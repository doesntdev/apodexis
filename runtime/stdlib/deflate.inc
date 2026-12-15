/* One fixed-Huffman DEFLATE block. One prior position per 3-byte hash,
 * bounded match length and distance: no data-dependent chain search. */
struct archive_writer {
    struct archive_buffer *out;
    unsigned pending, bits;
};
static int archive_emit(struct archive_writer *w, unsigned value, unsigned bits) {
    w->pending |= value << w->bits;
    w->bits += bits;
    while (w->bits >= 8) {
        unsigned char x = (unsigned char)w->pending;
        if (!archive_add(w->out, &x, 1))
            return 0;
        w->bits -= 8;
        w->pending >>= 8;
    }
    return 1;
}
static int archive_literal(struct archive_writer *w, unsigned sym) {
    unsigned bits = sym < 144 ? 8 : sym < 256 ? 9 : sym < 280 ? 7 : 8;
    unsigned val = sym < 144   ? 48 + sym
                   : sym < 256 ? 400 + sym - 144
                   : sym < 280 ? sym - 256
                               : 192 + sym - 280;
    return archive_emit(w, archive_rev(val, bits), bits);
}
static int archive_deflate(struct archive_buffer *out, const unsigned char *data, size_t size) {
    struct archive_writer w = {out, 0, 0};
    if (!archive_emit(&w, 3, 3))
        return 0;
    size_t slots = 256;
    while (slots < size && slots < 32768)
        slots *= 2;
    uint32_t *last = allocate(slots * sizeof *last);
    for (size_t i = 0; i < size;) {
        size_t matched = 0, dist = 0;
        apx_charge(1);
        if (size - i >= 3) {
            unsigned key = ((data[i] * 251u + data[i + 1]) * 251u + data[i + 2]) & (slots - 1);
            size_t prev = last[key];
            last[key] = (uint32_t)i + 1;
            if (prev && i - (prev - 1) <= 32768) {
                dist = i - (prev - 1);
                /* Bound compression ratio below the decoder's expansion cap. */
                while (matched < 192 && matched < size - i &&
                       data[i + matched] == data[i + matched - dist])
                    matched++;
            }
        }
        if (matched < 3) {
            if (!archive_literal(&w, data[i++]))
                return 0;
            continue;
        }
        unsigned li = 0, di = 0;
        while (li < 28 && lb[li + 1] <= matched)
            li++;
        while (di < 29 && db[di + 1] <= dist)
            di++;
        if (!archive_literal(&w, 257 + li) || !archive_emit(&w, (unsigned)matched - lb[li], le[li]) ||
            !archive_emit(&w, archive_rev(di, 5), 5) ||
            !archive_emit(&w, (unsigned)dist - db[di], de[di]))
            return 0;
        i += matched;
    }
    if (!archive_literal(&w, 256))
        return 0;
    return !w.bits || archive_emit(&w, 0, 8 - w.bits);
}
