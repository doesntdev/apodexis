#ifndef APX_LIBRARY_H
#define APX_LIBRARY_H
#include "../runtime/apx_runtime.h"

#define APX_LIB_CATALOG (2u * 1024 * 1024)
#define APX_LIB_SOURCE 65536u
#define APX_LIB_BLOBS (32u * 1024 * 1024)
#define APX_LIB_ROWS 1024u
#define APX_LIB_OBJECTS 2048u

/* One process-local snapshot. Parsed rows are valid until apx_json_reset;
 * end releases only the catalog bytes and lock. NULL error means success. */
typedef struct {
    ApxValue *rows;
    char *bytes;
    char revision[65];
    size_t objects, used;
    int exclusive;
} ApxLibrary;
int apx_library_open(const char *path);
const char *apx_library_load(int fd, ApxLibrary *lib, int exclusive);
void apx_library_end(int fd, ApxLibrary *lib);
char *apx_library_source(int fd, const char *sha256);
const char *apx_library_publish(int fd, const ApxLibrary *lib, const char *source, const char *row);
#endif
