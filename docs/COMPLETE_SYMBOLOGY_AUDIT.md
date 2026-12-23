# Complete Symbology Audit (Phase 8 — `main` above `v0.1.0`)

This audit classifies all **100 registered C API identifiers** (`include/barcode/barcode_types.h`, IDs `1..100`) plus researched missing symbologies, strictly separating **independent decodable symbologies** from **standardized variants**, **application conventions**, **encoding modes**, **composite components**, and **blocked proprietary formats**.

> **Verification rule**: A format is marked **Implemented and independently verified** only when an original native C++17 decoder exists in `src/`, returns the exact payload and format ID through the public C API, and passes independent third-party/generator fixtures and negative controls.

## Summary Counts

| Category | Registered IDs | Count | Notes |
|---|---:|---:|---|
| Independent 1D/stacked/postal symbologies | 1–81 (subset) | **49** | Preserved unchanged from `v0.0.0` |
| 1D standardized variants | 1–81 (subset) | **18** | Preserved unchanged from `v0.0.0` |
| 1D application conventions | 1–81 (subset) | **11** | Preserved unchanged from `v0.0.0` |
| 1D character encoding modes | 1–81 (subset) | **3** | Preserved unchanged from `v0.0.0` |
| Independent 2D/stacked/color symbologies | 82–86, 88–94, 98–100 | **15** | QR Model 2, Micro QR, Data Matrix, Aztec, PDF417 (+ Macro metadata API), **MaxiCode**, **MicroPDF417**, **rMQR**, **AIM DotCode**, **Han Xin**, **Grid Matrix**, **Code One**, **QR Model 1**, **AIM Ultracode**, **JAB Code** |
| 2D standardized variant | 87 | **1** | **Compact / Truncated PDF417** (ISO/IEC 15438 §5.2.9) |
| GS1 Composite components | 95–97 | **3** | **CC-A (`95`), CC-B (`96`), CC-C (`97`)** (ISO/IEC 24723, paired with linear EAN-13 / GS1-128) |
| **Total Registered C API Formats** | **1–100** | **100** | **64 independent symbologies** + **36 variants/conventions/modes/composite components** |

---

## 0. Phase 5 & Phase 6 Newly Implemented Native 2D Decoders (`IDs 91–94` + Macro PDF417)

| ID | C API Identifier | Classification | Standard | Source Files | Independent Validation (ARM64 `68976633`) | Status |
|---:|---|---|---|---|---|---|
| 91 | `BARCODE_FORMAT_DOTCODE` | Independent 2D matrix | AIMD013 Rev. 4.0 | `src/2d/dotcode/dotcode_decoder.{hpp,cpp}`, `src/2d/common/gf_rs.{hpp,cpp}` (`rs_decode_mod113`) | `bwip-js` **5/5** synthetic PGMs (`dotcode_01..05`) | **Implemented with limited verification** (synthetic verified; camera photos pending) |
| 92 | `BARCODE_FORMAT_HAN_XIN` | Independent 2D matrix | ISO/IEC 20830:2021 | `src/2d/hanxin/hanxin_decoder.{hpp,cpp}`, `hanxin_tables.hpp` | `bwip-js` **2/2** + `zint` **4/4** = **6/6** (V1–V3, L1–L4, numeric/text/mixed) | **Implemented with limited verification** (synthetic verified; camera photos pending) |
| 93 | `BARCODE_FORMAT_GRID_MATRIX` | Independent 2D matrix | AIMD014 | `src/2d/gridmatrix/gridmatrix_decoder.{hpp,cpp}`, `gridmatrix_tables.hpp` | `zint` **5/5** (layers 1–2, numeric/upper/lower/mixed/secure 5) | **Implemented with limited verification** (synthetic verified; camera photos pending) |
| 94 | `BARCODE_FORMAT_CODE_ONE` | Independent 2D matrix | AIM USS Code One | `src/2d/codeone/codeone_decoder.{hpp,cpp}` | `bwip-js` **2/2** + `zint` **3/3** = **5/5** (Versions A–C, incl. Decimal & C40/Text) | **Implemented with limited verification** (synthetic verified; camera photos pending) |
| 86 (ext) | Macro PDF417 (`barcode_engine_get_macro_pdf417_info`) | PDF417 extension | ISO/IEC 15438 §5.4.4 | `src/2d/pdf417/pdf417_decoder.{hpp,cpp}`, `src/c_api/barcode_c_api.cpp` | `test_macro_pdf417()` PASS + Zint `macro_pdf_1..2` exact payloads | **Implemented with limited verification** (metadata API + unit test verified) |
| 95 | `BARCODE_FORMAT_GS1_COMPOSITE_CCA` | Composite component | ISO/IEC 24723 | `src/2d/gs1_composite/gs1_composite_decoder.{hpp,cpp}` | `zint` **2/2** (`comp_ean13_cca`, `comp_gs1128_cca`) + linear partner | **Implemented with limited verification** (synthetic verified) |
| 96 | `BARCODE_FORMAT_GS1_COMPOSITE_CCB` | Composite component | ISO/IEC 24723 | `src/2d/gs1_composite/gs1_composite_decoder.{hpp,cpp}`, `micropdf417_decoder.cpp` | `zint` **2/2** (`comp_ean13_ccb`, `comp_gs1128_ccb`) + linear partner | **Implemented with limited verification** (synthetic verified) |
| 97 | `BARCODE_FORMAT_GS1_COMPOSITE_CCC` | Composite component | ISO/IEC 24723 | `src/2d/gs1_composite/gs1_composite_decoder.{hpp,cpp}`, `pdf417_decoder.cpp` | `zint` **1/1** (`comp_gs1128_ccc`) + linear GS1-128 partner | **Implemented with limited verification** (synthetic verified) |

