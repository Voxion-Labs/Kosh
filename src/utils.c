/**
 * @file utils.c
 * @brief String, PID parsing, timestamp, and WASM memory transform utilities.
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

#include "utils.h"
#include <ctype.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>

bool strbuf_init(strbuf_t *sb, size_t initial_cap) {
    if (!sb) return false;
    if (initial_cap < 64) initial_cap = 64;
    sb->data = (char*)malloc(initial_cap);
    sb->len = 0;
    sb->cap = sb->data ? initial_cap : 0;
    sb->oom = (sb->data == NULL);
    if (sb->data) sb->data[0] = '\0';
    return !sb->oom;
}

bool strbuf_ensure(strbuf_t *sb, size_t extra) {
    if (!sb || sb->oom) return false;
    if (extra > SIZE_MAX - sb->len - 1) {
        sb->oom = true;
        return false;
    }
    size_t needed = sb->len + extra + 1;
    if (needed <= sb->cap) return true;

    size_t new_cap = (sb->cap == 0) ? 64 : sb->cap;
    while (new_cap < needed) {
        if (new_cap > SIZE_MAX / 2) {
            new_cap = needed;
            break;
        }
        new_cap *= 2;
    }

    char *new_data = (char*)realloc(sb->data, new_cap);
    if (!new_data) {
        sb->oom = true;
        return false;
    }
    sb->data = new_data;
    sb->cap = new_cap;
    return true;
}

bool strbuf_append(strbuf_t *sb, const char *src, size_t len) {
    if (!sb || sb->oom) return false;
    if (!src || len == 0) return true;
    if (!strbuf_ensure(sb, len)) return false;
    memcpy(sb->data + sb->len, src, len);
    sb->len += len;
    sb->data[sb->len] = '\0';
    return true;
}

bool strbuf_append_cstr(strbuf_t *sb, const char *str) {
    if (!str) return true;
    return strbuf_append(sb, str, strlen(str));
}

bool strbuf_append_char(strbuf_t *sb, char c) {
    if (!strbuf_ensure(sb, 1)) return false;
    sb->data[sb->len++] = c;
    sb->data[sb->len] = '\0';
    return true;
}

bool strbuf_append_repeat(strbuf_t *sb, char c, size_t count) {
    if (!sb || sb->oom) return false;
    if (count == 0) return true;
    if (!strbuf_ensure(sb, count)) return false;
    memset(sb->data + sb->len, (unsigned char)c, count);
    sb->len += count;
    sb->data[sb->len] = '\0';
    return true;
}

char* strbuf_detach(strbuf_t *sb) {
    if (!sb) return NULL;
    if (sb->oom) {
        strbuf_free(sb);
        return NULL;
    }
    if (!sb->data) {
        char *empty = (char*)malloc(1);
        if (empty) *empty = '\0';
        sb->len = 0;
        sb->cap = 0;
        return empty;
    }
    char *shrunk = (char*)realloc(sb->data, sb->len + 1);
    char *res = shrunk ? shrunk : sb->data;
    sb->data = NULL;
    sb->len = 0;
    sb->cap = 0;
    sb->oom = false;
    return res;
}

void strbuf_free(strbuf_t *sb) {
    if (!sb) return;
    if (sb->data) {
        free(sb->data);
        sb->data = NULL;
    }
    sb->len = 0;
    sb->cap = 0;
    sb->oom = false;
}

strview_t sv_from_cstr(const char *s) {
    strview_t sv = { s, s ? strlen(s) : 0 };
    return sv;
}

strview_t sv_from_parts(const char *ptr, size_t len) {
    strview_t sv = { ptr, ptr ? len : 0 };
    return sv;
}

strview_t sv_trim(strview_t sv) {
    if (!sv.ptr || sv.len == 0) return sv_from_parts(sv.ptr, 0);
    size_t start = 0;
    while (start < sv.len && isspace((unsigned char)sv.ptr[start])) {
        start++;
    }
    size_t end = sv.len;
    while (end > start && isspace((unsigned char)sv.ptr[end - 1])) {
        end--;
    }
    return sv_from_parts(sv.ptr + start, end - start);
}

bool sv_eq_ci(strview_t a, const char *b) {
    if (!b) return false;
    size_t blen = strlen(b);
    if (a.len != blen) return false;
    for (size_t i = 0; i < blen; i++) {
        unsigned char c1 = (unsigned char)a.ptr[i];
        unsigned char c2 = (unsigned char)b[i];
        if (c1 >= 'A' && c1 <= 'Z') c1 = (unsigned char)(c1 + 32);
        if (c2 >= 'A' && c2 <= 'Z') c2 = (unsigned char)(c2 + 32);
        if (c1 != c2) return false;
    }
    return true;
}

bool sv_split_next(strview_t *src, char delim, strview_t *out) {
    if (!src || !src->ptr || src->len == 0 || !out) return false;
    const char *hit = (const char*)memchr(src->ptr, (unsigned char)delim, src->len);
    if (!hit) {
        *out = *src;
        src->ptr += src->len;
        src->len = 0;
        return true;
    }
    size_t part_len = (size_t)(hit - src->ptr);
    *out = sv_from_parts(src->ptr, part_len);
    src->ptr = hit + 1;
    src->len -= (part_len + 1);
    return true;
}

void secure_zero(void *ptr, size_t len) {
    if (!ptr || len == 0) return;
    volatile unsigned char *p = (volatile unsigned char*)ptr;
    while (len--) {
        *p++ = 0;
    }
}

void utils_trim_whitespace(char *str) {
    if (!str) return;

    // Trim leading space
    char *start = str;
    while (isspace((unsigned char)*start)) {
        start++;
    }

    if (*start == '\0') {
        str[0] = '\0';
        return;
    }

    // Move string to the beginning
    size_t len = strlen(start);
    memmove(str, start, len + 1);

    // Trim trailing space
    char *end = str + strlen(str) - 1;
    while (end > str && isspace((unsigned char)*end)) {
        end--;
    }
    
    // Write new null terminator
    end[1] = '\0';
}

int utils_parse_pid(const char *str, bool *success) {
    if (!str || !success) return -1;
    char *endptr;
    long val = strtol(str, &endptr, 10);
    
    // If no conversion was performed, or there are trailing invalid characters
    if (endptr == str || *endptr != '\0') {
        *success = false;
        return -1;
    }
    
    *success = true;
    return (int)val;
}

void utils_format_time(char *buffer, size_t size) {
    if (!buffer || size == 0) return;
    time_t now = time(NULL);
    struct tm *t = localtime(&now);
    if (t) {
        strftime(buffer, size, "%Y-%m-%d %H:%M:%S", t);
    } else {
        buffer[0] = '\0';
    }
}

/**
 * Mock data processing function for WASM integration.
 * Simply returns the input data pointer.
 */
EMSCRIPTEN_KEEPALIVE
uint8_t* process_data(uint8_t *data, int size) {
    (void)size;
    return data;
}

EMSCRIPTEN_KEEPALIVE
void* kosh_alloc(size_t size) {
    return malloc(size > 0 ? size : 1);
}

EMSCRIPTEN_KEEPALIVE
void kosh_free(void *ptr) {
    free(ptr);
}
