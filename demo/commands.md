# Kosh Command Reference

This document defines the complete command surface for Kosh across its native POSIX shell and WebAssembly browser terminal interface.

---

## Command Matrix Summary

| Command | Execution Surface | Purpose | Input Arguments |
| :--- | :--- | :--- | :--- |
| `start` | Native | Spawns a new process entry in the PCB table. | `<name>` (string, max 31 chars) |
| `kill` | Native | Terminates an active or stopped process. | `<pid>` (integer) |
| `pause` | Native | Suspends process execution; freezes CPU time counter. | `<pid>` (integer) |
| `resume` | Native | Restores suspended process to active execution. | `<pid>` (integer) |
| `ps` | Native / Web | Dumps active Process Control Block records. | None |
| `logs` | Native | Streams raw events from `kosh.log`. | None |
| `nuke-ads` | Extension / Web | Queries and purges common ad/banner DOM selectors from host page. | None |
| `extract-tables` | Extension / Web | Parses all `<table>` elements into CSV and triggers automated download. | None |
| `fetch <url> \| filter <kw>` | Web | Scrapes URL via Go CORS proxy and extracts matching lines via WASM log filter. | `<url>` and `<keyword>` |
| `query` | Web | Executes SQL against an in-memory CSV temporary table via SQLite-WASM. | `<sql_query>` (string) |
| `scan [--deep]` | Web / Extension | Scans text, DOM, or deep multi-surface bundles (`DOM`, hydration JSON, storage, same-origin scripts) via C11 `scanner.c`. | `[--deep] [text]` |
| `upload` / `stream` | Web | Streams massive files in 5MB slices using `File.slice()` to pure C11 `process_chunk`, keeping RAM strictly flat. | None (triggers file picker dialog) |
| `ingest [fmt]` / `stream-sql` | Web / Pipe | Normalizes CSV, JSONL, Nginx CLF, or HAR slices (`<= 5MB`) into SQLite-WASM DDL/DML (`ingest_table` / `temp_table`). | `[auto\|csv\|jsonl\|nginx\|har]` |
| `xray [mode]` | Web / Pipe | Inspects binary/file via `magic`, `hexdump`, `strings`, or `entropy-map` in C11 `xray.c`. | `[all\|magic\|hexdump\|strings\|entropy]` |
| `table` | Web / Pipe | Formats RFC 4180 CSV into an aligned ASCII terminal table via C11 `format_csv_table`. | `[csv]` or stdin |
| `wipe` / `zeroize` | Web / Native | Scrubs C11 stream state, ingest buffers, HUD telemetry, and in-memory SQLite tables. | None |
| `filter` | Web | Performs pointer-based substring extraction on log lines via WASM. | `<keyword>` (string) |
| `b64` | Web | Encodes or decodes text via RFC 4648 Base64 WASM engine. | `[-e\|-d] <text>` (flag and string) |
| `hash` | Web | Generates a 64-character lowercase SHA-256 hex digest via WASM. | `<text>` (string) |
| `check` | Web | Performs $O(N)$ single-pass bracket/brace/quote syntax validation. | `<json_string>` (string) |
| `echo` | Web | Outputs argument string directly to terminal buffer. | `[text]` (string) |
| `ping` | Web | Verifies terminal I/O latency. | None |
| `info` | Web | Displays runtime architecture and active subsystem specifications. | None |
| `clear` | Web | Flushes terminal display buffer. | None |
| `help` | Native / Web | Prints command index and argument syntax. | None |
| `exit` | Native | Joins scheduler thread, closes file handles, and halts binary. | None |

---

## Detailed Command Specifications

### Process Management Commands (Native Interface)

#### `start <name>`
- **Syntax:** `start <name>`
- **Description:** Allocates a Process Control Block within the static table.
- **Parameters:**
  - `<name>`: Alphanumeric process identifier (maximum length: 31 bytes).
- **Semantics:**
  - Assigns monotonically increasing integer PID starting at 1.
  - Initialises process state to `PROCESS_STATE_RUNNING`.
  - Initialises `cpu_time` to 0.
  - Returns error if process table is full (maximum: 256 entries).

#### `kill <pid>`
- **Syntax:** `kill <pid>`
- **Description:** Terminates execution of a target process.
- **Parameters:**
  - `<pid>`: Target Process ID.
- **Semantics:**
  - Sets target PCB state to `PROCESS_STATE_TERMINATED`.
  - Halts all further CPU time accumulation.
  - Returns error if `<pid>` does not exist.
  - Returns warning if `<pid>` is already terminated.

#### `pause <pid>`
- **Syntax:** `pause <pid>`
- **Description:** Suspends CPU time allocation for a running process.
- **Parameters:**
  - `<pid>`: Target Process ID.
- **Semantics:**
  - Transitions target process from `PROCESS_STATE_RUNNING` to `PROCESS_STATE_STOPPED`.
  - Rejects transition if target is not currently in `RUNNING` state.

