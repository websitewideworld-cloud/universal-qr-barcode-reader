# Changelog

All notable changes to this project are documented in this file.

## [0.0.0] — Initial Public Pre-Release (1D + 2D Native Engine)

Initial setup of **Universal QR Barcode Reader** as an independent project derived from the `universal-1d-barcode-decoder` foundation, preserving its stable public C API and **81 registered 1D barcode formats**, and adding **5 original zero-dependency native C++17 2D symbology decoders** (`IDs 82–86`).

> **Pre-release notice**: Version `0.0.0` indicates an initial public release whose internal behavior and API may continue to evolve. Planned 2D formats (rMQR, QR Model 1, MicroPDF417, Compact PDF417, MaxiCode, DotCode, Han Xin, Grid Matrix, Code One, GS1 Composite) are not yet implemented. Physical-device camera/gallery photograph corpus testing remains pending.

### Added
- Native C++17 2D decoding infrastructure (`src/2d/common/`): `BitMatrix`, `BitReader`, Otsu + integral-image adaptive local binarization, 3×3 perspective homography + grid sampling, general Reed–Solomon decoder over $GF(2^m)$ ($m \le 12$), and PDF417 Reed–Solomon decoder over $GF(929)$ with erasures.
- **5 native C++17 2D symbology decoders** (`include/barcode/barcode_types.h` IDs `82–86`, preserving `1–81` unchanged):
  - `BARCODE_FORMAT_QR_CODE` (82): Model 2 V1–V40, EC L/M/Q/H, masks 0–7, Numeric/Alpha/Byte/Kanji/Hanzi/ECI/FNC1/Structured Append.
  - `BARCODE_FORMAT_MICRO_QR_CODE` (83): M1–M4, EC L/M/Q, high-nibble RS alignment for M1/M3, timing-track validation.
  - `BARCODE_FORMAT_DATA_MATRIX` (84): ECC 200 Square (10×10–144×144), Rectangular (8×18–16×48), DMRE (8×48–26×64), ASCII/C40/Text/X12/EDIFACT/Base256/FNC1/ECI.
  - `BARCODE_FORMAT_AZTEC_CODE` (85): Compact (1–4), Full Range (1–32), Aztec Runes, Upper/Lower/Mixed/Punct/Digit/Byte/FNC1/ECI.
  - `BARCODE_FORMAT_PDF417` (86): Standard PDF417, EC 0–8, Text/Byte/Numeric compaction, 0°/90°/180°/270° rotation.
