/* Pure incremental text and CSV record framing. Included inside runtime TU. */
static int stream_utf8_valid(const unsigned char *s, size_t n) {
    size_t i = 0;
    while (i < n) {
        unsigned char c = s[i++];
        if (c < 0x80)
            continue;
        if (c >= 0xc2 && c <= 0xdf) {
            if (i >= n || (s[i++] & 0xc0) != 0x80)
                return 0;
        } else if (c >= 0xe0 && c <= 0xef) {
            if (i + 1 >= n)
                return 0;
            unsigned char a = s[i++], b = s[i++];
            if ((a & 0xc0) != 0x80 || (b & 0xc0) != 0x80 || (c == 0xe0 && a < 0xa0) ||
                (c == 0xed && a >= 0xa0))
                return 0;
        } else if (c >= 0xf0 && c <= 0xf4) {
            if (i + 2 >= n)
                return 0;
            unsigned char a = s[i++], b = s[i++], d = s[i++];
            if ((a & 0xc0) != 0x80 || (b & 0xc0) != 0x80 || (d & 0xc0) != 0x80 ||
                (c == 0xf0 && a < 0x90) || (c == 0xf4 && a >= 0x90))
                return 0;
        } else
            return 0;
    }
    return 1;
}

#define STREAM_CARRY_MAX (1024u * 1024u)
#define STREAM_WORK_MAX (8u * 1024u * 1024u)
#define STREAM_RECORDS_MAX 100000u

static ApxValue *stream_error(const char *message) {
    return apx_variant("err", apx_string(message, (int64_t)strlen(message)));
}

static ApxValue *stream_frame_lines(ApxValue *carry, ApxValue *chunk, ApxValue *final) {
    require_kind(carry, VSTR);
    require_kind(chunk, VSTR);
    require_kind(final, VBOOL);
    if (carry->length > STREAM_CARRY_MAX)
        return stream_error("stream carry limit exceeded");
    if (chunk->length > STREAM_WORK_MAX || carry->length > STREAM_WORK_MAX - chunk->length)
        return stream_error("stream work limit exceeded");
    size_t n = carry->length + chunk->length;
    char *data = allocate(n + 1);
    memcpy(data, carry->text, carry->length);
    memcpy(data + carry->length, chunk->text, chunk->length);
    data[n] = 0;
    apx_charge((int64_t)(n / 32u + 1u));
    if (!stream_utf8_valid((const unsigned char *)data, n))
        return stream_error("invalid UTF-8 stream text");
    size_t count = 0, i;
    for (i = 0; i < n; i++)
        if (data[i] == '\n')
            count++;
    if (final->integer && (n == 0 || data[n - 1] != '\n') && (n > 0 || carry->length > 0))
        count++;
    if (count > STREAM_RECORDS_MAX)
        return stream_error("stream record limit exceeded");
    size_t tail = n;
    if (!final->integer) {
        size_t last = n;
        while (last && data[last - 1] != '\n')
            last--;
        tail = last;
    }
    size_t carry_len = n - tail;
    if (carry_len > STREAM_CARRY_MAX)
        return stream_error("stream carry limit exceeded");
    /* In non-final mode tail marks the byte after the last complete LF. */
    if (final->integer)
        carry_len = 0;
    ApxValue *out = apx_array_new((int64_t)(count + 1));
    out->items[0] = apx_string(data + (n - carry_len), (int64_t)carry_len);
    size_t at = 0, slot = 1;
    for (i = 0; i < n; i++)
        if (data[i] == '\n') {
            size_t end = i;
            if (end > at && data[end - 1] == '\r')
                end--;
            out->items[slot++] = apx_string(data + at, (int64_t)(end - at));
            at = i + 1;
        }
    if (final->integer && at < n)
        out->items[slot++] = apx_string(data + at, (int64_t)(n - at));
    return apx_variant("ok", out);
}

