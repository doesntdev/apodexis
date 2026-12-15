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
#define APX_LIB_PAGE 16u
#define APX_LIB_REPLY (1280u * 1024)
#define APX_LIB_CONTRACT 65536u
#define APX_LIB_PSEUDO 131072u
#define APX_LIB_CACHE (16u * 1024 * 1024)

/* Compiler metadata uses the current request arena. Native execution records
 * are caller-owned; the library has no access to host policies or images. */
typedef struct {
    ApxValue *contract, *pseudocode, *failed_test;
    unsigned tests;
    char text_hash[80];
} ApxLibraryFacts;
typedef struct {
    const char *(*verify)(const char *source, ApxValue *saved, ApxLibraryFacts *out);
    const char *(*invoke)(const char *source, ApxValue *saved, ApxValue *args, char **record,
                          int *cached);
    int (*admit)(ApxValue *descriptor, const char *receipt);
} ApxLibraryDriver;
char *apx_library_call(int fd, const char *op, ApxValue *args, ApxValue *descriptor,
                       const ApxLibraryDriver *driver);
char *apx_library_error(const char *kind);
void apx_library_drop_edits(void);
#endif
