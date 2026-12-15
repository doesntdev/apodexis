#ifndef APX_MATH_MATH_INC
#define APX_MATH_MATH_INC
/* Exact fixed-point decimal helpers. Inputs have at most nine fractional digits;
 * results are bounded to signed 64-bit scaled coefficients. */
typedef __int128 math_wide;
static const int64_t math_p10[10] = {1,      10,      100,      1000,      10000,
                                     100000, 1000000, 10000000, 100000000, 1000000000};
static int64_t math_i(ApxValue *v) {
    require_kind(v, VINT);
    return v->integer;
}
static void math_scale(int64_t s) {
    if (s < 0 || s > 9)
        apx_trap("decimal scale must be 0..9");
}
static int64_t math_round_arg(ApxValue *v) {
    int64_t r = math_i(v);
    if (r < 0 || r > 3)
        apx_trap("rounding mode must be 0..3");
    return r;
}
/* Generated workers link with libc alone. Avoid compiler-specific 128-bit
 * division helpers. Use hardware for small operands and 128 bounded steps
 * for large intermediate results. */
typedef unsigned __int128 math_unsigned;
static math_wide math_quotient(math_wide x, math_wide y, math_wide *rem) {
    if (!y)
        apx_trap("decimal division by zero");
    math_unsigned n = x < 0 ? 0 - (math_unsigned)x : (math_unsigned)x;
    math_unsigned d = y < 0 ? 0 - (math_unsigned)y : (math_unsigned)y;
    math_unsigned q = 0, r = 0;
    if (n <= UINT64_MAX && d <= UINT64_MAX) {
        q = (uint64_t)n / (uint64_t)d;
        r = (uint64_t)n % (uint64_t)d;
    } else {
        for (int i = 127; i >= 0; --i) {
            r = (r << 1) | ((n >> i) & 1);
            if (r >= d) {
                r -= d;
                q |= (math_unsigned)1 << i;
            }
        }
    }
    if (q >> 127)
        apx_trap("decimal intermediate overflow");
    *rem = (math_wide)r;
    return (x < 0) != (y < 0) ? -(math_wide)q : (math_wide)q;
}
/* 0 toward zero, 1 half away, 2 half even, 3 toward negative infinity. */
static math_wide math_div(math_wide n, math_wide d, int mode) {
    if (!d)
        apx_trap("decimal division by zero");
    math_wide r, q = math_quotient(n, d, &r);
    if (r) {
        int neg = (n < 0) != (d < 0);
        math_wide ar = r < 0 ? -r : r, ad = d < 0 ? -d : d;
        if (mode == 3 && neg)
            q--;
        else if (mode == 1 && ar * 2 >= ad)
            q += neg ? -1 : 1;
        else if (mode == 2 && (ar * 2 > ad || (ar * 2 == ad && (q & 1))))
            q += neg ? -1 : 1;
    }
    return q;
}
static math_wide math_parse(ApxValue *v) {
    require_kind(v, VSTR);
    if (!v->length || v->length > 64)
        apx_trap("invalid decimal string");
    apx_charge((int64_t)(v->length / 32 + 1));
    size_t i = 0;
    int neg = 0;
    if (v->text[i] == '-') {
        neg = 1;
        if (++i == v->length)
            apx_trap("invalid decimal string");
    }
    if (v->text[i] < '0' || v->text[i] > '9')
        apx_trap("invalid decimal string");
    if (v->text[i] == '0' && i + 1 < v->length && v->text[i + 1] >= '0' && v->text[i + 1] <= '9')
        apx_trap("noncanonical decimal string");
    math_wide n = 0;
    int digits = 0;
    while (i < v->length && v->text[i] >= '0' && v->text[i] <= '9') {
        unsigned d = (unsigned)(v->text[i++] - '0');
        if (n > ((math_wide)1 << 63) * 100000000 + 99999999)
            apx_trap("decimal overflow");
        n = n * 10 + d;
        digits++;
    }
    int frac = 0;
    if (i < v->length && v->text[i] == '.') {
        i++;
        while (i < v->length && v->text[i] >= '0' && v->text[i] <= '9') {
            unsigned d = (unsigned)(v->text[i++] - '0');
            if (frac == 9)
                apx_trap("decimal precision exceeds 9 places");
            if (n > ((math_wide)1 << 63) * 100000000 + 99999999)
                apx_trap("decimal overflow");
            n = n * 10 + d;
            frac++;
        }
        if (!frac)
            apx_trap("invalid decimal string");
    }
    if (i != v->length || !digits)
        apx_trap("invalid decimal string");
    while (frac++ < 9)
        n *= 10;
    if (n > (math_wide)((unsigned __int128)1 << 63) * 1000000000 + 999999999)
        apx_trap("decimal overflow");
    if (neg && !n)
        apx_trap("noncanonical negative zero");
    return neg ? -n : n;
}
static math_wide math_at(ApxValue *v, int scale) {
    math_wide n = math_parse(v), d = math_p10[9 - scale];
    math_wide r, q = math_quotient(n, d, &r);
    if (r)
        apx_trap("value has more fractional places than scale");
    if (q < INT64_MIN || q > INT64_MAX)
        apx_trap("decimal overflow");
    return q;
}
static math_wide math_narrow(math_wide n) {
    if (n > (math_wide)INT64_MAX || n < (math_wide)INT64_MIN)
        apx_trap("decimal overflow");
    return n;
}
static math_wide math_mul_checked(math_wide x, math_wide y) {
    math_wide z;
    if (__builtin_mul_overflow(x, y, &z))
        apx_trap("decimal intermediate overflow");
    return z;
}
static math_wide math_add_checked(math_wide x, math_wide y) {
    math_wide z;
    if (__builtin_add_overflow(x, y, &z))
        apx_trap("decimal intermediate overflow");
    return z;
}
static ApxValue *math_format(math_wide n, int scale) {
    int64_t x = math_narrow(n);
    uint64_t u = x < 0 ? UINT64_C(0) - (uint64_t)x : (uint64_t)x;
    uint64_t base = (uint64_t)math_p10[scale], whole = u / base, frac = u % base;
    char rev[32], out[64];
    size_t k = 0, z = 0;
    do {
        rev[k++] = (char)('0' + whole % 10);
        whole /= 10;
    } while (whole);
    if (x < 0)
        out[z++] = '-';
    while (k)
        out[z++] = rev[--k];
    if (scale) {
        out[z++] = '.';
        uint64_t div = base / 10;
        for (int j = 0; j < scale; j++) {
            out[z++] = (char)('0' + frac / div);
            frac %= div;
            if (div > 1)
                div /= 10;
        }
    }
    return apx_string(out, (int64_t)z);
}
static math_wide math_rescale(math_wide x, int from, int to, int mode) {
    return to >= from ? x * math_p10[to - from] : math_div(x, math_p10[from - to], mode);
}
static math_wide math_isqrt(math_wide n) {
    if (n < 0)
        apx_trap("square root domain error");
    math_wide lo = 0, hi = (math_wide)1 << 64;
    while (lo + 1 < hi) {
        math_wide m = (lo + hi) / 2;
        if ((math_unsigned)m * (math_unsigned)m <= (math_unsigned)n)
            lo = m;
        else
            hi = m;
    }
    return lo;
}
static math_wide math_sqrt_round(math_wide n, int mode) {
    math_wide z = math_isqrt(n);
    if (mode == 1 || mode == 2) {
        math_wide rem = n - z * z;
        if (mode == 1 ? rem * 2 >= 2 * z + 1
                      : (rem * 2 > 2 * z + 1 || (rem * 2 == 2 * z + 1 && (z & 1))))
            z++;
    }
    return z;
}
static ApxValue *std_math(int op, ApxValue *a, ApxValue *b, ApxValue *c) {
    int64_t s = 0, r = 0;
    math_wide x = 0, y = 0, z = 0;
    size_t n = 0;
    switch (op) {
    case 140:
    case 141:
    case 142:
    case 143:
        s = math_i(c);
        math_scale(s);
        x = math_at(a, (int)s);
        y = math_at(b, (int)s);
        if (op == 140)
            z = x + y;
        else if (op == 141)
            z = x - y;
        else if (op == 142)
            z = math_div(x * y, math_p10[s], 0);
        else
            z = math_div(x * math_p10[s], y, 0);
        return math_format(z, (int)s);
    case 144:
    case 155:
    case 164:
        s = math_i(b);
        math_scale(s);
        r = math_round_arg(c);
        return math_format(math_rescale(math_parse(a), 9, (int)s, (int)r), (int)s);
    case 145: {
        s = math_i(b);
        math_scale(s);
        r = math_round_arg(c);
        x = math_at(a, (int)s);
        if (x < 0)
            apx_trap("square root domain error");
        return math_format(math_sqrt_round(x * math_p10[s], (int)r), (int)s);
    }
    case 146: {
        int64_t e = math_i(b);
        s = math_i(c);
        math_scale(s);
        if (e < 0 || e > 18)
            apx_trap("power exponent must be 0..18");
        x = math_at(a, (int)s);
        z = math_p10[s];
        while (e) {
            if (e & 1)
                z = math_narrow(math_div(z * x, math_p10[s], 0));
            e >>= 1;
            if (e)
                x = math_narrow(math_div(x * x, math_p10[s], 0));
        }
        return math_format(z, (int)s);
    }
    case 147:
    case 148:
    case 149:
    case 150:
    case 151:
    case 161:
    case 162:
    case 163:
    case 167: {
        require_kind(a, VARRAY);
        if (a->length > 4096)
            apx_trap("statistics array exceeds 4096 values");
        n = a->length;
        s = math_i(b);
        math_scale(s);
        r = (op == 147 || op == 148 || op == 149 || op == 162 || op == 163) ? math_round_arg(c) : 0;
        if (!n)
            apx_trap("statistics requires at least one value");
        math_wide total = 0, lo = 0, hi = 0, *vals = allocate(n * sizeof *vals);
        for (size_t j = 0; j < n; j++) {
            apx_charge(1);
            vals[j] = math_at(array_item(a, j), (int)s);
            if (!j || vals[j] < lo)
                lo = vals[j];
            if (!j || vals[j] > hi)
                hi = vals[j];
            total += vals[j];
        }
        if (op == 147 || op == 167 || op == 161)
            return math_format(op == 147 ? math_div(total, (math_wide)n, (int)r) : total, (int)s);
        if (op == 151)
            return math_format(hi - lo, (int)s);
        if (op == 150) {
            for (size_t j = 1; j < n; j++) {
                math_wide v = vals[j];
                size_t k = j;
                while (k && vals[k - 1] > v) {
                    apx_charge(1);
                    vals[k] = vals[k - 1];
                    k--;
                }
                vals[k] = v;
            }
            return math_format(n & 1 ? vals[n / 2] : math_div(vals[n / 2 - 1] + vals[n / 2], 2, 0),
                               (int)s);
        }
        if (op == 148 || op == 149 || op == 163) {
            if (op == 163 && n < 2)
                apx_trap("sample variance requires two values");
            /* Center before squaring. Keep the mean rational and round once. */
            math_wide accum = 0, center = math_div(total, n, 0);
            for (size_t j = 0; j < n; j++) {
                math_wide d = vals[j] - center;
                accum = math_add_checked(accum, math_mul_checked(d, d));
            }
            math_wide drift = total - center * n;
            math_wide numerator = math_mul_checked(accum, n) - drift * drift;
            math_wide denominator = (math_wide)n * (op == 163 ? n - 1 : n);
            if (op == 149) {
                z = math_isqrt(math_div(numerator, denominator, 0));
                math_wide rest = numerator - z * z * denominator;
                math_wide split = (4 * z + 1) * denominator;
                if ((r == 1 || r == 2) &&
                    (4 * rest > split || (4 * rest == split && (r == 1 || (z & 1)))))
                    z++;
            } else
                z = math_div(numerator, denominator * math_p10[s], (int)r);
            return math_format(z, (int)s);
        }
        if (op == 162) {
            math_wide dtotal = 0;
            for (size_t j = 0; j < n; j++) {
                math_wide d = vals[j] * n - total;
                dtotal += d < 0 ? -d : d;
            }
            return math_format(math_div(dtotal, (math_wide)n * n, (int)r), (int)s);
        }
        return math_format(total, (int)s);
    }
    case 152:
        x = math_parse(a);
        y = math_parse(b);
        return apx_int((x > y) - (x < y));
    case 153:
    case 154:
    case 165:
    case 166:
    case 168:
        x = math_parse(a);
        if (op == 153) {
            s = math_i(b);
            math_scale(s);
            x = math_at(a, (int)s);
            return math_format(x < 0 ? -x : x, (int)s);
        }
        if (op == 154) {
            s = math_i(b);
            math_scale(s);
            x = math_at(a, (int)s);
            return math_format(-x, (int)s);
        }
        if (op == 165)
            return apx_int((x > 0) - (x < 0));
        if (op == 166) {
            s = math_i(b);
            math_scale(s);
            x = math_at(a, (int)s);
            return apx_bool(x == 0);
        }
        return apx_bool(x < 0);
    case 156:
        s = math_i(c);
        math_scale(s);
        x = math_at(a, (int)s);
        y = math_at(b, (int)s);
        return math_format(math_div(x * y, math_p10[s] * 100, 0), (int)s);
    case 157: {
        size_t prec = 0;
        ApxValue *vs[3] = {a, b, c};
        for (int q = 0; q < 3; q++) {
            require_kind(vs[q], VSTR);
            size_t k = 0;
            while (k < vs[q]->length && vs[q]->text[k] != '.')
                k++;
            if (k < vs[q]->length && vs[q]->length - k - 1 > prec)
                prec = vs[q]->length - k - 1;
        }
        s = (int64_t)prec;
        math_scale(s);
        x = math_at(a, (int)s);
        y = math_at(b, (int)s);
        z = math_at(c, (int)s);
        if (y > z)
            apx_trap("clamp lower bound exceeds upper bound");
        return math_format(x < y ? y : x > z ? z : x, (int)s);
    }
    case 158:
        s = math_i(b);
        math_scale(s);
        x = math_at(a, (int)s);
        if (!x)
            apx_trap("decimal division by zero");
        return math_format(math_div(math_p10[s] * math_p10[s], x, (int)math_round_arg(c)), (int)s);
    case 159:
    case 160:
        s = math_i(b);
        math_scale(s);
        x = math_at(a, (int)s);
        z = math_div(x * x, math_p10[s], 0);
        if (op == 160)
            z = math_div(math_mul_checked(z, x), math_p10[s], 0);
        return math_format(z, (int)s);
    case 169:
        s = math_i(c);
        math_scale(s);
        x = math_at(a, (int)s);
        y = math_at(b, (int)s);
        z = math_add_checked(math_mul_checked(x, x), math_mul_checked(y, y));
        return math_format(math_isqrt(z), (int)s);
    default:
        apx_trap("invalid math opcode");
    }
    apx_trap("invalid math opcode");
    return NULL;
}
#endif
