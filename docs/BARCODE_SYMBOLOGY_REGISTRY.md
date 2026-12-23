# Canonical Barcode Symbology Registry

This registry is the single source of truth for all **100 registered C API format identifiers** (`include/barcode/barcode_types.h`, IDs `1..100`), separating **independent symbologies** from **variants**, **application conventions**, and **character encoding modes**.

## Summary Counts
- **1D Registered Formats (IDs 1–81)**: 81 (49 independent symbologies, 18 variants, 11 application conventions, 3 character encoding modes)
- **2D / Composite / Color Registered Formats (IDs 82–100)**: 19 (15 independent 2D/color symbologies + 1 standardized variant Compact PDF417 + 3 GS1 Composite component types CC-A/CC-B/CC-C)
- **Total Registered C API Formats**: **100** (**64 independent symbologies** + **36 variants/conventions/modes/composite components**)

## 1. Independent 1D Symbologies (49)
Code 128, Code 39, Code 93, Interleaved 2 of 5 (ITF), Standard Code 2 of 5, IATA Code 2 of 5, Data Logic Code 2 of 5, Industrial Code 2 of 5, Matrix 2 of 5, NEC Code 2 of 5, Codabar, EAN-13, EAN-8, UPC-A, UPC-E, MSI Plessey, UK Plessey, Plessey (Standard), Code 11, Telepen, Pharmacode One-Track, Pharmacode Two-Track, GS1 DataBar Omnidirectional, GS1 DataBar Limited, GS1 DataBar Expanded, GS1 DataBar Stacked, DX Film Edge, FIM, Channel Code, Flattermarken, BC412, USPS POSTNET, USPS PLANET, USPS Intelligent Mail (IMb), Royal Mail RM4SCC, Royal Mail Mailmark, Dutch Post KIX, Australia Post 4-State, Japan Post 4-State, Korea Post, Brazilian CEPNet, Codablock F, Code 16K, Code 49, Patch Code, Swiss Post 4-State, China Post, DAFT, PosiCode.

## 2. 1D Symbology Variants (18)
Code 32, PZN, ITF-14, ITF-6, EAN-2 Supplement, EAN-5 Supplement, GS1 DataBar Truncated, GS1 DataBar Stacked Omnidirectional, GS1 DataBar Expanded Stacked, Australia Post Reply Paid, Australia Post Routing, Australia Post Redirection, PostBar C10, PostBar D22, PostBar G12, Singapore Post 4-State, Tri-Optic Code 39, LOGMARS.

## 3. 1D Application Conventions (11)
GS1-128, Deutsche Post Identcode, Deutsche Post Leitcode, HIBC LIC (Code 39), HIBC LIC (Code 128), VIN (Code 39), DPD, ISBN-13, ISSN, JAN-13, UPU ID-tag (S18).

## 4. 1D Character Encoding Modes (3)
Code 39 Extended, Code 93 Extended, Telepen Numeric.

