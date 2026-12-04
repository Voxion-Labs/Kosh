#include "utils.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(void) {
    printf("Running test_utils...\n");

    // 1. strbuf_t amortized 2x growth and detach
    strbuf_t sb;
    assert(strbuf_init(&sb, 64));
    for (int i = 0; i < 32; i++) {
        assert(strbuf_append_cstr(&sb, "kosh-dsa-"));
    }
    assert(sb.len == 32 * 9);
    assert(sb.cap >= sb.len + 1);
    assert(strbuf_append_repeat(&sb, '*', 5));
    char *out = strbuf_detach(&sb);
    assert(out != NULL);
    assert(strlen(out) == 32 * 9 + 5);
    assert(strcmp(out + 32 * 9, "*****") == 0);
    free(out);

    // 2. strview_t zero-copy slicing, trimming, case-insensitive compare
    strview_t line = sv_from_cstr("  Extract  |  SCAN  |  HASH ");
    strview_t tok;
    assert(sv_split_next(&line, '|', &tok));
    assert(sv_eq_ci(sv_trim(tok), "extract"));
    assert(sv_split_next(&line, '|', &tok));
    assert(sv_eq_ci(sv_trim(tok), "scan"));
    assert(sv_split_next(&line, '|', &tok));
    assert(sv_eq_ci(sv_trim(tok), "hash"));
    assert(!sv_split_next(&line, '|', &tok));

    // 3. secure_zero memory wipe
    unsigned char secret[32];
    memset(secret, 0xA5, sizeof(secret));
    secure_zero(secret, sizeof(secret));
    for (size_t i = 0; i < sizeof(secret); i++) {
        assert(secret[i] == 0);
    }

    // 4. utils_trim_whitespace & utils_parse_pid
    char buf[] = "   42   ";
    utils_trim_whitespace(buf);
    assert(strcmp(buf, "42") == 0);
    bool ok = false;
    assert(utils_parse_pid("42", &ok) == 42 && ok);
    assert(utils_parse_pid("42x", &ok) == -1 && !ok);

    printf("All test_utils checks passed successfully!\n");
    return 0;
}
