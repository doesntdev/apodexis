/* Closed list, not fuzzy name resolution. Included by frontend and bundler. */
#ifndef APX_VOCABULARY_H
#define APX_VOCABULARY_H
#include <string.h>
static const char *compact_builtin(const char *name) {
    static const struct { const char *short_name, *canonical; } names[] = {
        {"trim", "str_trim"},
        {"split", "str_split"},
        {"join", "str_join"},
        {"starts_with", "str_starts_with"},
        {"ends_with", "str_ends_with"},
        {"replace", "str_replace"},
        {"normalize", "str_normalize"},
        {"lower", "str_lower_ascii"},
        {"upper", "str_upper_ascii"},
        {"repeat", "str_repeat"},
    };
    for (size_t i=0; i<sizeof names/sizeof *names; ++i)
        if (!strcmp(name,names[i].short_name)) return names[i].canonical;
    return NULL;
}
#endif
