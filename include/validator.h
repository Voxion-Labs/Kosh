/**
 * @file validator.h
 * @brief Single-pass AST-free JSON syntax validator.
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

#ifndef VALIDATOR_H
#define VALIDATOR_H

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#else
#ifndef EMSCRIPTEN_KEEPALIVE
#define EMSCRIPTEN_KEEPALIVE
#endif
#endif

/**
 * Performs a high-speed, single-pass syntax check on JSON strings.
 * Verifies matched brackets, braces, and quotes without building an AST.
 *
 * @param payload Null-terminated JSON string
 * @return 0 if valid, or the 1-based line number of the first syntax error
 */
EMSCRIPTEN_KEEPALIVE
int validate_json(char *payload);

#endif // VALIDATOR_H