#### `resume <pid>`
- **Syntax:** `resume <pid>`
- **Description:** Re-enables CPU time accumulation for a suspended process.
- **Parameters:**
  - `<pid>`: Target Process ID.
- **Semantics:**
  - Transitions target process from `PROCESS_STATE_STOPPED` to `PROCESS_STATE_RUNNING`.
  - Rejects transition if target is not currently in `STOPPED` state.

#### `ps`
- **Syntax:** `ps`
- **Description:** Formats and outputs the current snapshot of the process table.
- **Columns:**
  - `PID`: Monotonic process identifier.
  - `NAME`: Allocated process name.
  - `STATE`: Current status (`RUNNING`, `STOPPED`, `TERMINATED`).
  - `CPU_TIME`: Total simulated CPU execution seconds.
  - `CREATED_AT`: System timestamp of process creation.

#### `logs`
- **Syntax:** `logs`
- **Description:** Flushes and outputs historical records from `kosh.log`.
- **Format:** `[YYYY-MM-DD HH:MM:SS] [LEVEL] <message>`

---

### WebAssembly Engine Commands (Web & Extension Interface)

> Note: All terminal and pipeline commands accept an optional `kosh ` prefix (e.g., `kosh help`, `kosh scan --deep`, `kosh b64 -e Kosh | kosh hash`). Bare `kosh` displays the full command list.

#### `extract <tag>`
- **Syntax:** `extract <tag>`
- **Description:** Passes raw HTML (`document.documentElement.outerHTML`) to the pure C WASM parser `extract_page_data(raw_html, target_tag)` and displays the extracted tag blocks.
- **Parameters:**
  - `<tag>`: Tag name to extract (e.g. `table`, `script`, `div`, `h1`, `a`).
- **Semantics:**
  - Pure pointer arithmetic scanning; zero JavaScript DOM parsing.
  - Returns matching tag blocks and nested elements directly from C memory.

#### `nuke-ads`
- **Syntax:** `nuke-ads`
- **Description:** Passes raw HTML to the pure C WASM parser `extract_page_data` targeting `<script>` and tracking blocks to locate and isolate ad scripts.
- **Semantics:**
  - JS acts as a dumb pipe extracting `document.documentElement.outerHTML`.
  - C engine scans and extracts all script and tracker tag blocks.
  - Outputs extracted ad signatures directly from C pointer memory.

#### `extract-tables`
- **Syntax:** `extract-tables`
- **Description:** Passes raw HTML to the pure C WASM parser `extract_tables_csv` to parse table rows and cells into RFC 4180 CSV via pointer arithmetic and triggers download.
- **Semantics:**
  - Zero JavaScript DOM element querying or cell parsing loops.
  - C parser traverses table cells and formats CSV string directly in memory.
  - Downloads `extracted_tables.csv` and prints extracted data to terminal.

#### `query <sql>`
- **Syntax:** `query <sql>`
- **Description:** Executes SQL against client-side in-memory SQLite database populated from uploaded CSV files.
- **Parameters:**
  - `<sql>`: SQLite SQL query string (e.g. `SELECT * FROM temp_table WHERE age > 30 ORDER BY name LIMIT 10`).
- **Semantics:**
  - Connects to in-memory SQLite table (`temp_table`, with aliases `csv_data`, `data`, and `<filename>`).
  - Formats output as an aligned ASCII terminal table.
  - If no CSV table is loaded, automatically opens file picker to load a CSV and executes query upon selection.

#### `scan [--deep] [text]`
- **Syntax:** `kosh scan [text]` or `kosh scan --deep`
- **Description:** Scans inline text, the active page DOM, or (with `--deep`) four page surfaces (`DOM`, `HYDRATION` JSON, `localStorage`/`sessionStorage`, and same-origin `<script src>` bundles) inside C11 `scanner.c` (`scan_secrets` / `scan_deep_bundle`).
- **Rules & Patterns Detected:**
  - **AWS Access Keys:** `AKIA` / `ASIA` + 16 alphanumeric characters (20 chars total).
  - **Stripe Keys:** `sk_live_`, `rk_live_`, `sk_test_`, `rk_test_` + 24+ base62 characters.
  - **GitHub Tokens:** `ghp_`, `gho_`, `ghu_`, `ghs_`, `ghr_`, `github_pat_`.
  - **GitLab Tokens:** `glpat-` + 20+ characters.
  - **Slack Tokens:** `xoxb-`, `xoxp-`, `xoxa-`.
  - **Google / Firebase API Keys:** `AIza` + 35 characters.
  - **Cryptographic Private Keys:** `-----BEGIN ... PRIVATE KEY-----`.
  - **Generic High-Entropy Secrets:** Sliding window Shannon entropy calculation ($H \ge 3.6$ with keyword, or $H \ge 4.2$ with high randomness).
- **Output:**
  - Outputs line and column coordinates, matched entropy (bits/character), and mitigation actions.
  - Any detected vulnerabilities are printed in red text (`term-error`) directly to the terminal UI.

