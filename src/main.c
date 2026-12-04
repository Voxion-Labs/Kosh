/**
 * @file main.c
 * @brief Passive WASM subsystem entrypoint and initialization hook.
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

#include "logger.h"
#include "process.h"
#include "scheduler.h"
#include "shell.h"
#include <stdio.h>
#include <stdlib.h>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#else
#ifndef EMSCRIPTEN_KEEPALIVE
#define EMSCRIPTEN_KEEPALIVE
#endif
#endif

/**
 * Passive WASM subsystem initialization.
 * Initializes process table and shell state without starting any blocking I/O loops.
 */
EMSCRIPTEN_KEEPALIVE
int kosh_init(void) {
    process_init();
    shell_init();
    return 0;
}

/**
 * Passive library entrypoint: non-blocking initialization.
 */
int main(void) {
    kosh_init();
    return 0;
}
