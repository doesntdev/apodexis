/* Native, deterministic collection primitives. A stable bottom-up merge avoids
 * platform qsort tie behavior and charges comparisons independent of libc. */
typedef struct {
    ApxValue *key, *item;
    size_t original;
} Ordered;

ApxValue *apx_filter_finish(ApxValue *array, int64_t kept) {
    require_kind(array, VARRAY);
    if (array->integer || kept < 0 || (uint64_t)kept > array->length)
        bounds();
    array->length = (size_t)kept;
    return array;
}
static void order_key(ApxValue *v) {
    if (!v || (v->kind != VINT && v->kind != VBOOL && v->kind != VFLOAT && v->kind != VSTR))
        apx_trap("expected scalar sort key");
    if (v->kind == VFLOAT && !isfinite(v->scalar.real))
        apx_trap("finite sort key required");
}
static int compare_keys(ApxValue *x, ApxValue *y) {
    apx_charge(1);
    if (x->kind != y->kind)
        apx_trap("mismatched key types");
    if (x->kind == VSTR) {
        apx_charge((int64_t)((x->length < y->length ? x->length : y->length) / 32));
        return key_compare(x->text, x->length, y->text, y->length);
    }
    if (x->kind == VFLOAT)
        return (x->scalar.real > y->scalar.real) - (x->scalar.real < y->scalar.real);
    return (x->integer > y->integer) - (x->integer < y->integer);
}
static Ordered *order_items(Ordered *items, size_t n) {
    if (n < 2)
        return items;
    Ordered *dest = allocate(n * sizeof *dest);
    for (size_t width = 1; width < n; width *= 2) {
        for (size_t lo = 0; lo < n; lo += 2 * width) {
            size_t mid = lo + width < n ? lo + width : n, end = mid + width < n ? mid + width : n;
            size_t i = lo, j = mid;
            for (size_t k = lo; k < end; k++) {
                if (i < mid && (j == end || compare_keys(items[i].key, items[j].key) <= 0))
                    dest[k] = items[i++];
                else
                    dest[k] = items[j++];
            }
        }
        Ordered *tmp = items;
        items = dest;
        dest = tmp;
    }
    return items;
}
static void set_entry(ApxValue *map, size_t i, ApxValue *key, ApxValue *val) {
    map->members.names[i] = key->text;
    map->key_lengths[i] = key->length;
    map->items[i] = val;
}
static ApxValue *batch_map(Ordered *entries, size_t n, int group) {
    ApxValue *out = map_new(n);
    size_t used = 0;
    for (size_t i = 0; i < n;) {
        size_t last = i + 1;
        while (last < n && !compare_keys(entries[i].key, entries[last].key))
            last++;
        ApxValue *payload = entries[i].item;
        if (group) {
            payload = apx_array_new((int64_t)(last - i));
            for (size_t j = i; j < last; j++)
                payload->items[j - i] = entries[j].item;
        } else if (last != i + 1)
            return host_error("duplicate_key");
        set_entry(out, used++, entries[i].key, payload);
        i = last;
    }
    out->length = used;
    return group ? out : apx_variant("ok", out);
}
static ApxValue *collection_order(int op, ApxValue *a, ApxValue *b) {
    int finish = op == APX_OP_map_finish;
    require_kind(a, finish ? VBUILDER : VARRAY);
    size_t n = a->length;
    apx_charge((int64_t)n);
    size_check((int64_t)n, sizeof(Ordered));
    Ordered *entries = allocate(n * sizeof *entries);
    ApxValue **pairs = finish ? builder_items(a) : NULL;
    int keyed = op == APX_OP_index_by || op == APX_OP_group_by || op == APX_OP_sort_by;
    for (size_t i = 0; i < n; i++) {
        ApxValue *v, *key;
        if (finish) {
            ApxValue *pair = pairs[i];
            require_kind(pair, VMAP);
            if (pair->length != 1)
                return host_error("expected_singleton");
            key = value(VSTR);
            key->text = pair->members.names[0];
            key->length = key_length(pair, 0);
            v = pair->items[0];
        } else {
            v = array_item(a, i);
            key = keyed ? apx_field_index(v, integer(b)) : v;
        }
        order_key(key);
        if (op == APX_OP_group_by || op == APX_OP_index_by)
            require_kind(key, VSTR);
        entries[i] = (Ordered){key, v, i};
    }
    entries = order_items(entries, n);
    if (finish || op == APX_OP_group_by || op == APX_OP_index_by)
        return batch_map(entries, n, op == APX_OP_group_by);
    ApxValue *out = apx_array_new((int64_t)n);
    if (op == APX_OP_unique) {
        unsigned char *keep = allocate(n);
        size_t used = 0;
        for (size_t i = 0; i < n; i++)
            if (!i || compare_keys(entries[i - 1].key, entries[i].key))
                keep[entries[i].original] = 1;
        for (size_t i = 0; i < n; i++)
            if (keep[i])
                out->items[used++] = array_item(a, i);
        out->length = used;
    } else
        for (size_t i = 0; i < n; i++)
            out->items[i] = entries[i].item;
    return out;
}
static ApxValue *std_collections(int op, ApxValue *a, ApxValue *b, ApxValue *c) {
    if (op == APX_OP_map_push) {
        require_kind(a, VBUILDER);
        require_kind(b, VSTR);
        apx_charge(1);
        ApxValue *pair = map_new(1);
        set_entry(pair, 0, b, c);
        return apx_builtin(20, a, pair);
    }
    if (op == APX_OP_map_finish || op == APX_OP_sort || op == APX_OP_unique || op == APX_OP_sort_by ||
        op == APX_OP_index_by || op == APX_OP_group_by)
        return collection_order(op, a, b);
    require_kind(a, VARRAY);
    size_t n = a->length;
    if (op == APX_OP_contains) {
        for (size_t i = 0; i < n; i++) {
            ApxValue tmp;
            apx_charge(1);
            if (equal(array_read(a, i, &tmp), b, 0))
                return apx_bool(1);
        }
        return apx_bool(0);
    }
    apx_charge((int64_t)n);
    if (op == APX_OP_reverse) {
        ApxValue *out = apx_array_new((int64_t)n);
        for (size_t i = 0; i < n; i++)
            out->items[n - i - 1] = array_item(a, i);
        return out;
    }
    if (op == APX_OP_sum) {
        /* The checked element kind is carried explicitly, including for []. */
        if (integer(b)) {
            double total = 0;
            for (size_t i = 0; i < n; i++) {
                ApxValue *v = array_item(a, i);
                require_kind(v, VFLOAT);
                total += v->scalar.real;
                if (!isfinite(total))
                    apx_trap("non-finite sum");
            }
            return apx_float(total);
        }
        int64_t total = 0;
        for (size_t i = 0; i < n; i++)
            total = apx_i64_checked(1, total, apx_array_i64_at(a, (int64_t)i));
        return apx_int(total);
    }
    if (op == APX_OP_min || op == APX_OP_max) {
        if (!n)
            return apx_variant("none", NULL);
        ApxValue *best = array_item(a, 0);
        order_key(best);
        for (size_t i = 1; i < n; i++) {
            ApxValue *v = array_item(a, i);
            order_key(v);
            int cmp = compare_keys(v, best);
            if (op == APX_OP_min ? cmp < 0 : cmp > 0)
                best = v;
        }
        return apx_variant("some", best);
    }
    apx_trap("invalid collection operation");
    return NULL;
}
