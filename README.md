# Universal QR Barcode Reader

[![CI](https://github.com/websitewideworld-cloud/universal-qr-barcode-reader/actions/workflows/ci.yml/badge.svg)](https://github.com/websitewideworld-cloud/universal-qr-barcode-reader/actions/workflows/ci.yml)
[![Code Quality](https://github.com/websitewideworld-cloud/universal-qr-barcode-reader/actions/workflows/code-quality.yml/badge.svg)](https://github.com/websitewideworld-cloud/universal-qr-barcode-reader/actions/workflows/code-quality.yml)
[![License & Hygiene](https://github.com/websitewideworld-cloud/universal-qr-barcode-reader/actions/workflows/license-check.yml/badge.svg)](https://github.com/websitewideworld-cloud/universal-qr-barcode-reader/actions/workflows/license-check.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)

A standalone, **zero-dependency native C++17 barcode decoding engine** with a stable **C11 public API** (`include/barcode/`), built to extend an existing **81-format 1D barcode decoding foundation** with native **QR code and 2D barcode** support.

> **Status (`v0.0.0`)**: All **81 registered linear, stacked, pharmaceutical, and postal 1D barcode formats** are implemented and preserved from the original `universal-1d-barcode-decoder` foundation. **QR code and other 2D barcode decoders are planned and NOT yet implemented.** See [CHANGELOG.md](CHANGELOG.md).

## Key Features

- **Zero runtime third-party dependencies**: Pure C11/C++17 standard library core.
- **81 registered `BARCODE_FORMAT_*` 1D formats**: 49 independent symbologies, 18 variants, 11 application conventions, and 3 character encoding modes — see [BARCODE_CAPABILITY_REFERENCE.md](docs/BARCODE_CAPABILITY_REFERENCE.md).
- **2D / QR roadmap**: Architecture prepared to extend with native C++ QR and 2D decoders without breaking existing 1D decoding. (2D formats are not claimed as supported yet.)
- **Offline raw pixel-buffer decoding**: Accepts `GRAY8`, `RGB888`, `RGBA8888`, `BGR888`, and `BGRA8888` with row-stride support (no built-in PNG/JPEG parser).
- **Multi-stage robustness pipeline**: Adaptive local thresholding, median-3 filtering, 4× subpixel sharpening, outer-border stripping, 90°/180°/270° rotation, gated ±15° skew deskew, inverted reflectance, and ordered weak fallbacks.
- **Thread-safe & memory-hardened**: Zero mutable global state; concurrent decoding verified under Linux ASan + UBSan; 64-bit stride overflow check and 64 MP allocation cap.
- **CMake install & packaging**: Exports `UniversalQR::BarcodeReader` for external C and C++ consumers via `find_package(UniversalQRBarcodeReader REQUIRED)`.
- **Flutter FFI scanner app**: Real-time camera & gallery barcode scanner in [`tools/flutter_barcode_test_app/`](tools/flutter_barcode_test_app/) powered exclusively by this native library.

## Supported Platforms

| Platform | Status | Verification |
|---|---|---|
| **Linux** (`ubuntu-latest`) | Supported | CI: Build, 23/23 CTest, 81/81 clean, smoke, install, ASan/UBSan |
| **Windows** (`windows-latest`) | Supported | CI: Build, 23/23 CTest, 81/81 clean, smoke, install |
| **macOS** (`macos-latest`) | Supported | CI: Build, 23/23 CTest, 81/81 clean, smoke, install |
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

- **Clean validation**: **81 / 81** formats passing across Linux, Windows, and macOS CI (`48/81` strictly single-format; `33/81` share expected family/application-convention overlaps).
- **Synthetic robustness (Android ARM64, 3,031 cases)**: Tier 1 **92.6%**, Tier 2 **80.6%**, Tier 3 **61.4%**, `random_noise` rejection **100.0%**, `truncated_65pct` rejection **41.2%**.
- **Latency & memory (Android ARM64)**: `avg=10.996 ms`, `p50=5.824 ms`, `p95=36.081 ms`, `p99=88.892 ms`, peak RSS `4,256 KB`.
- **Not yet tested on physical camera photographs**: Real-world photographic validation (`tests/camera_corpus/`) and manual Flutter camera/gallery device verification remain pending.

## Documentation

| Guide | Description |
|---|---|
| [BARCODE_CAPABILITY_REFERENCE.md](docs/BARCODE_CAPABILITY_REFERENCE.md) | Complete 81-format table, industry uses, pixel/platform/validation matrices |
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
