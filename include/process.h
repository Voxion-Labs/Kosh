/**
 * @file process.h
 * @brief Thread-safe Process Control Block (PCB) table and lifecycle manager.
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

#ifndef PROCESS_H
#define PROCESS_H

#include <stddef.h>
#include <time.h>
#include <stdbool.h>

#define MAX_PROCESS_NAME 32

typedef enum {
    PROCESS_STATE_RUNNING,
    PROCESS_STATE_STOPPED,
    PROCESS_STATE_TERMINATED
} process_state_t;

typedef struct {
    int pid;
    char name[MAX_PROCESS_NAME];
    process_state_t state;
    time_t created_at;
    unsigned int cpu_time; // Simulated execution time
} pcb_t;

/**
 * @brief Resets the global PCB table and PID counter.
 */
void process_init(void);

/**
 * @brief Allocates and starts a new process entry in the PCB table.
 *
 * @param name Process identifier string (truncated to MAX_PROCESS_NAME - 1).
 * @return Assigned monotonic PID (>= 1), or -1 if table is full or invalid.
 */
int process_create(const char *name);

/**
 * @brief Marks an active or paused process as terminated.
 *
 * @param pid Target Process ID.
 * @return true if terminated, false if not found or already terminated.
 */
bool process_kill(int pid);

/**
 * @brief Transitions a running process to the stopped state.
 *
 * @param pid Target Process ID.
 * @return true on success, false otherwise.
 */
bool process_pause(int pid);

/**
 * @brief Restores a stopped process back to the running state.
 *
 * @param pid Target Process ID.
 * @return true on success, false otherwise.
 */
bool process_resume(int pid);

/**
 * @brief Returns a pointer to the internal PCB table and its active entry count.
 *
 * @param count Output pointer receiving the number of PCB entries.
 * @return Pointer to the static PCB array.
 */
pcb_t* process_get_table(size_t *count);

/**
 * @brief Looks up a PCB entry by Process ID.
 *
 * @param pid Target Process ID.
 * @return Pointer to matching pcb_t, or NULL if not found.
 */
pcb_t* process_get_by_pid(int pid);

#endif // PROCESS_H
