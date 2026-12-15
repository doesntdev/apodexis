/* Pure bounded text utilities. All offsets and lengths are UTF-8 bytes. */
typedef struct {
    unsigned long lo, hi;
    unsigned char cls, negate, quant, set[16];
} text_tok;
static int text_utf8(const unsigned char *s, size_t n, size_t *at, unsigned long *cp) {
    unsigned char c;
    if (*at >= n)
        return 0;
    c = s[(*at)++];
    if (c < 128) {
        *cp = c;
        return 1;
    }
    unsigned need;
    unsigned long v, min;
    if (c >= 0xc2 && c <= 0xdf) {
        need = 1;
        v = c & 31;
        min = 0x80;
    } else if (c >= 0xe0 && c <= 0xef) {
        need = 2;
        v = c & 15;
        min = 0x800;
    } else if (c >= 0xf0 && c <= 0xf4) {
        need = 3;
        v = c & 7;
        min = 0x10000;
    } else
        return -1;
    if (n - *at < need)
        return -1;
    while (need--) {
        unsigned char d = s[(*at)++];
        if ((d & 0xc0) != 0x80)
            return -1;
        v = (v << 6) | (d & 63);
    }
    if (v < min || (v >= 0xd800 && v <= 0xdfff) || v > 0x10ffff)
        return -1;
    *cp = v;
    return 1;
}
static int text_class(unsigned long c, const text_tok *t) {
    int yes = c < 128 && ((t->set[c >> 3] >> (c & 7)) & 1u);
    return t->negate ? !yes : yes;
}
static int text_accept(const text_tok *t, unsigned long c) {
    return t->cls ? text_class(c, t) : (c >= t->lo && c <= t->hi);
}
static int text_escaped_literal(unsigned long c) {
    return c > 0 && c < 128 && strchr("^$.*+?[]{}()|\\-", (int)c) != NULL;
}
static ApxValue *text_regex(ApxValue *pattern, ApxValue *input, int search) {
    if (!pattern || pattern->kind != VSTR || !input || input->kind != VSTR)
        return host_error("expected pattern and text strings");
    const unsigned char *p = (const unsigned char *)pattern->text,
                        *s = (const unsigned char *)input->text;
    size_t pn = pattern->length, sn = input->length, pi = 0;
    int begin = 0, end = 0;
    text_tok tok[256];
    size_t nt = 0;
    while (pi < pn) {
        unsigned long c;
        int r = text_utf8(p, pn, &pi, &c);
        if (r < 0)
            return host_error("invalid UTF-8 pattern");
        if (c == '^' && pi == 1) {
            begin = 1;
            continue;
        }
        if (c == '$' && pi == pn) {
            end = 1;
            continue;
        }
        if (c && c < 128 && strchr("^$|(){}]", (int)c))
            return host_error("unsupported or misplaced regex operator");
        if (c == '*' || c == '+' || c == '?')
            return host_error("quantifier has no preceding token");
        if (nt == 256)
            return host_error("pattern exceeds 256 tokens");
        text_tok t;
        memset(&t, 0, sizeof t);
        t.lo = c;
        t.hi = c;
        if (c == '\\') {
            if (pi >= pn)
                return host_error("trailing pattern escape");
            r = text_utf8(p, pn, &pi, &t.lo);
            if (r < 0)
                return host_error("invalid UTF-8 pattern");
            if (!text_escaped_literal(t.lo))
                return host_error("unsupported pattern escape");
            t.hi = t.lo;
        } else if (c == '.') {
            t.cls = 2;
        } else if (c == '[') {
            t.cls = 1;
            if (pi < pn && p[pi] == '^') {
                t.negate = 1;
                pi++;
            }
            int any = 0, range = 0;
            unsigned long prev = 0;
            while (pi < pn && p[pi] != ']') {
                unsigned long x;
                if (text_utf8(p, pn, &pi, &x) < 0)
                    return host_error("invalid character class");
                int escaped = x == '\\';
                if (escaped) {
                    if (pi >= pn || text_utf8(p, pn, &pi, &x) < 0 || !text_escaped_literal(x))
                        return host_error("invalid class escape");
                }
                if (!escaped && x == '-' && any && pi < pn && p[pi] != ']') {
                    unsigned long hi;
                    if (text_utf8(p, pn, &pi, &hi) < 0 ||
                        (hi == '\\' && (pi >= pn || text_utf8(p, pn, &pi, &hi) < 0 || !text_escaped_literal(hi))) ||
                        hi < prev || hi > 127)
                        return host_error("invalid character class range");
                    for (unsigned long z = prev; z <= hi; z++) {
                        t.set[z >> 3] |= (unsigned char)(1u << (z & 7));
                        if (z == hi)
                            break;
                    }
                    range = 1;
                    any = 0;
                    continue;
                }
                if (x > 127)
                    return host_error("classes are ASCII only");
                t.set[x >> 3] |= (unsigned char)(1u << (x & 7));
                prev = x;
                any = 1;
            }
            if (pi >= pn || (!any && !range))
                return host_error("unterminated or empty character class");
            pi++;
        }
        if (nt >= 256)
            return host_error("pattern exceeds 256 tokens");
        if (pi < pn) {
            if (p[pi] == '*') {
                t.quant = 2;
                pi++;
            } else if (p[pi] == '+') {
                t.quant = 3;
                pi++;
            } else if (p[pi] == '?') {
                t.quant = 1;
                pi++;
            }
        }
        tok[nt++] = t;
    }
    size_t *pos = allocate((sn + 1) * sizeof *pos);
    size_t count = 0, at = 0;
    pos[count++] = 0;
    while (at < sn) {
        unsigned long c;
        int r = text_utf8(s, sn, &at, &c);
        if (r < 0)
            return host_error("invalid UTF-8 input");
        pos[count++] = at;
    }
    int64_t *cur = allocate(count * sizeof *cur), *next = allocate(count * sizeof *next);
    for (size_t i = 0; i < count; i++)
        cur[i] = -1;
    if (search && !begin) {
        for (size_t i = 0; i < count; i++)
            cur[i] = (int64_t)i;
    } else
        cur[0] = 0;
    for (size_t t = 0; t < nt; t++) {
        if (count > (size_t)INT64_MAX)
            return host_error("text input too large");
        apx_charge((int64_t)count);
        for (size_t i = 0; i < count; i++)
            next[i] = -1;
        if (tok[t].quant == 1 || tok[t].quant == 2)
            for (size_t i = 0; i < count; i++)
                next[i] = cur[i];
        for (size_t i = 0; i + 1 < count; i++)
            if (cur[i] >= 0) {
                size_t q = pos[i];
                unsigned long cp;
                if (text_utf8(s, sn, &q, &cp) < 0)
                    return host_error("invalid UTF-8 input");
                if ((tok[t].cls == 2 && cp != '\n') || (tok[t].cls != 2 && text_accept(&tok[t], cp))) {
                    if (next[i + 1] < 0 || cur[i] < next[i + 1])
                        next[i + 1] = cur[i];
                }
            }
        if (tok[t].quant == 2 || tok[t].quant == 3) {
            for (size_t i = 0; i + 1 < count; i++)
                if (next[i] >= 0) {
                    size_t q = pos[i];
                    unsigned long cp;
                    if (text_utf8(s, sn, &q, &cp) < 0)
                        return host_error("invalid UTF-8 input");
                    if ((tok[t].cls == 2 && cp != '\n') || (tok[t].cls != 2 && text_accept(&tok[t], cp)))
                        if (next[i + 1] < 0 || next[i] < next[i + 1])
                            next[i + 1] = next[i];
                }
        }
        int64_t *tmp = cur;
        cur = next;
        next = tmp;
    }
    int64_t found = -1;

    for (size_t i = 0; i < count; i++)
        if (cur[i] >= 0 && (!end || i + 1 == count)) {
            if (!search && i + 1 != count)
                continue;
            if (found < 0 || cur[i] < found)
                found = cur[i];
        }

    if (search) {
        if (found < 0)
            return apx_variant("ok", apx_int(-1));
        return apx_variant("ok", apx_int((int64_t)pos[(size_t)found]));
    }
    return apx_variant("ok", apx_bool(found >= 0));
}
static void text_charge(size_t n) {
    size_t units = n / 32u + (n % 32u != 0);
    if (units > (size_t)INT64_MAX)
        fail("R204", "runtime", "memory_limit_exceeded", "text work bound exceeded");
    apx_charge((int64_t)units);
}
int32_t apx_text_edge_raw(int32_t suffix,ApxValue *text,ApxValue *edge) {
    require_kind(text,VSTR);
    require_kind(edge,VSTR);
    text_charge(text->length);
    if (edge->length>text->length) return 0;
    size_t start=suffix ? text->length-edge->length : 0;
    return !memcmp(text->text+start,edge->text,edge->length);
}
static int text_isstr(ApxValue *v) { return v && v->kind == VSTR; }
/* The initial scan covers short comparisons. Meter repeated long prefixes
 * separately so near-matches cannot turn a small input into unbounded work. */