## 5. Native 2D, Composite & Color Symbologies (19 — IDs 82–100)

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
| 90 | `BARCODE_FORMAT_RMQR_CODE` | ISO/IEC 23941 | All 32 sizes (R7×43–R17×139), EC M/H, BCH(18,6) format info, Numeric/Alpha/Byte/Kanji/ECI/FNC1, inverted | `bwip-js` **9/9**, `zxing_cpp:rmqrcode-1` **3/3** (incl. inverted) | **Implemented and verified** |
| 91 | `BARCODE_FORMAT_DOTCODE` | AIMD013 Rev. 4.0 | Connected-component dot grid sampler, even/odd folding, 6 corner dots, masks 0–3, $GF(113)$ RS w/ erasures, Code Sets A/B/C + Binary | `bwip-js` **5/5** synthetic PGMs on ARM64 | **Implemented with limited verification** (synthetic verified; camera photos pending) |
| 92 | `BARCODE_FORMAT_HAN_XIN` | ISO/IEC 20830:2021 | V1–V84, 4-corner finders, $GF(2^4)$ fn info RS, masks 0–3, 13-stripe de-interleave, $GF(2^8)$ (`0x163`) RS, Numeric/Text/Byte/Chinese/GB18030/ECI | `bwip-js` **2/2** + `zint` **4/4** (**6/6** on ARM64) | **Implemented with limited verification** (synthetic verified; camera photos pending) |
| 93 | `BARCODE_FORMAT_GRID_MATRIX` | AIMD014 | Layers 1–13, checkerboard framing, layer-ID ECC, spiral ring extraction, $GF(2^7)$ (`0x89`) RS, Chinese/Numeric/Lower/Upper/Mixed/Byte/ECI | `zint` **5/5** on ARM64 | **Implemented with limited verification** (synthetic verified; camera photos pending) |
| 94 | `BARCODE_FORMAT_CODE_ONE` | AIM USS Code One | Versions A–H (`18×16`–`134×148`), central finder, $GF(2^8)$ (`0x12D`, `fcr=0`) RS, ASCII/C40/Text/EDI/Byte/Decimal | `bwip-js` **2/2** + `zint` **3/3** (**5/5** on ARM64) | **Implemented with limited verification** (synthetic verified; camera photos pending) |
| 95 | `BARCODE_FORMAT_GS1_COMPOSITE_CCA` | ISO/IEC 24723 | All 17 CC-A variants, base-928 unpack, GF(929) RS, GS1 Method `0`/`10`, linear partner re-scan | `zint` **2/2** (EAN-13 + GS1-128) | **Implemented with limited verification** (synthetic verified) |
| 96 | `BARCODE_FORMAT_GS1_COMPOSITE_CCB` | ISO/IEC 24723 | MicroPDF417 codeword `920` linkage, GS1 Method `0`/`10`, linear partner re-scan | `zint` **2/2** (EAN-13 + GS1-128) | **Implemented with limited verification** (synthetic verified) |
| 97 | `BARCODE_FORMAT_GS1_COMPOSITE_CCC` | ISO/IEC 24723 | PDF417 codeword `920` linkage, GS1 Method `0`/`10`, linear GS1-128 partner re-scan | `zint` **1/1** (GS1-128) | **Implemented with limited verification** (synthetic verified) |
| 98 | `BARCODE_FORMAT_QR_CODE_MODEL_1` | ISO/IEC 18004:2000 Annex M | V1–V14, BCH(15,5) mask `0x2825`, 2×4/4×2 tiles, back-to-back data/EC blocks, Numeric/Alpha/Byte/Kanji | Annex M spec vectors **4/4** (V1 num/alpha/byte, V2 byte) | **Implemented with limited verification** (spec vectors verified; real-world photos pending) |
| 99 | `BARCODE_FORMAT_ULTRACODE` | AIMD/TSC15032-43 v0.99c | Color-preserving RGB/RGBA/BGR/BGRA, C/M/Y/G + K/W, `kUltTiles[285]`, $GF(283)$ RS w/ erasures, 8-bit/ASCII/digits/URL prefixes, 180° | `zint` **5/5** (+ 180°) + `bwip-js` **2/2** (**8/8** on ARM64) | **Implemented and independently verified** (multi-encoder synthetic RGB; camera photos pending) |
| 100 | `BARCODE_FORMAT_JAB_CODE` | ISO/IEC 23634:2022 | Color-preserving RGB/RGBA/BGR/BGRA, 4–64 colors, LDPC ECC, 8 masks, docked slave symbols, 0°/90°/180°/270° + `PerspectiveTransform` | Fraunhofer `jabcode` **13/13** (4c, 8c, docked 2-sym, rot90/180/270, 7° tilt, tinted, blurred) + negative | **Implemented and independently verified** (synthetic RGB; camera photos pending) |

> **Application payloads** (Wi-Fi, vCard, MeCard, URL, SMS, email, payment URIs, App Clip invocation URLs, etc.) are **not** registered as separate format IDs. See [`BARCODE_PAYLOAD_TYPES.md`](BARCODE_PAYLOAD_TYPES.md).
> **Blocked (proprietary / unpublished specs)**: SQRC (proprietary keys), Frame QR (unpublished canvas spec), Apple App Clip Code (unpublished spec + requires opaque 1.7 MB compression tables + NFC unreadable from image). See [`COMPLETE_SYMBOLOGY_AUDIT.md`](COMPLETE_SYMBOLOGY_AUDIT.md).
