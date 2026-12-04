/**
 * @file scheduler.h
 * @brief Background POSIX CPU time scheduler for simulated processes.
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

#ifndef SCHEDULER_H
#define SCHEDULER_H

#include <stdbool.h>

/**
 * @brief Initializes scheduler subsystem state.
 *
 * @return true on success.
 */
bool scheduler_init(void);

/**
 * @brief Spawns the background scheduler worker thread.
 */
void scheduler_start(void);

/**
 * @brief Signals shutdown and joins the scheduler worker thread.
 */
void scheduler_stop(void);

/**
 * @brief Advances CPU time by one tick for all currently running processes.
 */
void scheduler_tick(void);

#endif // SCHEDULER_H
