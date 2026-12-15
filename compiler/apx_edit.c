/* Exact-source top-level editing. Only references resolved by the checked
 * frontend are rename sites; neither raw word matches nor inferred types are. */
#include "apx_edit.h"
#include <ctype.h>
#include <stdlib.h>
#include <string.h>

void apx_edit_free(ApxEditIndex *idx) {
    if (idx) {
        apx_tree_close(idx->tree);
        free(idx);
    }
}
int apx_edit_find(const ApxEditIndex *idx, const char *name) {
    for (size_t i = 0; i < idx->count; i++)
        if (!strcmp(name, idx->symbols[i].name))
            return (int)i;
    return -1;
}
static int by_position(const void *a, const void *b) {
    const ApxSymbol *x = a, *y = b;
    return (int)x->span.start - (int)y->span.start;
}
/* Header through the final code line, including its exact line ending. Leave
 * standalone comments and separators between declarations in their places. */
static size_t block_end(const char *src, size_t start) {
    size_t end = start;
    for (size_t i = start; src[i];) {
        size_t next = i + strcspn(src + i, "\n");
        if (src[next])
            next++;
        size_t code = i;
        while (code < next && isspace((unsigned char)src[code]))
            code++;
        if (code != next && src[code] != ';') {
            if (i != start && i == code)
                break;
            end = next;
        }
        i = next;
    }
    return end;
}
static int symbol(ApxEditIndex *idx, const char *name, const char *kind, ApxSpan header, ApxSpan token) {
    if (idx->count >= APX_EDIT_SYMBOLS)
        return 0;
    header.end = block_end(idx->source, header.start);
    idx->symbols[idx->count++] = (ApxSymbol){name, kind, header, token, 0};
    return 1;
}
static int reference(ApxEditIndex *idx, int owner, const char *name, ApxSpan site) {
    int to = apx_edit_find(idx, name);
    if (owner < 0 || to < 0 || idx->refs >= APX_EDIT_REFS || site.end > idx->symbols[owner].span.end ||
        site.start < idx->symbols[owner].span.start || site.end - site.start != strlen(name) ||
        memcmp(idx->source + site.start, name, strlen(name)))
        return 0;
    idx->ref[idx->refs++] = (ApxReference){owner, to, site};
    return 1;
}
static int type_refs(ApxEditIndex *idx, int owner, ApxType *t) {
    if (!t)
        return 1;
    if (t->kind == APX_NAMED)
        return reference(idx, owner, t->name, t->span);
    return type_refs(idx, owner, t->a) && type_refs(idx, owner, t->b);
}
static int field_refs(ApxEditIndex *idx, int owner, ApxField *f) {
    for (; f; f = f->next)
        if (!type_refs(idx, owner, f->type))
            return 0;
    return 1;
}
static int expr_refs(ApxEditIndex *idx, int owner, ApxExpr *e) {
    if (!e)
        return 1;
    if (e->kind == APX_TYPE_EXPR) {
        /* Lowered projection markers borrow the already indexed annotation
         * or return type. Never splice the same authored token twice. */
        return e->borrowed_marker || type_refs(idx, owner, e->marker);
    }
    if (e->kind == APX_VAR_EXPR && e->function)
        return reference(idx, owner, e->function->name, e->span);
    if (e->kind == APX_CALL_EXPR && !e->opcode && (e->function || e->record)) {
        const char *name = e->function ? e->function->name : e->record->name;
        size_t pos = e->span.start + 1;
        while (pos < e->span.end && isspace((unsigned char)idx->source[pos]))
            pos++;
        if (!reference(idx, owner, name, (ApxSpan){pos, pos + strlen(name)}))
            return 0;
    }
    for (ApxArg *a = e->args; a; a = a->next)
        if (!expr_refs(idx, owner, a->expr))
            return 0;
    return 1;
}
static int statements(ApxEditIndex *idx, int owner, ApxStmt *s) {
    for (; s; s = s->next) {
        if (!type_refs(idx, owner, s->annotation) || !expr_refs(idx, owner, s->expr) ||
            !statements(idx, owner, s->body))
            return 0;
        for (ApxArm *a = s->arms; a; a = a->next)
            if (!statements(idx, owner, a->body))
                return 0;
    }
    return 1;
}
static int collect(ApxEditIndex *idx, ApxProgram *p) {
    ApxFunction *lists[] = {p->functions, p->tests};
    for (ApxDecl *d = p->types; d; d = d->next)
        if (!symbol(idx, d->name, "type", d->span, d->name_span))
            return 0;
    for (int k = 0; k < 2; k++)
        for (ApxFunction *f = lists[k]; f; f = f->next)
            if (!symbol(idx, f->name, k ? "test" : "function", f->span, f->name_span))
                return 0;
    qsort(idx->symbols, idx->count, sizeof *idx->symbols, by_position);
    size_t line = 1, pos = 0;
    for (size_t i = 0; i < idx->count; i++) {
        while (pos < idx->symbols[i].span.start)
            if (idx->source[pos++] == '\n')
                line++;
        idx->symbols[i].line = line;
    }
    for (ApxDecl *d = p->types; d; d = d->next) {
        int owner = apx_edit_find(idx, d->name);
        if (!field_refs(idx, owner, d->fields))
            return 0;
        for (ApxVariant *v = d->variants; v; v = v->next)
            if (!field_refs(idx, owner, v->fields))
                return 0;
    }
    for (int k = 0; k < 2; k++)
        for (ApxFunction *f = lists[k]; f; f = f->next) {
            int owner = apx_edit_find(idx, f->name);
            if (!field_refs(idx, owner, f->params) || !type_refs(idx, owner, f->returns) ||
                !statements(idx, owner, f->body))
                return 0;
        }
    return 1;
}
const char *apx_edit_index(const char *source, ApxEditIndex **out, char **diag) {
    *out = NULL;
    *diag = NULL;
    ApxEditIndex *idx = calloc(1, sizeof *idx);
    if (!idx)
        return "resource_limit";
    idx->source = source;
    ApxProgram *program;
    idx->tree = apx_tree_open(source, 1, &program, diag);
    if (!idx->tree) {
        free(idx);
        return "invalid_candidate";
    }
    if (!collect(idx, program)) {
        apx_edit_free(idx);
        return "resource_limit";
    }
    *out = idx;
    return NULL;
}
void apx_edit_impact(const ApxEditIndex *idx, unsigned char *selected) {
    int queue[APX_EDIT_SYMBOLS];
    size_t n = 0;
    for (size_t i = 0; i < idx->count; i++)
        if (selected[i])
            queue[n++] = (int)i;
    for (size_t i = 0; i < n; i++)
        for (size_t j = 0; j < idx->refs; j++) {
            const ApxReference *r = &idx->ref[j];
            if (r->target == queue[i] && !selected[r->owner]) {
                selected[r->owner] = 1;
                queue[n++] = r->owner;
            }
        }
}

