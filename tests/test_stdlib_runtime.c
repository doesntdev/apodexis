/* Exercise the runtime functions themselves under sanitizers, not only the
 * driver which invokes the separately linked, restricted native worker. */
#define APX_LIBRARY_ONLY
#include "../runtime/apx_runtime.c"
#include <assert.h>

static ApxValue *strval(const char *s) { return apx_string(s, (int64_t)strlen(s)); }
static ApxValue *ok(ApxValue *v) {
    assert(apx_tag_is(v, "ok"));
    return apx_payload(v);
}
static void expected_trap(int mode) {
    fuel_used = 0;
    fuel_limit = mode == 0 ? 3 : 100000;
    if (!setjmp(escape)) {
        switch (mode) {
        case 0:
            apx_builtin(APX_OP_regex_match, strval("a+"), strval("aaaaaaaaaa"));
            break;
        case 1:
            apx_builtin(APX_OP_str_repeat, strval("x"), apx_int(-1));
            break;
        case 2:
            apx_builtin3(APX_OP_decimal_pow, strval("99999999"), apx_int(18), apx_int(2));
            break;
        case 3:
            apx_builtin3(APX_OP_decimal_mul, strval("9999999999"), strval("9999999999"), apx_int(9));
            break;
        case 5: {
            char hay[1024], needle[512];
            memset(hay, 'a', sizeof hay);
            memset(needle, 'a', sizeof needle);
            needle[sizeof needle - 1] = 'b';
            fuel_limit = 150;
            apx_builtin(APX_OP_str_contains, apx_string(hay, sizeof hay),
                        apx_string(needle, sizeof needle));
            break;
        }
        default:
            assert(apx_tag_is(apx_builtin(APX_OP_json_pointer, strval("{"), strval("")), "err"));
            apx_trap("outer trap restored");
        }
        abort();
    }
    assert(!strcmp(error_code, mode == 0 || mode == 5 ? "R201" : "R999"));
    if (mode == 4)
        assert(!strcmp(error_message, "outer trap restored"));
    reset_memory();
}
static void archive_cases(void) {
    unsigned char raw[4096];
    for (size_t i = 0; i < sizeof raw; i++)
        raw[i] = (unsigned char)(i % 113);
    const size_t sizes[] = {0, 1, 3, 17, 256, 257, sizeof raw};
    for (size_t k = 0; k < sizeof sizes / sizeof *sizes; k++) {
        fuel_used = 0;
        fuel_limit = 1000000;
        ApxValue *source = binary_bytes(raw, sizes[k]);
        ApxValue *gz = ok(apx_builtin(APX_OP_archive_gzip_encode, source, NULL));
        ApxValue *zip = ok(apx_builtin(APX_OP_archive_zip_create, source, strval("x.bin")));
        assert(equal(source, ok(apx_builtin(APX_OP_archive_gzip_decode, gz, NULL)), 0));
        assert(equal(source, ok(apx_builtin(APX_OP_archive_zip_get, zip, strval("x.bin"))), 0));
        if (k == 6)
            assert(gz->length < sizes[k] && zip->length < sizes[k]);
        /* Walk truncations and corrupt headers without relying on the encoder
         * for the expected answer. A partial archive must never decode. */
        for (size_t i = 0; i < zip->length; i++) {
            ApxValue view = *zip;
            view.length = i;
            assert(apx_tag_is(apx_builtin(APX_OP_archive_zip_list, &view, NULL), "err"));
        }
        for (size_t i = 0; i < gz->length; i++) {
            ApxValue view = *gz;
            view.length = i;
            assert(apx_tag_is(apx_builtin(APX_OP_archive_gzip_decode, &view, NULL), "err"));
        }
        reset_memory();
    }
}
int main(void) {
    for (int i = 0; i < 6; i++)
        expected_trap(i);
    if (setjmp(escape)) {
        fprintf(stderr, "unexpected trap: %s %s\n", error_code, error_message);
        return 1;
    }
    archive_cases();
    fuel_used = 0;
    fuel_limit = 1000000;
    const char *bad_patterns[] = {"x|y", "(x)", "x{2}", "^^x", "x$y", "\\1", "\\d"};
    for (size_t i = 0; i < sizeof bad_patterns / sizeof *bad_patterns; i++)
        assert(apx_tag_is(apx_builtin(APX_OP_regex_match, strval(bad_patterns[i]), strval("x")), "err"));
    assert(!apx_truth(ok(apx_builtin(APX_OP_regex_match, strval("[a\\-z]"), strval("m")))));
    assert(apx_truth(ok(apx_builtin(APX_OP_regex_match, strval("[a\\-z]"), strval("-")))));
    assert(apx_truth(ok(apx_builtin(APX_OP_regex_match, strval("a\\|b"), strval("a|b")))));
    assert(equal(apx_builtin3(APX_OP_str_replace_all, strval("aaaaa"), strval("aa"), strval("")),
                 strval("a"), 0));
    ApxValue *xs = apx_array_new(2);
    apx_array_put(xs, 0, strval("-1.75"));
    apx_array_put(xs, 1, strval("1.25"));
    assert(equal(apx_builtin3(APX_OP_decimal_variance, xs, apx_int(2), apx_int(2)), strval("2.25"), 0));
    assert(
        equal(apx_builtin3(APX_OP_decimal_div, strval("9223372036.854775807"), strval("1"), apx_int(9)),
              strval("9223372036.854775807"), 0));
    assert(equal(ok(apx_builtin(APX_OP_timestamp_format, apx_int(-1), NULL)),
                 strval("1969-12-31T23:59:59Z"), 0));
    assert(equal(ok(apx_builtin(APX_OP_bytes_to_text,
                                ok(apx_builtin(APX_OP_base64_decode, strval("YQBi"), NULL)), NULL)),
                 apx_string("a\0b", 3), 0));
    ApxValue *table = ok(apx_builtin(APX_OP_csv_parse, strval("k,v\n1,\"x,y\"\n"), NULL));
    assert(equal(ok(apx_builtin(APX_OP_csv_encode, table, NULL)), strval("k,v\n1,\"x,y\""), 0));
    assert(equal(ok(apx_builtin(APX_OP_yaml_decode, strval("k: 1\n"), NULL)), strval("{\"k\":1}"), 0));
    assert(apx_truth(apx_builtin(APX_OP_xml_valid, strval("<a><b/></a>"), NULL)));
    assert(!apx_truth(apx_builtin(APX_OP_xml_valid, strval("<a><b></a>"), NULL)));
    assert(apx_tag_is(apx_builtin(APX_OP_xml_name, strval("a!"), NULL), "err"));
    assert(apx_truth(
        apx_builtin(APX_OP_xml_valid, strval("<?xml version='1.0' encoding=\"UTF-8\"?><x/>"), NULL)));
    assert(!apx_truth(apx_builtin(APX_OP_xml_valid, strval("<?xml-stylesheet href='foo'?><x/>"), NULL)));
    assert(!apx_truth(apx_builtin(APX_OP_xml_valid, strval("<?xml ?><x/>"), NULL)));
    assert(!apx_truth(apx_builtin(APX_OP_xml_valid, strval("<x>]]></x>"), NULL)));
    assert(!apx_truth(apx_builtin(APX_OP_yaml_valid, strval("k: 'm' 'n'"), NULL)));
    assert(!apx_truth(apx_builtin(APX_OP_yaml_valid, strval("k: - abc"), NULL)));
    assert(!apx_truth(apx_builtin(APX_OP_yaml_valid, strval("k: x: 42"), NULL)));
    assert(apx_truth(apx_builtin(APX_OP_yaml_valid, strval("k: https://example.org/a"), NULL)));
    ApxValue *batch = ok(
        apx_builtin3(APX_OP_stream_csv_records, strval("\"two\r"), strval("\nlines\"\n"), apx_bool(1)));
    assert(batch->length == 2 && equal(batch->items[1], strval("\"two\r\nlines\""), 0));
    reset_memory();
    puts("stdlib runtime: archive boundaries, traps, arithmetic, dates, binary, tables, formats, "
         "streaming PASS");
    return 0;
}
