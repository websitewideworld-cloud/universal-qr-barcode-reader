# Complete Symbology Audit (Phase 5 — `main` above `v0.1.0`)

This audit classifies all **91 registered C API identifiers** (`include/barcode/barcode_types.h`, IDs `1..91`) plus researched missing symbologies, strictly separating **independent decodable symbologies** from **standardized variants**, **application conventions**, **encoding modes**, and **unimplemented/unsupported formats**.

> **Verification rule**: A format is marked **Implemented and independently verified** only when an original native C++17 decoder exists in `src/`, returns the exact payload and format ID through the public C API, and passes independent third-party/generator fixtures and negative controls.

## Summary Counts

| Category | Registered IDs | Count | Notes |
|---|---:|---:|---|
| Independent 1D/stacked/postal symbologies | 1–81 (subset) | **49** | Preserved unchanged from `v0.0.0` |
| 1D standardized variants | 1–81 (subset) | **18** | Preserved unchanged from `v0.0.0` |
| 1D application conventions | 1–81 (subset) | **11** | Preserved unchanged from `v0.0.0` |
| 1D character encoding modes | 1–81 (subset) | **3** | Preserved unchanged from `v0.0.0` |
| Independent 2D/stacked symbologies | 82–86, 88–91 | **9** | QR, Micro QR, Data Matrix, Aztec, PDF417, **MaxiCode**, **MicroPDF417**, **rMQR**, **AIM DotCode** |
| 2D standardized variant | 87 | **1** | **Compact / Truncated PDF417** (ISO/IEC 15438 §5.2.9) |
| **Total Registered C API Formats** | **1–91** | **91** | **58 independent symbologies** + **33 variants/conventions/modes** |

---

## 0. Phase 5 Newly Implemented Native 2D Decoder (`ID 91`)

| ID | C API Identifier | Classification | Standard | Source Files | Independent Validation (ARM64 `68976633`) | Status |
|---:|---|---|---|---|---|---|
| 91 | `BARCODE_FORMAT_DOTCODE` | Independent 2D matrix | AIMD013 Rev. 4.0 | `src/2d/dotcode/dotcode_decoder.{hpp,cpp}`, `src/2d/common/gf_rs.{hpp,cpp}` (`rs_decode_mod113`) | `bwip-js` **5/5** synthetic PGMs (`HELLO DOTCODE 2026`, `12345678901234567890`, `AB12`, `Universal QR Barcode Reader DotCode test!`, `DOT-CODE-99`); covers even/odd folding, corner dots, Masks 0/1/2, Code Sets B/C, Shift/Latch | **Implemented with limited verification** (synthetic `bwip-js` verified; physical camera photos pending) |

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

## 3. Researched 2D & Composite Symbologies — Not Yet Implemented

| Symbology | Standard / Spec | Reference Repos | Feasibility / Blocker | Status |
|---|---|---|---|---|
| QR Code Model 1 | JIS X 0510 (legacy) | `zxing_cpp` (Apache-2.0) | Rare legacy format; no dedicated independent test set in `third_party/` | **Researched but not implemented** |
| Macro PDF417 | ISO/IEC 15438 §5.4.4 | `zxing_cpp` (Apache-2.0) | Multi-symbol linking metadata (`928` marker) | **Researched but not implemented** |
| Han Xin Code | ISO/IEC 20830 / GB/T 21049 | `zint` (gen), `bwip-js` (gen) | Complex 4-corner L-finder + multi-mode; no decoder in `third_party/` | **Researched but not implemented** |
| Grid Matrix | AIM Grid Matrix | `zint` (gen) | Sparse public test vectors | **Researched but not implemented** |
| Code One | AIM Code One | `zint` (gen), `bwip-js` (gen) | Sparse independent test vectors | **Researched but not implemented** |
| GS1 Composite (CC-A/B/C) | ISO/IEC 24723 | `zint` (gen), `bwip-js` (gen) | Requires pairing 1D DataBar/EAN/GS1-128 with MicroPDF417/CC | **Researched but not implemented** |
| Ultracode | AIM Ultracode | `zint` (gen) | Color 2D matrix; very high complexity | **Unsupported** |
| JAB Code | ISO/IEC 23634 | Fraunhofer ref (**LGPL-2.1**) | Polychrome LDPC; LGPL reference excluded | **Unsupported** |
| SQRC / Frame QR | DENSO WAVE proprietary | None permissive | Proprietary extensions | **Unsupported** |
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