/* Parse a fragment as one declaration, still permitting unresolved references
 * to the surrounding program. B metadata cannot be smuggled in as a sibling. */
static int fragment(const ApxChange *c, const char *kind) {
    const char *src = c->source;
    if (!src || !*src || strlen(src) > APX_MAX_SOURCE - 4)
        return 0;
    for (const char *p = src; *p;) {
        if (*p == 'B')
            return 0;
        p += strcspn(p, "\n");
        if (*p)
            p++;
    }
    char *unit = malloc(strlen(src) + 5);
    if (!unit)
        return 0;
    strcpy(unit, "M a\n");
    strcat(unit, src);
    char *diag = NULL;
    ApxProgram *p = NULL;
    ApxContext *ctx = apx_tree_open(unit, 0, &p, &diag);
    int ok = 0;
    if (ctx) {
        ApxFunction *f = p->functions ? p->functions : p->tests;
        if (!!p->types + !!p->functions + !!p->tests == 1) {
            if (p->types)
                ok = !p->types->next && !strcmp(p->types->name, c->symbol) &&
                     (!kind || !strcmp(kind, "type"));
            else
                ok = !f->next && !strcmp(f->name, c->symbol) &&
                     (!kind || !strcmp(kind, f->is_test ? "test" : "function"));
        }
    }
    apx_tree_close(ctx);
    free(diag);
    free(unit);
    return ok;
}
static int rename_ok(const char *s) {
    if (!s || !*s || !strcmp(s, "_") || isdigit((unsigned char)*s) || apx_builtin_opcode(s))
        return 0;
    if (strspn(s, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz_0123456789") != strlen(s))
        return 0;
    const char *reserved[] = {"option", "result", "builder", "str", "bool", "true", "false"};
    for (size_t i = 0; i < sizeof reserved / sizeof *reserved; i++)
        if (!strcmp(s, reserved[i]))
            return 0;
    return 1;
}
typedef struct {
    ApxSpan span;
    const char *text;
    int newline;
} Splice;
static int order(const void *a, const void *b) {
    const Splice *x = a, *y = b;
    return (int)x->span.start - (int)y->span.start;
}
static int emit(char *out, size_t *n, const char *text, size_t size) {
    if (size > APX_MAX_SOURCE - *n)
        return 0;
    memcpy(out + *n, text, size);
    *n += size;
    out[*n] = 0;
    return 1;
}
static const char *compose(const ApxEditIndex *idx, const ApxChange *c, size_t n, Splice *sp,
                           char *out) {
    const char *rename[APX_EDIT_SYMBOLS] = {0};
    unsigned char replaced[APX_EDIT_SYMBOLS] = {0};
    size_t used = 0;
    for (size_t i = 0; i < n; i++) {
        const ApxChange *q = c + i;
        int k = apx_edit_find(idx, q->symbol);
        const int add = !strcmp(q->op, "add"), change = !strcmp(q->op, "rename");
        if (add && k >= 0)
            return "symbol_conflict";
        if (!add && k < 0)
            return "symbol_not_found";
        const char *dest = change ? q->new_name : q->symbol;
        if (change && !rename_ok(dest))
            return "invalid_name";
        for (size_t j = 0; j < i; j++)
            if (!strcmp(c[j].symbol, q->symbol) ||
                !strcmp(c[j].new_name ? c[j].new_name : c[j].symbol, dest))
                return "symbol_conflict";
        if (change && apx_edit_find(idx, dest) >= 0)
            return "symbol_conflict";
        if (!strcmp(q->symbol, "main") && (change || !strcmp(q->op, "remove")))
            return "protected_entrypoint";
        if (add || !strcmp(q->op, "replace")) {
            if (!fragment(q, add ? NULL : idx->symbols[k].kind))
                return "invalid_fragment";
            if (add)
                continue;
            replaced[k] = 1;
            sp[used++] = (Splice){idx->symbols[k].span, q->source, 1};
        } else if (!strcmp(q->op, "remove")) {
            replaced[k] = 1;
            sp[used++] = (Splice){idx->symbols[k].span, "", 0};
        } else if (change) {
            rename[k] = dest;
            sp[used++] = (Splice){idx->symbols[k].name_span, dest, 0};
        } else
            return "invalid_operation";
    }
    for (size_t i = 0; i < idx->refs; i++) {
        const ApxReference *r = idx->ref + i;
        if (!replaced[r->owner] && rename[r->target])
            sp[used++] = (Splice){r->span, rename[r->target], 0};
    }
    qsort(sp, used, sizeof *sp, order);
    size_t at = 0, pos = 0;
    for (size_t i = 0; i < used; i++) {
        if (sp[i].span.start < pos)
            return "symbol_conflict";
        if (!emit(out, &at, idx->source + pos, sp[i].span.start - pos) ||
            !emit(out, &at, sp[i].text, strlen(sp[i].text)))
            return "source_limit";
        pos = sp[i].span.end;
        if (sp[i].newline && idx->source[pos] && out[at - 1] != '\n' && !emit(out, &at, "\n", 1))
            return "source_limit";
    }
    if (!emit(out, &at, idx->source + pos, strlen(idx->source + pos)))
        return "source_limit";
    for (size_t i = 0; i < n; i++)
        if (!strcmp(c[i].op, "add")) {
            if (at && out[at - 1] != '\n' && !emit(out, &at, "\n", 1))
                return "source_limit";
            if (!emit(out, &at, c[i].source, strlen(c[i].source)))
                return "source_limit";
        }
    return !strcmp(idx->source, out) ? "no_change" : NULL;
}
const char *apx_edit_apply(const ApxEditIndex *idx, const ApxChange *changes, size_t n, char **candidate,
                           char **diag, ApxEditIndex **result) {
    if (result)
        *result = NULL;
    *candidate = NULL;
    *diag = NULL;
    if (!n || n > APX_EDIT_CHANGES)
        return "invalid_operation";
    Splice *sp = calloc(n + idx->refs, sizeof *sp);
    char *out = malloc(APX_MAX_SOURCE + 1);
    if (!sp || !out) {
        free(sp);
        free(out);
        return "resource_limit";
    }
    const char *error = compose(idx, changes, n, sp, out);
    free(sp);
    ApxEditIndex *checked = NULL;
    if (!error)
        error = apx_edit_index(out, &checked, diag);
    if (result)
        *result = checked;
    else
        apx_edit_free(checked);
    if (error)
        free(out);
    else
        *candidate = out;
    return error;
}