- Native 2D unit tests (`tests/unit/test_2d_decoders.cpp`) and `bwip-js` 2D fixture generator (`tools/barcode_generator/bwip_gen/generate_2d.mjs`).
- Research & governance docs: `docs/2D_BARCODE_SYMBOLOGY_RESEARCH.md`, `docs/BARCODE_PAYLOAD_TYPES.md`, `docs/THIRD_PARTY_BARCODE_RESEARCH.md`, updated `docs/BARCODE_SYMBOLOGY_REGISTRY.md`.
- Multi-result display and format-name entries `82–86` in the Flutter FFI scanner app (`tools/flutter_barcode_test_app/`).
- Native C++17 decoding engine exposing a C11/C++17-compatible public API (`include/barcode/`) across **81 registered `BARCODE_FORMAT_*` identifiers** (49 independent symbologies, 18 variants, 11 application conventions, 3 character encoding modes).
- Multi-stage image processing pipeline: adaptive local thresholding, median-3 filtering, 4× subpixel sharpening, outer-border stripping, 90°/180°/270° rotation, gated small-angle skew deskew (±15°), inverted-reflectance retry, and ordered weak fallbacks.
- Raw pixel-buffer input support: `GRAY8`, `RGB888`, `RGBA8888`, `BGR888`, and `BGRA8888` with row-stride handling and BT.601 grayscale conversion.
- CMake install/export rules (`UniversalQR::BarcodeReader` via `find_package(UniversalQRBarcodeReader REQUIRED)`) and standalone external consumer examples (`examples/c_consumer/`, `examples/cpp_consumer/`).
- Security, malformed-input, pixel-format, deterministic fuzz (250 buffers), and concurrent multi-threaded decode suite (`tests/unit/test_security_threads.cpp`), verified under Linux **ASan + UBSan**.
- Real-world camera corpus scaffold (`tests/camera_corpus/README.md`, `manifest.json`) — pending physical photo collection.
- Flutter real-time camera & gallery barcode scanner (`tools/flutter_barcode_test_app/`) using Dart FFI (`BarcodeEngineFfi`) on a persistent background isolate with no third-party decoder dependencies.
- Complete developer documentation: `README.md`, `docs/BARCODE_CAPABILITY_REFERENCE.md`, `docs/INSTALLATION_AND_INTEGRATION.md`, `docs/API_USAGE_GUIDE.md`, `docs/REAL_WORLD_APPLICATION_INTEGRATION.md`, `docs/CAMERA_SCANNING_INTEGRATION.md`, `docs/FLUTTER_SCANNER_GUIDE.md`, `docs/API_AND_PACKAGING.md`, `docs/THREAD_SAFETY_AND_SECURITY.md`, `docs/ROBUSTNESS_METHODOLOGY.md`, `docs/ROBUSTNESS_RESULTS.md`, `docs/PERFORMANCE_BENCHMARKS.md`, `docs/PLATFORM_VERIFICATION.md`, and `docs/KNOWN_LIMITATIONS.md`.

### Fixed
- Multi-block Data Matrix ECC 200 codeword re-interleaving in `dm_deinterleave_and_rs()` (`src/2d/datamatrix/dm_decoder.cpp`), fixing all multi-block sizes (52×52 through 144×144, including `dm-52x52-IDAutomation`).
- Data Matrix EDIFACT trailing-codeword handling (ISO/IEC 16022 5.2.8.2): switch implicitly to ASCII when 1–2 codewords remain at end of symbol (`DataMatrix-ECC200`).
- GF(2^m) Forney's algorithm for `generator_base != 0` (`src/2d/common/gf_rs.cpp`): multiply by `xi_inv` instead of `xi`, fixing RS error correction for Data Matrix and Aztec symbols (`test_2d_decoders` under Linux ASan + UBSan).
- PDF417 GF(929) Reed–Solomon erasure decoding in `rs_decode_mod929()` (`src/2d/common/gf_rs.cpp`) — updated Euclidean stopping degree to `(ec_count + num_erasures) / 2`, multiplied the error locator polynomial by the erasure locator polynomial, and removed the spurious extra `xi` factor in Forney's numerator for `fcr = 1` — fixing truncated/cut-row symbols (`03-cut-bot`, `03-cut-top`). Added unit regression tests in `tests/unit/test_2d_decoders.cpp`.
- PDF417 ±1 px aliasing tolerance in `runs8_to_codeword()` (`src/2d/pdf417/pdf417_decoder.cpp`) for near-1 px/module downscaled symbols (note: `03-aliased` still misses on ARM64 and remains a known limitation).
- Micro QR slight aspect-ratio/perspective scale fallback in `decode_micro_qr_from_matrix()` (`src/2d/qr/qr_decoder.cpp`) for photographed symbols (note: `MQR-needs-br-update` still misses on ARM64 and remains a known limitation).
- Signed 32-bit integer overflow in `convert_to_gray()` (`row_stride < width * bpp`) using `int64_t`, plus a 64 MP allocation DoS guard.
- C API exception boundary guards returning `BARCODE_STATUS_OUT_OF_MEMORY` / `BARCODE_STATUS_INTERNAL_ERROR` safely.
- Exported CMake target name (`EXPORT_NAME BarcodeReader`) and single-config Release consumer matching in CI.
