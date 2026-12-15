/* Monomorphic signatures: S/I/F/B are scalars, A/M/O wrap the following
 * type, R wraps it in result T str. Exceptions use syntax-aware checks. */
static ApxType *stdlib_type(Checker *c, const char **cursor) {
    char kind = *(*cursor)++;
    switch (kind) {
    case 'S':
        return type_new(c->ctx, APX_STR, NULL, NULL);
    case 'I':
        return type_new(c->ctx, APX_I64, NULL, NULL);
    case 'F':
        return type_new(c->ctx, APX_F64, NULL, NULL);
    case 'B':
        return type_new(c->ctx, APX_BOOL, NULL, NULL);
    case 'R':
        return type_new(c->ctx, APX_RESULT, stdlib_type(c, cursor),
                        type_new(c->ctx, APX_STR, NULL, NULL));
    case 'A':
    case 'M':
    case 'O':
        return type_new(c->ctx,
                        kind == 'A'   ? APX_ARRAY
                        : kind == 'M' ? APX_MAP
                                      : APX_OPTION,
                        stdlib_type(c, cursor), NULL);
    default:
        mismatch(c, no_span, "invalid internal standard library signature");
        return &poison_type;
    }
}
static ApxType *stdlib_fixed(Checker *c, ApxExpr *e) {
    const StdOp *op = std_op(e->opcode);
    const char *args = op->args, *result = op->result;
    size_t arity = 1;
    for (const char *s = args; *s; s++)
        if (*s == ',')
            arity++;
    positional(c, e, arity);
    int bad = 0;
    for (ApxArg *p = e->args; p; p = p->next) {
        if (poisoned(infer(c, p->expr, stdlib_type(c, &args))))
            bad = 1;
        if (*args == ',')
            args++;
    }
    return bad ? &poison_type : stdlib_type(c, &result);
}
static int orderable(ApxType *item) {
    return item->kind == APX_I64 || item->kind == APX_F64 || item->kind == APX_BOOL ||
           item->kind == APX_STR;
}
/* Resolve the first bare name only after binding the call. This avoids
 * changing how older user functions named table_decode are parsed. */
