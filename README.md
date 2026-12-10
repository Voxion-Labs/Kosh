<p align="center">
  <a href="https://voxion-kosh.onrender.com/">
    <img src="public/logo.png" alt="Kosh Logo" width="130" />
  </a>
</p>
<h1 align="center"><a href="https://voxion-kosh.onrender.com/">Kosh</a></h1>
<p align="center">
  Browser-based C11 WebAssembly workstation and Manifest V3 extension overlay for client-side log filtering, secret scanning, binary inspection, stream-to-SQL normalization, and HTML/CSV extraction.
</p>

---

## Overview

Kosh implements all parsing, scanning, hashing, streaming, and tabular normalization in standard C11 compiled to WebAssembly (`kosh.wasm`) and a native POSIX CLI (`kosh`). JavaScript acts only as a thin I/O layer bridging DOM events, `File.slice()`, `sqlite3.wasm`, and WASM linear memory. A standard-library Go server delivers static assets with gzip compression, serves `/ping` healthchecks, and proxies cross-origin URLs via `/proxy?url=`.

```
+-----------------------------------------------------------------------------+
| Client Surfaces                                                             |
|   [Web Terminal UI: public/index.html + public/app.js]                      |
|   [MV3 Shadow-DOM Overlay: content.js] -- runtime msg --> [background.js]   |
+--------------------------------------+--------------------------------------+
                                       |
          +----------------------------+----------------------------+
          |                            |                            |
          v                            v                            v
+-------------------+     +------------------------+     +--------------------+
| Go HTTP Server    |     | C11 Core (kosh.wasm)   |     | SQLite-WASM        |
|   /ping           |     |   shell_eval (pipes)   |     |   sqlite3.wasm     |
|   /proxy?url=     |     |   scanner (Trie + Ent) |     |   :memory: DB      |
|   gzip + static   |     |   ingest (CSV/JSONL/   |     +--------------------+
+-------------------+     |     Nginx/HAR -> SQL)  |                ^
                          |   xray (magic/hex/     |                |
                          |     strings/entropy)   |----------------+
                          |   stream (5MB+FNV-1a)  |  emitted SQL DDL/DML
                          |   filter (BMH O(N))    |
                          |   html_parser / b64 /  |
                          |   sha256 / validator   |
                          +------------------------+
```

---

## Core Capabilities

### 1. C11 Pipeline Shell (`shell_eval.c`)
Quote-aware pipeline engine supporting optional `kosh` command prefixes and multi-stage `cmd1 | cmd2 | cmd3` execution across native CLI, web terminal, and MV3 extension:
- `kosh help`: displays all C11, SQLite-WASM, X-Ray, and file/network commands.
- `kosh extract <tag>`, `kosh extract-tables`, `kosh nuke-ads`: pointer-based HTML tag and RFC 4180 table extraction (`html_parser.c`).
- `kosh table [csv]`: formats CSV input or an uploaded CSV file into an aligned ASCII table (`format_csv_table`).
- `kosh filter <keyword>`: Boyer-Moore-Horspool `O(N)` newline-isolated log filtering (`filter.c`).
- `kosh b64 [-e|-d] [text]`, `kosh hash [text]`, `kosh check [json]`: RFC 4648 Base64, FIPS 180-4 SHA-256 (`crypto.c`), and single-pass JSON syntax validation (`validator.c`).
- `kosh wipe` / `kosh zeroize`: resets stream/ingest state and scrubs transient scratch buffers with `secure_zero`.

### 2. Secret & Entropy Scanner (`scanner.c`)
Scans raw text, fetched URLs (`kosh fetch <url> | kosh scan`), or active browser surfaces using a Prefix Trie for known token prefixes (`AKIA`/`ASIA`/`ABIA`/`ACCA`, `sk_live_`/`rk_live_`, `ghp_`/`github_pat_`, `glpat-`, `xoxb-`/`xoxp-`, `AIza`, PEM private key headers) combined with an `O(L)` sliding-window Shannon entropy check:

```
Input bytes --+-- Prefix Trie match? -- Yes --> Flag credential (CRITICAL/HIGH)
              |
              +-- No --> Length 16..128? -- Yes --> Keyword lookback / mixed classes
                                                    & Shannon H >= 3.6..4.2 --> Flag
```

