#include "collections.inc"
#include "table.inc"
static ApxValue *std_dispatch(int op, ApxValue *a, ApxValue *b, ApxValue *c) {
    if (op >= APX_OP_sort && op <= APX_OP_map_finish) return std_collections(op,a,b,c);
    apx_trap("unknown standard library operation");
    return NULL;
}
