# Canonical Barcode Symbology Registry

This registry is the single source of truth for all **91 registered C API format identifiers** (`include/barcode/barcode_types.h`, IDs `1..91`), separating **independent symbologies** from **variants**, **application conventions**, and **character encoding modes**.

## Summary Counts
- **1D Registered Formats (IDs 1–81)**: 81 (49 independent symbologies, 18 variants, 11 application conventions, 3 character encoding modes)
- **2D Registered Formats (IDs 82–91)**: 10 (9 independent symbologies + 1 standardized variant Compact PDF417)
- **Total Registered C API Formats**: **91** (**58 independent symbologies** + **33 variants/conventions/modes**)

## 1. Independent 1D Symbologies (49)
Code 128, Code 39, Code 93, Interleaved 2 of 5 (ITF), Standard Code 2 of 5, IATA Code 2 of 5, Data Logic Code 2 of 5, Industrial Code 2 of 5, Matrix 2 of 5, NEC Code 2 of 5, Codabar, EAN-13, EAN-8, UPC-A, UPC-E, MSI Plessey, UK Plessey, Plessey (Standard), Code 11, Telepen, Pharmacode One-Track, Pharmacode Two-Track, GS1 DataBar Omnidirectional, GS1 DataBar Limited, GS1 DataBar Expanded, GS1 DataBar Stacked, DX Film Edge, FIM, Channel Code, Flattermarken, BC412, USPS POSTNET, USPS PLANET, USPS Intelligent Mail (IMb), Royal Mail RM4SCC, Royal Mail Mailmark, Dutch Post KIX, Australia Post 4-State, Japan Post 4-State, Korea Post, Brazilian CEPNet, Codablock F, Code 16K, Code 49, Patch Code, Swiss Post 4-State, China Post, DAFT, PosiCode.

## 2. 1D Symbology Variants (18)
Code 32, PZN, ITF-14, ITF-6, EAN-2 Supplement, EAN-5 Supplement, GS1 DataBar Truncated, GS1 DataBar Stacked Omnidirectional, GS1 DataBar Expanded Stacked, Australia Post Reply Paid, Australia Post Routing, Australia Post Redirection, PostBar C10, PostBar D22, PostBar G12, Singapore Post 4-State, Tri-Optic Code 39, LOGMARS.

## 3. 1D Application Conventions (11)
GS1-128, Deutsche Post Identcode, Deutsche Post Leitcode, HIBC LIC (Code 39), HIBC LIC (Code 128), VIN (Code 39), DPD, ISBN-13, ISSN, JAN-13, UPU ID-tag (S18).

## 4. 1D Character Encoding Modes (3)
Code 39 Extended, Code 93 Extended, Telepen Numeric.

## 5. Native 2D Symbologies (10 — IDs 82–91)

| ID | C API Format Identifier | Standard | Implemented Scope | Validation Evidence (Android ARM64) | Status |
|---:|---|---|---|---|---|
| 82 | `BARCODE_FORMAT_QR_CODE` | ISO/IEC 18004 | Model 2 V1–V40, EC L/M/Q/H, masks 0–7, Numeric/Alpha/Byte/Kanji/Hanzi/ECI/FNC1/Structured Append | `bwip-js` **6/6**, `zxing_cpp:qrcode-1` **12/12** | **Implemented and verified** |
| 83 | `BARCODE_FORMAT_MICRO_QR_CODE` | ISO/IEC 18004 | M1–M4, EC L/M/Q, Numeric/Alpha/Byte/Kanji | `bwip-js` **4/4**, `zxing_cpp:microqrcode-1` **10/11** | **Implemented and verified** |
| 84 | `BARCODE_FORMAT_DATA_MATRIX` | ISO/IEC 16022 / 21471 | ECC 200 Square (10×10–144×144), Rectangular (8×18–16×48), DMRE (8×48–26×64), ASCII/C40/Text/X12/EDIFACT/Base256/FNC1/ECI | `bwip-js` **5/5**, `zxing_cpp:datamatrix-1` **10/11 valid** (`144x144_wrong` rejected) | **Implemented and verified** |
| 85 | `BARCODE_FORMAT_AZTEC_CODE` | ISO/IEC 24778 | Compact (1–4), Full Range (1–32), Aztec Runes, Upper/Lower/Mixed/Punct/Digit/Byte/FNC1/ECI | `bwip-js` **4/4**, `zxing_cpp:aztec-1` **12/12** | **Implemented and verified** |
| 86 | `BARCODE_FORMAT_PDF417` | ISO/IEC 15438 | Standard PDF417, EC 0–8, RS mod-929 with erasures, Text/Byte/Numeric compaction, 0°/90°/180°/270° | `bwip-js` **3/3**, `zxing_cpp:pdf417-1` **11/12** | **Implemented and verified** |
| 87 | `BARCODE_FORMAT_COMPACT_PDF417` | ISO/IEC 15438 §5.2.9 | Compact/Truncated PDF417 variant (omits right row indicator + trailing stop pattern) | `bwip-js` **5/5** | **Implemented and verified** |
| 88 | `BARCODE_FORMAT_MAXICODE` | ISO/IEC 16023 | Fixed 30×33 hexagonal grid, Modes 2–6, $GF(2^6)$ RS, Sets A–E, ECI | `zxing_cpp:maxicode-1` **9/9**, `bwip-js` **3/3** | **Implemented and verified** |
| 89 | `BARCODE_FORMAT_MICRO_PDF417` | ISO/IEC 24728 | 1–4 cols, 4–44 rows (34 variants), LRAP/CRAP/RRAP, RS mod-929 | `bwip-js` **5/5**, `zxing_cpp:micropdf417-1` **4/11** | **Implemented with limited verification** |
| 90 | `BARCODE_FORMAT_RMQR_CODE` | ISO/IEC 23941 | All 32 sizes (R7×43–R17×139), EC M/H, BCH(18,6) format info, Numeric/Alpha/Byte/Kanji/ECI/FNC1 | `bwip-js` **9/9**, `zxing_cpp:rmqrcode-1` **2/2** non-inverted | **Implemented and verified** |
| 91 | `BARCODE_FORMAT_DOTCODE` | AIMD013 Rev. 4.0 | Connected-component dot grid sampler, even/odd folding, 6 corner dots, masks 0–3, $GF(113)$ RS w/ erasures, Code Sets A/B/C + Binary | `bwip-js` **5/5** synthetic PGMs on ARM64 | **Implemented with limited verification** (synthetic verified; camera photos pending) |

> **Application payloads** (Wi-Fi, vCard, MeCard, URL, SMS, email, payment URIs, etc.) are **not** registered as separate format IDs. See [`BARCODE_PAYLOAD_TYPES.md`](BARCODE_PAYLOAD_TYPES.md).
> **Researched, not yet implemented**: QR Model 1, Macro PDF417, Han Xin, Grid Matrix, Code One, GS1/EAN Composite. See [`COMPLETE_SYMBOLOGY_AUDIT.md`](COMPLETE_SYMBOLOGY_AUDIT.md) and [`2D_BARCODE_SYMBOLOGY_RESEARCH.md`](2D_BARCODE_SYMBOLOGY_RESEARCH.md).
