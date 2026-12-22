# Open-Source 1D Barcode Decoder Comparison Matrix

This matrix compares the **Universal QR Barcode Reader** (`include/barcode/barcode_types.h`, 81 registered C API 1D formats; 2D/QR planned) against major open-source barcode decoder and generator reference implementations.

## Reference Projects Audited

| Project | Repository | Primary Role | License |
|---|---|---|---|
| **ZXing-C++** | `https://github.com/zxing-cpp/zxing-cpp` | Reference 1D/2D reader & writer (v3+ uses Zint for writing) | Apache-2.0 |
| **ZXing Java** | `https://github.com/zxing/zxing` | Reference 1D/2D reader & writer | Apache-2.0 |
| **ZBar** | `https://github.com/mchehab/zbar` | Reference 1D/QR reader | LGPL-2.1 |
| **Zint** | `https://github.com/zint/zint` | Reference 1D/2D encoder (50+ symbologies; generator only) | BSD-3-Clause |
| **ReportLab** | `reportlab.graphics.barcode` | Independent Python barcode encoder | BSD |
| **Dart `barcode`** | `https://pub.dev/packages/barcode` (v2.2.9) | Independent Dart barcode encoder | Apache-2.0 |
| **AnyDCode** | `https://github.com/KarpelesLab/anydcode` | Multi-symbology decoder/encoder research reference | MIT/Apache-2.0 |
| **JS_Barcode_Universal** | `https://github.com/Sythos/JS_Barcode_Universal` | Multi-symbology JS encoder/decoder research reference | MIT |
| **BoofCV** | `https://github.com/lessthanoptimal/BoofCV` | Java vision/barcode reader (EAN/UPC, Code 39, Code 128, ITF, Codabar) | Apache-2.0 |
| **Rxing** | `https://github.com/rxing-core/rxing` | Rust port of ZXing (1D/2D reader & writer) | Apache-2.0 |
| **Quagga2** | `https://github.com/ericblade/quagga2` | JS 1D reader (Code 128, Code 39, EAN/UPC, Codabar, ITF, Code 93) | MIT |

## Symbology Family Coverage Comparison

| Symbology Family | Universal QR (Ours, 1D baseline) | ZXing-C++ Reader | ZBar Reader | Rxing Reader | Zint Generator |
|---|---|---|---|---|---|
| Code 128 / GS1-128 | Native C++ (Image Verified) | Yes | Yes | Yes | Yes |
| Code 39 / Extended / LOGMARS / VIN / HIBC | Native C++ (Image Verified) | Yes | Yes | Yes | Yes |
| Code 93 / Extended | Native C++ (Image Verified) | Yes | Yes | Yes | Yes |
| EAN-13 / EAN-8 / UPC-A / UPC-E / ISBN / JAN | Native C++ (Image Verified) | Yes | Yes | Yes | Yes |
| EAN-2 / EAN-5 Supplements | Native C++ (Image Verified) | Yes | Yes | Yes | Yes |
| ITF / ITF-14 / Identcode / Leitcode | Native C++ (Image Verified) | Yes | Yes | Yes | Yes |
| Code 2 of 5 (IATA, Industrial, Std, DataLogic, Matrix, NEC) | Native C++ (All 6 Image Verified) | Partial | Partial | Partial | Yes |
| Codabar | Native C++ (Image Verified) | Yes | Yes | Yes | Yes |
| Plessey / MSI Plessey / UK Plessey | Native C++ (Image Verified) | No (MSI partial) | No | No | Yes |
| Code 11 | Native C++ (Image Verified) | No | No | No | Yes |
| Telepen / Telepen Numeric | Native C++ (Image Verified) | Partial | No | Yes | Yes |
| Pharmacode 1-Track / 2-Track | Native C++ (Image Verified) | No | No | No | Yes |
| GS1 DataBar (Omni, Ltd, Exp, Stacked) | Native C++ (Image Verified) | Yes | Yes | Yes | Yes |
| Postal 4-State (RM4SCC, KIX, AusPost, JapanPost, IMb, Mailmark, PostBar, UPU S18d) | Native C++ (All Image Verified) | No | No | No | Yes |
| Postal Height (POSTNET, PLANET, CEPNet, FIM) | Native C++ (Image Verified) | No | No | No | Yes |
| Stacked 1D (Codablock F, Code 16K, Code 49) | Native C++ (Image Verified) | No | No | No | Yes |
| Industrial (Code 32, PZN, BC412, Channel, Flattermarken, Patch, DX, PosiCode) | Native C++ (All 8 Image Verified) | Partial | No | No | Yes |
