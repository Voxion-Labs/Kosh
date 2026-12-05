/**
 * @file ingest.h
 * @brief Bounded-RAM (<= 5MB slice) Stream-to-SQLite normalizer for CSV, JSONL, Nginx, and HAR.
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

#ifndef INGEST_H
#define INGEST_H

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#else
#ifndef EMSCRIPTEN_KEEPALIVE
#define EMSCRIPTEN_KEEPALIVE
#endif
#endif

#include <stdbool.h>
#include <stddef.h>

/**
 * @brief Resets the streaming SQL normalizer state and configures target table/format.
 *
 * @param table_name  Target SQL table name (NULL defaults to "ingest_table").
 * @param format_hint One of "auto", "csv", "jsonl", "nginx", "har" (NULL defaults to "auto").
 */
EMSCRIPTEN_KEEPALIVE
void ingest_reset(const char *table_name, const char *format_hint);

/**
 * @brief Processes a bounded slice (<= 5MB) and emits SQLite DDL/DML statements.
 *        Safely preserves split lines across chunk boundaries in a bounded carry buffer.
 *
 * @param chunk   Pointer to UTF-8 slice bytes in linear memory.
 * @param len     Number of bytes in `chunk`.
 * @param is_last True if this is the final chunk of the file stream.
 * @return Newly allocated SQL script ("BEGIN TRANSACTION; ... COMMIT;") for sqlite3.wasm
 *         (caller must free via free()).
 */
EMSCRIPTEN_KEEPALIVE
char* ingest_chunk(const char *chunk, size_t len, bool is_last);

/**
 * @brief Returns total normalized data rows emitted since the last ingest_reset().
 */
EMSCRIPTEN_KEEPALIVE
size_t ingest_get_rows_count(void);

/**
 * @brief Returns detected format string ("csv", "jsonl", "nginx", "har", or "unknown").
 */
EMSCRIPTEN_KEEPALIVE
const char* ingest_get_format(void);

#endif // INGEST_H
