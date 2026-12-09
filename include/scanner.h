/**
 * @file scanner.h
 * @brief Zero-trust client-side credential & Shannon entropy scanner.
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

#ifndef SCANNER_H
#define SCANNER_H

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#else
#ifndef EMSCRIPTEN_KEEPALIVE
#define EMSCRIPTEN_KEEPALIVE
#endif
#endif

#include <stddef.h>

/**
 * Scans input text using a sliding window and pure C11 pointer arithmetic
 * for exposed secrets, common credential prefixes (e.g., 'AKIA', 'sk_live_'),
 * and high-entropy cryptographic strings.
 *
 * Strict Rule: Pure C pointer arithmetic only. No external regex libraries.
 *
 * @param text Null-terminated input text to analyze
 * @return Newly allocated null-terminated vulnerability report string.
 *         Caller is responsible for freeing the buffer via free().
 */
EMSCRIPTEN_KEEPALIVE
char* scan_secrets(char *text);

/**
 * Performs a multi-surface deep audit over a structured bundle containing
 * `<<<KOSH_SECTION:NAME>>>` markers (DOM, HYDRATION, STORAGE, SCRIPT:<url>).
 * Invokes the pure C11 secret & entropy scanner across each surface and
 * aggregates per-surface vulnerability findings.
 *
 * @param bundle Null-terminated deep-audit payload (may be plain text or sectioned).
 * @return Newly allocated null-terminated deep-audit report (caller frees via free()).
 */
EMSCRIPTEN_KEEPALIVE
char* scan_deep_bundle(const char *bundle);

#endif /* SCANNER_H */
