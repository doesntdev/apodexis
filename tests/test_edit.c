#include "../compiler/apx_edit.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char source[] = "M example\r\n; Item and grab should stay here\r\n"
                             "T Item struct\r\n  grab:i64\r\n"
                             "F grab grab:Item->i64\r\n  R grab.grab ; grab\r\n"
                             "\r\n; leave this line alone\r\n"
                             "F parse doc:str->result Item str\r\n  R (json_decode_fields Item doc)\r\n"
                             "F main n:i64->i64\r\n  L x:Item (Item grab=n)\r\n  R (  grab x)\r\n"
                             "X one\r\n  A (= (main 1) 1)\r\n  A (= \"grab Item\" \"grab Item\")";
static const char expected[] = "M example\r\n; Item and grab should stay here\r\n"
                               "T Row struct\r\n  grab:i64\r\n"
                               "F fetch grab:Row->i64\r\n  R grab.grab ; grab\r\n"
                               "\r\n; leave this line alone\r\n"
                               "F parse doc:str->result Row str\r\n  R (json_decode_fields Row doc)\r\n"
                               "F main n:i64->i64\r\n  L x:Row (Row grab=n)\r\n  R (  fetch x)\r\n"
                               "X kept\r\n  A (= (main 1) 1)\r\n  A (= \"grab Item\" \"grab Item\")";
static void reject(ApxEditIndex *idx, ApxChange c, const char *reason) {
    char *out = NULL, *diag = NULL;
    const char *error = apx_edit_apply(idx, &c, 1, &out, &diag, NULL);
    assert(error && !strcmp(error, reason) && !out);
    free(diag);
}
int main(void) {
    ApxEditIndex *idx = NULL;
    char *diag = NULL, *out = NULL;
    assert(!apx_edit_index(source, &idx, &diag) && !diag && idx->count == 5);
    int row = apx_edit_find(idx, "Item"), grab = apx_edit_find(idx, "grab"),
        main_i = apx_edit_find(idx, "main"), one = apx_edit_find(idx, "one");
    assert(row == 0 && grab == 1 && main_i == 3 && one == 4);
    ApxSpan span = idx->symbols[grab].span;
    const char *body = "F grab grab:Item->i64\r\n  R grab.grab ; grab\r\n";
    assert(span.end - span.start == strlen(body) && !memcmp(source + span.start, body, strlen(body)));
    unsigned char hits[APX_EDIT_SYMBOLS] = {0};
    hits[grab] = 1;
    apx_edit_impact(idx, hits);
    assert(hits[main_i] && hits[one] && !hits[row] && !hits[2]);
    ApxChange rename[] = {{"rename", "grab", "fetch", NULL},
                          {"rename", "Item", "Row", NULL},
                          {"rename", "one", "kept", NULL}};
    assert(!apx_edit_apply(idx, rename, 3, &out, &diag, NULL) && !strcmp(out, expected));
    free(out);
    ApxChange batch[] = {{"remove", "parse", NULL, NULL},
                         {"add", "two", NULL, "X two\n  A (= (main 2) 2)\n"},
                         {"replace", "grab", NULL, "F grab x:Item->i64\n  R x.grab"}};
    assert(!apx_edit_apply(idx, batch, 3, &out, &diag, NULL));
    assert(strstr(out, "X two\n") && !strstr(out, "F parse") && strstr(out, "R x.grab\n\r\n; leave"));
    free(out);
    reject(idx, (ApxChange){"remove", "grab", NULL, NULL}, "invalid_candidate");
    reject(idx, (ApxChange){"remove", "main", NULL, NULL}, "protected_entrypoint");
    reject(idx, (ApxChange){"rename", "Item", "str", NULL}, "invalid_name");
    reject(idx, (ApxChange){"rename", "grab", "main", NULL}, "symbol_conflict");
    reject(idx, (ApxChange){"replace", "grab", NULL, "F grab x:Item->i64\n  R x.grab\nB sneaky\n"},
           "invalid_fragment");
    reject(idx, (ApxChange){"replace", "one", NULL, "X one\n  A true\nX other\n  A false"},
           "invalid_fragment");
    reject(idx, (ApxChange){"replace", "one", NULL, "F one->i64\n  R 42"}, "invalid_fragment");
    reject(idx, (ApxChange){"add", "newname", NULL, "X other\n  A true"}, "invalid_fragment");
    reject(idx, (ApxChange){"remove", "missing", NULL, NULL}, "symbol_not_found");
    ApxChange duplicate[] = {rename[0], rename[0]};
    assert(!strcmp(apx_edit_apply(idx, duplicate, 2, &out, &diag, NULL), "symbol_conflict"));
    apx_edit_free(idx);
    const char *source_filter = "M app\nF keep x:i64->bool\n  R (> x 0)\n"
                                "F main v:[i64]->[i64]\n  R (filter v keep)\n"
                                "X ok_case\n  A (= (main [2 -1]) [2])\n";
    assert(!apx_edit_index(source_filter, &idx, &diag));
    unsigned char reach[APX_EDIT_SYMBOLS] = {1};
    apx_edit_impact(idx, reach);
    assert(reach[1] && reach[2]);
    ApxChange rename_filter = {"rename", "keep", "positive", NULL};
    assert(!apx_edit_apply(idx, &rename_filter, 1, &out, &diag, NULL));
    assert(strstr(out, "F positive x:i64") && strstr(out, "(filter v positive)"));
    free(out);
    apx_edit_free(idx);
    const char *table = "M cells\nT Row struct\n  x:i64\nF main cells:[[str]]->result [Row] str\n  R "
                        "(table_decode Row cells)\n";
    assert(!apx_edit_index(table, &idx, &diag));
    ApxChange rename_row = {"rename", "Row", "Data", NULL};
    assert(!apx_edit_apply(idx, &rename_row, 1, &out, &diag, NULL));
    assert(strstr(out, "T Data struct") && strstr(out, "result [Data] str") &&
           strstr(out, "(table_decode Data cells)"));
    free(out);
    apx_edit_free(idx);
    puts("edit graph: exact spans, typed references, transitive impact, batch isolation and rejection "
         "PASS");
}
