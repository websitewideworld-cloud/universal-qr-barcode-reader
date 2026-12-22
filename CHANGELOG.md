# Changelog

All notable changes to this project are documented in this file.

## [0.0.0] — Initial Public Pre-Release (Independent Project Fork)

Initial setup of **Universal QR Barcode Reader** as an independent project derived from the `universal-1d-barcode-decoder` foundation, preserving its stable public C API, **81 registered 1D barcode formats**, zero third-party runtime dependencies, cross-platform CMake packaging, sanitizer/thread-safety verification, and Flutter Dart FFI scanner scaffold.

> **Pre-release notice**: Version `0.0.0` indicates an initial public release whose internal behavior and API may continue to evolve. QR code and other 2D barcode decoders are **not yet implemented**. Physical-device camera/gallery validation and real-world photograph corpus testing remain pending.

### Added
- Native C++17 decoding engine exposing a C11/C++17-compatible public API (`include/barcode/`) across **81 registered `BARCODE_FORMAT_*` identifiers** (49 independent symbologies, 18 variants, 11 application conventions, 3 character encoding modes).
- Multi-stage image processing pipeline: adaptive local thresholding, median-3 filtering, 4× subpixel sharpening, outer-border stripping, 90°/180°/270° rotation, gated small-angle skew deskew (±15°), inverted-reflectance retry, and ordered weak fallbacks.
- Raw pixel-buffer input support: `GRAY8`, `RGB888`, `RGBA8888`, `BGR888`, and `BGRA8888` with row-stride handling and BT.601 grayscale conversion.
- CMake install/export rules (`UniversalQR::BarcodeReader` via `find_package(UniversalQRBarcodeReader REQUIRED)`) and standalone external consumer examples (`examples/c_consumer/`, `examples/cpp_consumer/`).
- Security, malformed-input, pixel-format, deterministic fuzz (250 buffers), and concurrent multi-threaded decode suite (`tests/unit/test_security_threads.cpp`), verified under Linux **ASan + UBSan**.
- Real-world camera corpus scaffold (`tests/camera_corpus/README.md`, `manifest.json`) — pending physical photo collection.
- Flutter real-time camera & gallery barcode scanner (`tools/flutter_barcode_test_app/`) using Dart FFI (`BarcodeEngineFfi`) on a persistent background isolate with no third-party decoder dependencies.
- Complete developer documentation: `README.md`, `docs/BARCODE_CAPABILITY_REFERENCE.md`, `docs/INSTALLATION_AND_INTEGRATION.md`, `docs/API_USAGE_GUIDE.md`, `docs/REAL_WORLD_APPLICATION_INTEGRATION.md`, `docs/CAMERA_SCANNING_INTEGRATION.md`, `docs/FLUTTER_SCANNER_GUIDE.md`, `docs/API_AND_PACKAGING.md`, `docs/THREAD_SAFETY_AND_SECURITY.md`, `docs/ROBUSTNESS_METHODOLOGY.md`, `docs/ROBUSTNESS_RESULTS.md`, `docs/PERFORMANCE_BENCHMARKS.md`, `docs/PLATFORM_VERIFICATION.md`, and `docs/KNOWN_LIMITATIONS.md`.

### Fixed
- Signed 32-bit integer overflow in `convert_to_gray()` (`row_stride < width * bpp`) using `int64_t`, plus a 64 MP allocation DoS guard.
- C API exception boundary guards returning `BARCODE_STATUS_OUT_OF_MEMORY` / `BARCODE_STATUS_INTERNAL_ERROR` safely.
- Exported CMake target name (`EXPORT_NAME BarcodeDecoder`) and single-config Release consumer matching in CI.
