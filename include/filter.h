/**
 * @file filter.h
 * @brief Newline-isolated pointer-based log filtering engine.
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

#ifndef FILTER_H
#define FILTER_H

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#else
#ifndef EMSCRIPTEN_KEEPALIVE
#define EMSCRIPTEN_KEEPALIVE
#endif
#endif

/**
 * @brief Filters lines containing a target substring across newline boundaries.
 *
 * @param input   Null-terminated input log buffer.
 * @param keyword Null-terminated substring to match within each line.
 * @return Newly allocated buffer of matching lines (caller must free via free()).
 */
EMSCRIPTEN_KEEPALIVE
char* filter_logs(const char *input, const char *keyword);

#endif // FILTER_H
