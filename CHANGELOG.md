# Changelog

All notable changes to this project are documented in this file.

## [Unreleased] — Phase 5 & Phase 6 Symbology Expansion (94 Registered Formats)

Expands the native C++17 decoder library from **90 to 94 registered C API formats** (`IDs 1–90` preserved unchanged; `v0.0.0` and `v0.1.0` release tags preserved untouched), adding **4 new independent 2D symbologies** plus **Macro PDF417** control-block metadata parsing and the **rMQR inverted** pipeline fix.

### Added
- `BARCODE_FORMAT_CODE_ONE` (**94**, AIM USS Code One): Original native C++17 decoder (`src/2d/codeone/codeone_decoder.{hpp,cpp}`) supporting Versions A–H (`18×16`–`134×148`), central finder validation, $GF(2^8)$ (`0x12D`, `fcr=0`) multi-block RS, and ASCII/C40/Text/EDI/Byte/Decimal modes. Verified **5/5 (100%)** on ARM64 `68976633` (`bwip-js` 2/2 + `zint` 3/3, Versions A–C).
- `BARCODE_FORMAT_GRID_MATRIX` (**93**, AIMD014): Original native C++17 decoder (`src/2d/gridmatrix/gridmatrix_decoder.{hpp,cpp}`, `gridmatrix_tables.hpp`) supporting layers 1–13, checkerboard macromodule framing, layer-ID ECC detection, spiral ring extraction, $GF(2^7)$ (`0x89`, `fcr=1`) RS, and Chinese/Numeric/Lower/Upper/Mixed/Byte/ECI modes. Verified **5/5 (100%)** on ARM64 `68976633` (`zint` fixtures).
- `BARCODE_FORMAT_HAN_XIN` (**92**, ISO/IEC 20830:2021): Original native C++17 decoder (`src/2d/hanxin/hanxin_decoder.{hpp,cpp}`, `hanxin_tables.hpp`) supporting V1–V84, 4-corner 7×7 finders, $GF(2^4)$ function info RS, masks 0–3, 13-stripe picket-fence de-interleaving, $GF(2^8)$ (`0x163`, `fcr=1`) multi-block RS, and Numeric/Text/Byte/Chinese Region 1&2/Double-byte/Four-byte GB18030/ECI modes. Verified **6/6 (100%)** on ARM64 `68976633` (`bwip-js` 2/2 + `zint` 4/4, L1–L4).
- **Macro PDF417 metadata parsing** (ISO/IEC 15438 §5.4.4): Full `928` control block parsing (segment index, file ID, optional fields `923` designators `0..6` for filename/segment count/timestamp/sender/addressee/file size/checksum, and `922` terminator) in `src/2d/pdf417/pdf417_decoder.{hpp,cpp}`. Exposed through the backward-compatible C API `barcode_macro_pdf417_info_t` and `barcode_engine_get_macro_pdf417_info()` (`include/barcode/barcode.h`, `include/barcode/barcode_types.h`, `src/c_api/barcode_c_api.cpp`). Verified via `test_macro_pdf417()` in `tests/unit/test_2d_decoders.cpp` and payload decode of 2-segment Zint fixtures `macro_pdf_1..2`.
- `BARCODE_FORMAT_DOTCODE` (**91**, AIMD013 Rev. 4.0): Original native C++17 AIM DotCode decoder (`src/2d/dotcode/dotcode_decoder.{hpp,cpp}`) with connected-component centroid grid sampling, constant-weight 5-of-9 `kDotPatterns[113]`, even-height vertical folding and odd-height horizontal folding, 6 reserved corner-dot wraparound extraction, masks 0–3 unmasking, shared $GF(113)$ Reed–Solomon decoding with erasures (`rs_decode_mod113()` in `src/2d/common/gf_rs.{hpp,cpp}`), odd-parity noise rejection, and Code Sets A/B/C (including 1–4 Shift B and 2–4 Shift C) plus Binary mode decoding. Verified `bwip-js` **5/5** exact payloads on Android ARM64 (`68976633`).
- Added `test_rs_mod113_roundtrip()` regression test and `BARCODE_FORMAT_DOTCODE`/`HAN_XIN`/`GRID_MATRIX`/`CODE_ONE` registry checks in `tests/unit/test_2d_decoders.cpp`, plus Flutter FFI format mappings (`91–94`), consumer examples (`94`), `generate.mjs`, and `run_validation.py` entries.

