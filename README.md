# Kosh

Browser-based C11 WebAssembly workstation and Manifest V3 extension overlay for client-side log filtering, secret scanning, binary inspection, stream-to-SQL normalization, and HTML/CSV extraction.

Live instance: [https://voxion-kosh.onrender.com/](https://voxion-kosh.onrender.com/)

---

## Overview

Kosh keeps application logic in standard C11 compiled to WebAssembly (`kosh.wasm`) and runs JavaScript strictly as a thin I/O bridge between the DOM, `File.slice()`, `sqlite3.wasm`, and WASM linear memory. A Go standard library server serves static assets with gzip compression, provides a `/ping` healthcheck, and proxies cross-origin URLs through `/proxy?url=`.

```
+-------------------------------------------------------------------------+
| Client Surfaces                                                         |
|   [Web Terminal UI: public/index.html + public/app.js]                  |
|   [MV3 Shadow-DOM Overlay: content.js] -- runtime msg --> [background.js]
+------------------------------------+------------------------------------+
                                     |
         +---------------------------+---------------------------+
         |                           |                           |
         v                           v                           v
+------------------+     +-----------------------+     +------------------+
| Go HTTP Server   |     | C11 Core (kosh.wasm)  |     | SQLite-WASM      |
|   /ping          |     |   shell_eval          |     |   sqlite3.wasm   |
|   /proxy?url=    |     |   scanner (Trie+Ent)  |     |   :memory: DB    |
|   gzip + static  |     |   ingest (CSV/JSONL/  |     +------------------+
+------------------+     |     Nginx/HAR -> SQL) |               ^
                         |   xray (magic/hex/    |               |
                         |     strings/entropy)  |---------------+
                         |   stream (5MB+FNV-1a) |   emitted SQL DDL/DML
                         |   filter (BMH O(N))   |
                         |   html_parser / b64 / |
                         |   sha256 / validator  |
                         +-----------------------+
```

---

## Core Capabilities

### 1. C11 Pipeline Shell (`shell_eval.c`)
Quote-aware pipeline engine supporting multi-stage `cmd1 | cmd2 | cmd3` execution across both native CLI and browser WASM:
- `extract <tag>`, `extract-tables`, `nuke-ads`: pointer-based HTML tag and RFC 4180 table extraction (`html_parser.c`).
- `table`: formats CSV input into aligned ASCII tables (`format_csv_table`).
- `filter <keyword>`: Boyer-Moore-Horspool `O(N)` newline-isolated log filtering (`filter.c`).
- `b64 [-e|-d]`, `hash`, `check`: RFC 4648 Base64, FIPS 180-4 SHA-256 (`crypto.c`), and single-pass JSON validation (`validator.c`).
- `wipe` / `zeroize`: clears stream state and transient scratch buffers via `secure_zero`.

### 2. Secret & Entropy Scanner (`scanner.c`)
Scans raw text, fetched pages, or live browser surfaces with a Prefix Trie for known token formats (`AKIA`/`ASIA`, `sk_live_`/`rk_live_`, `ghp_`/`github_pat_`, `glpat-`, `xoxb-`/`xoxp-`, `AIza`, PEM private key headers) combined with an `O(L)` sliding-window Shannon entropy check:

```
Input bytes --+--> Prefix Trie match? -- Yes --> Flag credential (CRITICAL/HIGH)
              |
              +--> No --> Length 16..128? -- Yes --> Keyword lookback / mixed classes
                                                      & Shannon H >= 3.6..4.2 --> Flag
```

`scan --deep` audits four surfaces collected from the active page (`DOM`, `HYDRATION` JSON, `localStorage`/`sessionStorage`, and same-origin `<script src>` bundles) inside C11 `scan_deep_bundle`.

### 3. Bounded 5MB Streaming & Stream-to-SQL (`stream.c`, `ingest.c`)
Large files are read using `File.slice()` in chunks of at most 5 MB, copied into WASM linear memory, processed in C, and freed after each chunk:

```
File.slice(offset, <=5MB)
  --> alloc in WASM heap
  --> process_chunk()  [updates byte count, line count, FNV-1a checksum]
  --> ingest_chunk()   [auto-detects CSV / JSONL / Nginx CLF / HAR, emits SQL]
  --> free slice ptr
  --> sqlite3.wasm :memory: exec(SQL)
```

The telemetry strip in the web UI tracks chunk ticks, active slice heap usage (`<= 5.00 MB` ceiling), throughput (`MB/s`), and running FNV-1a checksum.

### 4. Binary X-Ray Inspection (`xray.c`)
Inspects raw bytes (or the leading `<= 5MB` slice of a selected file) directly in C:
- `magic`: file signature lookup (ELF, PE, Mach-O, WASM, ZIP, GZIP, PNG, PDF, SQLite, etc.).
- `hexdump`: 16-byte aligned hex and ASCII view.
- `strings`: finite-state ASCII string extractor.
- `entropy-map` / `entropy`: block-wise byte Shannon entropy profile.

### 5. Manifest V3 Extension (`manifest.json`, `background.js`, `content.js`)
- `background.js` loads and executes `public/kosh.wasm` inside the extension origin under `script-src 'self' 'wasm-unsafe-eval'`, avoiding host-page CSP restrictions.
- `content.js` renders an isolated Shadow-DOM terminal overlay (`Alt+Shift+T`) and forwards commands to `background.js`.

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
[`Dockerfile`](Dockerfile) runs a three-stage build (`emscripten/emsdk` -> `golang:alpine` -> `alpine:latest`) for stateless deployment via [`render.yaml`](render.yaml).

---

## Additional References
- [Command Reference](demo/commands.md)
- [Architecture Notes](demo/architecture.md)
- [Contributing](CONTRIBUTING.md)

---

## License

Licensed under the Voxion Labs Proprietary Research License (`VL-PRL`) Local Repository Annex and the overarching `VL-MPL`. See [`LICENSE`](LICENSE) for full terms.
