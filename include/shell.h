/**
 * @file shell.h
 * @brief Interactive command-line REPL interface for Kosh.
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

#ifndef SHELL_H
#define SHELL_H

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#else
#ifndef EMSCRIPTEN_KEEPALIVE
#define EMSCRIPTEN_KEEPALIVE
#endif
#endif

#include <stdbool.h>

/**
 * @brief Evaluates a Kosh command line (including multi-stage '|' pipelines)
 *        using pure C11 pointer-to-pointer execution inside WASM or native memory.
 *
 * Supported pipeline commands include: extract, extract-tables, nuke-ads,
 * filter, scan, b64, hash, check, table, wipe, ps, info, ping, echo, help.
 *
 * @param cmd        Null-terminated command string (e.g. "extract script | scan").
 * @param stdin_data Optional null-terminated initial input buffer (may be NULL).
 * @return Newly allocated null-terminated output buffer (caller frees via free()).
 */
EMSCRIPTEN_KEEPALIVE
char* shell_eval(const char *cmd, const char *stdin_data);

/**
 * @brief Initializes shell state and logs startup.
 *
 * @return true on success.
 */
bool shell_init(void);

/**
 * @brief Runs the blocking interactive stdin/stdout command loop.
 */
void shell_run(void);

#endif // SHELL_H
