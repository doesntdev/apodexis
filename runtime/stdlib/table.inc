/* Header lookup is done once. All cells are validated against the checked
 * descriptor, then records are built in declaration order for native access. */
ApxValue *apx_table_decode(const ApxSchema *row, ApxValue *table) {
    if (!row || row->kind != APX_SCHEMA_STRUCT || !row->count || !row->fields || row->count > 256)
        apx_trap("bad table schema");
    require_kind(table, VARRAY);
    if (!table->length)
        return host_error("csv_header");
    ApxValue *header = array_item(table, 0);
    require_kind(header, VARRAY);
    if (header->length != row->count)
        return host_error("csv_header");
    size_t columns[256];
    for (size_t k = 0; k < row->count; k++) {
        const char *name = row->fields[k].name;
        size_t len = strlen(name), column = 0;
        for (; column < header->length; column++) {
            ApxValue *s = array_item(header, column);
            require_kind(s, VSTR);
            apx_charge(1);
            if (s->length == len && !memcmp(s->text, name, len))
                break;
        }
        if (column == header->length)
            return host_error("csv_header");
        columns[k] = column;
    }
    ApxValue *result = apx_array_new((int64_t)table->length - 1);
    for (size_t r = 1; r < table->length; r++) {
        ApxValue *cells = array_item(table, r);
        require_kind(cells, VARRAY);
        if (cells->length != row->count)
            return host_error("csv_width");
        ApxValue *record = apx_record_new(row->name, (int64_t)row->count);
        for (size_t k = 0; k < row->count; k++) {
            const ApxSchemaField *f = row->fields + k;
            ApxValue *s = array_item(cells, columns[k]), *cell = s;
            require_kind(s, VSTR);
            apx_charge(1 + (int64_t)(s->length / 32));
            if (f->type->kind == APX_SCHEMA_BOOL) {
                if (s->length == 4 && !memcmp(s->text, "true", 4))
                    cell = apx_bool(1);
                else if (s->length == 5 && !memcmp(s->text, "false", 5))
                    cell = apx_bool(0);
                else
                    return host_error("csv_bool");
            } else if (f->type->kind == APX_SCHEMA_I64 || f->type->kind == APX_SCHEMA_F64) {
                int floating = f->type->kind == APX_SCHEMA_F64;
                ApxValue *parsed = parse_number(s, floating);
                if (!apx_tag_is(parsed, "ok"))
                    return host_error(floating ? "csv_f64" : "csv_i64");
                cell = apx_payload(parsed);
            } else if (f->type->kind != APX_SCHEMA_STR)
                apx_trap("unsupported table column");
            apx_record_put(record, (int64_t)k, f->name, cell);
        }
        apx_array_put(result, (int64_t)r - 1, record);
    }
    return apx_variant("ok", result);
}
