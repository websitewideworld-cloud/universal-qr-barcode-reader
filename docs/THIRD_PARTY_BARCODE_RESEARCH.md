# Third-Party Barcode Research & Provenance

This document records the open-source repositories present in `third_party/` (excluded from Git via `.gitignore`) and external tools studied during research and validation for **Universal QR Barcode Reader**.

> **Zero-dependency production policy**: Per `PROJECT_RULES.md` and `AGENTS.md`, the production C++17 library (`src/`) has **zero runtime third-party dependencies** and contains **no GPL/LGPL source code**. All decoders in `src/` are original native C++17 implementations.

## Inventory of `third_party/` Repositories

| Directory | Upstream URL | Pinned Commit | License | Role in This Project | Integrated into `src/`? |
|---|---|---|---|---|---|
| `zxing_cpp` | https://github.com/zxing-cpp/zxing-cpp.git | `16f1d281` | Apache-2.0 | Algorithm study (QR, Micro QR, Data Matrix, Aztec, PDF417, rMQR, MaxiCode), differential comparison, and independent test sample source (`test/samples/`) | **No** (reference & validation only) |
| `zxing_java` | https://github.com/zxing/zxing.git | `1ef99b74a` | Apache-2.0 (+ bundled component notices) | Specification cross-check and independent blackbox test sample source (`core/src/test/resources/blackbox/`) | **No** (reference & validation only) |
| `zint` | https://github.com/zint/zint.git | `556fa719` | BSD-3-Clause (backend) / GPL-3.0 (frontends) | **Generator & reference only** for 1D/2D/Ultracode/GS1 Composite validation fixtures (never counted as a decoder) | **No** (generator reference only) |
| `jabcode` | https://github.com/jabcode/jabcode.git | `3b56eef7` | **MIT** (re-licensed from LGPL-2.1 in 2026, Copyright Fraunhofer SIT) | Reference ISO/IEC 23634 algorithm study & fixture generator for JAB Code (`src/2d/jabcode/` uses original thread-safe C++17 with `NOTICE` attribution) | **No** (original C++17 in `src/2d/jabcode/`) |
| `appclipcode` | https://github.com/rs/appclipcode.git | `47939535` | MIT | Technical audit of Apple App Clip Code reverse-engineering (`doc/SPEC.md` & 1.70 MB `data/*.data` tries); **not integrated** into `src/` | **No** (blocked — proprietary Apple compression tables) |
| `zbar` | https://github.com/mchehab/zbar.git | `f45755c` | LGPL-2.1 | Research comparison only; **excluded from `src/` due to LGPL-2.1** | **No** (LGPL — excluded) |
| `zbar_historical` | https://github.com/ZBar/ZBar.git | `854a5d9` | LGPL-2.1 | Historical research mirror only; **excluded from `src/` due to LGPL-2.1** | **No** (LGPL — excluded) |
| `bwipp` | https://github.com/bwipp/postscriptbarcode.git | `8606ff4` | MIT | Reference specification patterns & PostScript barcode definitions (generator ecosystem powering `bwip-js`) | **No** (generator reference only) |
| `anydcode` | https://github.com/KarpelesLab/anydcode.git | `0b02edb` | MIT | Research reference (Rust implementation; not linked into C/C++ core) | **No** (research only) |
| `openbarcode` | https://github.com/TimZaman/openbarcode.git | `504d1fa` | MIT | Research reference (depends on OpenCV; not suitable for zero-dep core) | **No** (research only) |
| `bcssupp0rt_patchcode` | https://github.com/bcssupp0rt/patchcode.git | `bf8e987` | See upstream | Reference for Patch Code 1D document separator patterns | **No** (research only) |

## Additional Candidate Projects Evaluated

| Project | License | Assessment | Decision |
|---|---|---|---|
| **quirc** | ISC | Compact C QR Code decoder; good conceptual reference for finder-ratio + flood-fill connected components + homography | Studied algorithmically; native C++17 implemented cleanly in `src/2d/qr/` |
| **libdmtx** | BSD-2-Clause | Classic C Data Matrix ECC 200 decoder; good conceptual reference for L-pattern border tracing | Studied algorithmically; native C++17 implemented cleanly in `src/2d/datamatrix/` |
| **bwip-js** (npm dev tool) | MIT | Used in `tools/barcode_generator/bwip_gen/` to generate independent PNG validation fixtures for 1D and 2D symbologies | **Validation fixture generator only** (not a runtime dependency) |
| **zxing-cpp** (Python wheel in CI/local) | Apache-2.0 | Used in `tools/barcode_validation/` for independent fixture generation & differential comparison | **Validation tool only** (not a runtime dependency) |

## Attribution & License Compliance

1. No GPL or LGPL code has been copied into `src/` or `include/`.
2. `third_party/`, `private/`, and `research/` remain gitignored and out of the public repository.
3. All decoders in `src/` are thread-safe C++17 implementations (`v0.0.0`, `v0.1.0`, and Phase 8 formats `IDs 1–100`) implementing published ISO/IEC and AIM standards (with MIT Fraunhofer SIT attribution in `NOTICE` for ISO/IEC 23634 JAB Code).
