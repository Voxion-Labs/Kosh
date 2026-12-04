/**
 * @file html_parser.c
 * @brief Pure C11 pointer-based HTML tag extractor and table-to-CSV converter.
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

#include "html_parser.h"
#include "utils.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <ctype.h>

// Case-insensitive ASCII tag name match using pure pointer arithmetic
static inline bool match_tag_name(const char *p, const char *tag_name, size_t tag_len) {
    for (size_t i = 0; i < tag_len; i++) {
        char c1 = p[i];
        char c2 = tag_name[i];
        if (c1 >= 'A' && c1 <= 'Z') c1 = (char)(c1 + 32);
        if (c2 >= 'A' && c2 <= 'Z') c2 = (char)(c2 + 32);
        if (c1 != c2) return false;
    }
    // Tag boundary must be followed by space, newline, tab, slash or closing '>'
    char next = p[tag_len];
    return (next == '>' || next == ' ' || next == '\t' || next == '\n' || next == '\r' || next == '/');
}

// Advances past the opening tag's closing '>' ignoring any quotes inside attributes
static inline const char* find_tag_close_bracket(const char *p) {
    bool in_quote = false;
    char q_char = '\0';

    while (*p) {
        if (!in_quote && (*p == '\'' || *p == '"')) {
            in_quote = true;
            q_char = *p;
        } else if (in_quote && *p == q_char) {
            in_quote = false;
        } else if (!in_quote && *p == '>') {
            return p;
        }
        p++;
    }
    return NULL;
}

/**
 * Parses all <table>, <tr>, <th>, <td> elements from raw HTML into
 * RFC 4180 CSV formatted text using pure C pointer arithmetic.
 */
