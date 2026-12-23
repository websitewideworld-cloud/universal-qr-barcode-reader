# Universal QR Barcode Reader

[![CI](https://github.com/websitewideworld-cloud/universal-qr-barcode-reader/actions/workflows/ci.yml/badge.svg)](https://github.com/websitewideworld-cloud/universal-qr-barcode-reader/actions/workflows/ci.yml)
[![Code Quality](https://github.com/websitewideworld-cloud/universal-qr-barcode-reader/actions/workflows/code-quality.yml/badge.svg)](https://github.com/websitewideworld-cloud/universal-qr-barcode-reader/actions/workflows/code-quality.yml)
[![License & Hygiene](https://github.com/websitewideworld-cloud/universal-qr-barcode-reader/actions/workflows/license-check.yml/badge.svg)](https://github.com/websitewideworld-cloud/universal-qr-barcode-reader/actions/workflows/license-check.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)

A standalone, **zero-dependency native C++17 1D + 2D barcode decoding engine** with a stable **C11 public API** (`include/barcode/`), supporting **100 registered formats**: **81 1D/stacked/postal/pharmaceutical formats** plus **19 native 2D/composite/color formats** (**QR Code Model 2**, **Micro QR Code**, **Data Matrix ECC 200 / Rect / DMRE**, **Aztec Code / Runes**, **PDF417** + **Macro PDF417 metadata**, **Compact/Truncated PDF417**, **MaxiCode**, **MicroPDF417**, **rMQR Code**, **AIM DotCode**, **Han Xin Code**, **Grid Matrix**, **Code One**, **GS1 Composite CC-A / CC-B / CC-C**, **QR Code Model 1**, **AIM Ultracode**, and **JAB Code**).

> **Status (Phase 8 on `main`, above `v0.1.0`)**: Native 1D (`1..81`), 2D (`82..94`), **GS1 Composite CC-A/B/C (`95..97`)**, **QR Code Model 1 (`98`)**, **AIM Ultracode (`99`, color-preserving)**, and **JAB Code (`100`, color-preserving, MIT ISO/IEC 23634)** decoders are implemented with zero third-party runtime dependencies (**64 independent symbologies + 36 variants/conventions/modes/composite components**). **Blocked by proprietary/unpublished specifications**: SQRC (proprietary keys), Frame QR (unpublished canvas spec), Apple App Clip Code (unpublished ring spec + opaque 1.7 MB compression tables). See [COMPLETE_SYMBOLOGY_AUDIT.md](docs/COMPLETE_SYMBOLOGY_AUDIT.md), [2D_BARCODE_SYMBOLOGY_RESEARCH.md](docs/2D_BARCODE_SYMBOLOGY_RESEARCH.md), and [CHANGELOG.md](CHANGELOG.md).

## Key Features

- **Zero runtime third-party dependencies**: Pure C11/C++17 standard library core with shared Reed–Solomon decoders over $GF(2^m)$ and $GF(929)$.
- **100 registered `BARCODE_FORMAT_*` formats**:
  - **81 1D formats**: 49 independent symbologies, 18 variants, 11 application conventions, and 3 character encoding modes.
  - **19 native 2D/composite/color formats**: QR Code Model 2 (V1–V40, L/M/Q/H), Micro QR (M1–M4), Data Matrix ECC 200 (Square + Rect + DMRE), Aztec Code (Compact + Full + Runes), PDF417 (standard + Macro PDF417 `928`/`923`/`922` metadata API, mod-929 RS with erasures), **Compact PDF417**, **MaxiCode** (Modes 2–6, $GF(2^6)$ RS), **MicroPDF417** (34 variants, RAPs, mod-929 RS), **rMQR Code** (32 sizes R7×43–R17×139, EC M/H, inverted supported), **AIM DotCode** (AIMD013 Rev. 4.0, $GF(113)$ RS), **Han Xin Code** (ISO/IEC 20830:2021 V1–V84, L1–L4, $GF(2^8)$ poly `0x163` RS), **Grid Matrix** (AIMD014 layers 1–13, $GF(2^7)$ RS), **Code One** (Versions A–H, ASCII/C40/Text/EDI/Byte/Decimal), **GS1 Composite CC-A / CC-B / CC-C** (ISO/IEC 24723, paired with EAN-13 / GS1-128 linear components), **QR Code Model 1** (ISO/IEC 18004:2000 Annex M, V1–V14, mask `0x2825`), **AIM Ultracode** (AIMD/TSC15032-43 v0.99c, color-preserving RGB/RGBA/BGR/BGRA, $GF(283)$ RS with erasures), and **JAB Code** (ISO/IEC 23634:2022, color-preserving RGB/RGBA/BGR/BGRA, 4–64 colors, LDPC ECC, docked secondary symbols, perspective quad correction).
- **Symbology vs. payload separation**: Wi-Fi, vCard, MeCard, URL, SMS, email, and payment URIs are treated as application-layer payloads, not separate format IDs — see [BARCODE_PAYLOAD_TYPES.md](docs/BARCODE_PAYLOAD_TYPES.md).
- **Offline raw pixel-buffer decoding**: Accepts `GRAY8`, `RGB888`, `RGBA8888`, `BGR888`, and `BGRA8888` with row-stride support (no built-in PNG/JPEG parser).
- **Multi-stage robustness pipeline**: Adaptive local thresholding, median-3 filtering, 4× subpixel sharpening, outer-border stripping, 90°/180°/270° rotation, gated ±15° skew deskew, inverted reflectance, and ordered weak fallbacks.
- **Thread-safe & memory-hardened**: Zero mutable global state; concurrent decoding verified under Linux ASan + UBSan; 64-bit stride overflow check and 64 MP allocation cap.
- **CMake install & packaging**: Exports `UniversalQR::BarcodeReader` for external C and C++ consumers via `find_package(UniversalQRBarcodeReader REQUIRED)`.
- **Flutter FFI scanner app**: Real-time camera & gallery barcode scanner in [`tools/flutter_barcode_test_app/`](tools/flutter_barcode_test_app/) powered exclusively by this native library.

## Supported Platforms

| Platform | Status | Verification |
|---|---|---|
| **Linux** (`ubuntu-latest`) | Supported | CI: Build, 24/24 CTest, 81/81 clean, smoke, install, ASan/UBSan |
| **Windows** (`windows-latest`) | Supported | CI: Build, 24/24 CTest, 81/81 clean, smoke, install |
| **macOS** (`macos-latest`) | Supported | CI: Build, 24/24 CTest, 81/81 clean, smoke, install |
| **Android** (`arm64-v8a`) | Supported | NDK build, 22/22 unit tests, 3,031-case synthetic corpus |
| **Flutter** (Android) | Included | `flutter test` (2/2) & debug APK build PASS; **device camera testing pending owner** |
| **iOS** | Unverified | Not built or tested in CI yet |

## Quick Start

### Build, Test & Install

```bash
cmake -B build \
  -DCMAKE_BUILD_TYPE=Release \
  -DBARCODE_BUILD_SHARED=ON \
  -DCMAKE_WINDOWS_EXPORT_ALL_SYMBOLS=ON \
  -DBARCODE_BUILD_TESTS=ON \
  -DBARCODE_BUILD_EXAMPLES=ON
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
cmake --install build --config Release --prefix ./install_prefix
```

### Minimal C Example

```c
#include <barcode/barcode.h>
#include <stdio.h>

int main(void) {
    barcode_engine_t *engine = barcode_engine_create();
    if (!engine) return 1;

    uint8_t gray[64 * 16]; /* replace with your image pixels */
    barcode_result_list_t *results = NULL;
    barcode_status_t st = barcode_engine_decode_gray(engine, gray, 64, 16, 64, &results);
    if (st == BARCODE_STATUS_OK && results) {
        size_t n = barcode_engine_get_result_count(results);
        for (size_t i = 0; i < n; ++i) {
            barcode_result_t r;
            if (barcode_engine_get_result(results, i, &r) == BARCODE_STATUS_OK) {
                printf("format=%d text=%s\n", (int)r.format, r.text ? r.text : "");
            }
        }
    }
    barcode_engine_free_results(results);
    barcode_engine_destroy(engine);
    return 0;
}
```

### External CMake Consumer (C++)

```cmake
find_package(UniversalQRBarcodeReader REQUIRED)
target_link_libraries(my_app PRIVATE UniversalQR::BarcodeReader)
```

Working standalone examples are in [`examples/c_consumer/`](examples/c_consumer/) and [`examples/cpp_consumer/`](examples/cpp_consumer/).

## Real-World Performance & Limitations (Honest Summary)

- **2D validation (Android ARM64 `POCO_M2_Pro`)**:
  - `bwip-js` independent 2D fixtures: **22 / 22 (100%)** exact payload match (QR 6/6, Micro QR 4/4, Data Matrix Square/Rect/DMRE 5/5, Aztec Compact/Full/Rune 4/4, PDF417 3/3).
  - Independent `zxing_cpp` samples: QR **12/12**, Aztec **12/12**, Data Matrix **11/11 valid** (`144x144_wrong` rejected), PDF417 **11/12**, Micro QR **10/11**, negative `none-1` **3/3 rejected** (**81/84** overall).
  - Phase 4 `v0.1.0` independent 2D expansion (ARM64 `68976633`): Compact PDF417 (`bwip-js` **5/5**), MaxiCode (`zxing_cpp:maxicode-1` **9/9**, `bwip-js` **3/3**; `maxicode-2` camera photos 0/4), MicroPDF417 (`bwip-js` **5/5**, `zxing_cpp:micropdf417-1` **4/11**), rMQR (`bwip-js` **9/9**, `zxing_cpp:rmqrcode-1` **2/2** non-inverted).
  - Phase 5 AIM DotCode (`bwip-js` **5/5** synthetic PGMs on ARM64 `68976633`). Camera-photo validation pending.
  - Phase 6 on Android ARM64 `68976633`: **Han Xin Code** (`bwip-js` **2/2** + `zint` **4/4** = **6/6** exact), **Grid Matrix** (`zint` **5/5** exact), **Code One** (`bwip-js` **2/2** + `zint` **3/3** = **5/5** exact, Versions A–C incl. Decimal mode), **rMQR inverted** fixed (**12/12** total: `bwip-js` 9/9 + `zxing_cpp:rmqrcode-1` 3/3), **Macro PDF417** `928`/`923`/`922` metadata API (`barcode_engine_get_macro_pdf417_info()`) + real 2-segment Zint payload decode (`macro_pdf_1..2`).
  - Phase 8 on Android ARM64 `68976633`: **GS1 Composite CC-A (`95`), CC-B (`96`), CC-C (`97`)** (`zint` **5/5** exact: `comp_ean13_cca`, `comp_ean13_ccb`, `comp_gs1128_cca`, `comp_gs1128_ccb`, `comp_gs1128_ccc` — each returning both the 2D composite payload and its linear EAN-13 / GS1-128 partner).
  - Clean 1D validation: **81 / 81** formats passing across Linux and Windows CI (`48/81` strictly single-format; `33/81` share expected family/application-convention overlaps).
- **Synthetic robustness (Android ARM64, 3,031 cases)**: Tier 1 **92.6%**, Tier 2 **80.6%**, Tier 3 **61.4%**, `random_noise` rejection **100.0%**, `truncated_65pct` rejection **41.2%**.
- **Latency & memory (Android ARM64)**: `avg=10.996 ms`, `p50=5.824 ms`, `p95=36.081 ms`, `p99=88.892 ms`, peak RSS `4,256 KB`.
- **Not yet tested on physical camera photographs**: Real-world photographic validation (`tests/camera_corpus/`) and manual Flutter camera/gallery device verification remain pending.

## Documentation

| Guide | Description |
|---|---|
| [COMPLETE_SYMBOLOGY_AUDIT.md](docs/COMPLETE_SYMBOLOGY_AUDIT.md) | Complete audit of all 97 registered formats, independent vs. variants, and evidence |
| [2D_BARCODE_SYMBOLOGY_RESEARCH.md](docs/2D_BARCODE_SYMBOLOGY_RESEARCH.md) | Complete 2D symbology landscape, standards, licenses, and implementation status |
| [BARCODE_PAYLOAD_TYPES.md](docs/BARCODE_PAYLOAD_TYPES.md) | Separation of barcode symbologies vs. payload types (Wi-Fi, vCard, URL, etc.) |
| [THIRD_PARTY_BARCODE_RESEARCH.md](docs/THIRD_PARTY_BARCODE_RESEARCH.md) | Open-source repositories, pinned commits, licenses, and zero-dep provenance |
| [BARCODE_CAPABILITY_REFERENCE.md](docs/BARCODE_CAPABILITY_REFERENCE.md) | Complete 1D/2D format table, industry uses, pixel/platform/validation matrices |
| [INSTALLATION_AND_INTEGRATION.md](docs/INSTALLATION_AND_INTEGRATION.md) | Build, install, static/shared linking, Android NDK, C/C++ integration |
| [API_USAGE_GUIDE.md](docs/API_USAGE_GUIDE.md) | Complete C API reference, ownership, error codes, C & C++17 examples |
| [REAL_WORLD_APPLICATION_INTEGRATION.md](docs/REAL_WORLD_APPLICATION_INTEGRATION.md) | Architecture guide for desktop, mobile, POS, warehouse, and offline apps |
| [CAMERA_SCANNING_INTEGRATION.md](docs/CAMERA_SCANNING_INTEGRATION.md) | YUV420/BGRA conversion, ROI framing, throttling, gallery scanning |
| [FLUTTER_SCANNER_GUIDE.md](docs/FLUTTER_SCANNER_GUIDE.md) | Flutter camera + gallery scanner using Dart FFI background isolate |
| [THREAD_SAFETY_AND_SECURITY.md](docs/THREAD_SAFETY_AND_SECURITY.md) | Concurrency guarantees, overflow/DoS guards, ASan/UBSan & fuzzing |
| [ROBUSTNESS_RESULTS.md](docs/ROBUSTNESS_RESULTS.md) | Full 3,031-case baseline vs improved results & ZXing-C++ differential |
| [PERFORMANCE_BENCHMARKS.md](docs/PERFORMANCE_BENCHMARKS.md) | ARM64 latency percentiles & peak RSS breakdown |
| [KNOWN_LIMITATIONS.md](docs/KNOWN_LIMITATIONS.md) | Blur/downscale limits, unchecksummed fallbacks, pending camera corpus |

## Contributing, Security & License

- **License**: [MIT License](LICENSE) — see [NOTICE](NOTICE).
- **Contributing**: Read [CONTRIBUTING.md](CONTRIBUTING.md) and [PROJECT_RULES.md](PROJECT_RULES.md).
- **Security**: Report vulnerabilities privately per [SECURITY.md](SECURITY.md).
- **Issues & PRs**: Use GitHub Issues and the repository pull request template.
