/* Bounded XML/YAML and JSON Pointer support. Included after apx_runtime.c. */
#ifndef APX_FORMATS_INCLUDED
#define APX_FORMATS_INCLUDED
#define FORMATS_MAX_INPUT (1024u * 1024u)
#define FORMATS_MAX_NODES 10000u
#define FORMATS_MAX_DEPTH 32u
struct formats_parser {
    const char *s;
    size_t n, p, nodes;
    unsigned depth;
};
static int formats_ws(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }
static void formats_skip(struct formats_parser *p) {
    while (p->p < p->n && formats_ws(p->s[p->p]))
        p->p++;
}
static int formats_name_char(unsigned char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' ||
           c == '-' || c == '.' || c == ':';
}
static int formats_name(struct formats_parser *p, size_t *a, size_t *n) {
    *a = p->p;
    if (p->p >= p->n)
        return 0;
    unsigned char first = (unsigned char)p->s[p->p];
    if (!((first >= 'a' && first <= 'z') || (first >= 'A' && first <= 'Z') || first == '_' ||
          first == ':'))
        return 0;
    while (p->p < p->n && formats_name_char((unsigned char)p->s[p->p]))
        p->p++;
    *n = p->p - *a;
    return *n > 0;
}
static int formats_xml_chars(const char *s, size_t n) {
    if (!valid_utf8((const unsigned char *)s, n))
        return 0;
    for (size_t i = 0; i < n; i++) {
        unsigned char c = (unsigned char)s[i];
        if (c < 0x20 && c != '\t' && c != '\n' && c != '\r')
            return 0;
    }
    return 1;
}
static ApxValue *formats_obj(size_t n) {
    ApxValue *v = apx_record_new("FormatObject", (int64_t)n);
    return v;
}
static void formats_field(ApxValue *v, size_t i, const char *name, ApxValue *x) {
    apx_record_put(v, (int64_t)i, name, x);
}
static ApxValue *formats_unescape(ApxValue *s);
static ApxValue *formats_xml_node(struct formats_parser *p);
static ApxValue *formats_xml_node(struct formats_parser *p) {
    formats_skip(p);
    if (p->p >= p->n || p->s[p->p++] != '<' || p->depth >= FORMATS_MAX_DEPTH ||
        ++p->nodes > FORMATS_MAX_NODES)
        return NULL;
    size_t ns, nn;
    apx_charge(1);
    if (!formats_name(p, &ns, &nn))
        return NULL;
    struct Output nameout = {0};
    put(&nameout, p->s + ns, nn);
    ApxValue *name = apx_string(nameout.text, (int64_t)nameout.length);
    ApxValue *attrs = map_new(0);
    size_t attr_count = 0;
    formats_skip(p);
    while (p->p < p->n && p->s[p->p] != '>' &&
           !(p->s[p->p] == '/' && p->p + 1 < p->n && p->s[p->p + 1] == '>')) {
        size_t ks, kn;
        if (!formats_name(p, &ks, &kn) || ++attr_count > 128)
            return NULL;
        formats_skip(p);
        if (p->p >= p->n || p->s[p->p++] != '=')
            return NULL;
        formats_skip(p);
        if (p->p >= p->n || (p->s[p->p] != '\'' && p->s[p->p] != '"'))
            return NULL;
        char q = p->s[p->p++];
        size_t vs = p->p;
        while (p->p < p->n && p->s[p->p] != q) {
            if (p->s[p->p] == '<')
                return NULL;
            p->p++;
        }
        if (p->p >= p->n || !formats_xml_chars(p->s + vs, p->p - vs))
            return NULL;
        ApxValue *k = apx_string(p->s + ks, (int64_t)kn),
                 *raw = apx_string(p->s + vs, (int64_t)(p->p - vs));
        ApxValue *decoded = formats_unescape(raw);
        if (!apx_tag_is(decoded, "ok"))
            return NULL;
        ApxValue *v = apx_payload(decoded);
        p->p++;
        apx_charge((int64_t)attrs->length + 1);
        ApxValue *next = map_new(attrs->length + 1);
        for (size_t i = 0; i < attrs->length; i++)
            map_entry(next, i, attrs, i);
        int found = 0;
        for (size_t i = 0; i < attrs->length; i++)
            if (key_length(attrs, i) == k->length &&
                !memcmp(attrs->members.names[i], k->text, k->length))
                found = 1;
        if (found)
            return NULL;
        next->members.names[attrs->length] = k->text;
        next->key_lengths[attrs->length] = k->length;
        next->items[attrs->length] = v;
        attrs = next;
        if (p->p < p->n && p->s[p->p] != '>' && p->s[p->p] != '/' && !formats_ws(p->s[p->p]))
            return NULL;
        formats_skip(p);
    }
    int empty = 0;
    if (p->p + 1 < p->n && p->s[p->p] == '/' && p->s[p->p + 1] == '>') {
        p->p += 2;
        empty = 1;
    } else if (p->p < p->n && p->s[p->p++] == '>') {
    } else
        return NULL;
    ApxValue *children = apx_builtin(19, apx_int(FORMATS_MAX_NODES), NULL);
    struct Output text = {0};
    p->depth++;
    int closed = empty;
    while (!empty && p->p < p->n) {
        if (p->p + 1 < p->n && p->s[p->p] == '<' && p->s[p->p + 1] == '/') {
            p->p += 2;
            size_t es, en;
            if (!formats_name(p, &es, &en) || en != nn || memcmp(p->s + es, p->s + ns, nn))
                return NULL;
            formats_skip(p);
            if (p->p >= p->n || p->s[p->p++] != '>')
                return NULL;
            closed = 1;
            break;
        }
        if (p->s[p->p] == '<') {
            ApxValue *child = formats_xml_node(p);
            if (!child)
                return NULL;
            apx_charge(1);
            children = apx_builtin(20, children, child);
        } else {
            size_t start = p->p;
            while (p->p < p->n && p->s[p->p] != '<') {
                if (p->n - p->p >= 3 && !memcmp(p->s + p->p, "]]>", 3))
                    return NULL;
                p->p++;
            }
            if (!formats_xml_chars(p->s + start, p->p - start))
                return NULL;
            ApxValue *raw = apx_string(p->s + start, (int64_t)(p->p - start));
            ApxValue *decoded = formats_unescape(raw);
            if (!apx_tag_is(decoded, "ok"))
                return NULL;
            ApxValue *part = apx_payload(decoded);
            put(&text, part->text, part->length);
        }
    }
    p->depth--;
    if (!closed)
        return NULL;
    if (p->depth == 0 && p->nodes > FORMATS_MAX_NODES)
        return NULL;
    ApxValue *out = formats_obj(4);
    formats_field(out, 0, "name", name);
    formats_field(out, 1, "attributes", attrs);
    formats_field(out, 2, "text", apx_string(text.text ? text.text : "", (int64_t)text.length));
    formats_field(out, 3, "children", apx_builtin(21, children, NULL));
    return out;
}
/* Declaration only, never arbitrary processing instructions or transcoding. */
static int formats_declaration(struct formats_parser *p) {
    p->p += 5;
    int fields = 0;
    for (;;) {
        size_t start = p->p, key, length;
        formats_skip(p);
        if (p->n - p->p >= 2 && !memcmp(p->s + p->p, "?>", 2)) {
            p->p += 2;
            return fields > 0;
        }
        if (p->p == start || !formats_name(p, &key, &length))
            return 0;
        formats_skip(p);
        if (p->p == p->n || p->s[p->p++] != '=')
            return 0;
        formats_skip(p);
        if (p->p == p->n || (p->s[p->p] != '\'' && p->s[p->p] != '"'))
            return 0;
        char quote = p->s[p->p++];
        size_t at = p->p;
        while (p->p < p->n && p->s[p->p] != quote)
            p->p++;
        if (p->p == p->n)
            return 0;
        size_t n = p->p++ - at;
        const char *v = p->s + at;
        if (!fields && length == 7 && !memcmp(p->s + key, "version", 7) && n == 3 && !memcmp(v, "1.0", 3))
            fields = 1;
        else if (fields == 1 && length == 8 && !memcmp(p->s + key, "encoding", 8) && n == 5 &&
                 !memcmp(v + 3, "-8", 2) && (v[0] == 'U' || v[0] == 'u') &&
                 (v[1] == 'T' || v[1] == 't') && (v[2] == 'F' || v[2] == 'f'))
            fields = 2;
        else if ((fields == 1 || fields == 2) && length == 10 && !memcmp(p->s + key, "standalone", 10) &&
                 ((n == 3 && !memcmp(v, "yes", 3)) || (n == 2 && !memcmp(v, "no", 2))))
            fields = 3;
        else
            return 0;
    }
}
static ApxValue *formats_xml(ApxValue *src) {
    if (src->length > FORMATS_MAX_INPUT)
        return apx_variant("err", apx_string("input_limit", 11));
    apx_charge((int64_t)(src->length / 32 + 1));
    if (memchr(src->text, 0, src->length))
        return apx_variant("err", apx_string("invalid_xml", 11));
    struct formats_parser p = {src->text, src->length, 0, 0, 0};
    if (p.n >= 5 && !memcmp(p.s, "<?xml", 5) && !formats_declaration(&p))
        return apx_variant("err", apx_string("invalid_xml", 11));
    formats_skip(&p);
    for (size_t i = p.p; i < p.n; i++) {
        if (p.s[i] == '<' && i + 1 < p.n && (p.s[i + 1] == '!' || p.s[i + 1] == '?'))
            return apx_variant("err", apx_string("unsupported_xml_feature", 23));
        if (p.s[i] == '&') {
            size_t j = i + 1;
            while (j < p.n && p.s[j] != ';' && j - i < 8)
                j++;
            size_t n = j - i + 1;
            if (j >= p.n || p.s[j] != ';' ||
                !((n == 5 && !memcmp(p.s + i, "&amp;", 5)) || (n == 4 && !memcmp(p.s + i, "&lt;", 4)) ||
                  (n == 4 && !memcmp(p.s + i, "&gt;", 4)) || (n == 6 && !memcmp(p.s + i, "&quot;", 6)) ||
                  (n == 6 && !memcmp(p.s + i, "&apos;", 6))))
                return apx_variant("err", apx_string("unsupported_xml_feature", 23));
            i = j;
        }
    }
    ApxValue *root = formats_xml_node(&p);
    formats_skip(&p);
    if (!root || p.p != p.n)
        return apx_variant("err", apx_string("invalid_xml", 11));
    struct Output o = {0};
    encode(&o, root, 0);
    return apx_variant("ok", apx_string(o.text, (int64_t)o.length));
}
static int formats_yaml_scalar(const char *s, size_t n, ApxValue **out) {
    size_t a = 0, z = n;
    while (a < z && (s[a] == ' ' || s[a] == '\t'))
        a++;
    while (z > a && s[z - 1] == ' ')
        z--;
    if (a == z) {
        *out = value(VNULL);
        return 1;
    }
    if (s[a] == '&' || s[a] == '*' || s[a] == '!' || s[a] == '[' || s[a] == '{' || s[a] == '>' ||
        s[a] == '|' || ((s[a] == '-' || s[a] == '?') && (a + 1 == z || formats_ws(s[a + 1]))))
        return 0;
    if ((s[a] == '"' || s[a] == '\'') && (z - a < 2 || s[z - 1] != s[a]))
        return 0;
    if ((s[a] == '"' || s[a] == '\'') && z - a >= 2 && s[z - 1] == s[a]) {
        char q = s[a];
        struct Output o = {0};
        for (size_t i = a + 1; i < z - 1; i++) {
            if (q == '\'' && s[i] == '\'' && i + 1 < z - 1 && s[i + 1] == '\'') {
                literal(&o, "'");
                i++;
            } else if (q == '"' && s[i] == '\\') {
                if (++i >= z - 1)
                    return 0;
                char c = s[i];
                if (c == 'n')
                    literal(&o, "\n");
                else if (c == 'r')
                    literal(&o, "\r");
                else if (c == '0') {
                    char nul = 0;
                    put(&o, &nul, 1);
                } else if (c == 'u') {
                    if (i + 4 >= z - 1)
                        return 0;
                    unsigned cp = 0;
                    for (size_t h = 1; h <= 4; h++) {
                        unsigned char d = (unsigned char)s[i + h];
                        unsigned v;
                        if (d >= '0' && d <= '9')
                            v = d - '0';
                        else if (d >= 'a' && d <= 'f')
                            v = d - 'a' + 10;
                        else if (d >= 'A' && d <= 'F')
                            v = d - 'A' + 10;
                        else
                            return 0;
                        cp = cp * 16 + v;
                    }
                    if (cp >= 0xd800 && cp <= 0xdfff)
                        return 0;
                    char bytes[4];
                    size_t count = 0;
                    utf8(bytes, &count, cp);
                    put(&o, bytes, count);
                    i += 4;
                } else if (c == 'b')
                    literal(&o, "\b");
                else if (c == 'f')
                    literal(&o, "\f");
                else if (c == 't')
                    literal(&o, "\t");
                else if (c == '"' || c == '\\')
                    put(&o, &c, 1);
                else
                    return 0;
            } else if (s[i] == q)
                return 0;
            else
                put(&o, s + i, 1);
        }
        if (!valid_utf8((const unsigned char *)(o.text ? o.text : ""), o.length))
            return 0;
        *out = apx_string(o.text ? o.text : "", (int64_t)o.length);
        return 1;
    }
    if ((z - a == 4 && !memcmp(s + a, "true", 4)) || (z - a == 5 && !memcmp(s + a, "false", 5))) {
        *out = apx_bool(s[a] == 't');
        return 1;
    }
    if ((z - a == 4 && !memcmp(s + a, "null", 4)) || (z - a == 1 && s[a] == '~')) {
        *out = value(VNULL);
        return 1;
    }
    ApxValue *token = apx_string(s + a, (int64_t)(z - a));
    ApxValue *parsed = parse_number(token, 0);
    if (apx_tag_is(parsed, "ok")) {
        *out = apx_payload(parsed);
        return 1;
    }
    int numeric_float = 0;
    for (size_t i = a; i < z; i++)
        if (s[i] == '.' || s[i] == 'e' || s[i] == 'E')
            numeric_float = 1;
    if (numeric_float) {
        parsed = parse_number(token, 1);
        if (apx_tag_is(parsed, "ok")) {
            *out = apx_payload(parsed);
            return 1;
        }
    }
    for (size_t i = a; i < z; i++)
        if ((s[i] == '#' && (i == a || formats_ws(s[i - 1]))) ||
            (s[i] == ':' && (i + 1 == z || formats_ws(s[i + 1]))))
            return 0;
    if (!valid_utf8((const unsigned char *)s + a, z - a))
        return 0;
    *out = apx_string(s + a, (int64_t)(z - a));
    return 1;
}
static ApxValue *formats_yaml(ApxValue *src) {
    if (src->length > FORMATS_MAX_INPUT)
        return apx_variant("err", apx_string("input_limit", 11));
    apx_charge((int64_t)(src->length / 32 + 1));
    if (memchr(src->text, 0, src->length) || !valid_utf8((const unsigned char *)src->text, src->length))
        return apx_variant("err", apx_string("invalid_yaml", 12));
    const char *s = src->text;
    size_t n = src->length, pos = 0;
    size_t capacity = 1;
    for (size_t j = 0; j < n && capacity < FORMATS_MAX_NODES; j++)
        if (s[j] == '\n')
            capacity++;
    Ordered *entries = allocate(capacity * sizeof *entries);
    size_t lines = 0;
    while (pos < n) {
        size_t end = pos;
        while (end < n && s[end] != '\n')
            end++;
        size_t len = end - pos;
        if (len && s[pos + len - 1] == '\r')
            len--;
        for (size_t i = 0; i < len; i++)
            if ((unsigned char)s[pos + i] < 0x20 && s[pos + i] != '\t')
                return apx_variant("err", apx_string("invalid_yaml", 12));
        size_t ind = 0;
        while (ind < len && s[pos + ind] == ' ')
            ind++;
        if (ind < len && s[pos + ind] == '\t')
            return apx_variant("err", apx_string("unsupported_yaml_feature", 24));
        size_t a = ind;
        while (a < len && s[pos + a] == ' ')
            a++;
        if (a == len || (s[pos + a] == '#')) {
            pos = end < n ? end + 1 : end;
            continue;
        }
        if (ind != 0)
            return host_error("unsupported_yaml_nesting");
        if (++lines > FORMATS_MAX_NODES)
            return apx_variant("err", apx_string("node_limit", 10));
        size_t colon = a;
        while (colon < len && s[pos + colon] != ':')
            colon++;
        if (colon == len || colon == a)
            return apx_variant("err", apx_string("invalid_yaml", 12));
        size_t ke = colon;
        while (ke > a && s[pos + ke - 1] == ' ')
            ke--;
        for (size_t i = a; i < ke; i++)
            if (!formats_name_char((unsigned char)s[pos + i]))
                return apx_variant("err", apx_string("invalid_yaml", 12));
        size_t va = colon + 1;
        while (va < len && s[pos + va] == ' ')
            va++;
        ApxValue *v;
        if (!formats_yaml_scalar(s + pos + va, len - va, &v))
            return apx_variant("err", apx_string("unsupported_yaml_feature", 24));
        ApxValue *k = apx_string(s + pos + a, (int64_t)(ke - a));
        apx_charge(1);
        entries[lines - 1] = (Ordered){k, v, lines - 1};
        pos = end < n ? end + 1 : end;
    }
    ApxValue *result = batch_map(order_items(entries, lines), lines, 0);
    if (!apx_tag_is(result, "ok"))
        return result;
    ApxValue *map = apx_payload(result);
    struct Output o = {0};
    encode(&o, map, 0);
    return apx_variant("ok", apx_string(o.text, (int64_t)o.length));
}
static ApxValue *formats_pointer(ApxValue *doc, ApxValue *path) {
    if (doc->length > FORMATS_MAX_INPUT || path->length > 4096)
        return apx_variant("err", apx_string("input_limit", 11));
    apx_charge((int64_t)(doc->length / 32 + path->length / 8 + 1));
    jmp_buf local;
    jmp_buf *previous = trap_target;
    ApxValue *volatile parsed = NULL;
    trap_target = &local;
    if (!setjmp(local))
        parsed = parse_complete(doc->text, doc->length);
    trap_target = previous;
    if (!parsed) {
        if (!strcmp(error_phase, "abi_input") &&
            (!strcmp(error_code, "A103") || !strcmp(error_code, "A104")))
            return apx_variant("err", apx_string("invalid_json", 12));
        longjmp(*previous, 1);
    }
    ApxValue *v = (ApxValue *)parsed;
    if (path->length == 0) {
        struct Output o = {0};
        encode(&o, v, 0);
        return apx_variant("ok", apx_string(o.text, (int64_t)o.length));
    }
    if (path->text[0] != '/')
        return apx_variant("err", apx_string("invalid_pointer", 15));
    size_t p = 1;
    for (;;) {
        size_t end = p;
        while (end < path->length && path->text[end] != '/')
            end++;
        struct Output token = {0};
        for (size_t i = p; i < end; i++) {
            char c = path->text[i];
            if (c == '~') {
                if (i + 1 >= end)
                    return apx_variant("err", apx_string("invalid_pointer", 15));
                char x = path->text[++i];
                if (x == '0')
                    c = '~';
                else if (x == '1')
                    c = '/';
                else
                    return apx_variant("err", apx_string("invalid_pointer", 15));
            }
            put(&token, &c, 1);
        }
        if (v->kind == VARRAY) {
            if (!token.length || token.text[0] == '-' || (token.length > 1 && token.text[0] == '0'))
                return apx_variant("err", apx_string("not_found", 9));
            size_t ix = 0;
            for (size_t i = 0; i < token.length; i++) {
                if (token.text[i] < '0' || token.text[i] > '9' ||
                    ix > (SIZE_MAX - (unsigned)(token.text[i] - '0')) / 10)
                    return apx_variant("err", apx_string("not_found", 9));
                ix = ix * 10 + (unsigned)(token.text[i] - '0');
            }
            if (ix >= v->length)
                return apx_variant("err", apx_string("not_found", 9));
            v = array_item(v, ix);
        } else if (v->kind == VRECORD || v->kind == VMAP) {
            ApxValue *key = apx_string(token.text ? token.text : "", (int64_t)token.length);
            int found = 0;
            size_t ix = map_position(v, key, &found);
            if (v->kind == VRECORD) {
                found = 0;
                for (size_t i = 0; i < v->length; i++)
                    if (key_length(v, i) == key->length &&
                        !memcmp(v->members.names[i], key->text, key->length)) {
                        ix = i;
                        found = 1;
                        break;
                    }
            }
            if (!found)
                return apx_variant("err", apx_string("not_found", 9));
            v = v->items[ix];
        } else
            return apx_variant("err", apx_string("not_found", 9));
        if (end == path->length)
            break;
        p = end + 1;
    }
    struct Output o = {0};
    encode(&o, v, 0);
    return apx_variant("ok", apx_string(o.text, (int64_t)o.length));
}
static ApxValue *formats_escape(ApxValue *s, int xml) {
    struct Output o = {0};
    for (size_t i = 0; i < s->length; i++) {
        char c = s->text[i];
        if (c == '&')
            literal(&o, "&amp;");
        else if (xml && c == '<')
            literal(&o, "&lt;");
        else if (xml && c == '>')
            literal(&o, "&gt;");
        else if (xml && c == '\"')
            literal(&o, "&quot;");
        else if (xml && c == '\'')
            literal(&o, "&apos;");
        else
            put(&o, &c, 1);
    }
    return apx_string(o.text ? o.text : "", (int64_t)o.length);
}
static ApxValue *formats_unescape(ApxValue *s) {
    struct Output o = {0};
    for (size_t i = 0; i < s->length; i++) {
        if (s->text[i] != '&') {
            put(&o, s->text + i, 1);
            continue;
        }
        size_t j = i + 1;
        while (j < s->length && s->text[j] != ';' && j - i < 8)
            j++;
        if (j >= s->length || s->text[j] != ';')
            return apx_variant("err", apx_string("invalid_entity", 14));
        const char *e = s->text + i;
        size_t n = j - i + 1;
        const char *r = NULL;
        size_t rn = 0;
        if (n == 5 && !memcmp(e, "&amp;", 5)) {
            r = "&";
            rn = 1;
        } else if (n == 4 && !memcmp(e, "&lt;", 4)) {
            r = "<";
            rn = 1;
        } else if (n == 4 && !memcmp(e, "&gt;", 4)) {
            r = ">";
            rn = 1;
        } else if (n == 6 && !memcmp(e, "&quot;", 6)) {
            r = "\"";
            rn = 1;
        } else if (n == 6 && !memcmp(e, "&apos;", 6)) {
            r = "'";
            rn = 1;
        } else
            return apx_variant("err", apx_string("unsupported_entity", 18));
        put(&o, r, rn);
        i = j;
    }
    return apx_variant("ok", apx_string(o.text ? o.text : "", (int64_t)o.length));
}
static ApxValue *formats_yaml_quote(ApxValue *s) {
    struct Output o = {0};
    quoted(&o, s->text, s->length);
    return apx_string(o.text, (int64_t)o.length);
}
static ApxValue *std_formats(int op, ApxValue *a, ApxValue *b, ApxValue *c) {
    (void)c;
    require_kind(a, VSTR);
    if (op == 192 || op == 193 || op == 195 || op == 199 || op == 200 || op == 202 || op == 203 ||
        op == 205 || op == 206 || op == 207 || op == 208)
        apx_charge((int64_t)(a->length / 32 + 1));
    if (op == 190)
        return formats_xml(a);
    if (op == 191)
        return formats_yaml(a);
    if (op == 192)
        return formats_escape(a, 1);
    if (op == 193)
        return formats_unescape(a);
    if (op == 194) {
        require_kind(b, VSTR);
        return formats_pointer(a, b);
    }
    if (op == 195)
        return formats_yaml_quote(a);
    if (op == 196) {
        ApxValue *r = formats_xml(a);
        return apx_bool(apx_tag_is(r, "ok"));
    }
    if (op == 197) {
        ApxValue *r = formats_yaml(a);
        return apx_bool(apx_tag_is(r, "ok"));
    }
    if (op == 198) {
        require_kind(b, VSTR);
        ApxValue *r = formats_pointer(a, b);
        return apx_bool(apx_tag_is(r, "ok"));
    }
    if (op == 199)
        return formats_unescape(a);
    if (op == 200) {
        size_t x = 0, n = 0;
        if (!formats_name(&(struct formats_parser){a->text, a->length, 0, 0, 0}, &x, &n) ||
            n != a->length)
            return apx_variant("err", apx_string("invalid_name", 12));
        return apx_variant("ok", apx_string(a->text + x, (int64_t)n));
    }
    if (op >= 201 && op <= 209) {
        if (op == 201)
            return formats_yaml(a);
        if (op == 202)
            return formats_escape(a, 1);
        if (op == 203)
            return formats_unescape(a);
        if (op == 204) {
            require_kind(b, VSTR);
            return formats_pointer(a, b);
        }
        if (op == 205)
            return apx_bool(valid_utf8((const unsigned char *)a->text, a->length));
        if (op == 206)
            return apx_int((int64_t)a->length);
        if (op == 207)
            return apx_bool(a->length <= FORMATS_MAX_INPUT);
        if (op == 208)
            return formats_yaml_quote(a);
        if (op == 209)
            return formats_yaml(a);
    }
    apx_trap("invalid formats opcode");
    return NULL;
}
#endif
