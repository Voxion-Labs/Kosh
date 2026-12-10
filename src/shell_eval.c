/**
 * @file shell_eval.c
 * @brief Pure C11 quote-aware Unix pipeline parser and command evaluator for Kosh.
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

#include "shell.h"
#include "crypto.h"
#include "filter.h"
#include "html_parser.h"
#include "ingest.h"
#include "scanner.h"
#include "stream.h"
#include "utils.h"
#include "validator.h"
#include "xray.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_PIPE_STAGES 16

typedef enum {
    TOK_OUTSIDE = 0,
    TOK_SINGLE_QUOTE,
    TOK_DOUBLE_QUOTE
} tok_quote_state_t;

typedef struct {
    char *cmd;
    char *arg;
} pipe_stage_t;

static char* dup_cstr(const char *s) {
    if (!s) s = "";
    size_t len = strlen(s);
    char *out = (char*)malloc(len + 1);
    if (out) memcpy(out, s, len + 1);
    return out;
}

static char* unquote_trim_arg(const char *raw, size_t len) {
    strview_t v = sv_trim(sv_from_parts(raw, len));
    if (v.len >= 2) {
        char q = v.ptr[0];
        if ((q == '"' || q == '\'') && v.ptr[v.len - 1] == q) {
            v.ptr++;
            v.len -= 2;
        }
    }
    char *out = (char*)malloc(v.len + 1);
    if (out) {
        if (v.len > 0) memcpy(out, v.ptr, v.len);
        out[v.len] = '\0';
    }
    return out;
}

/**
 * @brief Parses a single pipeline segment into lowercase command + trimmed argument.
 */
static bool parse_single_stage(const char *seg, size_t len, pipe_stage_t *out) {
    strview_t v = sv_trim(sv_from_parts(seg, len));
    if (v.len == 0) return false;

    size_t split = 0;
    while (split < v.len && !isspace((unsigned char)v.ptr[split])) {
        split++;
    }

    // Strip optional leading "kosh" command prefix (e.g. "kosh scan --deep")
    if (split == 4 &&
        (v.ptr[0] == 'k' || v.ptr[0] == 'K') &&
        (v.ptr[1] == 'o' || v.ptr[1] == 'O') &&
        (v.ptr[2] == 's' || v.ptr[2] == 'S') &&
        (v.ptr[3] == 'h' || v.ptr[3] == 'H')) {
        strview_t rest = sv_trim(sv_from_parts(v.ptr + 4, v.len - 4));
        if (rest.len == 0) {
            out->cmd = dup_cstr("help");
            out->arg = dup_cstr("");
            if (!out->cmd || !out->arg) {
                free(out->cmd);
                free(out->arg);
                out->cmd = NULL;
                out->arg = NULL;
                return false;
            }
            return true;
        }
        v = rest;
        split = 0;
        while (split < v.len && !isspace((unsigned char)v.ptr[split])) {
            split++;
        }
    }

    out->cmd = (char*)malloc(split + 1);
    if (!out->cmd) return false;
    for (size_t i = 0; i < split; i++) {
        char c = v.ptr[i];
        if (c >= 'A' && c <= 'Z') c = (char)(c + 32);
        out->cmd[i] = c;
    }
    out->cmd[split] = '\0';

    if (split < v.len) {
        out->arg = unquote_trim_arg(v.ptr + split, v.len - split);
    } else {
        out->arg = dup_cstr("");
    }
    if (!out->arg) {
        free(out->cmd);
        out->cmd = NULL;
        return false;
    }
    return true;
}

static void free_stages(pipe_stage_t *stages, size_t count) {
    for (size_t i = 0; i < count; i++) {
        if (stages[i].cmd) {
            secure_zero(stages[i].cmd, strlen(stages[i].cmd));
            free(stages[i].cmd);
        }
        if (stages[i].arg) {
            secure_zero(stages[i].arg, strlen(stages[i].arg));
            free(stages[i].arg);
        }
    }
}

/**
 * @brief Finite-state pipeline splitter respecting single/double quotes and escapes.
 */
