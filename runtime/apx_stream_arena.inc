/* One marker per active, compiler-selected loop. Every generation stays on
 * the ordinary reset chain, even if a trap interrupts copying. Epochs are
 * monotone across nested calls: an outer rewind owns all younger epochs. */
struct ApxStream {
    struct ArenaChunk *parent, *discard;
    size_t parent_payload, parent_backing, dead_payload, dead_backing;
    uint64_t first;
};

static void stream_fresh_chunks(void) {
    arena_current = NULL;
    arena_next_capacity = APX_ARENA_INITIAL;
}

ApxStream *apx_stream_begin(void) {
    ApxStream *loop = allocate(sizeof *loop);
    loop->parent = arena_chunks;
    loop->parent_payload = memory_used;
    loop->parent_backing = arena_backing;
    /* Each entry costs semantic fuel. Reserve the last epoch for forwarding. */
    if (stream_epoch == UINT64_MAX - 1) apx_fuel_exhausted();
    loop->first = ++stream_epoch;
    ++stream_depth;
    stream_fresh_chunks();
    return loop;
}

void apx_stream_stage(ApxStream *loop) {
    loop->discard = arena_chunks;
    loop->dead_payload = memory_used - loop->parent_payload;
    loop->dead_backing = arena_backing - loop->parent_backing;
    stream_fresh_chunks();
}

/* Only checked carry shapes reach this seam. Marking discarded wrappers
 * preserves sharing across roots without an unbounded side table. A parent
 * value is immutable and cannot contain a reference into its child region. */
ApxValue *apx_stream_keep(ApxStream *loop, ApxValue *v) {
    if (!v || v->kind == VBUILDER) apx_trap("invalid stream carry");
    if (v->life.epoch < loop->first) return v;
    if (v->life.epoch == UINT64_MAX) return v->members.forward;
    ApxValue *out;
    switch (v->kind) {
    case VINT: out = apx_int(v->integer); break;
    case VBOOL: out = apx_bool((int32_t)v->integer); break;
    case VFLOAT: out = apx_float(v->scalar.real); break;
    case VSTR: out = apx_string(v->text, (int64_t)v->length); break;
    case VVARIANT:
        /* The only supported tags are static ok/err/some/none literals. */
        out = apx_variant(v->text, v->length ? apx_stream_keep(loop, v->items[0]) : NULL);
        break;
    case VARRAY:
        if (v->integer == BYTE_VIEW) {
            unsigned char *copy=allocate(v->length);
            byte_copy(copy,v);
            out=byte_view(copy,v->length);
        } else if (v->integer) {
            out = apx_array_i64_new((int64_t)v->length);
            if (v->length) memcpy(out->members.i64, v->members.i64, v->length * sizeof(int64_t));
        } else {
            out = apx_array_new((int64_t)v->length);
            for (size_t i = 0; i < v->length; i++)
                out->items[i] = apx_stream_keep(loop, v->items[i]);
        }
        break;
    default: apx_trap("unsupported stream carry"); return NULL;
    }
    v->life.epoch = UINT64_MAX;
    v->members.forward = out;
    return out;
}

void apx_stream_rewind(ApxStream *loop) {
    /* New carry -> dead iteration (including prior carry) -> parent. */
    struct ArenaChunk **link = &arena_chunks;
    while (*link != loop->discard) link = &(*link)->next;
    *link = loop->parent;
    while (loop->discard != loop->parent) {
        struct ArenaChunk *dead = loop->discard;
        loop->discard = dead->next;
        free(dead);
    }
    memory_used -= loop->dead_payload;
    arena_backing -= loop->dead_backing;
}

void apx_stream_end(void) {
    /* The final condition or an early return may expose a live result. Leave
     * it linked until the enclosing generation or invocation is reset. */
    --stream_depth;
}
