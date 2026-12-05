#include "ingest.h"
#include "shell.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(void) {
    printf("Running test_ingest...\n");

    // 1. CSV multi-chunk ingestion with mid-row split & SQL single-quote escaping
    ingest_reset("users", "auto");
    const char *csv_c1 = "id,name,score\n1,\"O'Reilly\",42\n2,Al";
    const char *csv_c2 = "ice,99.5";

    char *sql1 = ingest_chunk(csv_c1, strlen(csv_c1), false);
    assert(sql1 != NULL);
    assert(strstr(sql1, "CREATE TABLE \"users\"") != NULL);
    assert(strstr(sql1, "INSERT INTO \"users\" VALUES (1, 'O''Reilly', 42);") != NULL);
    assert(strstr(sql1, "2, 'Al") == NULL); // Split row held in carry buffer
    free(sql1);

    char *sql2 = ingest_chunk(csv_c2, strlen(csv_c2), true);
    assert(sql2 != NULL);
    assert(strstr(sql2, "CREATE TABLE") == NULL); // Schema emitted once
    assert(strstr(sql2, "INSERT INTO \"users\" VALUES (2, 'Alice', 99.5);") != NULL);
    free(sql2);

    assert(strcmp(ingest_get_format(), "csv") == 0);
    assert(ingest_get_rows_count() == 2);

    // 2. JSONL multi-chunk split-line ingestion
    ingest_reset("events", "auto");
    const char *j_c1 = "{\"id\": 10, \"tag\": \"sec";
    const char *j_c2 = "ret\", \"lat\": 12.4}\n{\"id\": 11, \"tag\": \"ok\", \"lat\": 3.1}\n";

    char *js1 = ingest_chunk(j_c1, strlen(j_c1), false);
    assert(js1 != NULL);
    assert(strstr(js1, "INSERT INTO") == NULL); // Incomplete JSONL line buffered
    free(js1);

    char *js2 = ingest_chunk(j_c2, strlen(j_c2), true);
    assert(js2 != NULL);
    assert(strstr(js2, "CREATE TABLE \"events\" (\"id\" INTEGER, \"tag\" TEXT, \"lat\" REAL);") != NULL);
    assert(strstr(js2, "INSERT INTO \"events\" VALUES (10, 'secret', 12.4);") != NULL);
    assert(strstr(js2, "INSERT INTO \"events\" VALUES (11, 'ok', 3.1);") != NULL);
    free(js2);

    assert(strcmp(ingest_get_format(), "jsonl") == 0);
    assert(ingest_get_rows_count() == 2);

    // 3. Nginx / CLF access log streaming parser
    ingest_reset("access_logs", "auto");
    const char *ngx_c1 = "192.168.1.5 - - [05/Dec/2026:12:00:00 +0000] \"GET /api/keys HTTP/1.1\" 200 ";
    const char *ngx_c2 = "1024\n10.0.0.2 - - [05/Dec/2026:12:00:05 +0000] \"POST /login HTTP/2\" 401 -\n";

    char *ns1 = ingest_chunk(ngx_c1, strlen(ngx_c1), false);
    assert(ns1 != NULL);
    free(ns1);

    char *ns2 = ingest_chunk(ngx_c2, strlen(ngx_c2), true);
    assert(ns2 != NULL);
    assert(strstr(ns2, "CREATE TABLE \"access_logs\"") != NULL);
    assert(strstr(ns2, "'192.168.1.5', '05/Dec/2026:12:00:00 +0000', 'GET', '/api/keys', 'HTTP/1.1', 200, 1024") != NULL);
    assert(strstr(ns2, "'10.0.0.2', '05/Dec/2026:12:00:05 +0000', 'POST', '/login', 'HTTP/2', 401, 0") != NULL);
    free(ns2);

    assert(strcmp(ingest_get_format(), "nginx") == 0);
    assert(ingest_get_rows_count() == 2);

    // 4. HAR multi-chunk entry extraction
    ingest_reset("har_net", "auto");
    const char *har_c1 = "{\"log\":{\"version\":\"1.2\",\"entries\":[{\"startedDateTime\":\"2026-12-05T10:00:00Z\",\"time\":45.2,\"request\":{\"method\":\"GET\",\"url\":\"https://voxion-kosh.onrender.com/\"},\"response\":{\"status\":200}},{\"startedDateTime\":\"2026-12-05T10:00:01Z\",\"time\":12.5,";
    const char *har_c2 = "\"request\":{\"method\":\"POST\",\"url\":\"https://voxion-kosh.onrender.com/proxy\"},\"response\":{\"status\":400}}]}}";

    char *hs1 = ingest_chunk(har_c1, strlen(har_c1), false);
    assert(hs1 != NULL);
    assert(strstr(hs1, "CREATE TABLE \"har_net\"") != NULL);
    assert(strstr(hs1, "'GET', 'https://voxion-kosh.onrender.com/', 200, 45.2") != NULL);
    free(hs1);

    char *hs2 = ingest_chunk(har_c2, strlen(har_c2), true);
    assert(hs2 != NULL);
    assert(strstr(hs2, "'POST', 'https://voxion-kosh.onrender.com/proxy', 400, 12.5") != NULL);
    free(hs2);

    assert(strcmp(ingest_get_format(), "har") == 0);
    assert(ingest_get_rows_count() == 2);

    // 5. Pipeline ingest & forensic wipe reset check
    char *sh_ing = shell_eval("ingest csv", "col1,col2\n7,abc\n");
    assert(sh_ing != NULL && strstr(sh_ing, "INSERT INTO \"ingest_table\" VALUES (7, 'abc');") != NULL);
    assert(ingest_get_rows_count() == 1);
    free(sh_ing);

    char *wiped = shell_eval("wipe", NULL);
    assert(wiped != NULL && strstr(wiped, "[WIPED]") != NULL);
    assert(ingest_get_rows_count() == 0);
    assert(strcmp(ingest_get_format(), "unknown") == 0);
    free(wiped);

    printf("All test_ingest checks passed successfully!\n");
    return 0;
}
