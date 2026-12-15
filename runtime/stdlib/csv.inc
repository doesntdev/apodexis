/* CSV standard-library group. Included after apx_runtime.c. */
#define CSV_MAX_CELLS 200000u
#define CSV_MAX_BYTES (8u * 1024u * 1024u)
struct csv_cell {
    const char *bytes;
    size_t length;
};
struct csv_row {
    size_t start, count;
};
static int csv_same(ApxValue *a, ApxValue *b) {
    return a->length == b->length && !memcmp(a->text, b->text, a->length);
}
static uint64_t csv_hash(ApxValue *s) {
    uint64_t h = UINT64_C(1469598103934665603);
    for (size_t i = 0; i < s->length; i++) {
        h ^= (unsigned char)s->text[i];
        h *= UINT64_C(1099511628211);
    }
    return h;
}
static size_t csv_slot(ApxValue *s, size_t *slots, size_t capacity, ApxValue **names) {
    apx_charge((int64_t)(s->length / 32) + 1);
    size_t at = (size_t)(csv_hash(s) & (capacity - 1));
    while (slots[at]) {
        apx_charge(1);
        size_t prior = slots[at] - 1;
        if (csv_same(s, names[prior]))
            return at;
        at = (at + 1) & (capacity - 1);
    }
    return at;
}
static ApxValue *csv_error(const char *message) {
    return apx_variant("err", apx_string(message, (int64_t)strlen(message)));
}
static ApxValue *csv_parse(ApxValue *input) {
    if (!input || input->kind != VSTR)
        fail("T101", "type", "type_mismatch", "csv_parse expects str");
    if (input->length > CSV_MAX_BYTES)
        return csv_error("CSV input exceeds 8 MiB");
    apx_charge((int64_t)(input->length / 32u + 1u));
    if (!input->length)
        return apx_variant("ok", apx_array_new(0));
    size_t cap = input->length < CSV_MAX_CELLS ? input->length + 1 : CSV_MAX_CELLS;
    struct csv_cell *cells = allocate(cap * sizeof *cells);
    struct csv_row *rows = allocate(cap * sizeof *rows);
    size_t ncell = 0, nrow = 0, pos = 0;
    while (pos < input->length) {
        if (nrow >= CSV_MAX_CELLS)
            return csv_error("CSV exceeds 200000 rows");
        size_t first = ncell;
        int more = 1;
        while (more) {
            if (ncell >= CSV_MAX_CELLS)
                return csv_error("CSV exceeds 200000 cells");
            size_t start = pos;
            const char *bytes = NULL;
            size_t length = 0;
            if (pos < input->length && input->text[pos] == '"') {
                pos++;
                size_t decoded_len = 0;
                int closed = 0;
                while (pos < input->length) {
                    unsigned char ch = (unsigned char)input->text[pos++];
                    if (ch == '"') {
                        if (pos < input->length && input->text[pos] == '"') {
                            pos++;
                            decoded_len++;
                            continue;
                        }
                        closed = 1;
                        break;
                    }
                    if (ch == '\r') {
                        if (pos >= input->length || input->text[pos] != '\n')
                            return csv_error("bare CR in quoted field");
                        pos++;
                        decoded_len += 2;
                    } else
                        decoded_len++;
                }
                if (!closed)
                    return csv_error("unterminated quoted field");
                if (pos < input->length && input->text[pos] != ',' && input->text[pos] != '\n' &&
                    input->text[pos] != '\r')
                    return csv_error("bytes after closing quote");
                char *decoded = allocate(decoded_len + 1);
                size_t used = 0, q = start + 1;
                while (q < pos - 1) {
                    char ch = input->text[q++];
                    if (ch == '"' && q < pos - 1 && input->text[q] == '"')
                        q++;
                    decoded[used++] = ch;
                    if (ch == '\r' && q < pos - 1 && input->text[q] == '\n')
                        decoded[used++] = input->text[q++];
                }
                if (!valid_utf8((const unsigned char *)decoded, used))
                    return csv_error("invalid UTF-8 in CSV cell");
                bytes = decoded;
                length = used;
            } else {
                while (pos < input->length && input->text[pos] != ',' && input->text[pos] != '\n' &&
                       input->text[pos] != '\r') {
                    if (input->text[pos] == '"')
                        return csv_error("quote in unquoted field");
                    pos++;
                }
                length = pos - start;
                bytes = input->text + start;
                if (!valid_utf8((const unsigned char *)bytes, length))
                    return csv_error("invalid UTF-8 in CSV cell");
            }
            cells[ncell++] = (struct csv_cell){bytes, length};
            if (pos < input->length && input->text[pos] == ',') {
                pos++;
                if (pos == input->length) {
                    if (ncell >= CSV_MAX_CELLS)
                        return csv_error("CSV exceeds 200000 cells");
                    cells[ncell++] = (struct csv_cell){input->text + pos, 0};
                    more = 0;
                }
                continue;
            }
            if (pos < input->length && input->text[pos] == '\r') {
                if (pos + 1 >= input->length || input->text[pos + 1] != '\n')
                    return csv_error("bare CR outside quoted field");
                pos += 2;
            } else if (pos < input->length && input->text[pos] == '\n')
                pos++;
            more = 0;
        }
        rows[nrow++] = (struct csv_row){first, ncell - first};
    }
    size_t width = rows[0].count;
    for (size_t r = 1; r < nrow; r++)
        if (rows[r].count != width)
            return csv_error("CSV rows are not rectangular");
    ApxValue *table = apx_array_new((int64_t)nrow);
    for (size_t r = 0; r < nrow; r++) {
        ApxValue *row = apx_array_new((int64_t)rows[r].count);
        for (size_t c = 0; c < rows[r].count; c++) {
            struct csv_cell cell = cells[rows[r].start + c];
            row->items[c] = apx_string(cell.bytes, (int64_t)cell.length);
        }
        table->items[r] = row;
    }
    return apx_variant("ok", table);
}
static void csv_quote(struct Output *out, ApxValue *s) {
    int quote = 0;
    for (size_t i = 0; i < s->length; i++)
        if (s->text[i] == ',' || s->text[i] == '"' || s->text[i] == '\r' || s->text[i] == '\n') {
            quote = 1;
            break;
        }
    if (!quote) {
        put(out, s->text, s->length);
        return;
    }
    literal(out, "\"");
    for (size_t i = 0; i < s->length; i++) {
        if (s->text[i] == '\"')
            literal(out, "\"\"");
        else
            put(out, s->text + i, 1);
    }
    literal(out, "\"");
}
static ApxValue *csv_encode(ApxValue *table) {
    if (!table || table->kind != VARRAY)
        fail("T101", "type", "type_mismatch", "csv_encode expects [[str]]");
    if (table->length > CSV_MAX_CELLS)
        return csv_error("CSV exceeds 200000 rows");
    size_t width = 0;
    if (table->length) {
        if (!table->items[0] || table->items[0]->kind != VARRAY)
            fail("T101", "type", "type_mismatch", "csv_encode expects rows of strings");
        width = table->items[0]->length;
        if (!width)
            return csv_error("CSV rows require a field");
    }
    struct Output out = {0};
    size_t total_cells = 0;
    for (size_t r = 0; r < table->length; r++) {
        ApxValue *row = table->items[r];
        if (!row || row->kind != VARRAY)
            fail("T101", "type", "type_mismatch", "csv_encode expects rows of strings");
        if (row->length != width)
            return csv_error("CSV rows are not rectangular");
        if (row->length > CSV_MAX_CELLS - total_cells)
            return csv_error("CSV exceeds 200000 cells");
        total_cells += row->length;
        for (size_t c = 0; c < row->length; c++) {
            ApxValue *s = row->items[c];
            if (!s || s->kind != VSTR)
                fail("T101", "type", "type_mismatch", "csv_encode cells must be strings");
            if (c)
                literal(&out, ",");
            for (size_t i = 0; i < s->length; i++)
                if (s->text[i] == '\r' && (i + 1 == s->length || s->text[i + 1] != '\n'))
                    return csv_error("bare CR in CSV cell");
            if (row->length == 1 && !s->length)
                literal(&out, "\"\"");
            else
                csv_quote(&out, s);
        }
        if (r + 1 < table->length)
            literal(&out, "\n");
    }
    apx_charge((int64_t)(total_cells / 32u + out.length / 32u + 1u));
    return apx_variant("ok", apx_string(out.text ? out.text : "", (int64_t)out.length));
}
static ApxValue *csv_select(ApxValue *table, ApxValue *wanted) {
    if (!table || table->kind != VARRAY || !wanted || wanted->kind != VARRAY)
        fail("T101", "type", "type_mismatch", "csv_select expects table and [str] headers");
    if (!table->length)
        return csv_error("CSV selection requires a header row");
    if (table->length > CSV_MAX_CELLS || wanted->length > CSV_MAX_CELLS)
        return csv_error("CSV exceeds 200000 rows or headers");
    ApxValue *header = table->items[0];
    if (!header || header->kind != VARRAY)
        return csv_error("invalid CSV header row");
    size_t width = header->length;
    if (width > CSV_MAX_CELLS)
        return csv_error("CSV exceeds 200000 cells");
    size_t cells = 0;
    for (size_t r = 0; r < table->length; r++) {
        ApxValue *row = table->items[r];
        if (!row || row->kind != VARRAY)
            return csv_error("invalid CSV row");
        if (row->length != width)
            return csv_error("CSV rows are not rectangular");
        if (width > CSV_MAX_CELLS - cells)
            return csv_error("CSV exceeds 200000 cells");
        cells += width;
        for (size_t c = 0; c < width; c++)
            if (!row->items[c] || row->items[c]->kind != VSTR)
                return csv_error("CSV cells must be strings");
    }
    apx_charge((int64_t)(cells / 32u + wanted->length / 8u + 1u));
    size_t capacity = 1;
    while (capacity < (width ? width * 2 : 1))
        capacity *= 2;
    size_t *header_slots = allocate(capacity * sizeof *header_slots);
    for (size_t c = 0; c < width; c++) {
        size_t at = csv_slot(header->items[c], header_slots, capacity, header->items);
        if (header_slots[at])
            return csv_error("CSV header names must be unique");
        header_slots[at] = c + 1;
    }
    size_t req_capacity = 1;
    while (req_capacity < (wanted->length ? wanted->length * 2 : 1))
        req_capacity *= 2;
    size_t *requested_slots = allocate(req_capacity * sizeof *requested_slots);
    size_t *indices = allocate((wanted->length ? wanted->length : 1) * sizeof *indices);
    for (size_t i = 0; i < wanted->length; i++) {
        ApxValue *name = wanted->items[i];
        if (!name || name->kind != VSTR)
            fail("T101", "type", "type_mismatch", "csv_select headers must be strings");
        size_t slot = csv_slot(name, requested_slots, req_capacity, wanted->items);
        if (requested_slots[slot])
            return csv_error("requested CSV headers must be unique");
        requested_slots[slot] = i + 1;
        size_t found = csv_slot(name, header_slots, capacity, header->items);
        if (!header_slots[found])
            return csv_error("requested CSV header not found");
        indices[i] = header_slots[found] - 1;
    }
    ApxValue *out = apx_array_new((int64_t)table->length);
    for (size_t r = 0; r < table->length; r++) {
        ApxValue *row = apx_array_new((int64_t)wanted->length);
        for (size_t c = 0; c < wanted->length; c++)
            row->items[c] = table->items[r]->items[indices[c]];
        out->items[r] = row;
    }
    return apx_variant("ok", out);
}
static ApxValue *std_csv(int op, ApxValue *a, ApxValue *b, ApxValue *c) {
    (void)c;
    if (op == 80)
        return csv_parse(a);
    if (op == 81)
        return csv_encode(a);
    if (op == 82)
        return csv_select(a, b);
    apx_trap("invalid CSV opcode");
    return NULL;
}
#undef CSV_MAX_CELLS
#undef CSV_MAX_BYTES
