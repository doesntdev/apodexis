#ifndef APX_ARCHIVE_INC
#define APX_ARCHIVE_INC
#include <stdint.h>
#include <string.h>
#define ARCHIVE_MAX (8u * 1024u * 1024u)
struct archive_buffer {
    unsigned char *p;
    size_t n, cap;
};
static int archive_add(struct archive_buffer *b, const void *p, size_t n) {
    if (n > ARCHIVE_MAX || b->n > ARCHIVE_MAX - n)
        return 0;
    if (b->n + n > b->cap) {
        size_t c = b->cap ? b->cap : 256;
        while (c < b->n + n)
            c = c > ARCHIVE_MAX / 2 ? ARCHIVE_MAX : c * 2;
        unsigned char *q = allocate(c);
        if (b->n)
            memcpy(q, b->p, b->n);
        b->p = q;
        b->cap = c;
    }
    if (n)
        memcpy(b->p + b->n, p, n);
    b->n += n;
    return 1;
}
static uint32_t archive_crc(const unsigned char *p, size_t n) {
    uint32_t c = ~0u;
    for (size_t i = 0; i < n; i++) {
        c ^= p[i];
        for (int j = 0; j < 8; j++)
            c = (c >> 1) ^ ((0u - (c & 1u)) & 0xedb88320u);
    }
    return ~c;
}
static unsigned archive16(const unsigned char *p) { return p[0] | ((unsigned)p[1] << 8); }
static uint32_t archive32(const unsigned char *p) {
    return archive16(p) | ((uint32_t)archive16(p + 2) << 16);
}
static int archive_input(ApxValue *v, unsigned char **p, size_t *n) {
    if (!v || v->kind != VARRAY || v->length > ARCHIVE_MAX)
        return 0;
    apx_charge((int64_t)(1 + v->length / 16));
    *n = v->length;
    *p = allocate(*n ? *n : 1);
    for (size_t i = 0; i < *n; i++) {
        int64_t x = apx_array_i64_at(v, (int64_t)i);
        if (x < 0 || x > 255)
            return 0;
        (*p)[i] = (unsigned char)x;
    }
    return 1;
}
static ApxValue *archive_arr(const unsigned char *p, size_t n) {
    ApxValue *v = apx_array_i64_new((int64_t)n);
    for (size_t i = 0; i < n; i++)
        apx_array_i64_put(v, (int64_t)i, p[i]);
    return v;
}
static ApxValue *archive_err(const char *s) {
    return apx_variant("err", apx_string(s, (int64_t)strlen(s)));
}
struct archive_bits {
    const unsigned char *p;
    size_t n, at;
    unsigned hold, bits;
};
static int archive_getbits(struct archive_bits *b, unsigned n, unsigned *out) {
    while (b->bits < n) {
        if (b->at >= b->n)
            return 0;
        b->hold |= (unsigned)b->p[b->at++] << b->bits;
        b->bits += 8;
    }
    *out = b->hold & ((1u << n) - 1);
    b->hold >>= n;
    b->bits -= n;
    return 1;
}
static unsigned archive_rev(unsigned c, unsigned n) {
    unsigned r = 0;
    while (n--) {
        r = (r << 1) | (c & 1);
        c >>= 1;
    }
    return r;
}
struct archive_huff {
    unsigned first[16], offset[16], count[16], symbols[288];
};
static int archive_huff_make(struct archive_huff *h, const unsigned char *l, unsigned n) {
    unsigned next[16] = {0}, c = 0, at = 0;
    memset(h, 0, sizeof *h);
    if (n > 288)
        return 0;
    for (unsigned i = 0; i < n; i++) {
        if (l[i] > 15)
            return 0;
        if (l[i])
            h->count[l[i]]++;
    }
    for (unsigned i = 1; i <= 15; i++) {
        c = (c + h->count[i - 1]) << 1;
        h->first[i] = c;
        next[i] = h->offset[i] = at;
        at += h->count[i];
        if (c + h->count[i] > (1u << i))
            return 0;
    }
    if (c + h->count[15] != (1u << 15) && (n == 19 || at > 1 || (at == 1 && !h->count[1])))
        return 0;
    for (unsigned i = 0; i < n; i++)
        if (l[i])
            h->symbols[next[l[i]]++] = i;
    return 1;
}
static int archive_symbol(struct archive_bits *b, struct archive_huff *h, unsigned *out) {
    unsigned c = 0;
    apx_charge(1);
    for (unsigned l = 1; l <= 15; l++) {
        unsigned bit;
        if (!archive_getbits(b, 1, &bit))
            return 0;
        c = (c << 1) | bit;
        if (c - h->first[l] < h->count[l]) {
            *out = h->symbols[h->offset[l] + c - h->first[l]];
            return 1;
        }
    }
    return 0;
}
/* RFC 1951 length/distance bases and extra bits, shared with the encoder. */
static const unsigned short lb[29] = {3,  4,  5,  6,  7,  8,  9,  10, 11,  13,  15,  17,  19,  23, 27,
                                      31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258},
                            db[30] = {1,    2,    3,    4,    5,    7,    9,    13,    17,    25,
                                      33,   49,   65,   97,   129,  193,  257,  385,   513,   769,
                                      1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
static const unsigned char le[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2,
                                     2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0},
                           de[30] = {0, 0, 0, 0, 1, 1, 2, 2,  3,  3,  4,  4,  5,  5,  6,
                                     6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};
static int archive_inflate(const unsigned char *p, size_t n, unsigned char *out, size_t cap, size_t *on,
                           size_t *used) {
    struct archive_bits b = {p, n, 0, 0, 0};
    size_t o = 0;
    int last = 0;
    while (!last) {
        apx_charge(16);
        unsigned v, t;
        if (!archive_getbits(&b, 1, &v))
            return 0;
        last = v;
        if (!archive_getbits(&b, 2, &t))
            return 0;
        if (t == 0) {
            b.hold = 0;
            b.bits = 0;
            if (b.at + 4 > b.n)
                return 0;
            unsigned z = archive16(b.p + b.at), nz = archive16(b.p + b.at + 2);
            b.at += 4;
            if ((z ^ 65535u) != nz || b.at + z > b.n || z > cap - o)
                return 0;
            apx_charge(z / 16);
            memcpy(out + o, b.p + b.at, z);
            b.at += z;
            o += z;
            continue;
        }
        if (t == 3)
            return 0;
        unsigned char lens[320] = {0};
        struct archive_huff lh, dh;
        if (t == 1) {
            for (unsigned i = 0; i <= 143; i++)
                lens[i] = 8;
            for (unsigned i = 144; i <= 255; i++)
                lens[i] = 9;
            for (unsigned i = 256; i <= 279; i++)
                lens[i] = 7;
            for (unsigned i = 280; i < 288; i++)
                lens[i] = 8;
            if (!archive_huff_make(&lh, lens, 288))
                return 0;
            for (int i = 0; i < 32; i++)
                lens[i] = 5;
            if (!archive_huff_make(&dh, lens, 32))
                return 0;
        } else {
            unsigned nl, nd, nc;
            if (!archive_getbits(&b, 5, &v))
                return 0;
            nl = v + 257;
            if (!archive_getbits(&b, 5, &v))
                return 0;
            nd = v + 1;
            if (!archive_getbits(&b, 4, &v))
                return 0;
            nc = v + 4;
            if (nl > 286 || nd > 32)
                return 0;
            static const unsigned char ord[19] = {16, 17, 18, 0, 8,  7, 9,  6, 10, 5,
                                                  11, 4,  12, 3, 13, 2, 14, 1, 15};
            unsigned char cl[19] = {0};
            for (unsigned i = 0; i < nc; i++) {
                if (!archive_getbits(&b, 3, &v))
                    return 0;
                cl[ord[i]] = v;
            }
            struct archive_huff ch;
            if (!archive_huff_make(&ch, cl, 19))
                return 0;
            unsigned k = 0, total = nl + nd;
            while (k < total) {
                unsigned s;
                if (!archive_symbol(&b, &ch, &s))
                    return 0;
                if (s < 16)
                    lens[k++] = s;
                else {
                    unsigned r, x;
                    if (s == 16) {
                        if (!k || !archive_getbits(&b, 2, &v))
                            return 0;
                        r = v + 3;
                        x = lens[k - 1];
                    } else if (s == 17) {
                        if (!archive_getbits(&b, 3, &v))
                            return 0;
                        r = v + 3;
                        x = 0;
                    } else if (s == 18) {
                        if (!archive_getbits(&b, 7, &v))
                            return 0;
                        r = v + 11;
                        x = 0;
                    } else
                        return 0;
                    if (r > total - k)
                        return 0;
                    while (r--)
                        lens[k++] = x;
                }
            }
            if (!lens[256] || !archive_huff_make(&lh, lens, nl) ||
                !archive_huff_make(&dh, lens + nl, nd))
                return 0;
        }
        for (;;) {
            unsigned s;
            if (!archive_symbol(&b, &lh, &s))
                return 0;
            if (s < 256) {
                if (o >= cap)
                    return 0;
                out[o++] = s;
            } else if (s == 256)
                break;
            else {
                if (s < 257 || s > 285)
                    return 0;
                unsigned ix = s - 257, ex = 0;
                if (le[ix] && !archive_getbits(&b, le[ix], &ex))
                    return 0;
                size_t len = lb[ix] + ex;
                if (!archive_symbol(&b, &dh, &s) || s >= 30)
                    return 0;
                ex = 0;
                if (de[s] && !archive_getbits(&b, de[s], &ex))
                    return 0;
                size_t dist = db[s] + ex;
                if (dist > o || len > cap - o)
                    return 0;
                apx_charge((int64_t)len / 16);
                while (len--) {
                    out[o] = out[o - dist];
                    o++;
                }
            }
        }
    }
    *on = o;
    *used = b.at;
    return 1;
}
static int archive_name(ApxValue *v, const char **s, size_t *n) {
    if (!v || v->kind != VSTR || !v->length || v->length > 255)
        return 0;
    *s = v->text;
    *n = v->length;
    size_t part = 0;
    for (size_t i = 0; i <= *n; i++) {
        if (i == *n || (*s)[i] == '/') {
            if (i == part || (i - part == 1 && (*s)[part] == '.') ||
                (i - part == 2 && !memcmp(*s + part, "..", 2)))
                return 0;
            part = i + 1;
        } else if ((unsigned char)(*s)[i] < 32 || (*s)[i] == 127 || (*s)[i] == '\\' || (*s)[i] == ':')
            return 0;
    }
    return 1;
}
#include "deflate.inc"
static ApxValue *std_archive(int op, ApxValue *a, ApxValue *b, ApxValue *c) {
    (void)c;
    unsigned char *p;
    size_t n;
    if (op == 210 || op == 211) {
        if (!archive_input(a, &p, &n))
            return archive_err("invalid_byte_array");
        if (op == 210) {
            struct archive_buffer z = {0};
            if (!archive_add(&z, "\x1f\x8b\x08\x00\x00\x00\x00\x00\x00\xff", 10))
                return archive_err("archive_limit");
            if (!archive_deflate(&z, p, n))
                return archive_err("archive_limit");
            uint32_t crc = archive_crc(p, n), sz = (uint32_t)n;
            unsigned char tail[8];
            for (int i = 0; i < 4; i++) {
                tail[i] = crc >> (8 * i);
                tail[i + 4] = sz >> (8 * i);
            }
            if (!archive_add(&z, tail, 8))
                return archive_err("archive_limit");
            return apx_variant("ok", archive_arr(z.p, z.n));
        }
        if (n < 18 || p[0] != 31 || p[1] != 139 || p[2] != 8 || (p[3] & 0xe0))
            return archive_err("invalid_gzip");
        size_t at = 10;
        unsigned f = p[3];
        if (f & 4) {
            if (at + 2 > n)
                return archive_err("invalid_gzip");
            size_t x = archive16(p + at);
            at += 2;
            if (x > n - at)
                return archive_err("invalid_gzip");
            at += x;
        }
        for (unsigned bit = 8; bit <= 16; bit <<= 1)
            if (f & bit) {
                while (at < n && p[at++])
                    ;
                if (at > n)
                    return archive_err("invalid_gzip");
            }
        if (f & 2) {
            if (at + 2 > n || (archive_crc(p, at) & 65535u) != archive16(p + at))
                return archive_err("invalid_gzip");
            at += 2;
        }
        if (at + 8 > n)
            return archive_err("invalid_gzip");
        size_t expected = archive32(p + n - 4);
        if (expected > ARCHIVE_MAX || expected > 128 * n + 1024)
            return archive_err("expansion_limit");
        unsigned char *out = allocate(expected + 1);
        size_t on, used;
        if (!archive_inflate(p + at, n - at - 8, out, expected, &on, &used) || at + used + 8 != n ||
            archive_crc(out, on) != archive32(p + at + used) ||
            (uint32_t)on != archive32(p + at + used + 4))
            return archive_err("invalid_gzip");

        return apx_variant("ok", archive_arr(out, on));
    }
    if (op == 212) {
        if (!archive_input(a, &p, &n))
            return archive_err("invalid_byte_array");
        const char *name;
        size_t nn;
        if (!archive_name(b, &name, &nn))
            return archive_err("unsafe_name");
        struct archive_buffer z = {0};
        uint32_t crc = archive_crc(p, n);
        struct archive_buffer deflated = {0};
        int compress = archive_deflate(&deflated, p, n) && deflated.n < n;
        size_t compressed = compress ? deflated.n : n;
        unsigned char h[30] = {0x50, 0x4b, 3, 4, 20, 0, 0, 8, compress ? 8 : 0, 0, 0, 0, 33};
        h[14] = crc;
        h[15] = crc >> 8;
        h[16] = crc >> 16;
        h[17] = crc >> 24;
        for (int i = 0; i < 4; i++) {
            h[18 + i] = (compressed >> (8 * i));
            h[22 + i] = (n >> (8 * i));
        }
        h[26] = nn;
        if (!archive_add(&z, h, 30) || !archive_add(&z, name, nn) ||
            !archive_add(&z, compress ? deflated.p : p, compressed))
            return archive_err("archive_limit");
        unsigned char d[46] = {0x50, 0x4b, 1, 2, 20, 0, 20, 0, 0, 8, compress ? 8 : 0, 0, 0, 0, 33};
        d[16] = crc;
        d[17] = crc >> 8;
        d[18] = crc >> 16;
        d[19] = crc >> 24;
        for (int i = 0; i < 4; i++) {
            d[20 + i] = compressed >> (8 * i);
            d[24 + i] = n >> (8 * i);
        }
        d[28] = nn;
        uint32_t off = 30 + nn + compressed;
        if (!archive_add(&z, d, 46) || !archive_add(&z, name, nn))
            return archive_err("archive_limit");
        unsigned char e[22] = {0x50, 0x4b, 5, 6, 0, 0, 0, 0, 1, 0, 1, 0};
        uint32_t cds = 46 + nn;
        e[12] = cds;
        e[13] = cds >> 8;
        e[14] = cds >> 16;
        e[15] = cds >> 24;
        e[16] = off;
        e[17] = off >> 8;
        e[18] = off >> 16;
        e[19] = off >> 24;
        if (!archive_add(&z, e, 22))
            return archive_err("archive_limit");
        return apx_variant("ok", archive_arr(z.p, z.n));
    }
    if (op == 213 || op == 214) {
        if (!archive_input(a, &p, &n))
            return archive_err("invalid_byte_array");
        const char *name = "";
        size_t nn = 0;
        if (op == 214 && !archive_name(b, &name, &nn))
            return archive_err("unsafe_name");
        if (n < 22)
            return archive_err("invalid_zip");
        size_t ep = SIZE_MAX, low = n > 65557 ? n - 65557 : 0;
        for (size_t i = n - 22;; i--) {
            if (archive32(p + i) == 0x06054b50 && i + 22 + archive16(p + i + 20) == n) {
                ep = i;
                break;
            }
            if (i == low)
                break;
        }
        if (ep == SIZE_MAX || ep + 22 > n || archive16(p + ep + 4) || archive16(p + ep + 6) ||
            archive16(p + ep + 8) != archive16(p + ep + 10) || ep + 22u + archive16(p + ep + 20) != n)
            return archive_err("invalid_zip");
        unsigned count = archive16(p + ep + 10);
        size_t at = archive32(p + ep + 16), directory = at;
        if (at > ep || archive32(p + ep + 12) != ep - at || count > 4096)
            return archive_err("invalid_zip");
        ApxValue *names = apx_array_new(count), *result = NULL;
        Ordered *entries = allocate(count * sizeof *entries);
        for (unsigned i = 0; i < count; i++) {
            apx_charge(1);
            if (at + 46 > ep || archive32(p + at) != 0x02014b50)
                return archive_err("invalid_zip");
            unsigned nl = archive16(p + at + 28), xl = archive16(p + at + 30),
                     cl = archive16(p + at + 32), method = archive16(p + at + 10),
                     flags = archive16(p + at + 8);
            size_t cs = archive32(p + at + 20), us = archive32(p + at + 24), lo = archive32(p + at + 42);
            uint32_t crc = archive32(p + at + 16);
            if (at + 46u + nl + xl + cl > ep || (flags & ~0x806u) || lo + 30 > directory ||
                archive32(p + lo) != 0x04034b50 || us > ARCHIVE_MAX || cs > ARCHIVE_MAX ||
                (method != 0 && method != 8) || archive16(p + at + 34) || !nl || nl > 255 ||
                archive16(p + lo + 6) != flags || archive16(p + lo + 8) != method ||
                archive32(p + lo + 14) != crc || archive32(p + lo + 18) != cs ||
                archive32(p + lo + 22) != us || archive16(p + lo + 26) != nl)
                return archive_err("invalid_zip");
            size_t dat = lo + 30 + nl + archive16(p + lo + 28);
            if (dat + cs > directory || memcmp(p + at + 46, p + lo + 30, nl) || (!method && cs != us))
                return archive_err("invalid_zip");
            if (!valid_utf8(p + at + 46, nl))
                return archive_err("invalid_zip_name");
            ApxValue *label = apx_string((char *)p + at + 46, nl);
            const char *checked;
            size_t checked_len;
            if (!archive_name(label, &checked, &checked_len))
                return archive_err("unsafe_name");
            names->items[i] = label;
            entries[i] = (Ordered){label, label, i};
            if (op == 214 && nn == nl && !memcmp(name, p + at + 46, nn)) {
                if (result)
                    return archive_err("duplicate_key");
                if (us > cs * 128 + 1024)
                    return archive_err("expansion_limit");
                unsigned char *out = allocate(us + 1);
                size_t got = 0;
                if (method == 0) {
                    if (cs != us)
                        return archive_err("invalid_zip_entry");
                    memcpy(out, p + dat, us);
                    got = us;
                } else {
                    size_t used;
                    if (!archive_inflate(p + dat, cs, out, us, &got, &used) || used != cs)
                        return archive_err("invalid_zip_entry");
                }
                if (got != us || archive_crc(out, got) != crc)
                    return archive_err("invalid_zip_entry");
                result = apx_variant("ok", archive_arr(out, got));
            }
            at += 46u + nl + xl + cl;
        }
        if (at != ep)
            return archive_err("invalid_zip");
        entries = order_items(entries, count);
        for (size_t i = 1; i < count; i++)
            if (!compare_keys(entries[i - 1].key, entries[i].key))
                return archive_err("duplicate_key");
        if (op == 213)
            return apx_variant("ok", names);
        return result ? result : archive_err("entry_not_found");
    }
    return archive_err("unknown_opcode");
}
#endif
