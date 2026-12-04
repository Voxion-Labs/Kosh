/**
 * @file logger.h
 * @brief Thread-safe asynchronous event logger for native POSIX execution.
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

#ifndef LOGGER_H
#define LOGGER_H

#include <stdbool.h>

typedef enum {
    LOG_LEVEL_INFO,
    LOG_LEVEL_WARN,
    LOG_LEVEL_ERROR
} log_level_t;

/**
 * @brief Initializes the logger and opens the target log file.
 *
 * @param filepath Destination log file path.
 * @return true on success, false otherwise.
 */
bool logger_init(const char *filepath);

/**
 * @brief Flushes and closes the active log file handle.
 */
void logger_close(void);

/**
 * @brief Appends a formatted timestamped log entry in a thread-safe manner.
 *
 * @param level  Severity classification (INFO, WARN, ERROR).
 * @param format printf-style format string.
 */
void logger_log(log_level_t level, const char *format, ...);

/**
 * @brief Prints all recorded log entries from disk to stdout.
 */
void logger_dump_to_console(void);

#endif // LOGGER_H
