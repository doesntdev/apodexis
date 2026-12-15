/* Checked effect reachability, not a spelling heuristic. Propagate to a fixed
 * point so recursive helper cycles never recurse on the compiler's C stack. */
static int stream_expr(Emitter *owner, ApxExpr *e) {
    if (!e) return 0;
    if (e->function && owner->streams[e->function->index]) return 1;
    switch (e->opcode) {
    case APX_OP_cli_read: case APX_OP_cli_write: case APX_OP_cli_print: case APX_OP_cli_error:
    case APX_OP_asset_read: case APX_OP_fs_read_chunk: case APX_OP_stream_lines: case APX_OP_stream_csv_records:
        return 1;
    }
    for (ApxArg *a = e->args; a; a = a->next)
        if (stream_expr(owner, a->expr)) return 1;
    return 0;
}
static int stream_block(Emitter *owner, ApxStmt *s) {
    for (; s; s = s->next) {
        if (stream_expr(owner, s->expr) || stream_block(owner, s->body)) return 1;
        for (ApxArm *a = s->arms; a; a = a->next)
            if (stream_block(owner, a->body)) return 1;
    }
    return 0;
}
static void stream_functions(Emitter *owner) {
    size_t count = 0;
    ApxFunction *first = owner->program->functions;
    for (ApxFunction *f = first; f; f = f->next) ++count;
    owner->streams = apx_alloc(owner->ctx, count ? count : 1);
    int changed;
    do {
        changed = 0;
        for (ApxFunction *f = first; f; f = f->next)
            if (!owner->streams[f->index] && stream_block(owner, f->body)) {
                owner->streams[f->index] = 1;
                changed = 1;
            }
    } while (changed);
}

/* Bindings are assigned monotonically by the checker. The only escape paths
 * on a backedge are outer assignments and writes through older builders.
 * Builders cannot cross function/record boundaries, even inside containers. */
typedef struct {
    char *marker;
    unsigned first_local, count, roots[16];
} StreamLoop;
static int has_builder_type(ApxType *t) {
    return t && (t->kind == APX_BUILDER || has_builder_type(t->a) || has_builder_type(t->b));
}
static int touches_builder(ApxExpr *e, unsigned first_local) {
    if (!e) return 0;
    if (e->kind == APX_VAR_EXPR && e->binding < first_local && has_builder_type(e->type)) return 1;
    for (ApxArg *a = e->args; a; a = a->next)
        if (touches_builder(a->expr, first_local)) return 1;
    return 0;
}
static int stream_shape(ApxType *t) {
    switch (t->kind) {
    case APX_BOOL: case APX_I64: case APX_F64: case APX_STR: return 1;
    case APX_ARRAY: return t->a->kind == APX_I64 || t->a->kind == APX_STR;
    case APX_OPTION: return stream_shape(t->a);
    case APX_RESULT: return stream_shape(t->a) && stream_shape(t->b);
    default: return 0;
    }
}
static int stream_roots(StreamLoop *loop, ApxStmt *s) {
    for (; s; s = s->next) {
        if (touches_builder(s->expr, loop->first_local)) return 0;
        if (s->kind == 'S' && s->binding < loop->first_local && !scalar_type(s->expr->type)) {
            if (!stream_shape(s->expr->type)) return 0;
            unsigned n = 0;
            while (n < loop->count && loop->roots[n] != s->binding) ++n;
            if (n == loop->count) {
                if (n == sizeof loop->roots / sizeof *loop->roots) return 0;
                loop->roots[loop->count++] = s->binding;
            }
        }
        if (!stream_roots(loop, s->body)) return 0;
        for (ApxArm *a = s->arms; a; a = a->next)
            if (!stream_roots(loop, a->body)) return 0;
    }
    return 1;
}
static StreamLoop stream_open(FunctionEmitter *f, ApxStmt *s) {
    StreamLoop loop = {.first_local = s->binding};
    /* E snapshots its array before entry. Never mutate an iterated builder
     * (including a builder nested inside an option or array) across rewinds. */
    if (s->kind == 'E' && has_builder_type(s->expr->type)) return loop;
    if (!(s->kind == 'W' && stream_expr(f->owner, s->expr)) && !stream_block(f->owner, s->body))
        return loop;
    if (touches_builder(s->expr, s->binding) || !stream_roots(&loop, s->body)) return loop;
    loop.marker = call(f, "$apx_stream_begin", 'l', "");
    ++f->stream_depth;
    return loop;
}
static void stream_step(FunctionEmitter *f, const StreamLoop *loop) {
    if (!loop->marker || f->terminated) return;
    call1(f, "$apx_stream_stage", 0, 'l', loop->marker);
    for (unsigned i = 0; i < loop->count; i++) {
        char *address = binding_slot(f, loop->roots[i]);
        store(f, address, call2(f, "$apx_stream_keep", 'l', loop->marker, load(f, address)));
    }
    call1(f, "$apx_stream_rewind", 0, 'l', loop->marker);
}
static void stream_close(FunctionEmitter *f, const StreamLoop *loop) {
    if (!loop->marker) return;
    call(f, "$apx_stream_end", 0, "");
    --f->stream_depth;
}