EMSCRIPTEN_KEEPALIVE
char* extract_tables_csv(char *raw_html) {
    if (!raw_html || *raw_html == '\0') {
        char *empty = (char*)malloc(1);
        if (empty) *empty = '\0';
        return empty;
    }

    strbuf_t out;
    if (!strbuf_init(&out, 1024)) return NULL;

    const char *p = raw_html;
    const char *html_end = raw_html + strlen(raw_html);
    int table_count = 0;

    while (p < html_end && *p) {
        // Find opening <table tag
        if (*p == '<' && *(p + 1) != '/' && match_tag_name(p + 1, "table", 5)) {
            const char *table_gt = find_tag_close_bracket(p + 6);
            if (!table_gt) {
                p++;
                continue;
            }

            table_count++;
            if (table_count > 1) {
                strbuf_append_cstr(&out, "\n");
            }
            char header_banner[64];
            int banner_len = snprintf(header_banner, sizeof(header_banner), "=== Table %d ===\n", table_count);
            strbuf_append(&out, header_banner, (size_t)banner_len);

            // Find matching </table>
            const char *tbl_content = table_gt + 1;
            const char *tbl_close = tbl_content;
            int depth = 1;
            while (*tbl_close) {
                if (*tbl_close == '<') {
                    if (*(tbl_close + 1) == '/' && match_tag_name(tbl_close + 2, "table", 5)) {
                        depth--;
                        if (depth == 0) break;
                    } else if (*(tbl_close + 1) != '/' && match_tag_name(tbl_close + 1, "table", 5)) {
                        depth++;
                    }
                }
                tbl_close++;
            }

            // Parse <tr> elements inside this table using pointer arithmetic
            const char *tr_scan = tbl_content;
            while (tr_scan < tbl_close) {
                if (*tr_scan == '<' && *(tr_scan + 1) != '/' && match_tag_name(tr_scan + 1, "tr", 2)) {
                    const char *tr_gt = find_tag_close_bracket(tr_scan + 3);
                    if (!tr_gt || tr_gt >= tbl_close) {
                        tr_scan++;
                        continue;
                    }

                    // Find matching </tr> or next <tr>
                    const char *tr_content = tr_gt + 1;
                    const char *tr_close = tr_content;
                    while (tr_close < tbl_close) {
                        if (*tr_close == '<') {
                            if (*(tr_close + 1) == '/' && match_tag_name(tr_close + 2, "tr", 2)) {
                                break;
                            }
                            if (*(tr_close + 1) != '/' && match_tag_name(tr_close + 1, "tr", 2)) {
                                break;
                            }
                        }
                        tr_close++;
                    }

                    // Parse cells (<th> or <td>) inside this row
                    const char *cell_scan = tr_content;
                    bool first_cell = true;

                    while (cell_scan < tr_close) {
                        if (*cell_scan == '<' && *(cell_scan + 1) != '/') {
                            bool is_th = match_tag_name(cell_scan + 1, "th", 2);
                            bool is_td = match_tag_name(cell_scan + 1, "td", 2);
                            if (is_th || is_td) {
                                const char *tag_sym = is_th ? "th" : "td";
                                const char *cell_gt = find_tag_close_bracket(cell_scan + 3);
                                if (!cell_gt || cell_gt >= tr_close) {
                                    cell_scan++;
                                    continue;
                                }

                                const char *cell_content = cell_gt + 1;
                                const char *cell_close = cell_content;
                                while (cell_close < tr_close) {
                                    if (*cell_close == '<') {
                                        if (*(cell_close + 1) == '/' && match_tag_name(cell_close + 2, tag_sym, 2)) {
                                            break;
                                        }
                                        if (*(cell_close + 1) != '/' && (match_tag_name(cell_close + 1, "td", 2) || match_tag_name(cell_close + 1, "th", 2))) {
                                            break;
                                        }
                                    }
                                    cell_close++;
                                }

                                // Extract plain text stripping inner tags
                                strbuf_t cell_buf;
                                strbuf_init(&cell_buf, 64);
                                const char *txt = cell_content;
                                while (txt < cell_close) {
                                    if (*txt == '<') {
                                        while (txt < cell_close && *txt != '>') txt++;
                                        if (txt < cell_close && *txt == '>') txt++;
                                        continue;
                                    }
                                    if (*txt == '\r' || *txt == '\n' || *txt == '\t') {
                                        strbuf_append_char(&cell_buf, ' ');
                                    } else {
                                        strbuf_append_char(&cell_buf, *txt);
                                    }
                                    txt++;
                                }

                                // Trim cell string
                                char *raw_cell = strbuf_detach(&cell_buf);
                                char *start = raw_cell ? raw_cell : "";
                                while (*start == ' ') start++;
                                size_t clen = strlen(start);
                                while (clen > 0 && start[clen - 1] == ' ') {
                                    start[--clen] = '\0';
                                }

                                if (!first_cell) {
                                    strbuf_append_char(&out, ',');
                                }
                                first_cell = false;

                                // Quote escape if needed
                                bool needs_quotes = (strchr(start, ',') != NULL || strchr(start, '"') != NULL || strchr(start, '\n') != NULL);
                                if (needs_quotes) {
                                    strbuf_append_char(&out, '"');
                                    for (size_t k = 0; k < clen; k++) {
                                        if (start[k] == '"') {
                                            strbuf_append_char(&out, '"');
                                            strbuf_append_char(&out, '"');
                                        } else {
                                            strbuf_append_char(&out, start[k]);
                                        }
                                    }
                                    strbuf_append_char(&out, '"');
                                } else {
                                    strbuf_append(&out, start, clen);
                                }
                                free(raw_cell);

                                cell_scan = cell_close;
                                continue;
                            }
                        }
                        cell_scan++;
                    }

                    if (!first_cell) {
                        strbuf_append_char(&out, '\n');
                    }
                    tr_scan = tr_close;
                    continue;
                }
                tr_scan++;
            }

            p = (tbl_close < html_end) ? tbl_close : p + 1;
            continue;
        }
        p++;
    }

    return strbuf_detach(&out);
}

/**
 * Pure C HTML parser using pointer arithmetic.
 * Scans raw_html for target_tag (e.g. <table>, <script>, <div>) and
 * extracts matching tag blocks into a newly allocated buffer.
 */