static int split_pipeline(const char *cmdline, pipe_stage_t *stages, size_t max_stages) {
    if (!cmdline) return 0;

    tok_quote_state_t qstate = TOK_OUTSIDE;
    bool escaped = false;
    const char *seg_start = cmdline;
    const char *p = cmdline;
    size_t count = 0;

    while (*p) {
        char c = *p;
        if (escaped) {
            escaped = false;
            p++;
            continue;
        }
        if (c == '\\' && qstate != TOK_SINGLE_QUOTE) {
            escaped = true;
            p++;
            continue;
        }
        if (qstate == TOK_OUTSIDE) {
            if (c == '\'') qstate = TOK_SINGLE_QUOTE;
            else if (c == '"') qstate = TOK_DOUBLE_QUOTE;
            else if (c == '|') {
                if (count >= max_stages) return -1;
                if (!parse_single_stage(seg_start, (size_t)(p - seg_start), &stages[count])) {
                    return -1;
                }
                count++;
                seg_start = p + 1;
            }
        } else if (qstate == TOK_SINGLE_QUOTE) {
            if (c == '\'') qstate = TOK_OUTSIDE;
        } else if (qstate == TOK_DOUBLE_QUOTE) {
            if (c == '"') qstate = TOK_OUTSIDE;
        }
        p++;
    }

    if (count >= max_stages) return -1;
    strview_t tail = sv_trim(sv_from_parts(seg_start, (size_t)(p - seg_start)));
    if (tail.len == 0) {
        return (count == 0) ? 0 : -1;
    }
    if (!parse_single_stage(tail.ptr, tail.len, &stages[count])) {
        return -1;
    }
    count++;
    return (int)count;
}

static char* build_help_text(void) {
    return dup_cstr(
        "Kosh Commands (all commands work with or without leading 'kosh'):\n"
        "\n"
        "Security & Inspection:\n"
        "  kosh scan [text]          Scan input or active page DOM for exposed secrets\n"
        "  kosh scan --deep          Audit DOM, hydration JSON, storage, and same-origin scripts\n"
        "  kosh xray [mode]          Inspect binary/file (mode: all | magic | hexdump | strings | entropy)\n"
        "  kosh magic [text]         Identify file format via magic-byte table\n"
        "  kosh hexdump [text]       16-byte aligned hexadecimal + ASCII dump\n"
        "  kosh strings [text]       Extract printable ASCII sequences via FSM\n"
        "  kosh entropy-map [text]   Block-wise Shannon byte entropy profile\n"
        "\n"
        "Parsing, Filtering & Crypto:\n"
        "  kosh extract <tag>        Extract <tag> blocks from HTML/stdin\n"
        "  kosh extract-tables       Extract all <table> blocks into RFC 4180 CSV\n"
        "  kosh nuke-ads             Extract ad/tracking <script> blocks\n"
        "  kosh filter <keyword>     BMH O(N) newline-isolated log/line filter\n"
        "  kosh table [csv]          Format CSV as aligned ASCII table\n"
        "  kosh b64 [-e|-d] [text]   RFC 4648 Base64 encode or decode\n"
        "  kosh hash [text]          FIPS 180-4 SHA-256 hex digest\n"
        "  kosh check [json]         Single-pass JSON syntax validator\n"
        "\n"
        "Streaming, SQL & Pipeline:\n"
        "  kosh ingest [fmt]         Normalize CSV/JSONL/Nginx/HAR to SQLite DDL/DML\n"
        "  kosh wipe | kosh zeroize  Scrub stream metrics and scratch buffers\n"
        "  kosh ps                   Display runtime process/engine table\n"
        "  kosh info                 Display architecture and stream counters\n"
        "  kosh ping                 Return 'pong'\n"
        "  kosh echo [text]          Echo arguments or stdin\n"
        "  kosh help                 Show this command reference\n"
        "\n"
        "Pipelines:\n"
        "  kosh extract script | kosh scan\n"
        "  kosh b64 -e hello | kosh hash\n"
    );
}

