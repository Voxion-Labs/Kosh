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

#include <stdbool.h>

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