EMSCRIPTEN_KEEPALIVE
char* extract_page_data(char *raw_html, char *target_tag) {
    if (!raw_html || *raw_html == '\0') {
        char *empty = (char*)malloc(1);
        if (empty) *empty = '\0';
        return empty;
    }

    if (!target_tag || *target_tag == '\0') {
        char *copy = (char*)malloc(strlen(raw_html) + 1);
        if (copy) strcpy(copy, raw_html);
        return copy;
    }

    // Direct routing for CSV conversion requests
    if (strcmp(target_tag, "csv") == 0 || strcmp(target_tag, "table_csv") == 0) {
        return extract_tables_csv(raw_html);
    }

    // Normalize tag name (strip leading '<' and trailing '>')
    const char *tag_name = target_tag;
    while (*tag_name == '<' || *tag_name == ' ' || *tag_name == '\t') {
        tag_name++;
    }
    const char *tag_end = tag_name;
    while (*tag_end && *tag_end != '>' && *tag_end != ' ' && *tag_end != '\t' && *tag_end != '/') {
        tag_end++;
    }
    size_t tag_len = (size_t)(tag_end - tag_name);
    if (tag_len == 0) {
        char *empty = (char*)malloc(1);
        if (empty) *empty = '\0';
        return empty;
    }

    strbuf_t out;
    if (!strbuf_init(&out, strlen(raw_html) / 2 + 128)) return NULL;

    const char *p = raw_html;

    while (*p) {
        // Check for opening tag: '<' followed by tag_name
        if (*p == '<' && *(p + 1) != '/' && *(p + 1) != '!' && *(p + 1) != '?') {
            if (match_tag_name(p + 1, tag_name, tag_len)) {
                const char *open_tag_start = p;
                const char *open_tag_gt = find_tag_close_bracket(p + 1 + tag_len);
                if (!open_tag_gt) {
                    p++;
                    continue;
                }

                // Check for self-closing tag: <tag ... />
                bool self_closing = (*(open_tag_gt - 1) == '/');
                const char *block_end = NULL;

                if (self_closing) {
                    block_end = open_tag_gt + 1;
                } else {
                    // Search forward for matching closing tag with depth tracking
                    int depth = 1;
                    const char *scan = open_tag_gt + 1;

                    while (*scan) {
                        if (*scan == '<') {
                            if (*(scan + 1) == '/' && match_tag_name(scan + 2, tag_name, tag_len)) {
                                depth--;
                                if (depth == 0) {
                                    const char *close_gt = find_tag_close_bracket(scan + 2 + tag_len);
                                    block_end = close_gt ? close_gt + 1 : scan + 2 + tag_len;
                                    break;
                                }
                            } else if (*(scan + 1) != '/' && *(scan + 1) != '!' && *(scan + 1) != '?') {
                                if (match_tag_name(scan + 1, tag_name, tag_len)) {
                                    depth++;
                                }
                            }
                        }
                        scan++;
                    }

                    if (!block_end) {
                        block_end = scan;
                    }
                }

                // Append extracted tag block using pointer arithmetic
                size_t block_len = (size_t)(block_end - open_tag_start);
                strbuf_append(&out, open_tag_start, block_len);
                strbuf_append_char(&out, '\n');

                p = block_end;
                continue;
            }
        }
        p++;
    }

    return strbuf_detach(&out);
}

// -------------------------------------------------------------
// Deterministic RFC 4180 CSV FSM & Aligned ASCII Table Formatter
// -------------------------------------------------------------
typedef enum {
    CSV_FIELD_START = 0,
    CSV_IN_UNQUOTED,
    CSV_IN_QUOTED,
    CSV_QUOTE_ESCAPE
} csv_fsm_state_t;

typedef struct {
    char **cells;
    size_t count;
    size_t cap;
} csv_row_t;

typedef struct {
    csv_row_t *rows;
    size_t count;
    size_t cap;
    size_t max_cols;
} csv_table_t;

static void csv_table_free(csv_table_t *tbl) {
    if (!tbl || !tbl->rows) return;
    for (size_t r = 0; r < tbl->count; r++) {
        for (size_t c = 0; c < tbl->rows[r].count; c++) {
            free(tbl->rows[r].cells[c]);
        }
        free(tbl->rows[r].cells);
    }
    free(tbl->rows);
    tbl->rows = NULL;
    tbl->count = 0;
    tbl->cap = 0;
    tbl->max_cols = 0;
}

