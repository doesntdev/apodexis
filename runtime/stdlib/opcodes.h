#ifndef APX_STDLIB_OPCODES_H
#define APX_STDLIB_OPCODES_H
/* Append only. '*' marks signatures requiring compiler-directed lowering. */
enum ApxStdOpcode {
#define APX_OP(code, name, args, result, doc) APX_OP_##name = code,
#include "registry.def"
#undef APX_OP
};
#endif
