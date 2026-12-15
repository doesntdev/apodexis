/* Optional statement forms. Build only existing syntax nodes. The spelling of
 * every introduced name is absent from the entire input, including free uses. */
static char *fresh_name(Parser *p) {
    char name[32];
    do {
        snprintf(name, sizeof name, "apxTmp%u", (*p->serial)++);
    } while (strstr(p->ctx->source, name));
    return apx_copy(p->ctx, name, strlen(name));
}
static ApxStmt *statement(Parser *p, char kind, char *name, ApxExpr *expr, ApxSpan span) {
    ApxStmt *s = apx_alloc(p->ctx, sizeof *s);
    s->kind = kind; s->name = name; s->expr = expr; s->span = span;
    return s;
}
static ApxExpr *variable(Parser *p, char *name, ApxSpan span) {
    ApxExpr *v = apx_alloc(p->ctx, sizeof *v);
    v->kind = APX_VAR_EXPR; v->text = name; v->span = span;
    return v;
}
static ApxExpr *unary(Parser *p, const char *head, ApxExpr *arg, unsigned depth) {
    ApxExpr *e = apx_alloc(p->ctx, sizeof *e);
    e->kind = APX_CALL_EXPR; e->text = apx_copy(p->ctx,head,strlen(head));
    e->span = arg->span; e->count = 1;
    e->args = apx_alloc(p->ctx,sizeof *e->args); e->args->expr = arg;
    expression_height(p->ctx,e,depth);
    return e;
}
/* [E x xs] can still be a three-item literal. Only a top-level colon
 * distinguishes the compact projection, not the variable name E. */
static int projection_start(Token *t) {
    if (!t || strcmp(t->text,"[") || !t->next || strcmp(t->next->text,"E")) return 0;
    unsigned level = 0;
    for (t=t->next->next; t; t=t->next) {
        if (!level && !strcmp(t->text,":")) return 1;
        if (!strcmp(t->text,"[") || !strcmp(t->text,"(")) ++level;
        if (!strcmp(t->text,"]") || !strcmp(t->text,")")) {
            if (!level) return 0;
            --level;
        }
    }
    return 0;
}
static ApxStmt *projection(Parser *p, ApxStmt *dest, Token *tokens, unsigned depth) {
    ApxContext *ctx = p->ctx;
    unsigned outer = depth;
    ApxType *array = dest->kind=='R' ? p->returns : dest->annotation;
    if (!array || array->kind!=APX_ARRAY)
        apx_fail(ctx,"P001","parse","unexpected_token",tokens->span,"use an array return or L name:[T] for a comprehension");
    expect(ctx,&tokens,"["); expect(ctx,&tokens,"E");
    Token *item = take(ctx,&tokens);
    require_ident(ctx,item->text,item->span);
    ApxExpr *xs = parse_expr(ctx,&tokens,depth);
    ApxStmt *head = NULL, **tail = &head;
    /* Evaluate a nontrivial source just once, including host effects. */
    if (xs->kind != APX_VAR_EXPR) {
        char *tmp = fresh_name(p);
        *tail = statement(p,'L',tmp,xs,xs->span); tail = &(*tail)->next;
        xs = variable(p,tmp,xs->span);
    }
    char *out = fresh_name(p);
    ApxExpr *type = apx_alloc(ctx,sizeof *type);
    type->kind = APX_TYPE_EXPR; type->marker = array->a; type->span = array->a->span;
    type->syntax_height = parsed_type_height(type->marker);
    ApxExpr *size = unary(p,"#",variable(p,xs->text,xs->span),depth+1);
    ApxExpr *buf = access_call(ctx,"buf",type,size,dest->span,depth);
    *tail = statement(p,'L',out,buf,dest->span);
    ApxStmt *loop = statement(p,'E',item->text,xs,item->span);
    (*tail)->next = loop; loop->next = dest;
    ApxStmt **body = &loop->body;
    ++depth;
    if (tokens && !strcmp(tokens->text,"?")) {
        tokens = tokens->next;
        ApxExpr *test = parse_expr(ctx,&tokens,depth);
        *body = statement(p,'?',NULL,test,test->span); body = &(*body)->body;
        ++depth;
    }
    syntax_depth(ctx,depth+1,item->span);
    expect(ctx,&tokens,":");
    ApxExpr *value = parse_expr(ctx,&tokens,depth+1);
    expect(ctx,&tokens,"]"); end_tokens(ctx,tokens);
    ApxExpr *push = access_call(ctx,"push",variable(p,out,item->span),value,value->span,depth);
    *body = statement(p,'S',out,push,value->span);
    dest->expr = unary(p,"finish",variable(p,out,dest->span),outer);
    return head;
}