static ApxType *table_check(Checker *c, ApxExpr *e, int csv) {
    positional(c, e, 2);
    ApxExpr *name = e->args->expr;
    if (name->kind != APX_VAR_EXPR)
        mismatch(c, name->span, "table decoder expects a struct name");
    ApxDecl *decl = apx_find_decl(c->program, name->text);
    if (!decl)
        unknown(c, name->span);
    if (decl->is_enum || !decl->fields)
        mismatch(c, name->span, "expected a nonempty flat struct");
    unsigned width = 0;
    for (ApxField *f = decl->fields; f; f = f->next) {
        if (++width > 256 || !orderable(f->type))
            mismatch(c, name->span, "table rows need 1 to 256 scalar fields");
    }
    ApxType *row = type_at(c->ctx, APX_NAMED, NULL, NULL, name->span);
    row->name = name->text;
    name->kind = APX_TYPE_EXPR;
    name->marker = row;
    ApxType *s = type_new(c->ctx, APX_STR, NULL, NULL);
    ApxType *input = csv ? s : type_new(c->ctx, APX_ARRAY, type_new(c->ctx, APX_ARRAY, s, NULL), NULL);
    if (poisoned(infer(c, e->args->next->expr, input)))
        return &poison_type;
    return type_new(c->ctx, APX_RESULT, type_new(c->ctx, APX_ARRAY, row, NULL), s);
}
static ApxType *collection_check(Checker *c, ApxExpr *e, ApxType *expected) {
    const int op = e->opcode;
    int keyed = op == APX_OP_group_by || op == APX_OP_index_by || op == APX_OP_sort_by;
    positional(c, e,
               op == APX_OP_map_push                                     ? 3
               : (keyed || op == APX_OP_filter || op == APX_OP_contains) ? 2
                                                                         : 1);
    ApxArg *first = e->args;
    ApxExpr *second = first->next ? first->next->expr : NULL;
    ApxType *str = type_new(c->ctx, APX_STR, NULL, NULL);
    if (op == APX_OP_map_push || op == APX_OP_map_finish) {
        ApxType *builder = infer(c, first->expr, NULL);
        if (poisoned(builder))
            return &poison_type;
        if (builder->kind != APX_BUILDER || builder->a->kind != APX_MAP)
            mismatch(c, e->span, "use (buf map T capacity) for a map builder");
        if (op == APX_OP_map_finish)
            return type_new(c->ctx, APX_RESULT, builder->a, str);
        ApxType *k = infer(c, second, str), *v = infer(c, first->next->next->expr, builder->a->a);
        return poisoned(k) || poisoned(v) ? &poison_type : builder;
    }
    /* A predicate is a direct call target, not a first-class value. */
    ApxType *hint = NULL;
    if (op == APX_OP_filter) {
        if (second->kind != APX_VAR_EXPR)
            mismatch(c, second->span, "filter requires a named function");
        ApxFunction *test = apx_find_function(c->program, second->text);
        if (!test)
            unknown(c, second->span);
        if (!test->params || test->params->next || test->returns->kind != APX_BOOL)
            mismatch(c, second->span, "filter predicate must take one value and return bool");
        second->function = test;
        hint = type_new(c->ctx, APX_ARRAY, test->params->type, NULL);
    } else if (!poisoned(expected)) {
        if ((op == APX_OP_sort || op == APX_OP_sort_by || op == APX_OP_reverse || op == APX_OP_unique) &&
            expected->kind == APX_ARRAY)
            hint = expected;
        if (op == APX_OP_sum && (expected->kind == APX_I64 || expected->kind == APX_F64))
            hint = type_new(c->ctx, APX_ARRAY, expected, NULL);
        if ((op == APX_OP_min || op == APX_OP_max) && expected->kind == APX_OPTION)
            hint = type_new(c->ctx, APX_ARRAY, expected->a, NULL);
        if (op == APX_OP_group_by && expected->kind == APX_MAP && expected->a->kind == APX_ARRAY)
            hint = expected->a;
        if (op == APX_OP_index_by && expected->kind == APX_RESULT && expected->a->kind == APX_MAP)
            hint = type_new(c->ctx, APX_ARRAY, expected->a->a, NULL);
    }
    ApxType *array = infer(c, first->expr, hint);
    if (poisoned(array))
        return &poison_type;
    if (array->kind != APX_ARRAY || contains_builder(array))
        mismatch(c, e->span, "expected an array of non-builder elements");
    ApxType *item = array->a;
    if (op == APX_OP_contains) {
        if (poisoned(infer(c, second, item)))
            return &poison_type;
        return type_new(c->ctx, APX_BOOL, NULL, NULL);
    }
    if (op == APX_OP_filter || op == APX_OP_reverse)
        return array;
    if (op == APX_OP_sum) {
        if (item->kind != APX_I64 && item->kind != APX_F64)
            mismatch(c, e->span, "sum expects [i64] or [f64]");
        return item;
    }
    if (keyed) {
        if (item->kind != APX_NAMED)
            mismatch(c, e->span, "keyed operations require an array of structs");
        if (second->kind != APX_VAR_EXPR && second->kind != APX_STRING_EXPR)
            mismatch(c, second->span, "key must be a literal field name");
        if (second->kind == APX_STRING_EXPR && strlen(second->text) != second->length)
            unknown(c, second->span);
        ApxDecl *record = apx_find_decl(c->program, item->name);
        if (!record || record->is_enum)
            mismatch(c, e->span, "expected a known struct");
        ApxField *field = record->fields;
        unsigned position = 0;
        while (field && strcmp(field->name, second->text)) {
            field = field->next;
            position++;
        }
        if (!field)
            unknown(c, second->span);
        second->binding = position;
        if (op == APX_OP_sort_by) {
            if (!orderable(field->type))
                mismatch(c, second->span, "sort key must be scalar");
            return array;
        }
        if (field->type->kind != APX_STR)
            mismatch(c, second->span, "index/group key must be str");
        if (op == APX_OP_group_by)
            return type_new(c->ctx, APX_MAP, array, NULL);
        return type_new(c->ctx, APX_RESULT, type_new(c->ctx, APX_MAP, item, NULL), str);
    }
    if (!orderable(item))
        mismatch(c, e->span, "expected scalar array");
    if (op == APX_OP_min || op == APX_OP_max)
        return type_new(c->ctx, APX_OPTION, item, NULL);
    return array;
}
