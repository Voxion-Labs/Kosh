/**
 * @file xray.c
 * @brief Pure C11 Binary X-Ray engine implementation (magic, hexdump, strings FSM, entropy map).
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

#define __USE_MINGW_ANSI_STDIO 1
#include "xray.h"
#include "utils.h"

#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    size_t offset;
    const uint8_t *sig;
    size_t sig_len;
    const char *format;
    const char *mime;
} magic_rule_t;

static const uint8_t SIG_WASM[]   = { 0x00, 0x61, 0x73, 0x6D };
static const uint8_t SIG_ELF[]    = { 0x7F, 0x45, 0x4C, 0x46 };
static const uint8_t SIG_PE[]     = { 0x4D, 0x5A };
static const uint8_t SIG_PNG[]    = { 0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A };
static const uint8_t SIG_JPEG[]   = { 0xFF, 0xD8, 0xFF };
static const uint8_t SIG_GIF[]    = { 0x47, 0x49, 0x46, 0x38 };
static const uint8_t SIG_PDF[]    = { 0x25, 0x50, 0x44, 0x46, 0x2D };
static const uint8_t SIG_ZIP[]    = { 0x50, 0x4B, 0x03, 0x04 };
static const uint8_t SIG_GZIP[]   = { 0x1F, 0x8B, 0x08 };
static const uint8_t SIG_SQLITE[] = { 'S','Q','L','i','t','e',' ','f','o','r','m','a','t',' ','3',0x00 };

static const magic_rule_t MAGIC_TABLE[] = {
    { 0, SIG_SQLITE, sizeof(SIG_SQLITE), "SQLite 3 Database",        "application/vnd.sqlite3" },
    { 0, SIG_PNG,    sizeof(SIG_PNG),    "PNG Image",                "image/png" },
    { 0, SIG_WASM,   sizeof(SIG_WASM),   "WebAssembly Binary (WASM)","application/wasm" },
    { 0, SIG_ELF,    sizeof(SIG_ELF),    "ELF Executable / Shared",  "application/x-elf" },
    { 0, SIG_PDF,    sizeof(SIG_PDF),    "PDF Document",             "application/pdf" },
    { 0, SIG_ZIP,    sizeof(SIG_ZIP),    "ZIP / Archive / CRX",      "application/zip" },
    { 0, SIG_GIF,    sizeof(SIG_GIF),    "GIF Image",                "image/gif" },
    { 0, SIG_JPEG,   sizeof(SIG_JPEG),   "JPEG Image",               "image/jpeg" },
    { 0, SIG_GZIP,   sizeof(SIG_GZIP),   "GZIP Compressed Stream",   "application/gzip" },
    { 0, SIG_PE,     sizeof(SIG_PE),     "PE / DOS MZ Executable",   "application/vnd.microsoft.portable-executable" }
};

static bool is_mostly_printable(const uint8_t *buf, size_t len) {
    if (!buf || len == 0) return false;
    size_t sample = len < 256 ? len : 256;
    size_t printable = 0;
    for (size_t i = 0; i < sample; i++) {
        uint8_t b = buf[i];
        if ((b >= 0x20 && b <= 0x7E) || b == '\n' || b == '\r' || b == '\t') {
            printable++;
        }
    }
    return (printable * 10 >= sample * 9);
}

EMSCRIPTEN_KEEPALIVE
char* xray_magic(const uint8_t *buf, size_t len) {
    strbuf_t sb;
    if (!strbuf_init(&sb, 256)) return NULL;

    if (!buf || len == 0) {
        strbuf_append_cstr(&sb, "[X-RAY MAGIC] Empty buffer (0 bytes).\n");
        return strbuf_detach(&sb);
    }

    const size_t rule_count = sizeof(MAGIC_TABLE) / sizeof(MAGIC_TABLE[0]);
    const magic_rule_t *hit = NULL;
    for (size_t i = 0; i < rule_count; i++) {
        const magic_rule_t *r = &MAGIC_TABLE[i];
        if (len >= r->offset + r->sig_len && memcmp(buf + r->offset, r->sig, r->sig_len) == 0) {
            hit = r;
            break;
        }
    }

    // Format leading header bytes (up to 8 bytes)
    char hex_hdr[32] = {0};
    size_t hdr_n = len < 8 ? len : 8;
    size_t pos = 0;
    for (size_t i = 0; i < hdr_n && pos + 4 < sizeof(hex_hdr); i++) {
        int n = snprintf(hex_hdr + pos, sizeof(hex_hdr) - pos, "%s%02X", (i > 0 ? " " : ""), buf[i]);
        if (n > 0) pos += (size_t)n;
    }

    char line[256];
    if (hit) {
        snprintf(line, sizeof(line),
            "[X-RAY MAGIC] Detected : %s\n"
            "  MIME Type  : %s\n"
            "  Header Hex : %s\n"
            "  Slice Size : %lu bytes\n",
            hit->format, hit->mime, hex_hdr, (unsigned long)len);
    } else if (is_mostly_printable(buf, len)) {
        snprintf(line, sizeof(line),
            "[X-RAY MAGIC] Detected : Plain UTF-8 / ASCII Text\n"
            "  MIME Type  : text/plain\n"
            "  Header Hex : %s\n"
            "  Slice Size : %lu bytes\n",
            hex_hdr, (unsigned long)len);
    } else {
        snprintf(line, sizeof(line),
            "[X-RAY MAGIC] Detected : Unknown / Raw Binary Data\n"
            "  MIME Type  : application/octet-stream\n"
            "  Header Hex : %s\n"
            "  Slice Size : %lu bytes\n",
            hex_hdr, (unsigned long)len);
    }

    strbuf_append_cstr(&sb, line);
    return strbuf_detach(&sb);
}

EMSCRIPTEN_KEEPALIVE
char* xray_hexdump(const uint8_t *buf, size_t len, size_t max_bytes) {
    strbuf_t sb;
    if (!strbuf_init(&sb, 512)) return NULL;

    if (!buf || len == 0) {
        strbuf_append_cstr(&sb, "[X-RAY HEXDUMP] Empty buffer (0 bytes).\n");
        return strbuf_detach(&sb);
    }

    if (max_bytes == 0) max_bytes = 512;
    size_t dump_len = (len < max_bytes) ? len : max_bytes;

    char header[96];
    snprintf(header, sizeof(header), "[X-RAY HEXDUMP] Showing %lu of %lu byte(s):\n",
             (unsigned long)dump_len, (unsigned long)len);
    strbuf_append_cstr(&sb, header);

    for (size_t off = 0; off < dump_len; off += 16) {
        char row[128];
        int p = snprintf(row, sizeof(row), "%08lX: ", (unsigned long)off);
        if (p < 0) continue;

        for (size_t i = 0; i < 16; i++) {
            if (i == 8) p += snprintf(row + p, sizeof(row) - (size_t)p, " ");
            if (off + i < dump_len) {
                p += snprintf(row + p, sizeof(row) - (size_t)p, "%02X ", buf[off + i]);
            } else {
                p += snprintf(row + p, sizeof(row) - (size_t)p, "   ");
            }
        }

        p += snprintf(row + p, sizeof(row) - (size_t)p, "| ");
        for (size_t i = 0; i < 16 && off + i < dump_len; i++) {
            uint8_t c = buf[off + i];
            row[p++] = (c >= 0x20 && c <= 0x7E) ? (char)c : '.';
        }
        row[p++] = '\n';
        row[p] = '\0';
        strbuf_append(&sb, row, (size_t)p);
    }

    if (len > dump_len) {
        char tail[96];
        snprintf(tail, sizeof(tail), "... (%lu more bytes omitted)\n", (unsigned long)(len - dump_len));
        strbuf_append_cstr(&sb, tail);
    }

    return strbuf_detach(&sb);
}

typedef enum {
    STR_OUTSIDE = 0,
    STR_INSIDE
} str_fsm_state_t;

EMSCRIPTEN_KEEPALIVE
char* xray_strings(const uint8_t *buf, size_t len, size_t min_len) {
    strbuf_t sb;
    if (!strbuf_init(&sb, 512)) return NULL;

    if (!buf || len == 0) {
        strbuf_append_cstr(&sb, "[X-RAY STRINGS] Empty buffer (0 strings).\n");
        return strbuf_detach(&sb);
    }

    if (min_len == 0) min_len = 4;

    str_fsm_state_t state = STR_OUTSIDE;
    size_t run_start = 0;
    size_t found_count = 0;
    const size_t max_strings = 200;

    strbuf_t body;
    if (!strbuf_init(&body, 256)) {
        strbuf_free(&sb);
        return NULL;
    }

    for (size_t i = 0; i <= len; i++) {
        bool is_print = (i < len) && ((buf[i] >= 0x20 && buf[i] <= 0x7E) || buf[i] == '\t');
        if (state == STR_OUTSIDE) {
            if (is_print) {
                run_start = i;
                state = STR_INSIDE;
            }
        } else {
            if (!is_print) {
                size_t run_len = i - run_start;
                if (run_len >= min_len) {
                    if (found_count < max_strings) {
                        char off_buf[32];
                        int n = snprintf(off_buf, sizeof(off_buf), "0x%06lX: ", (unsigned long)run_start);
                        if (n > 0) strbuf_append(&body, off_buf, (size_t)n);
                        size_t emit_len = run_len > 160 ? 160 : run_len;
                        strbuf_append(&body, (const char*)(buf + run_start), emit_len);
                        if (run_len > 160) strbuf_append_cstr(&body, "...");
                        strbuf_append_char(&body, '\n');
                    }
                    found_count++;
                }
                state = STR_OUTSIDE;
            }
        }
    }

    char hdr[128];
    snprintf(hdr, sizeof(hdr), "[X-RAY STRINGS] Extracted %lu printable sequence(s) (min=%lu):\n",
             (unsigned long)found_count, (unsigned long)min_len);
    strbuf_append_cstr(&sb, hdr);
    strbuf_append(&sb, body.data, body.len);
    if (found_count > max_strings) {
        char note[96];
        snprintf(note, sizeof(note), "... (%lu additional strings omitted)\n",
                 (unsigned long)(found_count - max_strings));
        strbuf_append_cstr(&sb, note);
    }

    strbuf_free(&body);
    return strbuf_detach(&sb);
}

static double block_shannon_entropy(const uint8_t *blk, size_t len) {
    if (!blk || len == 0) return 0.0;
    size_t counts[256] = {0};
    for (size_t i = 0; i < len; i++) {
        counts[blk[i]]++;
    }
    double ent = 0.0;
    double dlen = (double)len;
    const double ln2 = 0.693147180559945309417;
    for (int i = 0; i < 256; i++) {
        if (counts[i] > 0) {
            double p = (double)counts[i] / dlen;
            ent -= p * (log(p) / ln2);
        }
    }
    return ent < 0.0 ? 0.0 : ent;
}

EMSCRIPTEN_KEEPALIVE
char* xray_entropy_map(const uint8_t *buf, size_t len, size_t block_size) {
    strbuf_t sb;
    if (!strbuf_init(&sb, 512)) return NULL;

    if (!buf || len == 0) {
        strbuf_append_cstr(&sb, "[X-RAY ENTROPY] Empty buffer (0.00 bits/byte).\n");
        return strbuf_detach(&sb);
    }

    if (block_size == 0) {
        block_size = (len <= 16 * 64) ? 64 : (len + 15) / 16;
        if (block_size < 1) block_size = 1;
    }

    double overall = block_shannon_entropy(buf, len);
    char hdr[160];
    snprintf(hdr, sizeof(hdr),
             "[X-RAY ENTROPY MAP] Overall: %.2f / 8.00 bits/byte (%lu bytes, block=%lu):\n",
             overall, (unsigned long)len, (unsigned long)block_size);
    strbuf_append_cstr(&sb, hdr);

    size_t block_idx = 0;
    for (size_t off = 0; off < len && block_idx < 32; off += block_size, block_idx++) {
        size_t blen = (len - off < block_size) ? (len - off) : block_size;
        double h = block_shannon_entropy(buf + off, blen);

        int filled = (int)((h / 8.0) * 16.0 + 0.5);
        if (filled > 16) filled = 16;
        if (filled < 0) filled = 0;

        char bar[17];
        for (int i = 0; i < 16; i++) {
            bar[i] = (i < filled) ? '#' : '.';
        }
        bar[16] = '\0';

        const char *tag = (h >= 7.2) ? "PACKED / ENCRYPTED"
                        : (h >= 4.5) ? "CODE / STRUCTURED"
                                     : "LOW / TEXT / PADDING";

        char row[160];
        snprintf(row, sizeof(row), "  0x%06lX..0x%06lX  [%s]  %.2f b/B  %s\n",
                 (unsigned long)off, (unsigned long)(off + blen), bar, h, tag);
        strbuf_append_cstr(&sb, row);
    }

    return strbuf_detach(&sb);
}

EMSCRIPTEN_KEEPALIVE
char* xray_inspect(const uint8_t *buf, size_t len, const char *mode) {
    const char *m = (mode && mode[0]) ? mode : "all";

    if (strcmp(m, "magic") == 0) return xray_magic(buf, len);
    if (strcmp(m, "hexdump") == 0) return xray_hexdump(buf, len, 512);
    if (strcmp(m, "strings") == 0) return xray_strings(buf, len, 4);
    if (strcmp(m, "entropy") == 0 || strcmp(m, "entropy-map") == 0) {
        return xray_entropy_map(buf, len, 0);
    }

    strbuf_t sb;
    if (!strbuf_init(&sb, 1024)) return NULL;

    char *p1 = xray_magic(buf, len);
    char *p2 = xray_entropy_map(buf, len, 0);
    char *p3 = xray_hexdump(buf, len, 256);

    if (p1) { strbuf_append_cstr(&sb, p1); strbuf_append_char(&sb, '\n'); free(p1); }
    if (p2) { strbuf_append_cstr(&sb, p2); strbuf_append_char(&sb, '\n'); free(p2); }
    if (p3) { strbuf_append_cstr(&sb, p3); free(p3); }

    return strbuf_detach(&sb);
}