### Fixed
- **rMQR inverted-symbol pipeline ordering** (`src/c_api/barcode_c_api.cpp`): Moved all RS/BCH-verified 2D passes (`otsu`, `adaptive`, `inv_otsu`, `inv_adapt`) ahead of unchecksummed 1D scanline fallbacks. Verified on Android ARM64 `68976633`: `zx_rmqr_R7x43-H_inverted.pgm` now decodes natively as `format=90` (`rmqr_native`), bringing rMQR to **12/12 (100%)** (`bwip-js` 9/9 + `zxing_cpp:rmqrcode-1` 3/3).
- **DotCode false-positive rejection on Code One Version A** (`src/2d/dotcode/dotcode_decoder.cpp`): Rejected candidate matrices with >5% dark pixels on odd-parity (non-dot) positions, eliminating `dotcode_native` `89` false positive on `c1_02.pgm` and `codeone_02.pgm`.

## [0.1.0] — Phase 4 Symbology Expansion (90 Registered Formats)

Expands the native C++17 decoder library from **86 to 90 registered C API formats** (`IDs 1–86` preserved unchanged; `v0.0.0` release tag preserved untouched), adding **3 new independent 2D/stacked symbologies** and **1 standardized 2D variant**.

### Added
- `BARCODE_FORMAT_COMPACT_PDF417` (**87**, ISO/IEC 15438 §5.2.9): Standardized Compact/Truncated PDF417 variant in `src/2d/pdf417/pdf417_decoder.cpp`, reusing `kSymbolTable`, `rs_decode_mod929()`, and `decode_pdf417_stream()`. Verified `bwip-js` **5/5** on ARM64.
- `BARCODE_FORMAT_MAXICODE` (**88**, ISO/IEC 16023): Original native C++17 decoder (`src/2d/maxicode/maxicode_decoder.{hpp,cpp}`) supporting fixed 30×33 hexagonal grid, Modes 2–6, $GF(2^6)$ Reed–Solomon (`GfField::aztec_64()`), Character Sets A–E, Shift/Latch, and ECI. Verified `zxing_cpp:maxicode-1` **9/9** and `bwip-js` **3/3** on ARM64 (`maxicode-2` camera photos 0/4 pending perspective/bullseye detector).
- `BARCODE_FORMAT_MICRO_PDF417` (**89**, ISO/IEC 24728): Original native C++17 decoder (`src/2d/micropdf417/micropdf417_decoder.{hpp,cpp}`) covering all 34 symbol variants (1–4 columns, 4–44 rows), Left/Center/Right Row Address Patterns (RAP), and shared mod-929 RS + PDF417 stream decoding. Verified `bwip-js` **5/5** and `zxing_cpp:micropdf417-1` **4/11** on ARM64.
- `BARCODE_FORMAT_RMQR_CODE` (**90**, ISO/IEC 23941): Original native C++17 decoder (`src/2d/rmqr/rmqr_decoder.{hpp,cpp}`) supporting all 32 sizes (R7×43–R17×139), EC M/H, BCH(18,6) format info, exact ISO/IEC 23941:2022 Table 3 CCI lengths, Numeric/Alphanumeric/Byte/Kanji/ECI/FNC1 decoding. Verified `bwip-js` **9/9** and `zxing_cpp:rmqrcode-1` **2/2** non-inverted on ARM64.
- Added `docs/COMPLETE_SYMBOLOGY_AUDIT.md`, updated `docs/BARCODE_SYMBOLOGY_REGISTRY.md`, `tools/barcode_validation/run_validation.py`, `tests/unit/test_2d_decoders.cpp`, and Flutter FFI format mappings (`87–90`).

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
