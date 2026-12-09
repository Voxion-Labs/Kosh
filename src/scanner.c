/**
 * @file scanner.c
 * @brief Zero-trust sliding-window credential & Shannon entropy scanner.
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
#include "scanner.h"
#include "utils.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <stdint.h>
#include <math.h>

// Pure pointer arithmetic character classifications
static inline bool is_alphanumeric(char c) {
    return (c >= '0' && c <= '9') ||
           (c >= 'A' && c <= 'Z') ||
           (c >= 'a' && c <= 'z');
}

static inline bool is_hex_digit(char c) {
    return (c >= '0' && c <= '9') ||
           (c >= 'A' && c <= 'F') ||
           (c >= 'a' && c <= 'f');
}

static inline bool is_token_char(char c) {
    return is_alphanumeric(c) ||
           c == '+' || c == '/' || c == '=' ||
           c == '_' || c == '-' || c == '.';
}

static inline bool is_token_delimiter(char c) {
    return ((unsigned char)c <= 32) ||
           c == '"' || c == '\'' || c == '`' ||
           c == '<' || c == '>' || c == '(' || c == ')' ||
           c == '{' || c == '}' || c == '[' || c == ']' ||
           c == ',' || c == ';' || c == '=' || c == ':' ||
           c == '&' || c == '?' || c == '|' || c == '\\';
}

// -------------------------------------------------------------
// Precomputed Entropy Tables & O(L) Sliding-Window Histogram
// -------------------------------------------------------------
#define SLIDE_WIN_MAX 32
static bool g_tables_ready = false;
static double g_klog2k[SLIDE_WIN_MAX + 1];

typedef enum {
    RULE_NONE = 0,
    RULE_AWS,
    RULE_STRIPE,
    RULE_GITHUB,
    RULE_GITLAB,
    RULE_SLACK,
    RULE_GOOGLE,
    RULE_PRIVKEY
} secret_rule_t;

#define MAX_TRIE_NODES 128
static uint8_t g_trie_next[MAX_TRIE_NODES][128];
static uint8_t g_trie_rule[MAX_TRIE_NODES];
static uint8_t g_trie_count = 0;

static void trie_insert(const char *prefix, secret_rule_t rule) {
    uint8_t cur = 1;
    for (const char *p = prefix; *p; p++) {
        unsigned char c = (unsigned char)*p;
        if (c >= 128) return;
        if (g_trie_next[cur][c] == 0) {
            if (g_trie_count + 1 >= MAX_TRIE_NODES) return;
            g_trie_next[cur][c] = ++g_trie_count;
        }
        cur = g_trie_next[cur][c];
    }
    g_trie_rule[cur] = (uint8_t)rule;
}

static void scanner_init_tables(void) {
    if (g_tables_ready) return;

    const double ln2 = 0.693147180559945309417;
    g_klog2k[0] = 0.0;
    for (size_t k = 1; k <= SLIDE_WIN_MAX; k++) {
        g_klog2k[k] = (double)k * (log((double)k) / ln2);
    }

    memset(g_trie_next, 0, sizeof(g_trie_next));
    memset(g_trie_rule, 0, sizeof(g_trie_rule));
    g_trie_count = 1; // Node 1 is root

    trie_insert("AKIA", RULE_AWS);
    trie_insert("ASIA", RULE_AWS);
    trie_insert("ABIA", RULE_AWS);
    trie_insert("ACCA", RULE_AWS);
    trie_insert("sk_live_", RULE_STRIPE);
    trie_insert("rk_live_", RULE_STRIPE);
    trie_insert("sk_test_", RULE_STRIPE);
    trie_insert("rk_test_", RULE_STRIPE);
    trie_insert("ghp_", RULE_GITHUB);
    trie_insert("gho_", RULE_GITHUB);
    trie_insert("ghu_", RULE_GITHUB);
    trie_insert("ghs_", RULE_GITHUB);
    trie_insert("ghr_", RULE_GITHUB);
    trie_insert("github_pat_", RULE_GITHUB);
    trie_insert("glpat-", RULE_GITLAB);
    trie_insert("xoxb-", RULE_SLACK);
    trie_insert("xoxp-", RULE_SLACK);
    trie_insert("xoxa-", RULE_SLACK);
    trie_insert("AIza", RULE_GOOGLE);
    trie_insert("-----BEGIN ", RULE_PRIVKEY);

    g_tables_ready = true;
}

static secret_rule_t trie_match_prefix(const char *p, size_t remaining) {
    uint8_t cur = 1;
    secret_rule_t matched = RULE_NONE;
    size_t limit = remaining < 16 ? remaining : 16;

    for (size_t i = 0; i < limit; i++) {
        unsigned char c = (unsigned char)p[i];
        if (c >= 128) break;
        uint8_t nxt = g_trie_next[cur][c];
        if (nxt == 0) break;
        cur = nxt;
        if (g_trie_rule[cur] != RULE_NONE) {
            matched = (secret_rule_t)g_trie_rule[cur];
        }
    }
    return matched;
}

// Shannon entropy calculation over [p, p + len)
static double calculate_entropy(const char *str, size_t len) {
    if (!str || len == 0) return 0.0;
    size_t counts[256] = {0};
    const unsigned char *p = (const unsigned char*)str;
    for (size_t i = 0; i < len; i++) {
        counts[p[i]]++;
    }

    double entropy = 0.0;
    double dlen = (double)len;
    const double ln2 = 0.693147180559945309417;

    for (int i = 0; i < 256; i++) {
        if (counts[i] > 0) {
            double prob = (double)counts[i] / dlen;
            entropy -= prob * (log(prob) / ln2);
        }
    }
    return entropy;
}

// Exact O(L) sliding-window maximum Shannon entropy using incremental histogram
static double max_sliding_entropy(const char *str, size_t len, size_t win_size) {
    if (!str || len == 0 || win_size == 0) return 0.0;
    if (win_size > len) win_size = len;
    if (win_size > SLIDE_WIN_MAX) return calculate_entropy(str, len);

    size_t counts[256] = {0};
    const unsigned char *u = (const unsigned char*)str;
    for (size_t i = 0; i < win_size; i++) {
        counts[u[i]]++;
    }

    double sum_klogk = 0.0;
    for (int i = 0; i < 256; i++) {
        if (counts[i] > 0) {
            sum_klogk += g_klog2k[counts[i]];
        }
    }

    const double log2_w = g_klog2k[win_size] / (double)win_size;
    const double inv_w = 1.0 / (double)win_size;
    double max_ent = log2_w - sum_klogk * inv_w;
    if (max_ent < 0.0) max_ent = 0.0;

    for (size_t pos = 1; pos + win_size <= len; pos++) {
        unsigned char out_c = u[pos - 1];
        unsigned char in_c = u[pos + win_size - 1];
        if (out_c != in_c) {
            size_t c_out = counts[out_c];
            sum_klogk -= (g_klog2k[c_out] - g_klog2k[c_out - 1]);
            counts[out_c] = c_out - 1;

            size_t c_in = counts[in_c];
            sum_klogk += (g_klog2k[c_in + 1] - g_klog2k[c_in]);
            counts[in_c] = c_in + 1;

            double ent = log2_w - sum_klogk * inv_w;
            if (ent > max_ent) max_ent = ent;
        }
    }

    return max_ent;
}

// Lookback in preceding text (up to 48 chars) for secret-associated keywords
static bool has_preceding_secret_keyword(const char *text, const char *match_start) {
    if (match_start <= text) return false;
    const char *limit = (match_start - text > 48) ? match_start - 48 : text;

    typedef struct {
        const char *kw;
        size_t len;
    } kw_entry_t;

    static const kw_entry_t keywords[] = {
        {"secret", 6}, {"key", 3}, {"token", 5}, {"password", 8},
        {"passwd", 6}, {"auth", 4}, {"bearer", 6}, {"credential", 10},
        {"private", 7}, {"access_key", 10}, {"api", 3}, {"apikey", 6}
    };
    const size_t kw_count = sizeof(keywords) / sizeof(keywords[0]);

    for (const char *p = limit; p < match_start; p++) {
        char first = *p;
        if (first >= 'A' && first <= 'Z') first += ('a' - 'A');
        size_t rem = (size_t)(match_start - p);

        for (size_t k = 0; k < kw_count; k++) {
            size_t kw_len = keywords[k].len;
            if (rem < kw_len || first != keywords[k].kw[0]) continue;

            bool match = true;
            for (size_t i = 1; i < kw_len; i++) {
                char c = p[i];
                if (c >= 'A' && c <= 'Z') c += ('a' - 'A');
                if (c != keywords[k].kw[i]) {
                    match = false;
                    break;
                }
            }
            if (match) {
                bool left_boundary = (p == text || !is_alphanumeric(*(p - 1)));
                bool right_boundary = (!is_alphanumeric(p[kw_len]));
                if (left_boundary && right_boundary) {
                    return true;
                }
            }
        }
    }
    return false;
}

// Check for sequential character runs (e.g. "abcdefgh", "12345678")
static bool is_sequential_or_repetitive(const char *str, size_t len) {
    if (len < 4) return false;
    size_t transitions = 0;
    size_t repetitions = 0;

    for (size_t i = 1; i < len; i++) {
        if (str[i] == str[i - 1] + 1) transitions++;
        if (str[i] == str[i - 1]) repetitions++;
    }

    if (transitions * 2 >= len || repetitions * 2 >= len) {
        return true;
    }
    return false;
}

// Count character class distribution
static void analyze_classes(const char *str, size_t len, int *out_upper, int *out_lower, int *out_digits, int *out_special) {
    int upper = 0, lower = 0, digits = 0, special = 0;
    for (size_t i = 0; i < len; i++) {
        char c = str[i];
        if (c >= 'A' && c <= 'Z') upper++;
        else if (c >= 'a' && c <= 'z') lower++;
        else if (c >= '0' && c <= '9') digits++;
        else special++;
    }
    *out_upper = upper;
    *out_lower = lower;
    *out_digits = digits;
    *out_special = special;
}

// -------------------------------------------------------------
// Prefix Matchers using Pure Pointer Arithmetic
// -------------------------------------------------------------

// AWS Access Key ID: "AKIA" or "ASIA" followed by 16 uppercase alphanumeric chars
static bool match_aws_key(const char *p, size_t remaining, size_t *out_len, const char **out_subtype) {
    if (remaining < 20) return false;

    bool is_akia = (p[0] == 'A' && p[1] == 'K' && p[2] == 'I' && p[3] == 'A');
    bool is_asia = (p[0] == 'A' && p[1] == 'S' && p[2] == 'I' && p[3] == 'A');
    bool is_abia = (p[0] == 'A' && p[1] == 'B' && p[2] == 'I' && p[3] == 'A');
    bool is_acca = (p[0] == 'A' && p[1] == 'C' && p[2] == 'C' && p[3] == 'A');

    if (!is_akia && !is_asia && !is_abia && !is_acca) return false;

    for (size_t i = 4; i < 20; i++) {
        char c = p[i];
        if (!((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z'))) {
            return false;
        }
    }

    if (remaining > 20 && is_alphanumeric(p[20])) {
        return false;
    }

    *out_len = 20;
    if (is_akia) *out_subtype = "AWS Access Key ID";
    else if (is_asia) *out_subtype = "AWS Temp Access Key ID (STS)";
    else *out_subtype = "AWS Account/Service Key ID";
    return true;
}

// Stripe Key: "sk_live_", "rk_live_", "sk_test_", "rk_test_" followed by 24+ chars
static bool match_stripe_key(const char *p, size_t remaining, size_t *out_len, const char **out_subtype) {
    if (remaining < 32) return false;

    const char *subtype = NULL;
    if (memcmp(p, "sk_live_", 8) == 0) subtype = "Stripe Live Secret Key";
    else if (memcmp(p, "rk_live_", 8) == 0) subtype = "Stripe Live Restricted Key";
    else if (memcmp(p, "sk_test_", 8) == 0) subtype = "Stripe Test Secret Key";
    else if (memcmp(p, "rk_test_", 8) == 0) subtype = "Stripe Test Restricted Key";
    else return false;

    size_t len = 8;
    while (len < remaining && is_alphanumeric(p[len])) {
        len++;
    }

    if (len - 8 < 24) return false;

    *out_len = len;
    *out_subtype = subtype;
    return true;
}

// GitHub Tokens: "ghp_", "gho_", "ghu_", "ghs_", "ghr_", "github_pat_"
static bool match_github_token(const char *p, size_t remaining, size_t *out_len, const char **out_subtype) {
    if (remaining >= 34 && (
        memcmp(p, "ghp_", 4) == 0 ||
        memcmp(p, "gho_", 4) == 0 ||
        memcmp(p, "ghu_", 4) == 0 ||
        memcmp(p, "ghs_", 4) == 0 ||
        memcmp(p, "ghr_", 4) == 0
    )) {
        size_t len = 4;
        while (len < remaining && is_alphanumeric(p[len])) {
            len++;
        }
        if (len >= 34) {
            *out_len = len;
            if (memcmp(p, "ghp_", 4) == 0) *out_subtype = "GitHub Personal Access Token";
            else *out_subtype = "GitHub OAuth/App Access Token";
            return true;
        }
        return false;
    }

    if (remaining >= 80 && memcmp(p, "github_pat_", 11) == 0) {
        size_t len = 11;
        while (len < remaining && (is_alphanumeric(p[len]) || p[len] == '_')) len++;
        if (len >= 80) {
            *out_len = len;
            *out_subtype = "GitHub Fine-Grained Personal Access Token";
            return true;
        }
    }

    return false;
}

// GitLab Token: "glpat-" followed by 20+ chars
static bool match_gitlab_token(const char *p, size_t remaining, size_t *out_len, const char **out_subtype) {
    if (remaining < 26) return false;
    if (memcmp(p, "glpat-", 6) != 0) return false;

    size_t len = 6;
    while (len < remaining && (is_alphanumeric(p[len]) || p[len] == '-' || p[len] == '_')) {
        len++;
    }

    if (len - 6 < 20) return false;

    *out_len = len;
    *out_subtype = "GitLab Personal Access Token";
    return true;
}

// Slack Token: "xoxb-", "xoxp-", "xoxa-"
static bool match_slack_token(const char *p, size_t remaining, size_t *out_len, const char **out_subtype) {
    if (remaining < 24) return false;
    if (memcmp(p, "xoxb-", 5) != 0 && memcmp(p, "xoxp-", 5) != 0 && memcmp(p, "xoxa-", 5) != 0) {
        return false;
    }

    size_t len = 5;
    while (len < remaining && (is_alphanumeric(p[len]) || p[len] == '-')) {
        len++;
    }

    if (len < 24) return false;

    *out_len = len;
    if (memcmp(p, "xoxb-", 5) == 0) *out_subtype = "Slack Bot Token";
    else if (memcmp(p, "xoxp-", 5) == 0) *out_subtype = "Slack User Token";
    else *out_subtype = "Slack API Token";
    return true;
}

// Google / Firebase API Key: "AIza" followed by 35 chars
static bool match_google_key(const char *p, size_t remaining, size_t *out_len, const char **out_subtype) {
    if (remaining < 39) return false;
    if (memcmp(p, "AIza", 4) != 0) return false;

    for (size_t i = 4; i < 39; i++) {
        char c = p[i];
        if (!is_alphanumeric(c) && c != '_' && c != '-') {
            return false;
        }
    }

    if (remaining > 39 && (is_alphanumeric(p[39]) || p[39] == '_' || p[39] == '-')) {
        return false;
    }

    *out_len = 39;
    *out_subtype = "Google / Firebase API Key";
    return true;
}

// Private Key Header Block: "-----BEGIN ... PRIVATE KEY-----"
static bool match_private_key(const char *p, size_t remaining, size_t *out_len, const char **out_subtype) {
    if (remaining < 27) return false;
    if (memcmp(p, "-----BEGIN ", 11) != 0) return false;

    const char *end = p + 11;
    const char *limit = p + (remaining < 64 ? remaining : 64);

    while (end + 16 <= limit) {
        if (memcmp(end, "PRIVATE KEY-----", 16) == 0) {
            *out_len = (size_t)((end + 16) - p);
            *out_subtype = "Cryptographic Private Key Block";
            return true;
        }
        end++;
    }

    return false;
}

// -------------------------------------------------------------
// Core Exported Function: scan_secrets
// -------------------------------------------------------------

EMSCRIPTEN_KEEPALIVE
char* scan_secrets(char *text) {
    scanner_init_tables();

    strbuf_t out;
    if (!strbuf_init(&out, 512)) return NULL;

    if (!text || *text == '\0') {
        strbuf_append_cstr(&out, "[CLEAN] Zero-Trust Scanner: Empty input. 0 vulnerabilities detected.\n");
        return strbuf_detach(&out);
    }

    size_t text_len = strlen(text);
    const char *p = text;
    const char *text_end = text + text_len;

    size_t line_num = 1;
    size_t col_num = 1;
    size_t vuln_count = 0;

    strbuf_t findings;
    if (!strbuf_init(&findings, 512)) {
        strbuf_free(&out);
        return NULL;
    }

    while (p < text_end) {
        char c = *p;

        if (c == '\n') {
            line_num++;
            col_num = 1;
            p++;
            continue;
        }

        size_t remaining = (size_t)(text_end - p);
        bool found = false;
        size_t match_len = 0;
        const char *rule_type = NULL;
        const char *severity = "HIGH";
        const char *action_desc = "Revoke and rotate exposed credential immediately.";
        double match_entropy = 0.0;

        // Ensure boundary preceding token
        bool left_boundary = (p == text || is_token_delimiter(*(p - 1)));

        // 1. Trie-dispatched prefix check
        if (left_boundary) {
            secret_rule_t rule = trie_match_prefix(p, remaining);
            switch (rule) {
                case RULE_AWS:
                    if (match_aws_key(p, remaining, &match_len, &rule_type)) {
                        severity = "CRITICAL";
                        action_desc = "Revoke AWS IAM access key immediately via AWS Console / IAM.";
                        match_entropy = calculate_entropy(p, match_len);
                        found = true;
                    }
                    break;
                case RULE_STRIPE:
                    if (match_stripe_key(p, remaining, &match_len, &rule_type)) {
                        severity = (strstr(rule_type, "Live") != NULL) ? "CRITICAL" : "MEDIUM";
                        action_desc = "Rotate Stripe secret key in Stripe Dashboard API settings.";
                        match_entropy = calculate_entropy(p, match_len);
                        found = true;
                    }
                    break;
                case RULE_GITHUB:
                    if (match_github_token(p, remaining, &match_len, &rule_type)) {
                        severity = "CRITICAL";
                        action_desc = "Revoke GitHub access token immediately in developer settings.";
                        match_entropy = calculate_entropy(p, match_len);
                        found = true;
                    }
                    break;
                case RULE_GITLAB:
                    if (match_gitlab_token(p, remaining, &match_len, &rule_type)) {
                        severity = "CRITICAL";
                        action_desc = "Revoke GitLab personal access token immediately.";
                        match_entropy = calculate_entropy(p, match_len);
                        found = true;
                    }
                    break;
                case RULE_SLACK:
                    if (match_slack_token(p, remaining, &match_len, &rule_type)) {
                        severity = "HIGH";
                        action_desc = "Revoke Slack token in Slack API app settings.";
                        match_entropy = calculate_entropy(p, match_len);
                        found = true;
                    }
                    break;
                case RULE_GOOGLE:
                    if (match_google_key(p, remaining, &match_len, &rule_type)) {
                        severity = "HIGH";
                        action_desc = "Restrict or revoke Google Cloud API key in GCP Console.";
                        match_entropy = calculate_entropy(p, match_len);
                        found = true;
                    }
                    break;
                case RULE_PRIVKEY:
                    if (match_private_key(p, remaining, &match_len, &rule_type)) {
                        severity = "CRITICAL";
                        action_desc = "Private key exposed. Regenerate keypair and replace certificate.";
                        match_entropy = calculate_entropy(p, match_len);
                        found = true;
                    }
                    break;
                case RULE_NONE:
                default:
                    break;
            }
        }

        // 2. Sliding window check: Generic high-entropy strings & candidate tokens
        if (!found && left_boundary) {
            const char *token_start = p;
            const char *token_cur = token_start;

            while (token_cur < text_end && is_token_char(*token_cur)) {
                token_cur++;
            }

            size_t token_len = (size_t)(token_cur - token_start);

            if (token_len >= 16 && token_len <= 128) {
                bool has_keyword = has_preceding_secret_keyword(text, token_start);

                int upper = 0, lower = 0, digits = 0, special = 0;
                analyze_classes(token_start, token_len, &upper, &lower, &digits, &special);

                int classes_present = (upper > 0) + (lower > 0) + (digits > 0) + (special > 0);
                bool not_repetitive = !is_sequential_or_repetitive(token_start, token_len);

                if (not_repetitive) {
                    size_t win_size = (token_len < SLIDE_WIN_MAX) ? token_len : SLIDE_WIN_MAX;
                    double max_win_entropy = max_sliding_entropy(token_start, token_len, win_size);

                    // Pure hex token check (e.g., MD5 / SHA256 / API token)
                    bool is_hex = (upper + lower + digits == (int)token_len) && (special == 0);
                    if (is_hex) {
                        for (size_t i = 0; i < token_len; i++) {
                            if (!is_hex_digit(token_start[i])) {
                                is_hex = false;
                                break;
                            }
                        }
                    }

                    if (has_keyword) {
                        if (is_hex && token_len >= 24 && max_win_entropy >= 3.2) {
                            match_len = token_len;
                            rule_type = "High-Entropy Hex Secret (Keyword Associated)";
                            severity = "HIGH";
                            action_desc = "Potential cryptographic secret or API token in configuration.";
                            match_entropy = max_win_entropy;
                            found = true;
                        } else if (classes_present >= 2 && max_win_entropy >= 3.6) {
                            match_len = token_len;
                            rule_type = "High-Entropy Secret / Token (Keyword Associated)";
                            severity = "HIGH";
                            action_desc = "Verify if token is an active credential or secret key.";
                            match_entropy = max_win_entropy;
                            found = true;
                        }
                    } else {
                        if (token_len >= 24 && classes_present >= 3 && max_win_entropy >= 4.2) {
                            match_len = token_len;
                            rule_type = "Generic High-Entropy Secret (High Randomness)";
                            severity = "MEDIUM";
                            action_desc = "High-entropy token detected. Review for exposed credentials.";
                            match_entropy = max_win_entropy;
                            found = true;
                        }
                    }
                }
            }
        }

        // If a vulnerability was identified at current pointer
        if (found && match_len > 0) {
            vuln_count++;

            char entry[512];
            char preview[72];

            // Safely truncate match preview if exceptionally long
            if (match_len > 48) {
                memcpy(preview, p, 24);
                preview[24] = '\0';
                strcat(preview, "...[REDACTED]...");
                strncat(preview, p + match_len - 12, 12);
            } else {
                memcpy(preview, p, match_len);
                preview[match_len] = '\0';
            }

            snprintf(entry, sizeof(entry),
                "[VULN #%lu] %s - %s\n"
                "  Location: Line %lu, Column %lu\n"
                "  Entropy:  %.2f bits/char\n"
                "  Match:    %s\n"
                "  Action:   %s\n\n",
                (unsigned long)vuln_count, severity, rule_type,
                (unsigned long)line_num, (unsigned long)col_num,
                match_entropy,
                preview,
                action_desc
            );

            strbuf_append_cstr(&findings, entry);

            p += match_len;
            col_num += match_len;
            continue;
        }

        p++;
        col_num++;
    }

    if (vuln_count > 0) {
        char header[256];
        snprintf(header, sizeof(header),
            "[!] ZERO-TRUST SCANNER: %lu VULNERABILITY(IES) DETECTED\n"
            "================================================================================\n",
            (unsigned long)vuln_count
        );
        strbuf_append_cstr(&out, header);
        strbuf_append(&out, findings.data, findings.len);

        char footer[128];
        snprintf(footer, sizeof(footer),
            "================================================================================\n"
            "Summary: %lu security vulnerability(ies) identified in text.\n",
            (unsigned long)vuln_count
        );
        strbuf_append_cstr(&out, footer);
    } else {
        strbuf_append_cstr(&out,
            "[CLEAN] Zero-Trust Scanner: 0 vulnerabilities detected.\n"
            "No known secret prefixes or high-entropy tokens found.\n"
        );
    }

    strbuf_free(&findings);
    return strbuf_detach(&out);
}

static void append_deep_section_result(strbuf_t *report, const char *sec_name, const char *sec_body, size_t sec_len, size_t *total_vulns) {
    char *copy = (char*)malloc(sec_len + 1);
    if (!copy) return;
    if (sec_len > 0) memcpy(copy, sec_body, sec_len);
    copy[sec_len] = '\0';

    char *sec_report = scan_secrets(copy);
    secure_zero(copy, sec_len);
    free(copy);
    if (!sec_report) return;

    const char *vuln_hdr = strstr(sec_report, "[!] ZERO-TRUST SCANNER: ");
    if (vuln_hdr) {
        unsigned long sec_vulns = 0;
        if (sscanf(vuln_hdr, "[!] ZERO-TRUST SCANNER: %lu", &sec_vulns) == 1) {
            *total_vulns += (size_t)sec_vulns;
        }
        char banner[192];
        snprintf(banner, sizeof(banner), "\n[SURFACE: %.120s] (%lu bytes) — %lu finding(s)\n",
                 sec_name, (unsigned long)sec_len, sec_vulns);
        strbuf_append_cstr(report, banner);
        strbuf_append_cstr(report, sec_report);
    } else {
        char banner[192];
        snprintf(banner, sizeof(banner), "[SURFACE: %.120s] (%lu bytes) — CLEAN\n",
                 sec_name, (unsigned long)sec_len);
        strbuf_append_cstr(report, banner);
    }

    secure_zero(sec_report, strlen(sec_report));
    free(sec_report);
}

EMSCRIPTEN_KEEPALIVE
char* scan_deep_bundle(const char *bundle) {
    if (!bundle || bundle[0] == '\0') {
        char *res = (char*)malloc(96);
        if (res) snprintf(res, 96, "[CLEAN] Zero-Trust Deep Audit: Empty bundle. 0 vulnerabilities detected.\n");
        return res;
    }

    const char *tag_prefix = "<<<KOSH_SECTION:";
    const size_t prefix_len = strlen(tag_prefix);
    const char *tag_suffix = ">>>";
    const size_t suffix_len = strlen(tag_suffix);

    strbuf_t body;
    if (!strbuf_init(&body, 1024)) return NULL;

    size_t sections_scanned = 0;
    size_t total_bytes = 0;
    size_t total_vulns = 0;

    const char *first_marker = strstr(bundle, tag_prefix);
    if (!first_marker) {
        size_t len = strlen(bundle);
        sections_scanned = 1;
        total_bytes = len;
        append_deep_section_result(&body, "RAW", bundle, len, &total_vulns);
    } else {
        const char *cur = first_marker;
        while (cur && strncmp(cur, tag_prefix, prefix_len) == 0) {
            const char *name_start = cur + prefix_len;
            const char *name_end = strstr(name_start, tag_suffix);
            if (!name_end) break;

            char sec_name[128];
            size_t name_len = (size_t)(name_end - name_start);
            if (name_len >= sizeof(sec_name)) name_len = sizeof(sec_name) - 1;
            memcpy(sec_name, name_start, name_len);
            sec_name[name_len] = '\0';

            const char *sec_start = name_end + suffix_len;
            if (*sec_start == '\r') sec_start++;
            if (*sec_start == '\n') sec_start++;

            const char *next_marker = strstr(sec_start, tag_prefix);
            const char *sec_end = next_marker ? next_marker : (sec_start + strlen(sec_start));
            size_t sec_len = (size_t)(sec_end - sec_start);

            sections_scanned++;
            total_bytes += sec_len;
            append_deep_section_result(&body, sec_name, sec_start, sec_len, &total_vulns);

            cur = next_marker;
        }
    }

    strbuf_t out;
    if (!strbuf_init(&out, body.len + 256)) {
        strbuf_free(&body);
        return NULL;
    }

    char header[256];
    if (total_vulns > 0) {
        snprintf(header, sizeof(header),
            "[!] ZERO-TRUST SCANNER (DEEP AUDIT): %lu VULNERABILITY(IES) ACROSS %lu SURFACE(S) (%lu bytes)\n"
            "================================================================================\n",
            (unsigned long)total_vulns, (unsigned long)sections_scanned, (unsigned long)total_bytes);
    } else {
        snprintf(header, sizeof(header),
            "[CLEAN] Zero-Trust Scanner (DEEP AUDIT): 0 vulnerabilities across %lu surface(s) (%lu bytes)\n"
            "================================================================================\n",
            (unsigned long)sections_scanned, (unsigned long)total_bytes);
    }
    strbuf_append_cstr(&out, header);
    strbuf_append(&out, body.data, body.len);
    strbuf_free(&body);

    return strbuf_detach(&out);
}