static bool csv_row_push_cell(csv_row_t *row, char *cell) {
    if (row->count == row->cap) {
        size_t new_cap = row->cap ? row->cap * 2 : 8;
        char **next = (char**)realloc(row->cells, new_cap * sizeof(char*));
        if (!next) return false;
        row->cells = next;
        row->cap = new_cap;
    }
    row->cells[row->count++] = cell;
    return true;
}

static bool csv_table_push_row(csv_table_t *tbl, csv_row_t *row) {
    // Skip completely empty single-cell rows
    bool has_content = false;
    for (size_t i = 0; i < row->count; i++) {
        if (row->cells[i] && row->cells[i][0] != '\0') {
            has_content = true;
            break;
        }
    }
    if (!has_content) {
        for (size_t i = 0; i < row->count; i++) free(row->cells[i]);
        free(row->cells);
        row->cells = NULL;
        row->count = 0;
        row->cap = 0;
        return true;
    }

    if (tbl->count == tbl->cap) {
        size_t new_cap = tbl->cap ? tbl->cap * 2 : 16;
        csv_row_t *next = (csv_row_t*)realloc(tbl->rows, new_cap * sizeof(csv_row_t));
        if (!next) return false;
        tbl->rows = next;
        tbl->cap = new_cap;
    }
    if (row->count > tbl->max_cols) tbl->max_cols = row->count;
    tbl->rows[tbl->count++] = *row;
    row->cells = NULL;
    row->count = 0;
    row->cap = 0;
    return true;
}

static char* trim_dup_cell(strbuf_t *sb) {
    char *raw = strbuf_detach(sb);
    if (!raw) return NULL;
    strview_t v = sv_trim(sv_from_cstr(raw));
    char *out = (char*)malloc(v.len + 1);
    if (out) {
        if (v.len > 0) memcpy(out, v.ptr, v.len);
        out[v.len] = '\0';
    }
    free(raw);
    return out;
}