`kosh scan --deep` audits four surfaces collected from the active page (`DOM`, `HYDRATION` JSON, `localStorage`/`sessionStorage`, and same-origin `<script src>` bundles) inside C11 `scan_deep_bundle`.

### 3. Bounded 5MB Streaming & Stream-to-SQL (`stream.c`, `ingest.c`)
Files are read via `File.slice()` in chunks of at most 5 MB, copied into WASM linear memory, processed in C, and freed after each chunk (`_free` / `_kosh_free`):

```
File.slice(offset, <=5MB)
  ||
  +-- alloc slice in WASM linear memory
  +-- process_chunk()  [byte count, line count, rolling FNV-1a checksum]
  +-- ingest_chunk()   [auto-detects CSV / JSONL / Nginx CLF / HAR, emits SQL]
  +-- free slice pointer
  +-- sqlite3.wasm :memory: exec(SQL)
```

- `kosh upload` / `kosh stream`: streams any file in `<= 5MB` slices and auto-ingests structured `.csv`, `.jsonl`, `.ndjson`, `.log`, and `.har` files into SQLite-WASM.
- `kosh ingest [auto|csv|jsonl|nginx|har]` / `kosh stream-sql [fmt]`: streams structured logs/data into `ingest_table` (aliased as `temp_table`).
- `kosh query <sql>`: runs SQLite queries against the transient `:memory:` database and renders aligned tables via C `format_csv_table`.

### 4. Binary X-Ray Inspection (`xray.c`)
Inspects raw buffers or the leading `<= 5MB` slice of a selected file directly in C:
- `kosh xray [all|magic|hexdump|strings|entropy]`
- `kosh magic`: file signature identification (ELF, PE, Mach-O, WASM, ZIP, GZIP, PNG, PDF, SQLite, etc.).
- `kosh hexdump`: 16-byte aligned hexadecimal and ASCII view.
- `kosh strings`: finite-state ASCII printable sequence extractor.
- `kosh entropy-map`: block-wise byte Shannon entropy profile.

### 5. Workstation UI, Go Server & MV3 Extension
- **Terminal & Telemetry HUD:** Edge-to-edge dark UI with live chunk ticks, `<= 5MB` slice heap ceiling gauge, throughput (`MB/s`), and running FNV-1a checksum. Supports `Ctrl+V`, `Cmd+V`, `Ctrl+Shift+V`, `Shift+Insert`, right-click, and middle-click paste, plus `Ctrl+C` selection copy.
- **Go Server (`main.go`, `build.go`):** Zero-dependency standard-library HTTP server with `.wasm` MIME registration, gzip middleware, `/ping` check, `/proxy?url=` CORS bypass, and pure-Go HTML/JS/CSS template compilation and minification.
- **MV3 Extension (`manifest.json`, `background.js`, `content.js`):** Runs `public/kosh.wasm` inside the extension-origin worker (`background.js`) under `script-src 'self' 'wasm-unsafe-eval'` so host-page CSP never blocks WASM; `content.js` renders an isolated Shadow-DOM terminal overlay (`Alt+Shift+T`).

---

## Build & Run

### Prerequisites
- C11 compiler (`gcc`) and `make`
- Go 1.22+
- Emscripten (`emcc`) for WebAssembly builds

### Commands

```bash
# Compile native POSIX CLI binary (includes pthread scheduler/logger)
make

# Run C unit tests
make test

# Compile C11 modules to public/kosh.js and public/kosh.wasm
make build-wasm

# Run Go server tests
go test -v ./...

# Compile Go templates and extension scripts into public/, content.js, background.js
go run build.go

# Build WASM and start the Go server on :8080
make run
```

### Docker
[`Dockerfile`](Dockerfile) executes a three-stage build (`emscripten/emsdk` -- `golang:alpine` -- `alpine:latest`) for stateless deployment via [`render.yaml`](render.yaml).

---

## Documentation & Policies
- [Command Reference](demo/commands.md)
- [Architecture Notes](demo/architecture.md)
- [Security Policy](SECURITY.md)
- [Code of Conduct](CODE_OF_CONDUCT.md)
- [Operational & Access Protocols](CONTRIBUTING.md)

---

## License

Licensed under the Voxion Labs Proprietary Research License (`VL-PRL`) Local Repository Annex and the overarching `VL-MPL`. See [`LICENSE`](LICENSE) for full terms.

---
<p align="center">
  &copy; 2026 Voxion Labs &amp; Rudranarayan Jena
</p>
