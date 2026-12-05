/**
 * @file ingest.c
 * @brief Bounded-RAM Stream-to-SQLite normalizer implementation (CSV, JSONL, Nginx CLF, HAR).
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

#define __USE_MINGW_ANSI_STDIO 1
#include "ingest.h"
#include "utils.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define INGEST_MAX_COLS 32
#define INGEST_MAX_CARRY (1024u * 1024u)

typedef enum {
    FMT_AUTO = 0,
    FMT_CSV,
    FMT_JSONL,
    FMT_NGINX,
    FMT_HAR
} ingest_fmt_t;

typedef enum {
    COL_TEXT = 0,
    COL_INTEGER,
    COL_REAL
} col_type_t;

typedef struct {
    char name[48];
    col_type_t type;
} col_def_t;

static struct {
    char table[48];
    ingest_fmt_t fmt;
    bool schema_emitted;
    size_t rows_emitted;
    size_t col_count;
    col_def_t cols[INGEST_MAX_COLS];
    strbuf_t carry;
    bool carry_ready;
} g_ing;

static void sanitize_sql_ident(const char *raw, size_t raw_len, char *dst, size_t dst_cap, const char *fallback) {
    size_t pos = 0;
    if (!raw || raw_len == 0) {
        snprintf(dst, dst_cap, "%s", fallback);
        return;
    }
    if (isdigit((unsigned char)raw[0])) {
        if (pos + 4 < dst_cap) {
            memcpy(dst, "col_", 4);
            pos = 4;
        }
    }
    for (size_t i = 0; i < raw_len && pos + 1 < dst_cap; i++) {
        unsigned char c = (unsigned char)raw[i];
        if (isalnum(c) || c == '_') {
            dst[pos++] = (char)tolower(c);
        } else {
            dst[pos++] = '_';
        }
    }
    dst[pos] = '\0';
    if (pos == 0) {
        snprintf(dst, dst_cap, "%s", fallback);
    }
}

static bool is_valid_int_slice(strview_t v) {
    if (v.len == 0) return false;
    size_t i = 0;
    if (v.ptr[0] == '-' || v.ptr[0] == '+') i = 1;
    if (i >= v.len) return false;
    for (; i < v.len; i++) {
        if (!isdigit((unsigned char)v.ptr[i])) return false;
    }
    return true;
}

static bool is_valid_real_slice(strview_t v) {
    if (v.len == 0) return false;
    size_t i = 0;
    bool seen_dot = false;
    bool seen_digit = false;
    if (v.ptr[0] == '-' || v.ptr[0] == '+') i = 1;
    for (; i < v.len; i++) {
        char c = v.ptr[i];
        if (isdigit((unsigned char)c)) {
            seen_digit = true;
        } else if (c == '.' && !seen_dot) {
            seen_dot = true;
        } else {
            return false;
        }
    }
    return seen_digit;
}

static void append_sql_literal(strbuf_t *out, strview_t val, col_type_t hint) {
    strview_t v = sv_trim(val);
    if (v.len == 0 || sv_eq_ci(v, "null")) {
        strbuf_append_cstr(out, "NULL");
        return;
    }
    if (hint == COL_INTEGER && is_valid_int_slice(v)) {
        strbuf_append(out, v.ptr, v.len);
        return;
    }
    if (hint == COL_REAL && is_valid_real_slice(v)) {
        strbuf_append(out, v.ptr, v.len);
        return;
    }
    strbuf_append_char(out, '\'');
    for (size_t i = 0; i < v.len; i++) {
        char c = v.ptr[i];
        if (c == '\'') {
            strbuf_append_cstr(out, "''");
        } else if ((unsigned char)c >= 0x20 || c == '\t') {
            strbuf_append_char(out, c);
        }
    }
    strbuf_append_char(out, '\'');
}

static void emit_create_table(strbuf_t *out) {
    char head[128];
    snprintf(head, sizeof(head), "DROP TABLE IF EXISTS \"%s\";\nCREATE TABLE \"%s\" (", g_ing.table, g_ing.table);
    strbuf_append_cstr(out, head);

    for (size_t i = 0; i < g_ing.col_count; i++) {
        const char *tname = (g_ing.cols[i].type == COL_INTEGER) ? "INTEGER"
                          : (g_ing.cols[i].type == COL_REAL)    ? "REAL"
                                                                : "TEXT";
        if (i > 0) strbuf_append_cstr(out, ", ");
        strbuf_append_char(out, '"');
        strbuf_append_cstr(out, g_ing.cols[i].name);
        strbuf_append_cstr(out, "\" ");
        strbuf_append_cstr(out, tname);
    }
    strbuf_append_cstr(out, ");\n");
    g_ing.schema_emitted = true;
}

static ingest_fmt_t parse_fmt_hint(const char *hint) {
    if (!hint || !hint[0] || strcmp(hint, "auto") == 0) return FMT_AUTO;
    if (strcmp(hint, "csv") == 0) return FMT_CSV;
    if (strcmp(hint, "jsonl") == 0 || strcmp(hint, "ndjson") == 0) return FMT_JSONL;
    if (strcmp(hint, "nginx") == 0 || strcmp(hint, "clf") == 0) return FMT_NGINX;
    if (strcmp(hint, "har") == 0) return FMT_HAR;
    return FMT_AUTO;
}

static ingest_fmt_t detect_format(const char *buf, size_t len) {
    strview_t v = sv_trim(sv_from_parts(buf, len < 2048 ? len : 2048));
    if (v.len == 0) return FMT_CSV;

    if (v.ptr[0] == '{') {
        // Distinguish HAR envelope vs JSONL records
        if (strstr(buf, "\"entries\"") != NULL && strstr(buf, "\"request\"") != NULL) {
            return FMT_HAR;
        }
        return FMT_JSONL;
    }

    // Detect Nginx / CLF access log pattern: IP ... [timestamp] "METHOD /path HTTP/..." status bytes
    const char *bracket = (const char*)memchr(v.ptr, '[', v.len);
    const char *quote = (const char*)memchr(v.ptr, '"', v.len);
    if (bracket && quote && bracket < quote) {
        if (memchr(bracket, ']', (size_t)(quote - bracket)) != NULL) {
            return FMT_NGINX;
        }
    }

    return FMT_CSV;
}

// -------------------------------------------------------------
// CSV Line Parser (RFC 4180 Single-Line FSM)
// -------------------------------------------------------------
static size_t parse_csv_line_fields(strview_t line, strview_t *fields, char *scratch, size_t scratch_cap, size_t max_fields) {
    if (line.len > 0 && line.ptr[line.len - 1] == '\r') {
        line.len--;
    }
    size_t fcount = 0;
    size_t spos = 0;
    bool in_quotes = false;
    size_t cur_start = 0;

    for (size_t i = 0; i <= line.len && fcount < max_fields; i++) {
        bool at_end = (i == line.len);
        char c = at_end ? ',' : line.ptr[i];

        if (!at_end && c == '"') {
            if (in_quotes && i + 1 < line.len && line.ptr[i + 1] == '"') {
                if (spos + 1 < scratch_cap) scratch[spos++] = '"';
                i++;
            } else {
                in_quotes = !in_quotes;
            }
            continue;
        }

        if (!in_quotes && (at_end || c == ',')) {
            size_t flen = spos - cur_start;
            fields[fcount++] = sv_trim(sv_from_parts(scratch + cur_start, flen));
            cur_start = spos;
        } else if (!at_end) {
            if (spos + 1 < scratch_cap) scratch[spos++] = c;
        }
    }
    return fcount;
}

static void process_csv_line(strbuf_t *sql, strview_t line) {
    strview_t trimmed = sv_trim(line);
    if (trimmed.len == 0) return;

    char scratch[8192];
    strview_t fields[INGEST_MAX_COLS];
    size_t n = parse_csv_line_fields(trimmed, fields, scratch, sizeof(scratch), INGEST_MAX_COLS);
    if (n == 0) return;

    if (!g_ing.schema_emitted) {
        g_ing.col_count = n;
        for (size_t i = 0; i < n; i++) {
            char base[40];
            char fallback[16];
            snprintf(fallback, sizeof(fallback), "col_%lu", (unsigned long)(i + 1));
            sanitize_sql_ident(fields[i].ptr, fields[i].len, base, sizeof(base), fallback);

            // Deduplicate repeated column names
            char candidate[48];
            snprintf(candidate, sizeof(candidate), "%s", base);
            int suffix = 2;
            bool clash = true;
            while (clash) {
                clash = false;
                for (size_t j = 0; j < i; j++) {
                    if (strcmp(g_ing.cols[j].name, candidate) == 0) {
                        clash = true;
                        snprintf(candidate, sizeof(candidate), "%.38s_%d", base, suffix++);
                        break;
                    }
                }
            }
            snprintf(g_ing.cols[i].name, sizeof(g_ing.cols[i].name), "%s", candidate);
            g_ing.cols[i].type = COL_TEXT;
        }
        emit_create_table(sql);
        return;
    }

    strbuf_append_cstr(sql, "INSERT INTO \"");
    strbuf_append_cstr(sql, g_ing.table);
    strbuf_append_cstr(sql, "\" VALUES (");
    for (size_t i = 0; i < g_ing.col_count; i++) {
        if (i > 0) strbuf_append_cstr(sql, ", ");
        if (i < n) {
            col_type_t hint = is_valid_int_slice(fields[i]) ? COL_INTEGER
                            : is_valid_real_slice(fields[i]) ? COL_REAL
                            : COL_TEXT;
            append_sql_literal(sql, fields[i], hint);
        } else {
            strbuf_append_cstr(sql, "NULL");
        }
    }
    strbuf_append_cstr(sql, ");\n");
    g_ing.rows_emitted++;
}

// -------------------------------------------------------------
// Zero-AST Flat JSONL Line Parser
// -------------------------------------------------------------
static const char* skip_ws(const char *p, const char *end) {
    while (p < end && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')) p++;
    return p;
}

static const char* scan_json_string(const char *p, const char *end, strview_t *out) {
    if (p >= end || *p != '"') return NULL;
    p++;
    const char *start = p;
    while (p < end) {
        if (*p == '\\') {
            p += 2;
            continue;
        }
        if (*p == '"') {
            *out = sv_from_parts(start, (size_t)(p - start));
            return p + 1;
        }
        p++;
    }
    return NULL;
}

static const char* scan_json_value(const char *p, const char *end, strview_t *out, col_type_t *type_out) {
    p = skip_ws(p, end);
    if (p >= end) return NULL;

    if (*p == '"') {
        *type_out = COL_TEXT;
        return scan_json_string(p, end, out);
    }

    if (*p == '{' || *p == '[') {
        const char *start = p;
        char open_c = *p;
        char close_c = (open_c == '{') ? '}' : ']';
        int depth = 0;
        bool in_str = false;
        while (p < end) {
            if (*p == '\\' && in_str) { p += 2; continue; }
            if (*p == '"') in_str = !in_str;
            else if (!in_str) {
                if (*p == open_c) depth++;
                else if (*p == close_c) {
                    depth--;
                    if (depth == 0) {
                        p++;
                        *out = sv_from_parts(start, (size_t)(p - start));
                        *type_out = COL_TEXT;
                        return p;
                    }
                }
            }
            p++;
        }
        return NULL;
    }

    const char *start = p;
    while (p < end && *p != ',' && *p != '}' && !isspace((unsigned char)*p)) p++;
    *out = sv_from_parts(start, (size_t)(p - start));
    *type_out = is_valid_int_slice(*out) ? COL_INTEGER
              : is_valid_real_slice(*out) ? COL_REAL
              : COL_TEXT;
    return p;
}

static void process_jsonl_line(strbuf_t *sql, strview_t line) {
    strview_t v = sv_trim(line);
    if (v.len < 2 || v.ptr[0] != '{') return;

    const char *p = v.ptr + 1;
    const char *end = v.ptr + v.len;

    strview_t keys[INGEST_MAX_COLS];
    strview_t vals[INGEST_MAX_COLS];
    col_type_t types[INGEST_MAX_COLS];
    size_t count = 0;

    while (p < end && count < INGEST_MAX_COLS) {
        p = skip_ws(p, end);
        if (p >= end || *p == '}') break;
        if (*p == ',') { p++; continue; }
        if (*p != '"') break;

        p = scan_json_string(p, end, &keys[count]);
        if (!p) break;
        p = skip_ws(p, end);
        if (p >= end || *p != ':') break;
        p++;

        p = scan_json_value(p, end, &vals[count], &types[count]);
        if (!p) break;
        count++;
    }

    if (count == 0) return;

    if (!g_ing.schema_emitted) {
        g_ing.col_count = count;
        for (size_t i = 0; i < count; i++) {
            char fallback[16];
            snprintf(fallback, sizeof(fallback), "field_%lu", (unsigned long)(i + 1));
            sanitize_sql_ident(keys[i].ptr, keys[i].len, g_ing.cols[i].name, sizeof(g_ing.cols[i].name), fallback);
            g_ing.cols[i].type = types[i];
        }
        emit_create_table(sql);
    }

    strbuf_append_cstr(sql, "INSERT INTO \"");
    strbuf_append_cstr(sql, g_ing.table);
    strbuf_append_cstr(sql, "\" VALUES (");

    for (size_t c = 0; c < g_ing.col_count; c++) {
        if (c > 0) strbuf_append_cstr(sql, ", ");
        bool matched = false;
        for (size_t k = 0; k < count; k++) {
            char kname[48];
            sanitize_sql_ident(keys[k].ptr, keys[k].len, kname, sizeof(kname), "");
            if (strcmp(kname, g_ing.cols[c].name) == 0) {
                append_sql_literal(sql, vals[k], types[k]);
                matched = true;
                break;
            }
        }
        if (!matched) strbuf_append_cstr(sql, "NULL");
    }
    strbuf_append_cstr(sql, ");\n");
    g_ing.rows_emitted++;
}

// -------------------------------------------------------------
// Nginx / Common Log Format (CLF) Pointer Parser
// -------------------------------------------------------------
static void process_nginx_line(strbuf_t *sql, strview_t line) {
    strview_t v = sv_trim(line);
    if (v.len == 0) return;

    if (!g_ing.schema_emitted) {
        static const char *names[7] = {"ip", "timestamp", "method", "path", "protocol", "status", "bytes"};
        static const col_type_t types[7] = {COL_TEXT, COL_TEXT, COL_TEXT, COL_TEXT, COL_TEXT, COL_INTEGER, COL_INTEGER};
        g_ing.col_count = 7;
        for (size_t i = 0; i < 7; i++) {
            snprintf(g_ing.cols[i].name, sizeof(g_ing.cols[i].name), "%s", names[i]);
            g_ing.cols[i].type = types[i];
        }
        emit_create_table(sql);
    }

    const char *p = v.ptr;
    const char *end = v.ptr + v.len;

    // 1. Remote IP (first token)
    const char *sp = (const char*)memchr(p, ' ', (size_t)(end - p));
    if (!sp) return;
    strview_t ip = sv_from_parts(p, (size_t)(sp - p));

    // 2. [timestamp]
    const char *lb = (const char*)memchr(sp, '[', (size_t)(end - sp));
    if (!lb) return;
    const char *rb = (const char*)memchr(lb + 1, ']', (size_t)(end - (lb + 1)));
    if (!rb) return;
    strview_t ts = sv_from_parts(lb + 1, (size_t)(rb - (lb + 1)));

    // 3. "METHOD /path HTTP/1.1"
    const char *q1 = (const char*)memchr(rb + 1, '"', (size_t)(end - (rb + 1)));
    if (!q1) return;
    const char *q2 = (const char*)memchr(q1 + 1, '"', (size_t)(end - (q1 + 1)));
    if (!q2) return;
    strview_t req = sv_from_parts(q1 + 1, (size_t)(q2 - (q1 + 1)));

    strview_t method = sv_from_parts("", 0), path = sv_from_parts("", 0), proto = sv_from_parts("", 0);
    sv_split_next(&req, ' ', &method);
    sv_split_next(&req, ' ', &path);
    proto = sv_trim(req);

    // 4. status & bytes
    strview_t tail = sv_trim(sv_from_parts(q2 + 1, (size_t)(end - (q2 + 1))));
    strview_t status_sv = sv_from_parts("", 0), bytes_sv = sv_from_parts("", 0);
    sv_split_next(&tail, ' ', &status_sv);
    tail = sv_trim(tail);
    sv_split_next(&tail, ' ', &bytes_sv);
    if (bytes_sv.len == 1 && bytes_sv.ptr[0] == '-') {
        bytes_sv = sv_from_parts("0", 1);
    }

    strbuf_append_cstr(sql, "INSERT INTO \"");
    strbuf_append_cstr(sql, g_ing.table);
    strbuf_append_cstr(sql, "\" VALUES (");
    append_sql_literal(sql, ip, COL_TEXT);       strbuf_append_cstr(sql, ", ");
    append_sql_literal(sql, ts, COL_TEXT);       strbuf_append_cstr(sql, ", ");
    append_sql_literal(sql, method, COL_TEXT);   strbuf_append_cstr(sql, ", ");
    append_sql_literal(sql, path, COL_TEXT);     strbuf_append_cstr(sql, ", ");
    append_sql_literal(sql, proto, COL_TEXT);    strbuf_append_cstr(sql, ", ");
    append_sql_literal(sql, status_sv, COL_INTEGER); strbuf_append_cstr(sql, ", ");
    append_sql_literal(sql, bytes_sv, COL_INTEGER);
    strbuf_append_cstr(sql, ");\n");
    g_ing.rows_emitted++;
}

// -------------------------------------------------------------
// HAR Streaming Entry Extractor
// -------------------------------------------------------------
static bool extract_har_field(const char *block, size_t blen, const char *field_key, strview_t *val_out, col_type_t *type_out) {
    char pat[48];
    int plen = snprintf(pat, sizeof(pat), "\"%s\"", field_key);
    if (plen <= 0) return false;

    const char *end = block + blen;
    const char *cur = block;
    while (cur + (size_t)plen < end) {
        const char *hit = (const char*)memchr(cur, '"', (size_t)(end - cur));
        if (!hit || hit + (size_t)plen > end) return false;
        if (memcmp(hit, pat, (size_t)plen) == 0) {
            const char *p = skip_ws(hit + plen, end);
            if (p < end && *p == ':') {
                p = scan_json_value(p + 1, end, val_out, type_out);
                return (p != NULL);
            }
        }
        cur = hit + 1;
    }
    return false;
}

static void process_har_buffer(strbuf_t *sql, const char *buf, size_t len, bool is_last, size_t *consumed_out) {
    if (!g_ing.schema_emitted) {
        static const char *names[5] = {"started", "method", "url", "status", "time_ms"};
        static const col_type_t types[5] = {COL_TEXT, COL_TEXT, COL_TEXT, COL_INTEGER, COL_REAL};
        g_ing.col_count = 5;
        for (size_t i = 0; i < 5; i++) {
            snprintf(g_ing.cols[i].name, sizeof(g_ing.cols[i].name), "%s", names[i]);
            g_ing.cols[i].type = types[i];
        }
        emit_create_table(sql);
    }

    const char *p = buf;
    const char *end = buf + len;
    const char *last_consumed = buf;

    // Locate each entry block anchored by "startedDateTime" or "request"
    while (p < end) {
        const char *hit = strstr(p, "\"startedDateTime\"");
        if (!hit || hit >= end) break;

        // Walk backward to opening '{' of entry object
        const char *obj_start = hit;
        while (obj_start > buf && *obj_start != '{') obj_start--;
        if (*obj_start != '{') { p = hit + 1; continue; }

        // Walk forward with balanced brace depth respecting strings
        const char *scan = obj_start;
        int depth = 0;
        bool in_str = false;
        const char *obj_end = NULL;
        while (scan < end) {
            if (*scan == '\\' && in_str) { scan += 2; continue; }
            if (*scan == '"') in_str = !in_str;
            else if (!in_str) {
                if (*scan == '{') depth++;
                else if (*scan == '}') {
                    depth--;
                    if (depth == 0) { obj_end = scan + 1; break; }
                }
            }
            scan++;
        }

        if (!obj_end) {
            if (!is_last) {
                *consumed_out = (size_t)(obj_start - buf);
                return;
            }
            break;
        }

        size_t olen = (size_t)(obj_end - obj_start);
        strview_t started = sv_from_parts("", 0), method = sv_from_parts("", 0);
        strview_t url = sv_from_parts("", 0), status = sv_from_parts("0", 1);
        strview_t time_ms = sv_from_parts("0", 1);
        col_type_t dt;

        extract_har_field(obj_start, olen, "startedDateTime", &started, &dt);
        extract_har_field(obj_start, olen, "method", &method, &dt);
        extract_har_field(obj_start, olen, "url", &url, &dt);
        extract_har_field(obj_start, olen, "status", &status, &dt);
        extract_har_field(obj_start, olen, "time", &time_ms, &dt);

        strbuf_append_cstr(sql, "INSERT INTO \"");
        strbuf_append_cstr(sql, g_ing.table);
        strbuf_append_cstr(sql, "\" VALUES (");
        append_sql_literal(sql, started, COL_TEXT);    strbuf_append_cstr(sql, ", ");
        append_sql_literal(sql, method, COL_TEXT);     strbuf_append_cstr(sql, ", ");
        append_sql_literal(sql, url, COL_TEXT);        strbuf_append_cstr(sql, ", ");
        append_sql_literal(sql, status, COL_INTEGER);  strbuf_append_cstr(sql, ", ");
        append_sql_literal(sql, time_ms, COL_REAL);
        strbuf_append_cstr(sql, ");\n");
        g_ing.rows_emitted++;

        last_consumed = obj_end;
        p = obj_end;
    }

    // Keep trailing tail if incomplete entry starts near end of chunk
    if (!is_last && last_consumed == buf && len > 4096) {
        *consumed_out = len - 4096;
    } else {
        *consumed_out = (size_t)(last_consumed - buf);
    }
}

// -------------------------------------------------------------
// Public API
// -------------------------------------------------------------
EMSCRIPTEN_KEEPALIVE
void ingest_reset(const char *table_name, const char *format_hint) {
    if (g_ing.carry_ready && g_ing.carry.data) {
        secure_zero(g_ing.carry.data, g_ing.carry.cap);
        strbuf_free(&g_ing.carry);
    }
    memset(&g_ing, 0, sizeof(g_ing));
    sanitize_sql_ident(table_name, table_name ? strlen(table_name) : 0,
                       g_ing.table, sizeof(g_ing.table), "ingest_table");
    g_ing.fmt = parse_fmt_hint(format_hint);
    g_ing.carry_ready = strbuf_init(&g_ing.carry, 256);
}

EMSCRIPTEN_KEEPALIVE
char* ingest_chunk(const char *chunk, size_t len, bool is_last) {
    if (!g_ing.carry_ready) {
        ingest_reset(NULL, NULL);
    }

    // Combine any leftover partial line from previous chunk with incoming slice
    strbuf_t work;
    if (!strbuf_init(&work, g_ing.carry.len + len + 1)) return NULL;
    if (g_ing.carry.len > 0) {
        strbuf_append(&work, g_ing.carry.data, g_ing.carry.len);
        secure_zero(g_ing.carry.data, g_ing.carry.len);
        g_ing.carry.len = 0;
        g_ing.carry.data[0] = '\0';
    }
    if (chunk && len > 0) {
        strbuf_append(&work, chunk, len);
    }

    if (work.len == 0) {
        strbuf_free(&work);
        char *empty = (char*)malloc(1);
        if (empty) *empty = '\0';
        return empty;
    }

    if (g_ing.fmt == FMT_AUTO) {
        g_ing.fmt = detect_format(work.data, work.len);
    }

    strbuf_t sql;
    if (!strbuf_init(&sql, 1024)) {
        strbuf_free(&work);
        return NULL;
    }

    strbuf_append_cstr(&sql, "BEGIN TRANSACTION;\n");

    if (g_ing.fmt == FMT_HAR) {
        size_t consumed = 0;
        process_har_buffer(&sql, work.data, work.len, is_last, &consumed);
        if (!is_last && consumed < work.len) {
            size_t rem = work.len - consumed;
            if (rem <= INGEST_MAX_CARRY) {
                strbuf_append(&g_ing.carry, work.data + consumed, rem);
            }
        }
    } else {
        const char *cur = work.data;
        const char *end = work.data + work.len;
        while (cur < end) {
            const char *nl = (const char*)memchr(cur, '\n', (size_t)(end - cur));
            if (!nl) {
                if (!is_last) {
                    size_t rem = (size_t)(end - cur);
                    if (rem <= INGEST_MAX_CARRY) {
                        strbuf_append(&g_ing.carry, cur, rem);
                    }
                    break;
                }
                nl = end;
            }
            strview_t line = sv_from_parts(cur, (size_t)(nl - cur));
            if (g_ing.fmt == FMT_CSV) process_csv_line(&sql, line);
            else if (g_ing.fmt == FMT_JSONL) process_jsonl_line(&sql, line);
            else if (g_ing.fmt == FMT_NGINX) process_nginx_line(&sql, line);

            cur = (nl < end) ? (nl + 1) : end;
        }
    }

    strbuf_append_cstr(&sql, "COMMIT;\n");
    secure_zero(work.data, work.len);
    strbuf_free(&work);
    return strbuf_detach(&sql);
}

EMSCRIPTEN_KEEPALIVE
size_t ingest_get_rows_count(void) {
    return g_ing.rows_emitted;
}

EMSCRIPTEN_KEEPALIVE
const char* ingest_get_format(void) {
    switch (g_ing.fmt) {
        case FMT_CSV:   return "csv";
        case FMT_JSONL: return "jsonl";
        case FMT_NGINX: return "nginx";
        case FMT_HAR:   return "har";
        default:        return "unknown";
    }
}