EMSCRIPTEN_KEEPALIVE
char* format_csv_table(const char *csv_text) {
    if (!csv_text || *csv_text == '\0') {
        char *empty = (char*)malloc(1);
        if (empty) *empty = '\0';
        return empty;
    }

    csv_table_t tbl = { NULL, 0, 0, 0 };
    csv_row_t row = { NULL, 0, 0 };
    strbuf_t cell;
    if (!strbuf_init(&cell, 64)) return NULL;

    csv_fsm_state_t state = CSV_FIELD_START;
    const char *p = csv_text;

    while (*p) {
        char c = *p;
        switch (state) {
            case CSV_FIELD_START:
                if (c == '"') {
                    state = CSV_IN_QUOTED;
                } else if (c == ',') {
                    char *val = trim_dup_cell(&cell);
                    if (!val || !csv_row_push_cell(&row, val) || !strbuf_init(&cell, 64)) {
                        free(val);
                        goto fail;
                    }
                } else if (c == '\r' || c == '\n') {
                    if (c == '\r' && *(p + 1) == '\n') p++;
                    char *val = trim_dup_cell(&cell);
                    if (!val || !csv_row_push_cell(&row, val) || !csv_table_push_row(&tbl, &row) || !strbuf_init(&cell, 64)) {
                        free(val);
                        goto fail;
                    }
                } else {
                    if (!strbuf_append_char(&cell, c)) goto fail;
                    state = CSV_IN_UNQUOTED;
                }
                break;

            case CSV_IN_UNQUOTED:
                if (c == ',') {
                    char *val = trim_dup_cell(&cell);
                    if (!val || !csv_row_push_cell(&row, val) || !strbuf_init(&cell, 64)) {
                        free(val);
                        goto fail;
                    }
                    state = CSV_FIELD_START;
                } else if (c == '\r' || c == '\n') {
                    if (c == '\r' && *(p + 1) == '\n') p++;
                    char *val = trim_dup_cell(&cell);
                    if (!val || !csv_row_push_cell(&row, val) || !csv_table_push_row(&tbl, &row) || !strbuf_init(&cell, 64)) {
                        free(val);
                        goto fail;
                    }
                    state = CSV_FIELD_START;
                } else {
                    if (!strbuf_append_char(&cell, c)) goto fail;
                }
                break;

            case CSV_IN_QUOTED:
                if (c == '"') {
                    state = CSV_QUOTE_ESCAPE;
                } else {
                    if (!strbuf_append_char(&cell, c)) goto fail;
                }
                break;

            case CSV_QUOTE_ESCAPE:
                if (c == '"') {
                    if (!strbuf_append_char(&cell, '"')) goto fail;
                    state = CSV_IN_QUOTED;
                } else if (c == ',') {
                    char *val = trim_dup_cell(&cell);
                    if (!val || !csv_row_push_cell(&row, val) || !strbuf_init(&cell, 64)) {
                        free(val);
                        goto fail;
                    }
                    state = CSV_FIELD_START;
                } else if (c == '\r' || c == '\n') {
                    if (c == '\r' && *(p + 1) == '\n') p++;
                    char *val = trim_dup_cell(&cell);
                    if (!val || !csv_row_push_cell(&row, val) || !csv_table_push_row(&tbl, &row) || !strbuf_init(&cell, 64)) {
                        free(val);
                        goto fail;
                    }
                    state = CSV_FIELD_START;
                } else {
                    if (!strbuf_append_char(&cell, c)) goto fail;
                    state = CSV_IN_UNQUOTED;
                }
                break;
        }
        p++;
    }

    if (cell.len > 0 || row.count > 0) {
        char *val = trim_dup_cell(&cell);
        if (!val || !csv_row_push_cell(&row, val) || !csv_table_push_row(&tbl, &row)) {
            free(val);
            goto fail;
        }
    } else {
        strbuf_free(&cell);
    }

    if (tbl.count == 0 || tbl.max_cols == 0) {
        csv_table_free(&tbl);
        char *empty = (char*)malloc(1);
        if (empty) *empty = '\0';
        return empty;
    }

    size_t *widths = (size_t*)calloc(tbl.max_cols, sizeof(size_t));
    if (!widths) {
        csv_table_free(&tbl);
        return NULL;
    }

    for (size_t c = 0; c < tbl.max_cols; c++) {
        widths[c] = 3;
    }
    for (size_t r = 0; r < tbl.count; r++) {
        for (size_t c = 0; c < tbl.rows[r].count; c++) {
            size_t len = strlen(tbl.rows[r].cells[c]);
            if (len > widths[c]) widths[c] = len;
        }
    }

    strbuf_t out;
    if (!strbuf_init(&out, 512)) {
        free(widths);
        csv_table_free(&tbl);
        return NULL;
    }

    for (size_t r = 0; r < tbl.count; r++) {
        for (size_t c = 0; c < tbl.max_cols; c++) {
            const char *val = (c < tbl.rows[r].count && tbl.rows[r].cells[c][0] != '\0')
                              ? tbl.rows[r].cells[c]
                              : "";
            size_t vlen = strlen(val);
            strbuf_append(&out, val, vlen);
            if (widths[c] > vlen) {
                strbuf_append_repeat(&out, ' ', widths[c] - vlen);
            }
            if (c + 1 < tbl.max_cols) {
                strbuf_append_cstr(&out, " | ");
            }
        }
        strbuf_append_char(&out, '\n');

        // Print separator line after header row
        if (r == 0) {
            for (size_t c = 0; c < tbl.max_cols; c++) {
                strbuf_append_repeat(&out, '-', widths[c]);
                if (c + 1 < tbl.max_cols) {
                    strbuf_append_cstr(&out, "-+-");
                }
            }
            strbuf_append_char(&out, '\n');
        }
    }

    free(widths);
    csv_table_free(&tbl);
    return strbuf_detach(&out);

fail:
    strbuf_free(&cell);
    for (size_t i = 0; i < row.count; i++) free(row.cells[i]);
    free(row.cells);
    csv_table_free(&tbl);
    return NULL;
}
