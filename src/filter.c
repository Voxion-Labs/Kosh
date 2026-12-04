/**
 * @file filter.c
 * @brief Newline-isolated pointer-based log filtering implementation.
 *
 * Copyright (c) 2026 Rudranarayan Jena & Voxion Labs. All Rights Reserved.
 *
 * Licensed under the Voxion Labs Proprietary Research License (VL-PRL)
 * Local Repository Annex, strictly governed by the overarching
 * Voxion Labs Master Proprietary License (VL-MPL).
 *
 * Strictly localized, non-commercial, offline viewing for academic review only.
 * NO Modification, NO Distribution, NO Commercial or SaaS Deployment.
 * See the LICENSE file in the repository root for full terms.
 */

#include "filter.h"
#include "utils.h"
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>

/**
 * @brief Builds a 256-entry Boyer-Moore-Horspool bad-character shift table.
 */
static void bmh_build_table(const char *pat, size_t pat_len, size_t shift[256]) {
    for (size_t i = 0; i < 256; i++) {
        shift[i] = pat_len;
    }
    for (size_t i = 0; i + 1 < pat_len; i++) {
        shift[(unsigned char)pat[i]] = pat_len - 1 - i;
    }
}

/**
 * @brief Searches for `pat` inside bounded slice `[hay, hay + hay_len)` via BMH.
 */
static bool bmh_contains(const char *hay, size_t hay_len, const char *pat, size_t pat_len, const size_t shift[256]) {
    if (pat_len == 0) return true;
    if (hay_len < pat_len) return false;

    size_t i = 0;
    const size_t limit = hay_len - pat_len;
    const size_t last = pat_len - 1;

    while (i <= limit) {
        size_t j = last;
        while (hay[i + j] == pat[j]) {
            if (j == 0) return true;
            j--;
        }
        i += shift[(unsigned char)hay[i + last]];
    }
    return false;
}

/**
 * Filter log lines containing a keyword using zero-copy line slices and BMH search.
 * Ensures lines are strictly bounded by '\n', guaranteeing keywords never match across lines.
 *
 * @param input   Null-terminated input log buffer
 * @param keyword Null-terminated search term
 * @return Newly allocated null-terminated output buffer containing matching lines
 */
EMSCRIPTEN_KEEPALIVE
char* filter_logs(const char *input, const char *keyword) {
    if (!input) {
        char *empty = (char*)malloc(1);
        if (empty) *empty = '\0';
        return empty;
    }

    size_t in_len = strlen(input);

    if (!keyword || *keyword == '\0') {
        char *copy = (char*)malloc(in_len + 1);
        if (!copy) return NULL;
        memcpy(copy, input, in_len + 1);
        return copy;
    }

    // A keyword spanning across a newline boundary cannot match within any individual line
    if (memchr(keyword, '\n', strlen(keyword)) != NULL) {
        char *empty = (char*)malloc(1);
        if (empty) *empty = '\0';
        return empty;
    }

    size_t kw_len = strlen(keyword);
    if (kw_len > in_len) {
        char *empty = (char*)malloc(1);
        if (empty) *empty = '\0';
        return empty;
    }

    size_t bmh_shift[256];
    bmh_build_table(keyword, kw_len, bmh_shift);

    strbuf_t out;
    if (!strbuf_init(&out, in_len / 4 + 64)) return NULL;

    strview_t remaining = sv_from_parts(input, in_len);
    strview_t line;
    while (sv_split_next(&remaining, '\n', &line)) {
        if (line.len >= kw_len && bmh_contains(line.ptr, line.len, keyword, kw_len, bmh_shift)) {
            if (!strbuf_append(&out, line.ptr, line.len) || !strbuf_append_char(&out, '\n')) {
                strbuf_free(&out);
                return NULL;
            }
        }
    }

    return strbuf_detach(&out);
}