/* The tail of the current lexical block becomes the success arm. Track the
 * hidden nesting explicitly; source spans still reference the authored bytes. */
static ApxField *payload(Parser *p, char *name, ApxSpan span) {
    ApxField *f = apx_alloc(p->ctx,sizeof *f);
    f->name = name; f->span = span;
    return f;
}
static ApxStmt *guarded_binding(Parser *p, Line *line, unsigned indent, unsigned depth) {
    ApxContext *ctx = p->ctx;
    Token *tokens = lex(ctx,line->text+3,line->span.start+3);
    Token *name = take(ctx,&tokens);
    require_ident(ctx,name->text,name->span);
    if (tokens && tokens->span.start == name->span.end)
        apx_fail(ctx,"P001","parse","unexpected_token",name->span,"expected space before guarded value");
    ApxExpr *value = parse_expr(ctx,&tokens,depth);
    int option = tokens && !strcmp(tokens->text,"none");
    if (option) tokens = tokens->next;
    else if (tokens) {
        expect(ctx,&tokens,"else");
        if (!tokens) apx_fail(ctx,"P001","parse","unexpected_token",line->span,"expected fallback after else");
    }
    syntax_depth(ctx,depth+3,line->span);
    ApxStmt *match = statement(p,'C',NULL,value,line->span);
    ApxArm *yes = apx_alloc(ctx,sizeof *yes), *no = apx_alloc(ctx,sizeof *no);
    match->arms = yes; yes->next = no;
    yes->span = no->span = line->span;
    yes->name = option ? "some" : "ok"; no->name = option ? "none" : "err";
    yes->bindings = payload(p,name->text,name->span);
    if (tokens) {
        if (strcmp(tokens->text,"R") && strcmp(tokens->text,"Z"))
            apx_fail(ctx,"P001","parse","unexpected_token",tokens->span,"guard fallback must return or trap");
        no->body = inline_leaf(p,line,tokens,indent+4);
    } else {
        ApxExpr *fallback;
        if (option) {
            fallback = apx_alloc(ctx,sizeof *fallback);
            fallback->kind = APX_CALL_EXPR; fallback->text = "none"; fallback->span = line->span;
        } else {
            char *reason = fresh_name(p);
            no->bindings = payload(p,reason,line->span);
            fallback = unary(p,"err",variable(p,reason,line->span),depth+2);
        }
        no->body = statement(p,'R',NULL,fallback,line->span);
    }
    if (!p->line || p->line->indent != indent)
        apx_fail(ctx,"P001","parse","unexpected_token",line->span,"guard needs a following statement at the same indentation");
    p->extra += 2;
    yes->body = parse_block(p,indent);
    p->extra -= 2;
    return match;
}

/* Resolve only after collecting every declaration. Preserve calls to user
 * functions and record constructors, including forward references. */
static void expand_calls(ApxContext *ctx, ApxProgram *program, ApxExpr *e) {
    if (e->kind == APX_CALL_EXPR) {
        const char *target = compact_builtin(e->text);
        if (target && !apx_find_function(program,e->text) && !apx_find_decl(program,e->text)) {
            if (apx_find_function(program,target) || apx_find_decl(program,target))
                apx_fail(ctx,"P001","parse","unexpected_token",e->span,"canonical alias target is shadowed");
            e->text = apx_copy(ctx,target,strlen(target));
        }
    }
    for (ApxArg *a=e->args; a; a=a->next) expand_calls(ctx,program,a->expr);
}
static void expand_body(ApxContext *ctx, ApxProgram *program, ApxStmt *body) {
    for (ApxStmt *s=body; s; s=s->next) {
        expand_calls(ctx,program,s->expr);
        expand_body(ctx,program,s->body);
        for (ApxArm *a=s->arms; a; a=a->next) expand_body(ctx,program,a->body);
    }
}
