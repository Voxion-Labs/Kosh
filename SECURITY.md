# Security Policy

## License & Scope Boundaries
All source code, binaries, and documentation in this repository are strictly governed by [`LICENSE`](LICENSE) (`VL-PRL` Local Repository Annex and overarching `VL-MPL`).

**This Security Policy defines vulnerability reporting channels only. It does NOT grant open-source safe harbor or waive any `VL-PRL` / `VL-MPL` restrictions against modification, redistribution, cloning/forking for derivative works, automated scraping, or unauthorized deployment.**

### Prohibited Testing
- Do **not** perform active exploitation, automated scanning, load testing, or denial-of-service probes against the live hosted deployment (`https://voxion-kosh.onrender.com/`).
- Do **not** publish exploits, PoCs, or buffer/memory corruption details in public GitHub Issues, Pull Requests, or Discussions.

### Permitted Review
- Passive, localized, non-destructive academic review of published source code strictly within the bounds of [`LICENSE`](LICENSE).

## Reporting a Vulnerability
If you identify a memory-safety issue, WASM boundary flaw, parser bug, Go proxy issue, or MV3 CSP/message isolation bug:

1. **Do NOT open a public Issue or Pull Request.**
2. Report privately through **GitHub Private Vulnerability Reporting** on `Voxion-Labs/Kosh` (Security tab -> Report a vulnerability), or contact the Lead Architect (`R-Jena` / `Voxion-Labs`) directly.
3. Include:
   - Affected file path and symbol/function name
   - Minimal non-destructive reproduction steps or input payload
   - Expected vs. observed behavior and potential impact

Maintainers will acknowledge private reports and coordinate fixes internally without external disclosure until resolved.