#### `fetch <url> | filter <keyword>`
- **Syntax:** `fetch <url> | filter <keyword>`
- **Description:** Scrapes any web URL via the Kosh Go CORS proxy and filters matching lines via WASM `filter_logs`.
- **Parameters:**
  - `<url>`: Target URL to fetch raw HTML from.
  - `<keyword>`: Substring term to search for across lines.
- **Semantics:**
  - Performs an HTTP GET request to `/proxy?url=<target>`.
  - Passes received HTML buffer into WASM `filter_logs` bounded strictly by newline boundaries.
  - Outputs matching lines directly to the terminal display.

#### `upload`
- **Syntax:** `upload`
- **Description:** Streams arbitrary massive files (gigabytes) into WASM linear memory using bounded 5MB slices.
- **Execution Flow:**
  1. Opens local file picker input via hidden DOM element.
  2. Slices input file into strictly 5MB segments using the browser `File.slice(offset, nextOffset)` API.
  3. Allocates memory in WASM linear heap for only the active slice via `Module._malloc(sliceSize)`.
  4. Copies slice data into `Module.HEAPU8`.
  5. Executes pure C11 function `process_chunk(char *buffer, size_t size)` using pointer arithmetic and 32-bit FNV-1a checksum calculation.
  6. Immediately deallocates the chunk memory via `Module._free(chunkPtr)` in a `finally` block, ensuring flat memory consumption (<= 5MB) regardless of file size.
  7. Renders real-time progress indicators (`[=====>  ] % | Chunk X/Y | RAM: flat 5MB`) to the terminal interface.

#### `filter <keyword>`
- **Syntax:** `filter <keyword>`
- **Description:** Executes high-throughput pointer arithmetic line extraction via WASM `filter_logs`.
- **Parameters:**
  - `<keyword>`: Substring term to search for across lines.
- **Semantics:**
  - Calls `char* filter_logs(char *input, char *keyword)` compiled from `src/filter.c`.
  - Scans character buffers using raw pointer increments; outputs matching lines directly.

#### `b64 [-e|-d] <text>`
- **Syntax:**
  - `b64 -e <text>` or `b64 encode <text>`: Encodes raw string into RFC 4648 Base64 format.
  - `b64 -d <text>` or `b64 decode <text>`: Decodes Base64 string into plain text.
  - `b64 <text>`: Defaults to encoding.
- **Semantics:**
  - Executes `char* base64_encode(const char *input)` or `char* base64_decode(const char *input)` from `src/crypto.c`.
  - Runs with zero external libraries; returns newly allocated heap string.

#### `hash <text>`
- **Syntax:** `hash <text>`
- **Description:** Computes a cryptographic SHA-256 digest over the input string.
- **Parameters:**
  - `<text>`: Input message payload.
- **Semantics:**
  - Executes `char* sha256_hash(const char *input)` from `src/crypto.c`.
  - Implements standard 512-bit block compression; outputs 64-character lowercase hex digest.

#### `check <json_string>`
- **Syntax:** `check <json_string>`
- **Description:** Executes high-speed AST-free structural syntax validation on JSON payloads.
- **Parameters:**
  - `<json_string>`: Raw JSON payload to parse.
- **Semantics:**
  - Invokes `int validate_json(char *payload)` from `src/validator.c`.
  - Evaluates matching brackets (`[]`), braces (`{}`), and string literal quotes (`""`).
  - Output values:
    - `0`: Valid syntax.
    - `> 0`: 1-based line number of the first encountered syntax failure.

#### `ingest [auto|csv|jsonl|nginx|har]` / `stream-sql`
- **Syntax:** `kosh ingest [fmt]` or `<data> | kosh ingest [fmt]`
- **Description:** Streams structured data in `<= 5MB` `File.slice()` chunks into C11 `ingest_chunk()`, preserving split lines across chunk boundaries and executing emitted SQLite DDL/DML inside `sqlite3.wasm` (`ingest_table`, aliased as `temp_table`).

#### `xray [all|magic|hexdump|strings|entropy]` / `magic` / `hexdump` / `strings` / `entropy-map`
- **Syntax:** `kosh xray [mode]` or `<data> | kosh hexdump`
- **Description:** Runs pure C11 binary inspection (`xray_inspect`) over inline stdin or the leading `<= 5MB` slice of a selected file.

#### `table [csv]` & `wipe` / `zeroize`
- **Syntax:** `<csv> | kosh table` (or standalone file picker) and `kosh wipe`
- **Description:** `table` formats RFC 4180 CSV into aligned ASCII columns via `format_csv_table`; `wipe`/`zeroize` zeroes stream/ingest state via `secure_zero`, resets HUD telemetry, and closes active `:memory:` SQLite tables.

#### `clear`
- **Syntax:** `clear`
- **Description:** Resets terminal output container and scrolls viewport to origin.

#### `exit`
- **Syntax:** `exit`
- **Description:** Halts native runtime loop, signals background scheduler shutdown, joins POSIX thread, closes log file descriptors, and terminates with status code `0`.
