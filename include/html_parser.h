/**
 * @file html_parser.h
 * @brief Pure C11 pointer-based HTML tag extractor and RFC 4180 table-to-CSV parser.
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

#ifndef HTML_PARSER_H
#define HTML_PARSER_H

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#else
#ifndef EMSCRIPTEN_KEEPALIVE
#define EMSCRIPTEN_KEEPALIVE
#endif
#endif

#include <stddef.h>

/**
 * Pure C HTML parser using pointer arithmetic.
 * Scans raw_html for target_tag (e.g. <table>, <script>, <div>) and
 * extracts matching tag blocks into a newly allocated buffer.
 *
 * @param raw_html   Null-terminated raw HTML string
 * @param target_tag Target tag name to search for (e.g. "table", "script", "a")
 * @return Newly allocated null-terminated buffer with extracted tags (caller frees via free())
 */
EMSCRIPTEN_KEEPALIVE
char* extract_page_data(char *raw_html, char *target_tag);

/**
 * Pure C table parser using pointer arithmetic.
 * Parses all <table>, <tr>, <th>, <td> elements from raw HTML into
 * RFC 4180 CSV formatted text.
 *
 * @param raw_html Null-terminated raw HTML string
 * @return Newly allocated null-terminated CSV string (caller frees via free())
 */
EMSCRIPTEN_KEEPALIVE
char* extract_tables_csv(char *raw_html);

/**
 * @brief Parses RFC 4180 CSV text using a deterministic finite-state machine
 *        and formats it into a column-aligned ASCII terminal table.
 *
 * @param csv_text Null-terminated RFC 4180 CSV string.
 * @return Newly allocated null-terminated aligned table (caller frees via free()).
 */
EMSCRIPTEN_KEEPALIVE
char* format_csv_table(const char *csv_text);

#endif // HTML_PARSER_H
