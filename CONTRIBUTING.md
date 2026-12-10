# Kosh Operational & Access Protocols

## 1. Repository Access & External Contributions
This repository is proprietary intellectual property governed strictly by [`LICENSE`](LICENSE) (`VL-PRL` Local Repository Annex and overarching `VL-MPL`).

- **No External Pull Requests or Fork Modifications:** In accordance with [`LICENSE`](LICENSE) (`NO Modification`, `NO Distribution`) and [`bot-manifest.json`](bot-manifest.json) (`external_pr_write_access: false`, `fork_write_permissions: "strictly_denied"`), unsolicited external Pull Requests, forks, and derivative code submissions are not accepted.
- **Permitted Review:** Access is limited to localized, non-commercial academic viewing as defined in [`LICENSE`](LICENSE).

## 2. Internal Engineering Standards (Maintainers)
All authorized changes by repository maintainers (`Voxion-Labs` / `R-Jena`) adhere to the following baseline:
- **C11 DSA Core:** Computational modules in `src/` and `include/` must compile cleanly under `-Wall -Wextra -Werror -std=c11` with bounded memory management (`_malloc` / `_free` / `kosh_alloc` / `kosh_free`, `secure_zero`).
- **Bounded Streaming:** Large payloads processed in the browser must stay bounded to `<= 5MB` `File.slice()` chunks.
- **Zero-Dependency Go & Templates:** `main.go` and `build.go` use only the Go standard library (`go.mod` has zero external dependencies), compiling HTML/CSS/JS directly from `templates/*.tmpl` without Node, npm, or external CDN scripts.

## 3. Vulnerability Disclosure & Conduct
- **Security Reports:** Follow [`SECURITY.md`](SECURITY.md) — never open public Issues for security, memory, or WASM boundary bugs.
- **Code of Conduct:** All interactions in Issues, Discussions, and reviews are governed by [`CODE_OF_CONDUCT.md`](CODE_OF_CONDUCT.md).