static int stream_csv_scan(const char *s, size_t n, size_t *count, int *open_quote) {
    int quoted = 0, field_start = 1, after_quote = 0;
    size_t records = 0;
    for (size_t i = 0; i < n; i++) {
        char c = s[i];
        if (quoted) {
            if (c == '"') {
                if (i + 1 < n && s[i + 1] == '"')
                    i++;
                else {
                    quoted = 0;
                    after_quote = 1;
                }
            }
        } else if (c == '\n') {
            records++;
            field_start = 1;
            after_quote = 0;
        } else if (c == ',') {
            field_start = 1;
            after_quote = 0;
        } else if (c == '"') {
            if (!field_start)
                return 0;
            quoted = 1;
            field_start = 0;
        } else {
            if (after_quote && !(c == '\r' && (i + 1 == n || s[i + 1] == '\n')))
                return 0;
            if (c != '\r' || !after_quote)
                field_start = 0;
        }
    }
    *count = records;
    *open_quote = quoted;
    return 1;
}

static ApxValue *stream_frame_csv(ApxValue *carry, ApxValue *chunk, ApxValue *final) {
    require_kind(carry, VSTR);
    require_kind(chunk, VSTR);
    require_kind(final, VBOOL);
    if (carry->length > STREAM_CARRY_MAX)
        return stream_error("CSV carry limit exceeded");
    if (chunk->length > STREAM_WORK_MAX || carry->length > STREAM_WORK_MAX - chunk->length)
        return stream_error("CSV work limit exceeded");
    size_t n = carry->length + chunk->length;
    char *data = allocate(n + 1);
    memcpy(data, carry->text, carry->length);
    memcpy(data + carry->length, chunk->text, chunk->length);
    data[n] = 0;
    apx_charge((int64_t)(n / 32u + 1u));
    if (!stream_utf8_valid((const unsigned char *)data, n))
        return stream_error("invalid UTF-8 CSV text");
    size_t count = 0;
    int quoted = 0;
    if (!stream_csv_scan(data, n, &count, &quoted))
        return stream_error("invalid CSV quoting");
    if (final->integer && quoted)
        return stream_error("unterminated CSV quoted field");
    size_t tail = 0;
    int in_quote = 0;
    for (size_t i = 0; i < n; i++) {
        if (data[i] == '\"') {
            if (in_quote && i + 1 < n && data[i + 1] == '\"') {
                i++;
                continue;
            }
            in_quote = !in_quote;
        } else if (data[i] == '\n' && !in_quote)
            tail = i + 1;
    }
    if (final->integer)
        tail = n;
    size_t carry_len = n - tail;
    if (carry_len > STREAM_CARRY_MAX)
        return stream_error("CSV carry limit exceeded");
    if (final->integer && n && (tail == 0 || data[n - 1] != '\n'))
        count++;
    if (count > STREAM_RECORDS_MAX)
        return stream_error("CSV record limit exceeded");
    ApxValue *out = apx_array_new((int64_t)(count + 1));
    out->items[0] = apx_string(data + tail, (int64_t)carry_len);
    size_t at = 0, slot = 1;
    int record_quote = 0;
    for (size_t i = 0; i < tail; i++) {
        if (data[i] == '"') {
            if (record_quote && i + 1 < tail && data[i + 1] == '"') {
                i++;
                continue;
            }
            record_quote = !record_quote;
        } else if (data[i] == '\n' && !record_quote) {
            size_t end = i;
            if (end > at && data[end - 1] == '\r')
                end--;
            out->items[slot++] = apx_string(data + at, (int64_t)(end - at));
            at = i + 1;
        }
    }
    if (final->integer && at < n)
        out->items[slot++] = apx_string(data + at, (int64_t)(n - at));
    return apx_variant("ok", out);
}

static ApxValue *std_stream(int op, ApxValue *a, ApxValue *b, ApxValue *c) {
    if (op == 230)
        return stream_frame_lines(a, b, c);
    if (op == 231)
        return stream_frame_csv(a, b, c);
    (void)a;
    (void)b;
    (void)c;
    return host_error("unknown stream opcode");
}
#undef STREAM_CARRY_MAX
#undef STREAM_WORK_MAX