static int text_equal_at(const char *s, const ApxValue *needle) {
    if (needle->length > 32)
        text_charge(needle->length);
    return !memcmp(s, needle->text, needle->length);
}
static ApxValue *std_text(int op, ApxValue *a, ApxValue *b, ApxValue *c) {
    (void)c;
    if (a && a->kind == VSTR)
        text_charge(a->length);
    if (op == 120)
        return text_regex(a, b, 0);
    if (op == 121)
        return text_regex(a, b, 1);
    if (op == 123) {
        if (!text_isstr(a))
            return host_error("expected string");
        char *o = allocate(a->length + 1);
        size_t n = 0;
        int pending = 0;
        for (size_t i = 0; i < a->length; i++) {
            unsigned char x = (unsigned char)a->text[i];
            if (x == ' ' || x == '\t' || x == '\n' || x == '\r' || x == '\f' || x == '\v') {
                if (n)
                    pending = 1;
                continue;
            }
            if (pending) {
                o[n++] = ' ';
                pending = 0;
            }
            o[n++] = (x >= 'A' && x <= 'Z') ? (char)(x + 32) : (char)x;
        }
        return apx_string(o, (int64_t)n);
    }
    if (op == 124) {
        if (!a || a->kind != VARRAY || !text_isstr(b))
            return host_error("expected [str] and separator");
        size_t total = 0;
        for (size_t i = 0; i < a->length; i++) {
            ApxValue *x = array_item(a, i);
            if (!text_isstr(x))
                return host_error("join item is not a string");
            if (x->length > SIZE_MAX - total)
                apx_trap("joined text too large");
            total += x->length;
        }
        if (a->length > 1) {
            if (b->length > (SIZE_MAX - total) / (a->length - 1))
                apx_trap("joined text too large");
            total += b->length * (a->length - 1);
        }
        if (total >= APX_MEMORY)
            apx_trap("joined text too large");
        text_charge(total + a->length);
        char *o = allocate(total + 1);
        size_t n = 0;
        for (size_t i = 0; i < a->length; i++) {
            if (i) {
                memcpy(o + n, b->text, b->length);
                n += b->length;
            }
            ApxValue *x = array_item(a, i);
            memcpy(o + n, x->text, x->length);
            n += x->length;
        }
        /* The join buffer already has arena lifetime and a zero terminator. */
        ApxValue *out = value(VSTR);
        out->length=n;
        out->text=o;
        return out;
    }
    if (op == 122) {
        if (!text_isstr(a) || !b || b->kind != VARRAY)
            return host_error("format needs a format string and [str]");
        size_t total = 0, k = 0;
        for (size_t i = 0; i < a->length; i++) {
            if (a->text[i] == '{' && i + 1 < a->length && a->text[i + 1] == '{') {
                i++;
                total++;
            } else if (a->text[i] == '}' && i + 1 < a->length && a->text[i + 1] == '}') {
                i++;
                total++;
            } else if (a->text[i] == '{' && i + 1 < a->length && a->text[i + 1] == '}') {
                if (k >= b->length)
                    return host_error("not enough format arguments");
                ApxValue *v = array_item(b, k++);
                if (!text_isstr(v))
                    return host_error("format argument is not a string");
                total += v->length;
                i++;
            } else
                total++;
        }
        if (k != b->length)
            return host_error("unused format arguments");
        if (total >= APX_MEMORY)
            return host_error("formatted text too large");
        text_charge(total);
        char *o = allocate(total + 1);
        size_t n = 0;
        k = 0;
        for (size_t i = 0; i < a->length; i++) {
            if ((a->text[i] == '{' || a->text[i] == '}') && i + 1 < a->length &&
                a->text[i + 1] == a->text[i]) {
                o[n++] = a->text[++i];
            } else if (a->text[i] == '{' && i + 1 < a->length && a->text[i + 1] == '}') {
                ApxValue *v = array_item(b, k++);
                memcpy(o + n, v->text, v->length);
                n += v->length;
                i++;
            } else
                o[n++] = a->text[i];
        }
        return apx_variant("ok", apx_string(o, (int64_t)n));
    }
    if (op == 125 || op == 126 || op == 127) {
        if (!text_isstr(a) || !text_isstr(b))
            return host_error("expected two strings");
        int yes = 0;
        if (op == 127) {
            if (!b->length)
                yes = 1;
            else
                for (size_t i = 0; i + b->length <= a->length; i++)
                    if (text_equal_at(a->text + i, b)) {
                        yes = 1;
                        break;
                    }
        } else if (b->length <= a->length) {
            size_t i = op == 125 ? 0 : a->length - b->length;
            yes = !memcmp(a->text + i, b->text, b->length);
        }
        return apx_bool(yes);
    }
    if (op == 128) {
        if (!text_isstr(a) || !b || b->kind != VINT || b->integer < 0)
            apx_trap("repeat expects string and nonnegative count");
        if (a->length == 0)
            return apx_string("", 0);
        if ((uint64_t)b->integer > APX_MEMORY / a->length)
            apx_trap("repeated text too large");
        size_t n = a->length * (size_t)b->integer;
        if (n >= APX_MEMORY)
            apx_trap("repeated text too large");
        text_charge(n);
        char *o = allocate(n + 1);
        for (size_t i = 0; i < (size_t)b->integer; i++)
            memcpy(o + i * a->length, a->text, a->length);
        return apx_string(o, (int64_t)n);
    }
    if (op == 129 || op == 130) {
        if (!text_isstr(a) || !b || b->kind != VINT || b->integer < 0 || (uint64_t)b->integer > APX_MEMORY)
            apx_trap("pad expects string and bounded width");
        size_t n = (size_t)b->integer;
        text_charge(n);
        if (n <= a->length)
            return apx_string(a->text, (int64_t)a->length);
        size_t extra = n - a->length;
        char *o = allocate(n + 1);
        if (op == 129)
            memset(o, ' ', extra);
        memcpy(o + (op == 129 ? extra : 0), a->text, a->length);
        if (op == 130)
            memset(o + a->length, ' ', extra);
        return apx_string(o, (int64_t)n);
    }
    if (op == 131) {
        if (!text_isstr(a))
            return host_error("expected string");
        size_t count = 0, at = 0;
        while (at < a->length) {
            unsigned long cp;
            if (text_utf8((const unsigned char *)a->text, a->length, &at, &cp) < 0)
                return host_error("invalid UTF-8");
            count++;
        }
        size_t *starts = allocate((count + 1) * sizeof *starts);
        at = 0;
        for (size_t i = 0; i < count; i++) {
            starts[i] = at;
            unsigned long cp;
            text_utf8((const unsigned char *)a->text, a->length, &at, &cp);
        }
        starts[count] = at;
        char *o = allocate(a->length + 1);
        size_t out = 0;
        for (size_t i = 0; i < count; i++) {
            size_t src = count - i - 1, len = starts[src + 1] - starts[src];
            memcpy(o + out, a->text + starts[src], len);
            out += len;
        }
        return apx_string(o, (int64_t)out);
    }
    if (op == 132) {
        if (!text_isstr(a))
            return host_error("expected string");
        size_t n = 0, at = 0;
        while (at < a->length) {
            unsigned long cp;
            if (text_utf8((const unsigned char *)a->text, a->length, &at, &cp) < 0)
                return host_error("invalid UTF-8");
            n++;
        }
        return apx_int((int64_t)n);
    }
    if (op == 133 || op == 134) {
        if (!text_isstr(a) || !text_isstr(b) || !text_isstr(c))
            return host_error("replace needs three strings");
        if (!b->length)
            apx_trap("empty replacement target");
        size_t matches = 0;
        for (size_t i = 0; i + b->length <= a->length;) {
            if (text_equal_at(a->text + i, b)) {
                matches++;
                i += b->length;
                if (op == 133)
                    break;
            } else
                i++;
        }
        size_t keep = a->length - matches * b->length;
        if (keep >= APX_MEMORY || (matches && c->length > (APX_MEMORY - 1 - keep) / matches))
            apx_trap("replacement text too large");
        size_t capacity = keep + matches * c->length;
        text_charge(capacity);
        if (!matches)
            return a;
        char *o = allocate(capacity + 1);
        size_t at = 0, out = 0;
        while (at < a->length) {
            if (at + b->length <= a->length && text_equal_at(a->text + at, b)) {
                memcpy(o + out, c->text, c->length);
                out += c->length;
                at += b->length;
                if (--matches == 0) {
                    memcpy(o + out, a->text + at, a->length - at);
                    out += a->length - at;
                    break;
                }
            } else
                o[out++] = a->text[at++];
        }
        return apx_string(o, (int64_t)out);
    }
    if (op == 135) {
        if (!text_isstr(a))
            return host_error("expected string");
        char *o = allocate(a->length + 1);
        size_t n = 0;
        int dash = 0;
        for (size_t i = 0; i < a->length; i++) {
            unsigned char x = (unsigned char)a->text[i];
            if (x >= 'A' && x <= 'Z')
                x = (unsigned char)(x + 32);
            if ((x >= 'a' && x <= 'z') || (x >= '0' && x <= '9')) {
                if (dash && n)
                    o[n++] = '-';
                o[n++] = (char)x;
                dash = 0;
            } else
                dash = 1;
        }
        return apx_string(o, (int64_t)n);
    }
    if (op == 136) {
        if (!text_isstr(a))
            return host_error("expected string");
        int yes = 1;
        for (size_t i = 0; i < a->length; i++)
            if ((unsigned char)a->text[i] >= 128)
                yes = 0;
        return apx_bool(yes);
    }
    if (op == 137) {
        if (!text_isstr(a))
            return host_error("expected string");
        static const char hex[] = "0123456789abcdef";
        if (a->length > APX_MEMORY / 2)
            apx_trap("hex text too large");
        char *o = allocate(a->length * 2 + 1);
        for (size_t i = 0; i < a->length; i++) {
            unsigned char x = (unsigned char)a->text[i];
            o[2 * i] = hex[x >> 4];
            o[2 * i + 1] = hex[x & 15];
        }
        return apx_string(o, (int64_t)(a->length * 2));
    }
    if (op == 138) {
        if (!text_isstr(a) || a->length % 2)
            return host_error("invalid hex text");
        char *o = allocate(a->length / 2 + 1);
        for (size_t i = 0; i < a->length; i += 2) {
            int x = a->text[i], y = a->text[i + 1];
            x = x >= '0' && x <= '9'   ? x - '0'
                : x >= 'a' && x <= 'f' ? x - 'a' + 10
                : x >= 'A' && x <= 'F' ? x - 'A' + 10
                                       : -1;
            y = y >= '0' && y <= '9'   ? y - '0'
                : y >= 'a' && y <= 'f' ? y - 'a' + 10
                : y >= 'A' && y <= 'F' ? y - 'A' + 10
                                       : -1;
            if (x < 0 || y < 0)
                return host_error("invalid hex text");
            o[i / 2] = (char)((x << 4) | y);
        }
        size_t at = 0;
        while (at < a->length / 2) {
            unsigned long cp;
            if (text_utf8((const unsigned char *)o, a->length / 2, &at, &cp) < 0)
                return host_error("decoded bytes are not valid UTF-8");
        }
        return apx_variant("ok", apx_string(o, (int64_t)(a->length / 2)));
    }

    return host_error("unknown text opcode");
}
