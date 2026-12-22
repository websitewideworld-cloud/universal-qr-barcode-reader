# 2D Barcode Symbology Research

This document surveys the practical 2D and stacked/composite barcode symbology landscape for **Universal QR Barcode Reader**, distinguishing standardized symbologies, variants, encoding modes, and proprietary/restricted profiles.

> **Important distinction**: Application payloads (Wi-Fi, vCard, URL, SMS, email, payment URIs, etc.) are **not** barcode symbologies and are documented separately in [`BARCODE_PAYLOAD_TYPES.md`](BARCODE_PAYLOAD_TYPES.md).

## Status Definitions

| Status | Meaning |
|---|---|
| **Implemented and verified** | Native C++17 decoder in `src/2d/` passing independent test vectors, generator fixtures, negative tests, and CI |
| **Implemented, partially verified** | Native C++17 decoder passing core fixtures with documented gaps or pending edge-case verification |
| **Experimental** | Initial decoder exists; not recommended for production reliance |
| **Planned** | Public specification and open-source reference identified; not yet implemented natively |
| **Not supported** | Proprietary, unstandardized, or lacks public specification / test vectors |

---

## 1. QR Code Family

| Format / Variant | Standard / Spec | Structure & Data Encoding | Error Correction | Public Spec | Open-Source Reference | License | Complexity | Test Images | Native Status |
|---|---|---|---|---|---|---|---|---|---|
| **QR Code Model 2** | ISO/IEC 18004 | Square 21×21 to 177×177 (V1–V40); 3 finder squares + timing + alignment patterns; Numeric, Alphanumeric, Byte, Kanji, ECI, FNC1, Structured Append | Reed–Solomon $GF(2^8)$ (`0x11D`), levels L/M/Q/H (7/15/25/30%) | Yes | ZXing-C++, ZXing Java, quirc | Apache-2.0 / ISC | Medium–High | Abundant (`qrcode-1..4`, `bwip-js`, `zint`) | **Implemented and verified** (`bwip-js` 6/6, `zxing_cpp` 12/12) |
| **Micro QR Code (M1–M4)** | ISO/IEC 18004 | Square 11×11 to 17×17; 1 finder square + 2 timing tracks; Numeric, Alphanumeric (M2–M4), Byte (M3–M4), Kanji (M3–M4) | Reed–Solomon $GF(2^8)$ (`0x11D`), L/M/Q (EC-only M1) | Yes | ZXing-C++, Zint | Apache-2.0 / BSD | Medium | `microqrcode-1`, `bwip-js`, `zint` | **Implemented and verified** (`bwip-js` 4/4, `zxing_cpp` 10/11) |
| **rMQR (Rectangular Micro QR)** | ISO/IEC 23941 | Rectangular 7×43 to 17×139; 1 finder + corner/sub-finder + timing borders; Numeric/Alpha/Byte/Kanji/ECI/FNC1 | Reed–Solomon $GF(2^8)$ (`0x11D`), M/H | Yes | ZXing-C++, Zint | Apache-2.0 / BSD | High | `rmqrcode-1`, `bwip-js`, `zint` | **Planned** |
| **QR Code Model 1** | JIS X 0510 (legacy) | Square 21×21 to 73×73 (V1–V14); no alignment patterns, different module placement & format info | Reed–Solomon $GF(2^8)$ (`0x11D`) | Yes (legacy) | ZXing-C++ (limited) | Apache-2.0 | Medium | Rare (`zint` optional) | **Planned** |
| **SQRC / Frame QR** | DENSO WAVE proprietary | Extended/encrypted/framed QR profiles | Proprietary extensions | Partial / Proprietary | None permissive | Proprietary | High | Very rare | **Not supported** |

*QR features treated as decoding capabilities (not separate symbologies)*: Structured Append, ECI, FNC1/GS1 QR, error correction levels L/M/Q/H, mask patterns 0–7, Numeric/Alphanumeric/Byte/Kanji modes.

---

## 2. Data Matrix Family

