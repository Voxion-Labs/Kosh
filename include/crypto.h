/**
 * @file crypto.h
 * @brief Zero-dependency RFC 4648 Base64 and FIPS 180-4 SHA-256 cryptographic engine.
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

#ifndef CRYPTO_H
#define CRYPTO_H

#include <stddef.h>
#include <stdint.h>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#else
#ifndef EMSCRIPTEN_KEEPALIVE
#define EMSCRIPTEN_KEEPALIVE
#endif
#endif

/**
 * @brief Encodes a null-terminated input string into RFC 4648 Base64.
 *
 * @param input Null-terminated input buffer.
 * @return Newly allocated Base64 string (caller must free via free()).
 */
EMSCRIPTEN_KEEPALIVE
char* base64_encode(const char *input);

/**
 * @brief Decodes a null-terminated RFC 4648 Base64 string.
 *
 * @param input Null-terminated Base64-encoded string.
 * @return Newly allocated decoded string (caller must free via free()).
 */
EMSCRIPTEN_KEEPALIVE
char* base64_decode(const char *input);

/**
 * @brief Computes a 64-character lowercase hexadecimal SHA-256 digest.
 *
 * @param input Null-terminated message buffer.
 * @return Newly allocated hex digest string (caller must free via free()).
 */
EMSCRIPTEN_KEEPALIVE
char* sha256_hash(const char *input);

#endif // CRYPTO_H
