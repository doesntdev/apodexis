#ifndef APX_EDIT_H
#define APX_EDIT_H
#include "apx_frontend.h"
#define APX_EDIT_SYMBOLS 1024u
#define APX_EDIT_CHANGES 32u
#define APX_EDIT_REFS 16384u
#define APX_EDIT_DRAFTS 8u

typedef struct {
    const char *op, *symbol, *new_name, *source;
} ApxChange;
typedef struct {
    const char *name, *kind;
    ApxSpan span, name_span;
    size_t line;
} ApxSymbol;
typedef struct {
    int owner, target;
    ApxSpan span;
} ApxReference;
typedef struct {
    ApxContext *tree;
    const char *source;
    size_t count, refs;
    ApxSymbol symbols[APX_EDIT_SYMBOLS];
    ApxReference ref[APX_EDIT_REFS];
} ApxEditIndex;
/* Index borrows source. Error tokens are static; candidate and diagnostic
 * JSON strings belong to the caller. Coordinates are UTF-8 byte offsets. */
const char *apx_edit_index(const char *source, ApxEditIndex **out, char **diag);
void apx_edit_free(ApxEditIndex *idx);
int apx_edit_find(const ApxEditIndex *idx, const char *name);
void apx_edit_impact(const ApxEditIndex *idx, unsigned char *selected);
const char *apx_edit_apply(const ApxEditIndex *idx, const ApxChange *changes, size_t n, char **candidate,
                           char **diag, ApxEditIndex **result);
#endif