static char* eval_stage(const pipe_stage_t *st, const char *input) {
    const char *cmd = st->cmd;
    const char *arg = st->arg ? st->arg : "";
    const char *in = input ? input : "";

    if (strcmp(cmd, "help") == 0) {
        return build_help_text();
    }
    if (strcmp(cmd, "ping") == 0) {
        return dup_cstr("pong\n");
    }
    if (strcmp(cmd, "echo") == 0) {
        const char *src = (arg[0] != '\0') ? arg : in;
        strbuf_t sb;
        if (!strbuf_init(&sb, strlen(src) + 4)) return NULL;
        strbuf_append_cstr(&sb, src);
        strbuf_append_char(&sb, '\n');
        return strbuf_detach(&sb);
    }
    if (strcmp(cmd, "ps") == 0) {
        return dup_cstr(
            "PID   NAME            STATE       CPU%   MEM\n"
            "1     init            RUNNING     0.2    <=5M\n"
            "2     kosh_wasm       RUNNING     1.1    <=5M\n"
            "3     stream_chunker  IDLE        0.0    0M\n"
        );
    }
    if (strcmp(cmd, "info") == 0) {
        char buf[384];
        snprintf(buf, sizeof(buf),
            "Kosh v1.0 [Pure C11 / WASM Core]\n"
            "Architecture : C11 DSA Engines + Dumb-Pipe JS\n"
            "Stream Stats : %lu bytes | %lu chunk(s) | Checksum: 0x%08X\n",
            (unsigned long)stream_get_total_bytes(),
            (unsigned long)stream_get_chunks_count(),
            (unsigned int)stream_get_checksum()
        );
        return dup_cstr(buf);
    }
    if (strcmp(cmd, "wipe") == 0 || strcmp(cmd, "zeroize") == 0) {
        stream_reset();
        ingest_reset(NULL, NULL);
        return dup_cstr("[WIPED] Forensic zeroize complete: WASM stream state and scratch buffers zeroed.\n");
    }
    if (strcmp(cmd, "extract") == 0) {
        char *tag_copy = dup_cstr(arg[0] ? arg : "table");
        char *html_copy = dup_cstr(in);
        if (!tag_copy || !html_copy) {
            free(tag_copy);
            free(html_copy);
            return NULL;
        }
        char *res = extract_page_data(html_copy, tag_copy);
        free(tag_copy);
        free(html_copy);
        return res;
    }
    if (strcmp(cmd, "extract-tables") == 0) {
        char *html_copy = dup_cstr(in);
        if (!html_copy) return NULL;
        char *res = extract_tables_csv(html_copy);
        free(html_copy);
        return res;
    }
    if (strcmp(cmd, "nuke-ads") == 0) {
        char *html_copy = dup_cstr(in);
        if (!html_copy) return NULL;
        char *res = extract_page_data(html_copy, "script");
        free(html_copy);
        return res;
    }
    if (strcmp(cmd, "filter") == 0) {
        if (arg[0] == '\0') {
            return dup_cstr("Usage: filter <keyword>\n");
        }
        return filter_logs(in, arg);
    }
    if (strcmp(cmd, "scan") == 0) {
        if (strncmp(arg, "--deep", 6) == 0 && (arg[6] == '\0' || isspace((unsigned char)arg[6]))) {
            const char *tail = arg + 6;
            while (*tail && isspace((unsigned char)*tail)) tail++;
            const char *payload = (in[0] != '\0') ? in : tail;
            return scan_deep_bundle(payload);
        }
        const char *target = (arg[0] != '\0') ? arg : in;
        char *copy = dup_cstr(target);
        if (!copy) return NULL;
        char *res = scan_secrets(copy);
        secure_zero(copy, strlen(copy));
        free(copy);
        return res;
    }
    if (strcmp(cmd, "b64") == 0) {
        bool decode = false;
        const char *payload = arg;

        if (strncmp(arg, "-d", 2) == 0 && (arg[2] == '\0' || isspace((unsigned char)arg[2]))) {
            decode = true;
            payload = arg + 2;
        } else if (strncmp(arg, "decode", 6) == 0 && (arg[6] == '\0' || isspace((unsigned char)arg[6]))) {
            decode = true;
            payload = arg + 6;
        } else if (strncmp(arg, "-e", 2) == 0 && (arg[2] == '\0' || isspace((unsigned char)arg[2]))) {
            payload = arg + 2;
        } else if (strncmp(arg, "encode", 6) == 0 && (arg[6] == '\0' || isspace((unsigned char)arg[6]))) {
            payload = arg + 6;
        }

        strview_t trimmed = sv_trim(sv_from_cstr(payload));
        if (trimmed.len == 0) {
            trimmed = sv_trim(sv_from_cstr(in));
        }
        if (trimmed.len == 0) {
            return dup_cstr("Usage: b64 [-e|-d] <text>\n");
        }
        char *tmp = (char*)malloc(trimmed.len + 1);
        if (!tmp) return NULL;
        memcpy(tmp, trimmed.ptr, trimmed.len);
        tmp[trimmed.len] = '\0';

        char *res = decode ? base64_decode(tmp) : base64_encode(tmp);
        secure_zero(tmp, trimmed.len);
        free(tmp);
        return res;
    }
    if (strcmp(cmd, "hash") == 0) {
        const char *target = (arg[0] != '\0') ? arg : in;
        if (target[0] == '\0') {
            return dup_cstr("Usage: hash <text>\n");
        }
        return sha256_hash(target);
    }
    if (strcmp(cmd, "check") == 0) {
        const char *target = (arg[0] != '\0') ? arg : in;
        if (target[0] == '\0') {
            return dup_cstr("Usage: check <json_payload>\n");
        }
        char *copy = dup_cstr(target);
        if (!copy) return NULL;
        int err_line = validate_json(copy);
        free(copy);
        if (err_line == 0) {
            return dup_cstr("VALID: JSON syntax is valid (0 errors).\n");
        }
        char msg[128];
        snprintf(msg, sizeof(msg), "SYNTAX ERROR: Bracket/brace/quote mismatch at line %d.\n", err_line);
        return dup_cstr(msg);
    }
    if (strcmp(cmd, "table") == 0) {
        const char *target = (arg[0] != '\0') ? arg : in;
        return format_csv_table(target);
    }
    if (strcmp(cmd, "ingest") == 0 || strcmp(cmd, "stream-sql") == 0) {
        if (in[0] == '\0') {
            return dup_cstr("Usage: <data> | ingest [auto|csv|jsonl|nginx|har] (or stream-sql file picker in UI)\n");
        }
        ingest_reset("ingest_table", arg[0] ? arg : "auto");
        return ingest_chunk(in, strlen(in), true);
    }
    if (strcmp(cmd, "magic") == 0 || strcmp(cmd, "hexdump") == 0 ||
        strcmp(cmd, "strings") == 0 || strcmp(cmd, "entropy-map") == 0 ||
        strcmp(cmd, "xray") == 0) {
        const char *target = (arg[0] != '\0') ? arg : in;
        const char *mode = (strcmp(cmd, "xray") == 0) ? "all" : cmd;
        return xray_inspect((const uint8_t*)target, strlen(target), mode);
    }

    char err[192];
    snprintf(err, sizeof(err), "kosh: command not found: %.96s. Type 'help' for manual.\n", cmd);
    return dup_cstr(err);
}

