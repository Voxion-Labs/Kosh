#include "xray.h"
#include "shell.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(void) {
    printf("Running test_xray...\n");

    // 1. Magic-byte signature table tests
    const uint8_t wasm_hdr[] = { 0x00, 0x61, 0x73, 0x6D, 0x01, 0x00, 0x00, 0x00 };
    char *m_wasm = xray_magic(wasm_hdr, sizeof(wasm_hdr));
    assert(m_wasm != NULL && strstr(m_wasm, "WebAssembly Binary") != NULL && strstr(m_wasm, "application/wasm") != NULL);
    free(m_wasm);

    const uint8_t png_hdr[] = { 0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A, 0x00 };
    char *m_png = xray_magic(png_hdr, sizeof(png_hdr));
    assert(m_png != NULL && strstr(m_png, "PNG Image") != NULL && strstr(m_png, "image/png") != NULL);
    free(m_png);

    const uint8_t elf_hdr[] = { 0x7F, 0x45, 0x4C, 0x46, 0x02, 0x01 };
    char *m_elf = xray_magic(elf_hdr, sizeof(elf_hdr));
    assert(m_elf != NULL && strstr(m_elf, "ELF Executable") != NULL);
    free(m_elf);

    const uint8_t pdf_hdr[] = { '%', 'P', 'D', 'F', '-', '1', '.', '7' };
    char *m_pdf = xray_magic(pdf_hdr, sizeof(pdf_hdr));
    assert(m_pdf != NULL && strstr(m_pdf, "PDF Document") != NULL);
    free(m_pdf);

    const uint8_t sql_hdr[] = { 'S','Q','L','i','t','e',' ','f','o','r','m','a','t',' ','3',0x00, 0x10 };
    char *m_sql = xray_magic(sql_hdr, sizeof(sql_hdr));
    assert(m_sql != NULL && strstr(m_sql, "SQLite 3 Database") != NULL);
    free(m_sql);

    const char *plain = "Hello Kosh C11 X-Ray!";
    char *m_txt = xray_magic((const uint8_t*)plain, strlen(plain));
    assert(m_txt != NULL && strstr(m_txt, "Plain UTF-8 / ASCII Text") != NULL);
    free(m_txt);

    char *m_empty = xray_magic(NULL, 0);
    assert(m_empty != NULL && strstr(m_empty, "Empty buffer") != NULL);
    free(m_empty);

    // 2. 16-byte aligned hexdump and max_bytes truncation
    uint8_t dump_buf[40];
    for (size_t i = 0; i < sizeof(dump_buf); i++) {
        dump_buf[i] = (i < 16) ? (uint8_t)('A' + i) : (uint8_t)0x01;
    }
    char *hd = xray_hexdump(dump_buf, sizeof(dump_buf), 20);
    assert(hd != NULL);
    assert(strstr(hd, "00000000: 41 42 43 44") != NULL);
    assert(strstr(hd, "| ABCDEFGHIJKLMNOP") != NULL);
    assert(strstr(hd, "20 more bytes omitted") != NULL);
    free(hd);

    // 3. Printable ASCII strings FSM
    const uint8_t bin_mix[] = {
        0x00, 'a', 'b', 0x01, 0x02,
        'V', 'O', 'X', 'I', 'O', 'N', '_', 'K', 'E', 'Y',
        0x00, 0xFF,
        'K', 'o', 's', 'h', 'W', 'A', 'S', 'M',
        0x00
    };
    char *strs = xray_strings(bin_mix, sizeof(bin_mix), 4);
    assert(strs != NULL);
    assert(strstr(strs, "VOXION_KEY") != NULL);
    assert(strstr(strs, "KoshWASM") != NULL);
    assert(strstr(strs, "0x000005:") != NULL);
    assert(strstr(strs, ": ab\n") == NULL);
    free(strs);

    // 4. Entropy map: low-entropy vs packed/high-entropy (8.00 b/B)
    uint8_t zeros[128];
    memset(zeros, 0xAA, sizeof(zeros));
    char *ent_low = xray_entropy_map(zeros, sizeof(zeros), 64);
    assert(ent_low != NULL);
    assert(strstr(ent_low, "0.00 b/B") != NULL);
    assert(strstr(ent_low, "LOW / TEXT / PADDING") != NULL);
    free(ent_low);

    uint8_t full_perm[256];
    for (size_t i = 0; i < 256; i++) full_perm[i] = (uint8_t)i;
    char *ent_high = xray_entropy_map(full_perm, sizeof(full_perm), 256);
    assert(ent_high != NULL);
    assert(strstr(ent_high, "8.00 b/B") != NULL);
    assert(strstr(ent_high, "PACKED / ENCRYPTED") != NULL);
    free(ent_high);

    // 5. Combined inspect + shell_eval integration
    char *all = xray_inspect(wasm_hdr, sizeof(wasm_hdr), "all");
    assert(all != NULL && strstr(all, "[X-RAY MAGIC]") != NULL && strstr(all, "[X-RAY ENTROPY MAP]") != NULL && strstr(all, "[X-RAY HEXDUMP]") != NULL);
    free(all);

    char *sh_magic = shell_eval("echo \"%PDF-1.5\" | magic", NULL);
    assert(sh_magic != NULL && strstr(sh_magic, "PDF Document") != NULL);
    free(sh_magic);

    printf("All test_xray checks passed successfully!\n");
    return 0;
}