| Format / Variant | Standard / Spec | Structure & Data Encoding | Error Correction | Public Spec | Open-Source Reference | License | Complexity | Test Images | Native Status |
|---|---|---|---|---|---|---|---|---|---|
| **Data Matrix ECC 200 (Square)** | ISO/IEC 16022 | Square 10×10 to 144×144; solid L-finder + dashed timing border; ASCII, C40, Text, X12, EDIFACT, Base256, FNC1, ECI | Reed–Solomon $GF(2^8)$ (`0x12D`, fcr=1) | Yes | ZXing-C++, libdmtx | Apache-2.0 / BSD-2 | Medium–High | Abundant (`datamatrix-1..5`, `bwip-js`, `zint`) | **Implemented and verified** (`bwip-js` 5/5, `zxing_cpp` 10/11 valid) |
| **Data Matrix ECC 200 (Rectangular)** | ISO/IEC 16022 | 8×18, 8×32, 12×26, 12×36, 16×36, 16×48 | Reed–Solomon $GF(2^8)$ (`0x12D`, fcr=1) | Yes | ZXing-C++, libdmtx | Apache-2.0 / BSD-2 | Medium | `datamatrix-*`, `bwip-js`, `zint` | **Implemented and verified** |
| **DMRE (Rectangular Extension)** | ISO/IEC 21471 | Extended rectangular shapes (8×48..26×64) | Reed–Solomon $GF(2^8)$ (`0x12D`, fcr=1) | Yes | ZXing-C++, Zint | Apache-2.0 / BSD | Low (on top of DM) | `bwip-js`, `zint` | **Implemented and verified** (`bwip-js` 8×48 PASS) |
| **GS1 Data Matrix** | GS1 General Specs | FNC1 in first codeword position of ECC 200 | Same as ECC 200 | Yes | ZXing-C++ | Apache-2.0 | Low (profile) | `bwip-js`, `zint` | **Supported as profile of Data Matrix** |
| **Data Matrix ECC 000–140** | Legacy ISO/IEC 16022 | Obsolete convolutional ECC | Legacy | Legacy | Rare | — | High | Very rare | **Not supported** |

---

## 3. Aztec Code Family

| Format / Variant | Standard / Spec | Structure & Data Encoding | Error Correction | Public Spec | Open-Source Reference | License | Complexity | Test Images | Native Status |
|---|---|---|---|---|---|---|---|---|---|
| **Aztec Compact (1–4 layers)** | ISO/IEC 24778 | 15×15 to 27×27; 9×9 bullseye + orientation corners; Upper, Lower, Mixed, Punct, Digit, Byte, FNC1, ECI | Reed–Solomon $GF(2^6)$/$GF(2^8)$ | Yes | ZXing-C++, ZXing Java | Apache-2.0 | Medium–High | `aztec-1..2`, `bwip-js`, `zint` | **Implemented and verified** (`bwip-js` 4/4, `zxing_cpp` 12/12) |
| **Aztec Full Range (1–32 layers)** | ISO/IEC 24778 | 19×19 to 151×151; 13×13 bullseye + reference grid every 16 modules | Reed–Solomon $GF(2^6)$/$GF(2^8)$/$GF(2^{10})$/$GF(2^{12})$ | Yes | ZXing-C++, ZXing Java | Apache-2.0 | High | `aztec-1..2`, `bwip-js`, `zint` | **Implemented and verified** |
| **Aztec Runes** | ISO/IEC 24778 | 11×11 compact bullseye encoding single byte `0..255` | Reed–Solomon $GF(2^4)$ (`0x13`) | Yes | ZXing-C++, ZXing Java | Apache-2.0 | Low (on top of Aztec) | `aztec-*`, `bwip-js` | **Implemented and verified** (`bwip-js` `042` PASS) |

---

## 4. PDF417 Family (Stacked 2D)

| Format / Variant | Standard / Spec | Structure & Data Encoding | Error Correction | Public Spec | Open-Source Reference | License | Complexity | Test Images | Native Status |
|---|---|---|---|---|---|---|---|---|---|
| **PDF417** | ISO/IEC 15438 | 3–90 rows, 1–30 data columns; 17-module codewords, start/stop + left/right row indicators; Text, Byte, Numeric compaction, ECI, Macro | Reed–Solomon mod-929, levels 0–8 (2–512 codewords) | Yes | ZXing-C++, ZXing Java | Apache-2.0 | High | `pdf417-1..3`, `bwip-js`, `zint` | **Implemented and verified** (`bwip-js` 3/3, `zxing_cpp` 9/12) |
| **Compact / Truncated PDF417** | ISO/IEC 15438 | Omits right row indicator + trailing stop bar | Reed–Solomon mod-929 | Yes | ZXing-C++, ZXing Java | Apache-2.0 | Low (on top of PDF417) | `pdf417-*`, `bwip-js`, `zint` | **Planned** (standard PDF417 verified; truncated variant pending) |
| **MicroPDF417** | ISO/IEC 24728 | 1–4 columns, 4–44 rows; 2-column/1-column RAP markers | Reed–Solomon mod-929 | Yes | ZXing-C++, Zint | Apache-2.0 / BSD | High | `micropdf417-1`, `bwip-js`, `zint` | **Planned** |
| **Macro PDF417** | ISO/IEC 15438 | Multi-symbol linking metadata (`928` marker) | Same as PDF417 | Yes | ZXing-C++ | Apache-2.0 | Low (metadata) | `pdf417-*` | **Planned** |