EMSCRIPTEN_KEEPALIVE
char* shell_eval(const char *cmd, const char *stdin_data) {
    if (!cmd) return dup_cstr("");

    strview_t trimmed = sv_trim(sv_from_cstr(cmd));
    if (trimmed.len == 0) return dup_cstr("");

    pipe_stage_t stages[MAX_PIPE_STAGES];
    memset(stages, 0, sizeof(stages));

    int stage_count = split_pipeline(cmd, stages, MAX_PIPE_STAGES);
    if (stage_count <= 0) {
        free_stages(stages, MAX_PIPE_STAGES);
        return dup_cstr("kosh: syntax error near unexpected pipe '|'\n");
    }

    char *cur_buf = NULL;
    for (int i = 0; i < stage_count; i++) {
        const char *stage_in = (i == 0) ? (stdin_data ? stdin_data : "") : (cur_buf ? cur_buf : "");
        char *next_buf = eval_stage(&stages[i], stage_in);

        if (cur_buf) {
            secure_zero(cur_buf, strlen(cur_buf));
            free(cur_buf);
        }
        cur_buf = next_buf;
        if (!cur_buf) {
            free_stages(stages, (size_t)stage_count);
            return dup_cstr("kosh: out of memory during pipeline execution\n");
        }
    }

    free_stages(stages, (size_t)stage_count);
    return cur_buf ? cur_buf : dup_cstr("");
}
