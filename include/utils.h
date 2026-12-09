/**
 * @file utils.h
 * @brief Core string, PID parsing, timestamp, and WASM memory helper utilities.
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

#ifndef UTILS_H
#define UTILS_H

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#else
#ifndef EMSCRIPTEN_KEEPALIVE
#define EMSCRIPTEN_KEEPALIVE
#endif
#endif

/**
 * @brief Dynamic amortized 2x growable byte buffer.
 */
typedef struct {
    char *data;
    size_t len;
    size_t cap;
    bool oom;
} strbuf_t;

/**
 * @brief Zero-copy immutable string slice.
 */
typedef struct {
    const char *ptr;
    size_t len;
} strview_t;

/**
 * @brief Initializes a dynamic string buffer with an initial heap capacity.
 *
 * @param sb          Buffer struct to initialize.
 * @param initial_cap Minimum initial capacity in bytes (clamped to >= 64).
 * @return true on allocation success, false on OOM.
 */
bool strbuf_init(strbuf_t *sb, size_t initial_cap);

/**
 * @brief Ensures capacity for at least `extra` more bytes plus null terminator.
 *
 * @param sb    Target buffer.
 * @param extra Additional payload bytes required.
 * @return true if sufficient capacity is available, false on overflow/OOM.
 */
bool strbuf_ensure(strbuf_t *sb, size_t extra);

/**
 * @brief Appends `len` raw bytes to the buffer, maintaining null termination.
 *
 * @param sb  Target buffer.
 * @param src Source byte pointer.
 * @param len Number of bytes to append.
 * @return true on success, false on OOM.
 */
bool strbuf_append(strbuf_t *sb, const char *src, size_t len);

/**
 * @brief Appends a null-terminated C string to the buffer.
 *
 * @param sb  Target buffer.
 * @param str Null-terminated source string.
 * @return true on success, false on OOM.
 */
bool strbuf_append_cstr(strbuf_t *sb, const char *str);

/**
 * @brief Appends a single character to the buffer.
 *
 * @param sb Target buffer.
 * @param c  Character byte to append.
 * @return true on success, false on OOM.
 */
bool strbuf_append_char(strbuf_t *sb, char c);

/**
 * @brief Appends a repeated character `count` times.
 *
 * @param sb    Target buffer.
 * @param c     Character to repeat.
 * @param count Repetition count.
 * @return true on success, false on OOM.
 */
bool strbuf_append_repeat(strbuf_t *sb, char c, size_t count);

/**
 * @brief Shrinks the buffer to exact length, transfers ownership, and resets `sb`.
 *
 * @param sb Source buffer.
 * @return Heap-allocated null-terminated string (caller frees via free()), or NULL on OOM.
 */
char* strbuf_detach(strbuf_t *sb);

/**
 * @brief Releases internal buffer storage and resets `sb`.
 *
 * @param sb Target buffer.
 */
void strbuf_free(strbuf_t *sb);

/**
 * @brief Creates a zero-copy string slice from a null-terminated C string.
 */
strview_t sv_from_cstr(const char *s);

/**
 * @brief Creates a zero-copy string slice from pointer and length.
 */
strview_t sv_from_parts(const char *ptr, size_t len);

/**
 * @brief Returns a view with leading and trailing ASCII whitespace trimmed.
 */
strview_t sv_trim(strview_t sv);

/**
 * @brief Case-insensitive ASCII equality check against a null-terminated C string.
 */
bool sv_eq_ci(strview_t a, const char *b);

/**
 * @brief Splits the next token from `src` on delimiter `delim` in O(token_len).
 *
 * @param src   In/out remaining slice.
 * @param delim Single delimiter byte.
 * @param out   Receives the extracted slice before `delim`.
 * @return true if a slice was produced, false if `src` was empty.
 */
bool sv_split_next(strview_t *src, char delim, strview_t *out);

/**
 * @brief Securely zeroes memory using volatile access so optimizers cannot elide it.
 *
 * @param ptr Target memory address.
 * @param len Number of bytes to wipe.
 */
void secure_zero(void *ptr, size_t len);

/**
 * @brief Trims leading and trailing ASCII whitespace in-place.
 *
 * @param str Mutable null-terminated string buffer.
 */
void utils_trim_whitespace(char *str);

/**
 * @brief Parses a strictly non-negative integer PID from a string.
 *
 * @param str     Input string.
 * @param success Optional output flag set to true if parsing succeeded.
 * @return Parsed integer PID, or -1 on failure.
 */
int utils_parse_pid(const char *str, bool *success);

/**
 * @brief Formats the current local time into "YYYY-MM-DD HH:MM:SS".
 *
 * @param buffer Output character buffer.
 * @param size   Capacity of buffer in bytes.
 */
void utils_format_time(char *buffer, size_t size);

/**
 * @brief Applies an XOR byte transform across a WASM linear memory buffer.
 *
 * @param data Pointer to byte buffer in WASM memory.
 * @param size Buffer length in bytes.
 * @return Newly allocated transformed buffer (caller must free via free()).
 */
EMSCRIPTEN_KEEPALIVE
uint8_t* process_data(uint8_t *data, int size);

/**
 * @brief Allocates `size` bytes inside WASM linear memory for JS-to-C handoff.
 */
EMSCRIPTEN_KEEPALIVE
void* kosh_alloc(size_t size);

/**
 * @brief Frees a pointer previously allocated via kosh_alloc or C malloc.
 */
EMSCRIPTEN_KEEPALIVE
void kosh_free(void *ptr);

#endif // UTILS_H