---

## 5. Other 2D Matrix Symbologies

| Format | Standard / Spec | Structure & ECC | Public Spec | Reference | License | Complexity | Test Images | Native Status |
|---|---|---|---|---|---|---|---|---|
| **MaxiCode** | ISO/IEC 16023 | Fixed hexagonal 33×30 grid + bullseye; RS $GF(2^6)$ | Yes | ZXing-C++, ZXing Java | Apache-2.0 | High | `maxicode-1..2`, `bwip-js`, `zint` | **Planned** |
| **DotCode** | AIM DotCode | Rectangular dot matrix (checkerboard array); RS mod-113 | Yes | Zint (gen) | BSD | High | `bwip-js`, `zint` | **Planned** |
| **Han Xin Code** | ISO/IEC 20830 / GB/T 21049 | 4 L-shaped finder corners; RS $GF(2^8)$ | Yes | Zint (gen) | BSD | High | `bwip-js`, `zint` | **Planned** |
| **Grid Matrix** | AIM Grid Matrix | Checkerboard macro-module grid; RS $GF(2^8)$ | Yes | Zint (gen) | BSD | High | `zint` | **Planned** |
| **Code One** | AIM Code One | Horizontal finder bars; RS $GF(2^8)$ | Yes | Zint (gen) | BSD | High | `bwip-js`, `zint` | **Planned** |
| **Ultracode** | AIM Ultracode | Color 2D matrix; RS mod-283 | Yes | Zint (gen) | BSD | Very High | `zint` | **Not supported** |
| **JAB Code** | ISO/IEC 23634 | Polychrome 2D matrix (4/8 colors); LDPC | Yes | Fraunhofer reference | LGPL-2.1 | Very High | Rare | **Not supported** |

---

## 6. Stacked Linear & Composite Symbologies

| Format | Classification | Standard / Spec | Current Status in This Repo |
|---|---|---|---|
| **Codablock F** | Stacked 1D | AIM Codablock F | Already implemented (`BARCODE_FORMAT_CODABLOCK_F = 55`) |
| **Code 16K** | Stacked 1D | AIM Code 16K | Already implemented (`BARCODE_FORMAT_CODE_16K = 56`) |
| **Code 49** | Stacked 1D | AIM Code 49 | Already implemented (`BARCODE_FORMAT_CODE_49 = 57`) |
| **GS1 DataBar Stacked / Omni / Expanded Stacked** | Stacked 1D | ISO/IEC 24724 | Already implemented (IDs `44`, `51`, `52`) |
| **GS1 Composite (CC-A / CC-B / CC-C)** | Composite (1D + MicroPDF/PDF417) | ISO/IEC 24723 | **Planned** (requires MicroPDF417/CC decoding) |
| **EAN/UPC Composite** | Composite (EAN/UPC + CC-A/CC-B) | ISO/IEC 24723 | **Planned** |

---

## 7. Implementation Architecture (`src/2d/`)

```
src/2d/
├── common/
│   ├── bit_matrix.hpp          # Compact row-major binary matrix
│   ├── bit_reader.hpp          # MSB-first bitstream reader
│   ├── adaptive_threshold.*    # Otsu + integral-image local binarizer
│   ├── perspective_transform.* # 3x3 homography solver + grid sampler
│   └── gf_rs.*                 # General Reed-Solomon over GF(2^m) & GF(929)
├── qr/                         # QR Code Model 2 + Micro QR (M1-M4)
├── datamatrix/                 # Data Matrix ECC 200 (Square + Rect + DMRE)
├── aztec/                      # Aztec Compact, Full Range, and Runes
└── pdf417/                     # PDF417 Standard & Compact/Truncated
```

All 2D modules are original, zero-dependency C++17 implementations sharing the same `barcode::GrayImageView` input and `barcode::DecodedSymbol` output pipeline as the existing 81 1D decoders.
