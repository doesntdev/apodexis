/* Scalar bit patterns are moved with memcpy; bytes at either endian never
 * depend on pointer alignment. All offsets count bytes, not elements. */
#include <float.h>
static ApxValue *wire_words(int op, ApxValue *a, ApxValue *b) {
    int id = op - APX_OP_pack_u16_le;
    int big = id >= 12, read_word = id % 2, kind = (id % 12) / 2;
    size_t width = kind == 0 ? 2 : kind == 3 || kind == 5 ? 8 : 4;
    if (read_word) {
        require_kind(a, VARRAY);
        int64_t offset = integer(b);
        if (offset < 0 || (uint64_t)offset > a->length || a->length - (size_t)offset < width)
            apx_trap("binary field outside input");
        uint64_t bits = 0;
        for (size_t i = 0; i < width; i++) {
            unsigned char v;
            if (!binary_byte_at(a, (size_t)offset + i, &v))
                apx_trap("not a byte");
            bits |= (uint64_t)v << (8 * (big ? width - 1 - i : i));
        }
        if (kind == 4) {
            uint32_t u = (uint32_t)bits;
            float f;
            memcpy(&f, &u, 4);
            return sp_num(f);
        }
        if (kind == 5) {
            double f;
            memcpy(&f, &bits, 8);
            return sp_num(f);
        }
        if (kind == 2) {
            uint32_t u = (uint32_t)bits;
            int32_t i;
            memcpy(&i, &u, 4);
            return apx_int(i);
        }
        if (kind == 3) {
            int64_t i;
            memcpy(&i, &bits, 8);
            return apx_int(i);
        }
        return apx_int((int64_t)bits);
    }
    if (kind >= 4)
        require_kind(a, VARRAY);
    size_t count = kind < 4 ? 1 : a->length;
    size_check(count, width * sizeof(int64_t));
    apx_charge(count);
    ApxValue *out = apx_array_i64_new(count * width);
    for (size_t j = 0; j < count; j++) {
        uint64_t bits = 0;
        if (kind < 4) {
            int64_t i = integer(a);
            if ((kind == 0 && (i < 0 || i > UINT16_MAX)) ||
                (kind == 1 && (i < 0 || i > UINT32_MAX)) ||
                (kind == 2 && (i < INT32_MIN || i > INT32_MAX)))
                apx_trap("integer outside binary field");
            bits = (uint64_t)i;
        } else {
            double f = sp_at(a, j);
            if (kind == 4) {
                if (fabs(f) > FLT_MAX)
                    apx_trap("float outside binary32 range");
                float single = (float)f;
                uint32_t u;
                memcpy(&u, &single, 4);
                bits = u;
            } else
                memcpy(&bits, &f, 8);
        }
        for (size_t k = 0; k < width; k++)
            out->members.i64[j * width + k] = (bits >> (8 * (big ? width - 1 - k : k))) & 255;
    }
    return out;
}
static ApxValue *wire_join(ApxValue *parts) {
    require_kind(parts, VARRAY);
    size_t n = 0;
    for (size_t i = 0; i < parts->length; i++) {
        ApxValue *chunk = array_item(parts, i);
        require_kind(chunk, VARRAY);
        if (chunk->length > (size_t)INT64_MAX - n)
            apx_trap("byte total overflow");
        n += chunk->length;
    }
    apx_charge(parts->length);
    apx_charge(n / 32);
    ApxValue *out = apx_array_i64_new(n);
    size_t at = 0;
    for (size_t i = 0; i < parts->length; i++) {
        ApxValue *chunk = parts->items[i];
        for (size_t j = 0; j < chunk->length; j++) {
            unsigned char byte;
            if (!binary_byte_at(chunk, j, &byte))
                apx_trap("not a byte");
            out->members.i64[at++] = byte;
        }
    }
    return out;
}
/* Structured editing without a dynamic language type: each member value
 * is a complete JSON document; reassembly validates every fragment. */
static ApxValue *wire_parse(ApxValue *text) {
    require_kind(text, VSTR);
    text_charge(text->length);
    if (text->length > APX_INPUT)
        fail("R202", "runtime", "input_limit_exceeded", "native input hard limit exceeded");
    return parse_complete(text->text, text->length);
}
static ApxValue *std_wire(int op, ApxValue *a, ApxValue *b) {
    if (op < APX_OP_bytes_join)
        return wire_words(op, a, b);
    if (op == APX_OP_bytes_join)
        return wire_join(a);
    if (op == APX_OP_json_members || op == APX_OP_json_elements) {
        ApxValue *tree = wire_parse(a);
        size_t n = tree->length;
        if (op == APX_OP_json_elements) {
            require_kind(tree, VARRAY);
            ApxValue *out = apx_array_new(n);
            for (size_t i = 0; i < n; i++)
                out->items[i] = language_json_encode(tree->items[i]);
            return out;
        }
        require_kind(tree, VRECORD);
        size_check(n, sizeof(struct MapEntry));
        struct MapEntry *pairs = allocate(n * sizeof *pairs);
        ApxValue *out = map_new(n);
        for (size_t i = 0; i < n; i++)
            pairs[i] =
                (struct MapEntry){tree->members.names[i], key_length(tree, i), tree->items[i]};
        qsort(pairs, n, sizeof *pairs, entry_compare);
        for (size_t i = 0; i < n; i++) {
            out->members.names[i] = pairs[i].key;
            out->key_lengths[i] = pairs[i].length;
            out->items[i] = language_json_encode(pairs[i].item);
        }
        return out;
    }
    int object = op == APX_OP_json_object;
    require_kind(a, object ? VMAP : VARRAY);
    ApxValue *tree = object ? map_new(a->length) : apx_array_new(a->length);
    for (size_t i = 0; i < a->length; i++) {
        if (object)
            map_entry(tree, i, a, i);
        tree->items[i] = wire_parse(array_item(a, i));
    }
    return language_json_encode(tree);
}
