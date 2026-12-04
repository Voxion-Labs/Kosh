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

#endif // UTILS_H
