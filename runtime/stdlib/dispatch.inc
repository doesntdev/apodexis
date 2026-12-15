#include "collections.inc"
#include "table.inc"
#include "csv.inc"
#include "dates.inc"
#include "text.inc"
#include "math.inc"
#include "spatial.inc"
/* Standalone native images link the runtime and glibc (libc + libm). Keep the same
 * SHA implementation as the compiler under a distinct linker symbol. */
#define apx_sha256 binary_sha256
#include "../../compiler/apx_hash.c"
#undef apx_sha256
#include "binary.inc"
#include "console.inc"
#include "wire.inc"
#include "formats.inc"
#include "archive.inc"
#include "stream.inc"

ApxValue *apx_csv_decode(const ApxSchema *row, ApxValue *text) {
    ApxValue *parsed = std_csv(APX_OP_csv_parse, text, NULL, NULL);
    return apx_tag_is(parsed, "ok") ? apx_table_decode(row, apx_payload(parsed)) : parsed;
}

static ApxValue *std_dispatch(int op, ApxValue *a, ApxValue *b, ApxValue *c) {
    if (op >= APX_OP_sort && op <= APX_OP_map_finish)
        return std_collections(op, a, b, c);
    if (op >= 80 && op < 100)
        return std_csv(op, a, b, c);
    if (op >= 100 && op < 120)
        return std_dates(op, a, b, c);
    if (op >= 120 && op < 140)
        return std_text(op, a, b, c);
    if (op >= 140 && op < 170)
        return std_math(op, a, b, c);
    if (op >= 170 && op < 190)
        return std_binary(op, a, b, c);
    if (op >= 190 && op < 210)
        return std_formats(op, a, b, c);
    if (op >= 210 && op < 230)
        return std_archive(op, a, b, c);
    if (op >= 230 && op < 250)
        return std_stream(op, a, b, c);
    if (op >= APX_OP_sin && op <= APX_OP_quat_slerp) return std_spatial(op,a,b,c);
    if (op >= APX_OP_pack_u16_le && op <= APX_OP_json_array) return std_wire(op,a,b);
    apx_trap("unknown standard library operation");
    return NULL;
}
