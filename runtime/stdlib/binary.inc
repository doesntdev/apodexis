/* Binary group: byte values are represented by [i64], checked at every boundary. */
static ApxValue *binary_error(const char *message) {
    return apx_variant("err", apx_string(message, (int64_t)strlen(message)));
}
static ApxValue *binary_ok(ApxValue *value) { return apx_variant("ok", value); }
static int binary_byte_at(ApxValue *value, size_t index, unsigned char *out) {
    if (!value || value->kind != VARRAY || index >= value->length)
        return 0;
    int64_t n = value->integer ? packed_at(value,index)
                               : (value->items[index] && value->items[index]->kind == VINT
                                      ? value->items[index]->integer
                                      : -1);
    if (n < 0 || n > 255)
        return 0;
    *out = (unsigned char)n;
    return 1;
}
static int binary_validate_bytes(ApxValue *value) {
    if (!value || value->kind != VARRAY)
        return 0;
    if (value->integer != BYTE_VIEW) for (size_t i = 0; i < value->length; i++) {
        unsigned char byte;
        if (!binary_byte_at(value, i, &byte))
            return 0;
    }
    apx_charge((int64_t)(value->length / 32u + 1u));
    return 1;
}
static ApxValue *binary_bytes(const unsigned char *data, size_t length) {
    unsigned char *copy = allocate(length);
    if (length) memcpy(copy,data,length);
    return byte_view(copy,length);
}
static int binary_copy_bytes(ApxValue *array, unsigned char **data) {
    if (!binary_validate_bytes(array))
        return 0;
    unsigned char *bytes = allocate(array->length ? array->length : 1);
    if (array->integer == BYTE_VIEW) {
        byte_copy(bytes,array);
        *data=bytes;
        return 1;
    }
    for (size_t i = 0; i < array->length; i++) {
        unsigned char byte;
        if (!binary_byte_at(array, i, &byte))
            return 0;
        bytes[i] = byte;
    }
    *data = bytes;
    return 1;
}
static int binary_utf8_bytes(ApxValue *array, unsigned char **data) {
    unsigned char *bytes;
    if (!binary_copy_bytes(array, &bytes) || !valid_utf8(bytes, array->length))
        return 0;
    *data = bytes;
    return 1;
}
static int binary_hex_value(unsigned char c) {
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    return -1;
}
static const char binary_b64_alphabet[] =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
static int binary_b64_value(unsigned char c) {
    for (int i = 0; i < 64; i++)
        if ((unsigned char)binary_b64_alphabet[i] == c)
            return i;
    return -1;
}
static ApxValue *std_binary(int op, ApxValue *a, ApxValue *b, ApxValue *c) {
    (void)c;
    if (op == 170)
        return binary_validate_bytes(a) ? binary_ok(a) : binary_error("byte out of range");
    if (op == 171) {
        if (!binary_validate_bytes(a))
            return binary_error("byte out of range");
        return binary_ok(apx_int((int64_t)a->length));
    }
    if (op == 172) {
        if (!binary_validate_bytes(a) || !binary_validate_bytes(b))
            return binary_error("byte out of range");
        if (b->length > (size_t)INT64_MAX - a->length)
            return binary_error("byte result too large");
        ApxValue *out = apx_array_i64_new((int64_t)(a->length + b->length));
        for (size_t i = 0; i < a->length; i++)
            apx_array_i64_put(out, (int64_t)i, apx_array_i64_at(a, (int64_t)i));
        for (size_t i = 0; i < b->length; i++)
            apx_array_i64_put(out, (int64_t)(a->length + i), apx_array_i64_at(b, (int64_t)i));
        return binary_ok(out);
    }
    if (op == 173) {
        if (!binary_validate_bytes(a))
            return binary_error("byte out of range");
        int64_t start = integer(b), count = integer(c);
        if (start < 0 || count < 0 || (uint64_t)start > a->length ||
            (uint64_t)count > a->length - (size_t)start)
            return binary_error("byte slice out of bounds");
        if (a->integer==BYTE_VIEW) return binary_ok(byte_slice(a,(size_t)start,(size_t)count));
        ApxValue *out = apx_array_i64_new(count);
        for (int64_t i = 0; i < count; i++)
            apx_array_i64_put(out, i, apx_array_i64_at(a, start + i));
        return binary_ok(out);
    }
    if (op == 174) {
        if (!a || a->kind != VSTR)
            return binary_error("expected UTF-8 text");
        apx_charge((int64_t)(a->length / 32u + 1u));
        return byte_view(a->text, a->length);
    }
    if (op == 175) {
        if (!binary_validate_bytes(a))
            return binary_error("byte out of range");
        if (a->integer == BYTE_VIEW && a->length == a->scalar.split) {
            /* Keep the validation charge of binary_utf8_bytes, even on failure. */
            apx_charge((int64_t)(a->length / 32u + 1u));
            if (!valid_utf8((const unsigned char *)a->text,a->length))
                return binary_error("invalid UTF-8 bytes");
            return binary_ok(apx_string(a->text,(int64_t)a->length));
        }
        unsigned char *bytes;
        if (!binary_utf8_bytes(a, &bytes))
            return binary_error("invalid UTF-8 bytes");
        return binary_ok(apx_string((const char *)bytes, (int64_t)a->length));
    }
    if (op == 176 || op == 178) {
        if (!binary_validate_bytes(a))
            return binary_error("byte out of range");
        size_t factor = op == 176 ? 4u : 2u;
        if (a->length > (SIZE_MAX - 1u) / factor)
            return binary_error("byte result too large");
        size_t n = op == 176 ? ((a->length + 2u) / 3u) * 4u : a->length * 2u;
        char *out = allocate(n + 1u);
        static const char hex[] = "0123456789abcdef";
        if (op == 178) {
            for (size_t i = 0; i < a->length; i++) {
                unsigned char x = (unsigned char)apx_array_i64_at(a, (int64_t)i);
                out[2 * i] = hex[x >> 4];
                out[2 * i + 1] = hex[x & 15];
            }
        } else {
            size_t i = 0, j = 0;
            while (i + 3u <= a->length) {
                unsigned x = (unsigned)apx_array_i64_at(a, (int64_t)i) << 16 |
                             (unsigned)apx_array_i64_at(a, (int64_t)i + 1) << 8 |
                             (unsigned)apx_array_i64_at(a, (int64_t)i + 2);
                out[j++] = binary_b64_alphabet[(x >> 18) & 63];
                out[j++] = binary_b64_alphabet[(x >> 12) & 63];
                out[j++] = binary_b64_alphabet[(x >> 6) & 63];
                out[j++] = binary_b64_alphabet[x & 63];
                i += 3;
            }
            if (i < a->length) {
                unsigned x = (unsigned)apx_array_i64_at(a, (int64_t)i) << 16;
                if (i + 1u < a->length)
                    x |= (unsigned)apx_array_i64_at(a, (int64_t)i + 1) << 8;
                out[j++] = binary_b64_alphabet[(x >> 18) & 63];
                out[j++] = binary_b64_alphabet[(x >> 12) & 63];
                out[j++] = i + 1u < a->length ? binary_b64_alphabet[(x >> 6) & 63] : '=';
                out[j++] = '=';
            }
        }
        out[n] = 0;
        apx_charge((int64_t)(a->length / 32u + 1u));
        return binary_ok(apx_string(out, (int64_t)n));
    }
    if (op == 177) {
        if (!a || a->kind != VSTR || a->length % 4u)
            return binary_error("invalid canonical base64");
        size_t n = a->length, pad = 0;
        if (n && a->text[n - 1] == '=')
            pad++;
        if (n > 1 && a->text[n - 2] == '=')
            pad++;
        if (pad > 2 || (pad && n == 0))
            return binary_error("invalid canonical base64");
        for (size_t i = 0; i < n - pad; i++)
            if (binary_b64_value((unsigned char)a->text[i]) < 0)
                return binary_error("invalid canonical base64");
        for (size_t i = n - pad; i < n; i++)
            if (a->text[i] != '=')
                return binary_error("invalid canonical base64");
        if ((pad == 1 && (n < 4 || binary_b64_value((unsigned char)a->text[n - 2]) < 0)) ||
            (pad == 2 && (n < 4 || binary_b64_value((unsigned char)a->text[n - 3]) < 0)))
            return binary_error("invalid canonical base64");
        if ((pad == 1 && (binary_b64_value((unsigned char)a->text[n - 2]) & 3)) ||
            (pad == 2 && (binary_b64_value((unsigned char)a->text[n - 3]) & 15)))
            return binary_error("invalid canonical base64");
        size_t outn = n / 4u * 3u - pad;
        unsigned char *out = allocate(outn ? outn : 1);
        size_t j = 0;
        for (size_t i = 0; i < n; i += 4) {
            int x0 = binary_b64_value((unsigned char)a->text[i]),
                x1 = binary_b64_value((unsigned char)a->text[i + 1]);
            int x2 = a->text[i + 2] == '=' ? 0 : binary_b64_value((unsigned char)a->text[i + 2]);
            int x3 = a->text[i + 3] == '=' ? 0 : binary_b64_value((unsigned char)a->text[i + 3]);
            unsigned x = (unsigned)x0 << 18 | (unsigned)x1 << 12 | (unsigned)x2 << 6 | (unsigned)x3;
            if (j < outn)
                out[j++] = (unsigned char)(x >> 16);
            if (j < outn)
                out[j++] = (unsigned char)(x >> 8);
            if (j < outn)
                out[j++] = (unsigned char)x;
        }
        apx_charge((int64_t)(n / 32u + 1u));
        return binary_ok(byte_view(out, outn));
    }
    if (op == 179) {
        if (!a || a->kind != VSTR || (a->length & 1u))
            return binary_error("invalid canonical hex");
        size_t n = a->length / 2u;
        ApxValue *out = apx_array_i64_new((int64_t)n);
        for (size_t i = 0; i < n; i++) {
            int hi = binary_hex_value((unsigned char)a->text[i * 2]),
                lo = binary_hex_value((unsigned char)a->text[i * 2 + 1]);
            if (hi < 0 || lo < 0)
                return binary_error("invalid canonical hex");
            apx_array_i64_put(out, (int64_t)i, hi * 16 + lo);
        }
        apx_charge((int64_t)(a->length / 32u + 1u));
        return binary_ok(out);
    }
    if (op == 180 || op == 181 || op == 182) {
        unsigned char *left = NULL, *right = NULL;
        size_t leftn, rightn = 0;
        if (op == 181) {
            if (!a || a->kind != VSTR)
                return binary_error("expected text");
            left = (unsigned char *)a->text;
            leftn = a->length;
        } else {
            if (!binary_copy_bytes(a, &left))
                apx_trap("byte out of range");
            leftn = a->length;
        }
        if (op == 182) {
            if (!binary_copy_bytes(b, &right))
                apx_trap("byte out of range");
            rightn = b->length;
        }
        if (rightn > SIZE_MAX - leftn)
            apx_trap("byte result too large");
        unsigned char *joined = allocate(leftn + rightn ? leftn + rightn : 1);
        if (leftn)
            memcpy(joined, left, leftn);
        if (rightn)
            memcpy(joined + leftn, right, rightn);
        char digest[65];
        binary_sha256(joined, leftn + rightn, digest);
        apx_charge((int64_t)((leftn + rightn) / 32u + 1u));
        return apx_string(digest, 64);
    }
    if (op == 183 || op == 184) {
        if (!binary_validate_bytes(a) || !binary_validate_bytes(b))
            return binary_error("byte out of range");
        size_t common = a->length < b->length ? a->length : b->length;
        int cmp = 0;
        for (size_t i = 0; i < common; i++) {
            int x = (int)apx_array_i64_at(a, (int64_t)i), y = (int)apx_array_i64_at(b, (int64_t)i);
            if (x != y) {
                cmp = x < y ? -1 : 1;
                break;
            }
        }
        if (!cmp)
            cmp = (a->length > b->length) - (a->length < b->length);
        return op == 183 ? binary_ok(apx_bool(cmp == 0)) : binary_ok(apx_int(cmp));
    }
    if (op == 185) {
        if (!binary_validate_bytes(a) || !binary_validate_bytes(b))
            return binary_error("byte out of range");
        if (!b->length)
            return binary_ok(apx_int(0));
        for (size_t i = 0; i <= a->length && b->length <= a->length - i; i++) {
            size_t j = 0;
            while (j < b->length &&
                   apx_array_i64_at(a, (int64_t)(i + j)) == apx_array_i64_at(b, (int64_t)j)) {
                if (!(j % 32))
                    apx_charge(1);
                j++;
            }
            if (j == b->length)
                return binary_ok(apx_int((int64_t)i));
        }
        return binary_ok(apx_int(-1));
    }
    if (op == 186) {
        if (!binary_validate_bytes(a))
            return binary_error("byte out of range");
        ApxValue *out = apx_array_i64_new((int64_t)a->length);
        for (size_t i = 0; i < a->length; i++)
            apx_array_i64_put(out, (int64_t)i, apx_array_i64_at(a, (int64_t)(a->length - 1u - i)));
        return binary_ok(out);
    }
    if (op == 187) {
        if (!binary_validate_bytes(a))
            return binary_error("byte out of range");
        int64_t count = integer(b);
        if (count < 0)
            return binary_error("invalid repeat count");
        if (a->length && (uint64_t)count > (uint64_t)INT64_MAX / a->length)
            return binary_error("byte result too large");
        size_t n = a->length * (size_t)count;
        apx_charge((int64_t)(n / 32u));
        ApxValue *out = apx_array_i64_new((int64_t)n);
        for (size_t i = 0; i < n; i++)
            apx_array_i64_put(out, (int64_t)i, apx_array_i64_at(a, (int64_t)(i % a->length)));
        return binary_ok(out);
    }
    if (op == 188) {
        if (!binary_validate_bytes(a) || !binary_validate_bytes(b))
            return binary_error("byte out of range");
        if (a->length != b->length)
            return binary_error("byte xor length mismatch");
        ApxValue *out = apx_array_i64_new((int64_t)a->length);
        for (size_t i = 0; i < a->length; i++)
            apx_array_i64_put(out, (int64_t)i,
                              apx_array_i64_at(a, (int64_t)i) ^ apx_array_i64_at(b, (int64_t)i));
        return binary_ok(out);
    }
    if (op == 189) {
        if (!binary_validate_bytes(a))
            return binary_error("byte out of range");
        int64_t target = integer(b), pad = integer(c);
        if (target < 0 || pad < 0 || pad > 255)
            return binary_error("invalid byte padding");
        if ((uint64_t)target < a->length)
            return binary_error("padding target shorter than bytes");
        apx_charge(target / 32);
        ApxValue *out = apx_array_i64_new(target);
        for (size_t i = 0; i < a->length; i++)
            apx_array_i64_put(out, (int64_t)i, apx_array_i64_at(a, (int64_t)i));
        for (size_t i = a->length; i < (size_t)target; i++)
            apx_array_i64_put(out, (int64_t)i, pad);
        return binary_ok(out);
    }
    return host_error("unknown binary opcode");
}
