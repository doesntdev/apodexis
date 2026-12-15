/* Pure proleptic-Gregorian date and UTC timestamp operations. */
#include <stdint.h>
#include <limits.h>

static int dates_leap(int y) { return y % 4 == 0 && (y % 100 != 0 || y % 400 == 0); }
static int dates_month_days(int y, int m) {
    static const int n[] = {0, 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    return m == 2 ? 28 + dates_leap(y) : (m >= 1 && m <= 12 ? n[m] : 0);
}
static int64_t dates_days_civil(int y, unsigned m, unsigned d) {
    y -= m <= 2;
    int era = (y >= 0 ? y : y - 399) / 400;
    unsigned yoe = (unsigned)(y - era * 400);
    unsigned doy = (153 * (m + (m > 2 ? (unsigned)-3 : 9)) + 2) / 5 + d - 1;
    unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return (int64_t)era * 146097 + (int64_t)doe - 719468;
}
static void dates_civil_days(int64_t z, int *y, unsigned *m, unsigned *d) {
    z += 719468;
    int64_t era = (z >= 0 ? z : z - 146096) / 146097;
    unsigned doe = (unsigned)(z - era * 146097);
    unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    int yy = (int)yoe + (int)(era * 400);
    unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    unsigned mp = (5 * doy + 2) / 153;
    *d = doy - (153 * mp + 2) / 5 + 1;
    *m = mp + (mp < 10 ? 3 : (unsigned)-9);
    *y = yy + (*m <= 2);
}
static int dates_read_uint(const char *p, size_t n, int *v) {
    int x = 0;
    for (size_t i = 0; i < n; i++) {
        if (p[i] < '0' || p[i] > '9')
            return 0;
        x = x * 10 + p[i] - '0';
    }
    *v = x;
    return 1;
}
static int dates_parse_date(const char *s, size_t n, int *y, int *m, int *d) {
    if (n != 10 || s[4] != '-' || s[7] != '-' || !dates_read_uint(s, 4, y) ||
        !dates_read_uint(s + 5, 2, m) || !dates_read_uint(s + 8, 2, d))
        return 0;
    return *y >= 1 && *y <= 9999 && *m >= 1 && *m <= 12 && *d >= 1 && *d <= dates_month_days(*y, *m);
}
static int dates_from_days(int64_t days, int *y, unsigned *m, unsigned *d) {
    if (days < dates_days_civil(1, 1, 1) || days > dates_days_civil(9999, 12, 31))
        return 0;
    dates_civil_days(days, y, m, d);
    return *y >= 1 && *y <= 9999;
}
static int dates_i64(ApxValue *v, int64_t *n) {
    if (!v || v->kind != VINT)
        return 0;
    *n = v->integer;
    return 1;
}
static int dates_str(ApxValue *v, const char **s, size_t *n) {
    if (!v || v->kind != VSTR)
        return 0;
    *s = v->text;
    *n = v->length;
    return 1;
}
static ApxValue *dates_result_i64(int ok, int64_t n) {
    return apx_variant(ok ? "ok" : "err", ok ? apx_int(n) : apx_string("date out of range", 17));
}
static ApxValue *dates_result_invalid(void) {
    return apx_variant("err", apx_string("invalid ISO date/time", 21));
}
static ApxValue *dates_format_date(int64_t days) {
    int y;
    unsigned m, d;
    char out[16];
    if (!dates_from_days(days, &y, &m, &d))
        return dates_result_invalid();
    snprintf(out, sizeof out, "%04d-%02u-%02u", y, m, d);
    return apx_variant("ok", apx_string(out, 10));
}
static int dates_parse_timestamp(const char *s, size_t n, int require_offset, int64_t *out) {
    if (n < 20 || s[4] != '-' || s[7] != '-' || s[10] != 'T' || s[13] != ':' || s[16] != ':')
        return 0;
    int y, mo, da, hh, mm, ss;
    if (!dates_read_uint(s, 4, &y) || !dates_read_uint(s + 5, 2, &mo) ||
        !dates_read_uint(s + 8, 2, &da) || !dates_read_uint(s + 11, 2, &hh) ||
        !dates_read_uint(s + 14, 2, &mm) || !dates_read_uint(s + 17, 2, &ss))
        return 0;
    if (y < 1 || y > 9999 || mo < 1 || mo > 12 || da < 1 || da > dates_month_days(y, mo) || hh > 23 ||
        mm > 59 || ss > 59)
        return 0;
    int off = 0;
    if (n == 20 && s[19] == 'Z' && !require_offset)
        off = 0;
    else if (n == 25 && (s[19] == '+' || s[19] == '-') && s[22] == ':') {
        int oh, om;
        if (!dates_read_uint(s + 20, 2, &oh) || !dates_read_uint(s + 23, 2, &om) || oh > 14 || om > 59 ||
            (oh == 14 && om))
            return 0;
        off = (oh * 60 + om) * (s[19] == '+' ? 1 : -1);
    } else
        return 0;
    int64_t local =
        dates_days_civil(y, (unsigned)mo, (unsigned)da) * 86400 + (int64_t)hh * 3600 + mm * 60 + ss;
    int64_t utc = local - (int64_t)off * 60;
    int uy;
    unsigned um, ud;
    int64_t day = utc / 86400, rem = utc % 86400;
    if (rem < 0)
        day--;
    if (!dates_from_days(day, &uy, &um, &ud))
        return 0;
    *out = utc;
    return 1;
}
static int dates_timestamp_parts(int64_t t, int *y, unsigned *m, unsigned *d, int *hh, int *mm,
                                 int *ss) {
    int64_t day = t / 86400, rem = t % 86400;
    if (rem < 0) {
        day--;
        rem += 86400;
    }
    if (!dates_from_days(day, y, m, d))
        return 0;
    *hh = (int)(rem / 3600);
    *mm = (int)(rem / 60 % 60);
    *ss = (int)(rem % 60);
    return 1;
}
static ApxValue *dates_format_timestamp(int64_t t) {
    int y, h, mi, se;
    unsigned m, d;
    char out[32];
    if (!dates_timestamp_parts(t, &y, &m, &d, &h, &mi, &se))
        return dates_result_invalid();
    snprintf(out, sizeof out, "%04d-%02u-%02uT%02d:%02d:%02dZ", y, m, d, h, mi, se);
    return apx_variant("ok", apx_string(out, 20));
}
static int dates_timestamp_valid(int64_t t) {
    int y, h, mn, s;
    unsigned m, d;
    return dates_timestamp_parts(t, &y, &m, &d, &h, &mn, &s);
}
static int dates_parse_duration(const char *s, size_t n, int64_t *out) {
    size_t i = 0;
    int sign = 1, intime = 0, saw = 0;
    uint64_t total = 0;
    if (i < n && s[i] == '-') {
        sign = -1;
        i++;
    }
    if (i >= n || s[i++] != 'P')
        return 0;
    int last = 0;
    uint64_t limit = sign < 0 ? (uint64_t)INT64_MAX + 1u : (uint64_t)INT64_MAX;
    while (i < n) {
        if (s[i] == 'T' && !intime) {
            intime = 1;
            i++;
            if (i >= n)
                return 0;
            continue;
        }
        if (s[i] < '0' || s[i] > '9')
            return 0;
        uint64_t v = 0;
        while (i < n && s[i] >= '0' && s[i] <= '9') {
            unsigned digit = (unsigned)(s[i++] - '0');
            if (v > (UINT64_MAX - digit) / 10)
                return 0;
            v = v * 10 + digit;
        }
        if (i >= n)
            return 0;
        char unit = s[i++];
        int rank;
        uint64_t mult;
        if (!intime && unit == 'D') {
            rank = 1;
            mult = 86400;
        } else if (intime && unit == 'H') {
            rank = 2;
            mult = 3600;
        } else if (intime && unit == 'M') {
            rank = 3;
            mult = 60;
        } else if (intime && unit == 'S') {
            rank = 4;
            mult = 1;
        } else
            return 0;
        if (rank <= last || v > limit / mult)
            return 0;
        uint64_t add = v * mult;
        if (total > limit - add)
            return 0;
        total += add;
        last = rank;
        saw = 1;
    }
    if (!saw)
        return 0;
    if (sign < 0 && total == (uint64_t)INT64_MAX + 1u)
        *out = INT64_MIN;
    else
        *out = sign < 0 ? -(int64_t)total : (int64_t)total;
    return 1;
}
static ApxValue *dates_duration_format(int64_t value) {
    char out[96];
    uint64_t n = value < 0 ? (uint64_t)(-(value + 1)) + 1 : (uint64_t)value;
    size_t k = 0;
    if (value < 0)
        out[k++] = '-';
    out[k++] = 'P';
    uint64_t days = n / 86400;
    n %= 86400;
    uint64_t h = n / 3600;
    n %= 3600;
    uint64_t m = n / 60, s = n % 60;
    if (days) {
        k += (size_t)snprintf(out + k, sizeof out - k, "%" PRIu64 "D", days);
    }
    if (h || m || s || !days) {
        out[k++] = 'T';
        if (h)
            k += (size_t)snprintf(out + k, sizeof out - k, "%" PRIu64 "H", h);
        if (m)
            k += (size_t)snprintf(out + k, sizeof out - k, "%" PRIu64 "M", m);
        if (s || (!h && !m))
            k += (size_t)snprintf(out + k, sizeof out - k, "%" PRIu64 "S", s);
    }
    return apx_variant("ok", apx_string(out, (int64_t)k));
}
static ApxValue *std_dates(int op, ApxValue *a, ApxValue *b, ApxValue *c) {
    int64_t x, y, z;
    const char *s;
    size_t n;
    int yy, mo, dd;
    unsigned um, ud;
    apx_charge(1);
    switch (op) {
    case 100:
        if (!dates_str(a, &s, &n))
            return dates_result_invalid();
        apx_charge((int64_t)((n + 31) / 32));
        if (!dates_parse_date(s, n, &yy, &mo, &dd))
            return dates_result_invalid();
        return apx_variant("ok", apx_int(dates_days_civil(yy, (unsigned)mo, (unsigned)dd)));
    case 101:
        return dates_i64(a, &x) ? dates_format_date(x) : dates_result_invalid();
    case 102:
        if (!dates_i64(a, &x) || !dates_i64(b, &y) ||
            ((y > 0 && x > INT64_MAX - y) || (y < 0 && x < INT64_MIN - y)))
            return dates_result_invalid();
        z = x + y;
        return dates_from_days(z, &yy, &um, &ud) ? dates_result_i64(1, z) : dates_result_invalid();
    case 103:
        if (!dates_i64(a, &x) || !dates_i64(b, &y) || !dates_from_days(x, &yy, &um, &ud))
            return dates_result_invalid();
        {
            int64_t idx = (int64_t)yy * 12 + (int64_t)um - 1;
            if ((y > 0 && idx > INT64_MAX - y) || (y < 0 && idx < INT64_MIN - y))
                return dates_result_invalid();
            idx += y;
            int64_t q = idx / 12, rem = idx % 12;
            if (rem < 0) {
                q--;
                rem += 12;
            }
            if (q < 1 || q > 9999)
                return dates_result_invalid();
            int ny = (int)q;
            int nm = (int)rem + 1;
            if (ny < 1 || ny > 9999)
                return dates_result_invalid();
            int nd = dates_month_days(ny, nm);
            int day = (int)ud;
            if (day > nd)
                day = nd;
            z = dates_days_civil(ny, (unsigned)nm, (unsigned)day);
            return dates_result_i64(1, z);
        }
    case 104:
        if (!dates_i64(a, &x) || !dates_i64(b, &y) || !dates_from_days(x, &yy, &um, &ud) ||
            !dates_from_days(y, &yy, &um, &ud))
            return dates_result_invalid();
        return dates_result_i64(1, x - y);
    case 105:
        if (!dates_i64(a, &x) || !dates_from_days(x, &yy, &um, &ud))
            return dates_result_invalid();
        {
            int w = (int)((x + 3) % 7);
            if (w < 0)
                w += 7;
            return apx_variant("ok", apx_int(w + 1));
        }
    case 106:
        if (!dates_i64(a, &x) || x < 1 || x > 9999)
            return dates_result_invalid();
        return apx_variant("ok", apx_bool(dates_leap((int)x)));
    case 107:
        if (!dates_str(a, &s, &n))
            return dates_result_invalid();
        apx_charge((int64_t)((n + 31) / 32));
        if (!dates_parse_timestamp(s, n, 0, &x))
            return dates_result_invalid();
        return apx_variant("ok", apx_int(x));
    case 108:
        return dates_i64(a, &x) ? dates_format_timestamp(x) : dates_result_invalid();
    case 109:
        if (!dates_i64(a, &x))
            return dates_result_invalid();
        z = x / 86400;
        if (x % 86400 < 0)
            z--;
        return dates_from_days(z, &yy, &um, &ud) ? dates_result_i64(1, z) : dates_result_invalid();
    case 110:
        if (!dates_i64(a, &x) || !dates_from_days(x, &yy, &um, &ud))
            return dates_result_invalid();
        if (x > INT64_MAX / 86400 || x < INT64_MIN / 86400)
            return dates_result_invalid();
        return dates_result_i64(1, x * 86400);
    case 111:
        if (!dates_i64(a, &x) || !dates_i64(b, &y) || !dates_timestamp_valid(x) ||
            (y > 0 && x > INT64_MAX - y) || (y < 0 && x < INT64_MIN - y))
            return dates_result_invalid();
        z = x + y;
        return dates_timestamp_valid(z) ? dates_result_i64(1, z) : dates_result_invalid();
    case 112:
        if (!dates_i64(a, &x) || !dates_i64(b, &y) || !dates_timestamp_valid(x) ||
            !dates_timestamp_valid(y) || (y < 0 && x > INT64_MAX + y) || (y > 0 && x < INT64_MIN + y))
            return dates_result_invalid();
        return dates_result_i64(1, x - y);
    case 113:
        if (!dates_str(a, &s, &n))
            return dates_result_invalid();
        apx_charge((int64_t)((n + 31) / 32));
        if (!dates_parse_timestamp(s, n, 1, &x))
            return dates_result_invalid();
        return apx_variant("ok", apx_int(x));
    case 114:
        if (!dates_str(a, &s, &n))
            return dates_result_invalid();
        apx_charge((int64_t)((n + 31) / 32));
        if (!dates_parse_duration(s, n, &x))
            return dates_result_invalid();
        return apx_variant("ok", apx_int(x));
    case 115:
        return dates_i64(a, &x) ? dates_duration_format(x) : dates_result_invalid();
    case 116:
        if (!dates_i64(a, &x) || !dates_i64(b, &y) || !dates_timestamp_valid(x) ||
            ((y > 0 && x > INT64_MAX - y) || (y < 0 && x < INT64_MIN - y)))
            return dates_result_invalid();
        z = x + y;
        return dates_timestamp_valid(z) ? dates_result_i64(1, z) : dates_result_invalid();
    case 117:
        if (!dates_i64(a, &x) || !dates_i64(b, &y) || x < 1 || x > 9999 || y < 1 || y > 12)
            return dates_result_invalid();
        return apx_variant("ok", apx_int(dates_month_days((int)x, (int)y)));
    case 118:
        if (!dates_i64(a, &x))
            return dates_result_invalid();
        {
            int h, mi, se;
            if (!dates_timestamp_parts(x, &yy, &um, &ud, &h, &mi, &se))
                return dates_result_invalid();
            ApxValue *r = apx_array_i64_new(6);
            apx_array_i64_put(r, 0, yy);
            apx_array_i64_put(r, 1, um);
            apx_array_i64_put(r, 2, ud);
            apx_array_i64_put(r, 3, h);
            apx_array_i64_put(r, 4, mi);
            apx_array_i64_put(r, 5, se);
            return apx_variant("ok", r);
        }
    case 119:
        if (!dates_i64(a, &x) || !dates_i64(b, &y) || !dates_i64(c, &z) || x < 1 || x > 9999 || y < 1 ||
            y > 12 || z < 1 || z > dates_month_days((int)x, (int)y))
            return dates_result_invalid();
        return apx_variant("ok", apx_int(dates_days_civil((int)x, (unsigned)y, (unsigned)z)));
    default:
        return host_error("unknown dates opcode");
    }
}
