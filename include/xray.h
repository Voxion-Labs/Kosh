/**
 * @file xray.h
 * @brief Pure C11 Binary X-Ray inspector: magic signatures, hexdump, strings FSM, and entropy profiling.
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

#ifndef XRAY_H
#define XRAY_H

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#else
#ifndef EMSCRIPTEN_KEEPALIVE
#define EMSCRIPTEN_KEEPALIVE
#endif
#endif

#include <stddef.h>
#include <stdint.h>

/**
 * @brief Identifies file format via magic-byte prefix lookup table.
 *
 * @param buf Pointer to raw binary bytes.
 * @param len Length of byte buffer.
 * @return Newly allocated report string (caller frees via free()).
 */
EMSCRIPTEN_KEEPALIVE
char* xray_magic(const uint8_t *buf, size_t len);

/**
 * @brief Formats a 16-byte aligned hexadecimal + ASCII inspection dump.
 *
 * @param buf       Pointer to raw binary bytes.
 * @param len       Length of byte buffer.
 * @param max_bytes Maximum bytes to dump (0 defaults to 512 bytes).
 * @return Newly allocated hexdump string (caller frees via free()).
 */
EMSCRIPTEN_KEEPALIVE
char* xray_hexdump(const uint8_t *buf, size_t len, size_t max_bytes);

/**
 * @brief Extracts printable ASCII sequences using a finite-state machine.
 *
 * @param buf     Pointer to raw binary bytes.
 * @param len     Length of byte buffer.
 * @param min_len Minimum printable run length (0 defaults to 4).
 * @return Newly allocated newline-delimited strings report (caller frees via free()).
 */
EMSCRIPTEN_KEEPALIVE
char* xray_strings(const uint8_t *buf, size_t len, size_t min_len);

/**
 * @brief Profiles block-wise Shannon byte entropy across a binary buffer.
 *
 * @param buf        Pointer to raw binary bytes.
 * @param len        Length of byte buffer.
 * @param block_size Block granularity in bytes (0 auto-scales up to 16 blocks).
 * @return Newly allocated entropy map report (caller frees via free()).
 */
EMSCRIPTEN_KEEPALIVE
char* xray_entropy_map(const uint8_t *buf, size_t len, size_t block_size);

/**
 * @brief Unified Binary X-Ray dispatcher for WASM linear memory buffers.
 *
 * @param buf  Pointer to raw binary bytes.
 * @param len  Length of byte buffer.
 * @param mode One of "magic", "hexdump", "strings", "entropy", or "all".
 * @return Newly allocated report string (caller frees via free()).
 */
EMSCRIPTEN_KEEPALIVE
char* xray_inspect(const uint8_t *buf, size_t len, const char *mode);

#endif // XRAY_H