---

## 1. Phase 4 Newly Implemented Native 2D Decoders (`IDs 87–90`)

| ID | C API Identifier | Classification | Standard | Source Files | Independent Validation (ARM64 `68976633`) | Status |
|---:|---|---|---|---|---|---|
| 87 | `BARCODE_FORMAT_COMPACT_PDF417` | Standardized variant | ISO/IEC 15438 §5.2.9 | `src/2d/pdf417/pdf417_decoder.cpp` | `bwip-js` **5/5** (exact payloads), CI `zxing-cpp` + `zint` | **Implemented and independently verified** |
| 88 | `BARCODE_FORMAT_MAXICODE` | Independent 2D matrix | ISO/IEC 16023 | `src/2d/maxicode/maxicode_decoder.{hpp,cpp}` | `zxing_cpp:maxicode-1` **9/9** (Modes 2–6, ECIs, mixed sets, seq 2/3), `bwip-js` **3/3** (Modes 4 & 5); `maxicode-2` camera photos **0/4** | **Implemented and independently verified** (clean/cropped); camera perspective pending |
| 89 | `BARCODE_FORMAT_MICRO_PDF417` | Independent stacked 2D | ISO/IEC 24728 | `src/2d/micropdf417/micropdf417_decoder.{hpp,cpp}` | `bwip-js` **5/5** (exact), `zxing_cpp:micropdf417-1` **4/11** (`1x20`, `1x20-pitch+45`, `2x20`, `MPDF-0`) | **Implemented with limited verification** (clean/45°-pitch pass; rotated/low-res/thick variants pending) |
| 90 | `BARCODE_FORMAT_RMQR_CODE` | Independent 2D matrix | ISO/IEC 23941 | `src/2d/rmqr/rmqr_decoder.{hpp,cpp}` | `bwip-js` **9/9** (R7×43–R17×59, EC M/H), `zxing_cpp:rmqrcode-1` **2/2** non-inverted (`R7x43-H`, `R17x139`); inverted image intercepted by weak 1D fallback | **Implemented and independently verified** (non-inverted) |

---

## 2. Previously Implemented Native 2D Decoders (`IDs 82–86`, preserved)

| ID | C API Identifier | Classification | Standard | Independent Validation (ARM64 `68976633`) | Status |
|---:|---|---|---|---|---|
| 82 | `BARCODE_FORMAT_QR_CODE` | Independent 2D matrix | ISO/IEC 18004 | `bwip-js` **6/6**, `zxing_cpp:qrcode-1` **12/12** | **Implemented and independently verified** |
| 83 | `BARCODE_FORMAT_MICRO_QR_CODE` | Independent 2D matrix | ISO/IEC 18004 | `bwip-js` **4/4**, `zxing_cpp:microqrcode-1` **10/11** (`MQR-needs-br-update` remains unrecovered) | **Implemented and independently verified** |
| 84 | `BARCODE_FORMAT_DATA_MATRIX` | Independent 2D matrix | ISO/IEC 16022 / 21471 | `bwip-js` **5/5**, `zxing_cpp:datamatrix-1` **11/11 valid** (`144x144_wrong` rejected) | **Implemented and independently verified** |
| 85 | `BARCODE_FORMAT_AZTEC_CODE` | Independent 2D matrix | ISO/IEC 24778 | `bwip-js` **4/4**, `zxing_cpp:aztec-1` **12/12** (incl. Runes) | **Implemented and independently verified** |
| 86 | `BARCODE_FORMAT_PDF417` | Independent stacked 2D | ISO/IEC 15438 | `bwip-js` **3/3**, `zxing_cpp:pdf417-1` **11/12** (`03-aliased` remains unrecovered) | **Implemented and independently verified** |

---

