#include "shell.h"
#include "stream.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(void) {
    printf("Running test_shell...\n");

    // 1. Basic shell commands
    char *pong = shell_eval("ping", NULL);
    assert(pong != NULL && strcmp(pong, "pong\n") == 0);
    free(pong);

    char *chk = shell_eval("check {\"ok\": true}", NULL);
    assert(chk != NULL && strstr(chk, "VALID:") != NULL);
    free(chk);

    char *h = shell_eval("hash abc", NULL);
    assert(h != NULL && strcmp(h, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad") == 0);
    free(h);

    // 2. Multi-stage pointer pipeline: b64 encode -> b64 decode
    char *roundtrip = shell_eval("b64 -e kosh | b64 -d", NULL);
    assert(roundtrip != NULL && strcmp(roundtrip, "kosh") == 0);
    free(roundtrip);

    // 3. 3-stage HTML extract -> filter -> scan pipeline
    const char *html =
        "<html><body>"
        "<p>AWS_KEY=AKIAIOSFODNN7EXAMPLE</p>"
        "<script>const cfg='safe';</script>"
        "<script>const tracker='ads'; const key='AKIAIOSFODNN7EXAMPLE';</script>"
        "</body></html>";
    char *pipe_scan = shell_eval("extract script | filter tracker | scan", html);
    assert(pipe_scan != NULL);
    assert(strstr(pipe_scan, "AWS Access Key ID") != NULL);
    assert(strstr(pipe_scan, "CRITICAL") != NULL);
    free(pipe_scan);

    // 4. Quote-aware pipe tokenizer: '|' inside quotes must not split stages
    char *quoted = shell_eval("echo \"alpha|beta\" | filter \"|\"", NULL);
    assert(quoted != NULL && strcmp(quoted, "alpha|beta\n") == 0);
    free(quoted);

    // 5. CSV ASCII table command over stdin
    char *tbl = shell_eval("table", "id,name\n1,Kosh\n");
    assert(tbl != NULL);
    assert(strstr(tbl, "id  | name") != NULL);
    assert(strstr(tbl, "1   | Kosh") != NULL);
    free(tbl);

    // 6. Forensic wipe resets stream metrics
    stream_reset();
    char sample[] = "sensitive-chunk";
    assert(process_chunk(sample, strlen(sample)) == 0);
    assert(stream_get_total_bytes() == strlen(sample));
    char *wiped = shell_eval("wipe", NULL);
    assert(wiped != NULL && strstr(wiped, "[WIPED]") != NULL);
    assert(stream_get_total_bytes() == 0);
    assert(stream_get_chunks_count() == 0);
    assert(stream_get_checksum() == 2166136261u);
    free(wiped);

    // 7. Malformed pipe syntax handling
    char *bad = shell_eval("echo hi |", NULL);
    assert(bad != NULL && strstr(bad, "syntax error") != NULL);
    free(bad);

    // 8. Optional "kosh" command prefix across stages & bare "kosh" -> help
    char *khelp = shell_eval("kosh", NULL);
    assert(khelp != NULL && strstr(khelp, "kosh scan") != NULL && strstr(khelp, "kosh ingest") != NULL);
    free(khelp);

    char *kpipe = shell_eval("kosh b64 -e Kosh | kosh hash", NULL);
    assert(kpipe != NULL && strlen(kpipe) == 64);
    free(kpipe);

    printf("All test_shell checks passed successfully!\n");
    return 0;
}