| 98 | `BARCODE_FORMAT_QR_CODE_MODEL_1` | Independent 2D matrix | ISO/IEC 18004:2000 Annex M | `src/2d/qr/qr_model1_decoder.{hpp,cpp}` | Standards-based Annex M spec vectors **4/4** (V1 num/alpha/byte, V2 byte) on ARM64 `68976633` | **Implemented with limited verification** (real-world photos pending) |
| 99 | `BARCODE_FORMAT_ULTRACODE` | Independent 2D color matrix | AIMD/TSC15032-43 v0.99c | `src/2d/ultracode/ultracode_decoder.{hpp,cpp}`, `src/c_api/barcode_c_api.cpp` (RGB/RGBA/BGR/BGRA) | `zint` **5/5** (+ 180°) + `bwip-js` **2/2** (**8/8** on ARM64) + multi-stride + negatives | **Implemented and independently verified** (multi-encoder synthetic RGB; camera photos pending) |
| 100 | `BARCODE_FORMAT_JAB_CODE` | Independent 2D color matrix | ISO/IEC 23634:2022 | `src/2d/jabcode/jabcode_decoder.{hpp,cpp}`, `src/c_api/barcode_c_api.cpp` (RGB/RGBA/BGR/BGRA) | Fraunhofer `jabcode` **13/13** (4c, 8c, V1–V2, docked 2-sym, rot90/180/270, 7° tilt, tinted, blurred) + negative grayscale rejected | **Implemented and independently verified** (synthetic RGB; camera photos pending) |

## 3. Researched 2D & Composite Symbologies — Blocked / Not Implemented

| Symbology / Feature | Standard / Spec | Reference Repos | Exact Technical / Legal Blocker | Status |
|---|---|---|---|---|
| Apple App Clip Code | Proprietary Apple circular visual code (`https://` URL ≤128-bit payload) | `rs/appclipcode` (`47939535`, MIT) | Apple publishes only URL rules/generator CLI; decompression requires 1.70 MB of opaque binary frequency tries (`h.data`, `spq.data`, `cpq.data`) extracted from proprietary `URLCompression.framework`; NFC variant carries physical tag unreadable from images | **Blocked (unpublished proprietary spec)** |
| SQRC | DENSO WAVE proprietary | None permissive | Public payload mirrors standard QR Model 2; private data uses proprietary encryption & authorized hardware/SDK keys | **Blocked (proprietary keys)** |
| Frame QR | DENSO WAVE proprietary | None permissive | Custom canvas-area marker layout specification is unpublished and proprietary to DENSO WAVE | **Blocked (proprietary spec)** |
| Datastrip 2D / SuperCode | Legacy/proprietary | None in `third_party/` | No open spec or test vectors available | **Unsupported** |
| Data Matrix ECC 000–140 | Legacy ISO/IEC 16022 | None permissive | Obsolete convolutional ECC | **Unsupported** |

---

## 4. Existing 1D Format Audit (`IDs 1–81`)

All **81** existing 1D/stacked/postal/pharmaceutical format IDs from `v0.0.0` are **preserved unchanged** and continue to pass CI clean-image validation:
- **Independent (49)**: Code 128, Code 39, Code 93, ITF, Standard 2 of 5, IATA 2 of 5, Data Logic 2 of 5, Industrial 2 of 5, Matrix 2 of 5, NEC 2 of 5, Codabar, EAN-13, EAN-8, UPC-A, UPC-E, MSI Plessey, UK Plessey, Plessey (Standard), Code 11, Telepen, Pharmacode One-Track, Pharmacode Two-Track, GS1 DataBar Omni, GS1 DataBar Limited, GS1 DataBar Expanded, GS1 DataBar Stacked, DX Film Edge, FIM, Channel Code, Flattermarken, BC412, POSTNET, PLANET, USPS IMb, Royal Mail RM4SCC, Royal Mail Mailmark, Dutch Post KIX, Australia Post Standard, Japan Post, Korea Post, Brazilian CEPNet, Codablock F, Code 16K, Code 49, Patch Code, Swiss Post, China Post, DAFT, PosiCode.
- **Variants (18)**: Code 32, PZN, ITF-14, ITF-6, EAN-2, EAN-5, GS1 DataBar Truncated, GS1 DataBar Stacked Omni, GS1 DataBar Expanded Stacked, Australia Post Reply Paid/Routing/Redirection, PostBar C10/D22/G12, Singapore Post, Tri-Optic, LOGMARS.
- **Application conventions (11)**: GS1-128, Deutsche Post Identcode, Deutsche Post Leitcode, HIBC Code 39, HIBC Code 128, VIN, DPD, ISBN-13, ISSN, JAN-13, UPU ID-tag (S18).
- **Encoding modes (3)**: Code 39 Extended, Code 93 Extended, Telepen Numeric.
- **Remaining unimplemented 1D candidates**: See [`REMAINING_1D_SYMBOLOGIES.md`](REMAINING_1D_SYMBOLOGIES.md) (Code 93i, Code 2/5 Compressed, Code 2/5 Inverted, and proprietary legacy formats like ADS Anker / Label Code IV–V / IBM Delta Distance A).
