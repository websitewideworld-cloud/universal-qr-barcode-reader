# Barcode Capability Reference

This reference documents all **81 registered C API formats** (`include/barcode/barcode_types.h`, IDs `1..81`), their families, native implementation status, validation evidence, common applications, image input compatibility, platform support, and application requirements.

> **Summary Counts** (from [`BARCODE_SYMBOLOGY_REGISTRY.md`](BARCODE_SYMBOLOGY_REGISTRY.md)):
> - **Independent Symbologies**: 49
> - **Symbology Variants**: 18
> - **Application Conventions**: 11
> - **Character Encoding Modes**: 3
> - **Total Registered C API Formats**: **81**

---

## 1. Complete 81-Format Reference Table

| ID | C API Format Identifier | Family / Class | Kind | Checksum / Validation | Fixture Validation | Notes / Limitations |
|---:|---|---|---|---|---|---|
| 1 | `BARCODE_FORMAT_CODE_11` | Linear 1D | Independent | C / C+K Mod-11 | PASS (81/81 suite) | Zero trailing quiet zone verified in `test_batch13_regressions`. |
| 2 | `BARCODE_FORMAT_CODE_2_OF_5_STANDARD` | Code 2 of 5 | Independent | Optional Mod-10 | PASS (81/81 suite) | Overlaps structurally with Industrial 2 of 5. |
| 3 | `BARCODE_FORMAT_CODE_2_OF_5_IATA` | Code 2 of 5 | Independent | Start/stop pattern | PASS (81/81 suite) | Fixed narrow/wide structure. |
| 4 | `BARCODE_FORMAT_CODE_2_OF_5_DATA_LOGIC` | Code 2 of 5 | Independent | Bimodal ratio guard | PASS (81/81 suite) | Hardened ratio guard prevents noise FPs. |
| 5 | `BARCODE_FORMAT_CODE_2_OF_5_INDUSTRIAL` | Code 2 of 5 | Independent | Start/stop pattern | PASS (81/81 suite) | Shares bars with Standard 2 of 5. |
| 6 | `BARCODE_FORMAT_MSI_PLESSEY` | Plessey | Independent | Mod-10 / Mod-11 | PASS (81/81 suite) | Tightened bimodal ratio guards. |
| 7 | `BARCODE_FORMAT_UK_PLESSEY` | Plessey | Independent | CRC-8 | PASS (81/81 suite) | Also emits `BARCODE_FORMAT_PLESSEY`. |
| 8 | `BARCODE_FORMAT_CHANNEL_CODE` | Linear 1D | Independent | Structure constraint | PASS (81/81 suite) | Uniform 1X bar guard prevents DAFT collision. |
| 9 | `BARCODE_FORMAT_FLATTERMARKEN` | Linear 1D | Independent | Pitch/run structure | PASS (81/81 suite) | Unchecksummed print-house mark. |
| 10 | `BARCODE_FORMAT_BC412` | Linear 1D | Independent | Checksum char | PASS (81/81 suite) | Semiconductor wafer marking format. |
| 11 | `BARCODE_FORMAT_PHARMACODE_ONE_TRACK` | Pharma | Independent | None (spec) | PASS (81/81 suite) | Weak fallback; Tier 1+2 `17/23`; sensitive to truncation. |
| 12 | `BARCODE_FORMAT_PHARMACODE_TWO_TRACK` | Pharma | Independent | None (spec) | PASS (81/81 suite) | Prioritized ahead of One-Track in Stage 5 fallback. |
| 13 | `BARCODE_FORMAT_AUSTRALIA_POST_STANDARD` | Postal 4-State | Independent | GF(64) Reed-Solomon | PASS (81/81 suite) | Adaptive column thresholding. |
| 14 | `BARCODE_FORMAT_AUSTRALIA_POST_REPLY_PAID` | Postal 4-State | Variant | GF(64) Reed-Solomon | PASS (81/81 suite) | AusPost FCC variant. |
| 15 | `BARCODE_FORMAT_AUSTRALIA_POST_ROUTING` | Postal 4-State | Variant | GF(64) Reed-Solomon | PASS (81/81 suite) | AusPost FCC variant. |
| 16 | `BARCODE_FORMAT_AUSTRALIA_POST_REDIRECTION` | Postal 4-State | Variant | GF(64) Reed-Solomon | PASS (81/81 suite) | AusPost FCC variant. |
| 17 | `BARCODE_FORMAT_DUTCH_POST_KIX` | Postal 4-State | Independent | 4-state mapping | PASS (81/81 suite) | No start/stop bars per spec. |
| 18 | `BARCODE_FORMAT_JAPAN_POST` | Postal 4-State | Independent | Mod-19 check | PASS (81/81 suite) | Tier 1+2 `19/26`. |
| 19 | `BARCODE_FORMAT_KOREA_POST` | Postal 4-State | Independent | Check slot verified | PASS (81/81 suite) | Negative check-slot test in `test_batch13_regressions`. |
| 20 | `BARCODE_FORMAT_USPS_PLANET` | Postal 2-State | Independent | Mod-10 check | PASS (81/81 suite) | Adaptive column sampling. |
| 21 | `BARCODE_FORMAT_USPS_INTELLIGENT_MAIL` | Postal 4-State | Independent | 11-bit CRC FCS | PASS (81/81 suite) | Full 65-bar decode verified. |
| 22 | `BARCODE_FORMAT_ROYAL_MAIL_MAILMARK` | Postal 4-State | Independent | Reed-Solomon | PASS (81/81 suite) | Negative corruption test in `test_batch13_regressions`. |
| 23 | `BARCODE_FORMAT_BRAZILIAN_CEPNET` | Postal 2-State | Independent | Mod-10 check | PASS (81/81 suite) | Tier 1+2 `19/26`. |
| 24 | `BARCODE_FORMAT_FIM` | Postal | Independent | 9-bar pattern | PASS (81/81 suite) | Facing Identification Mark (A/B/C/D/E). |
| 25 | `BARCODE_FORMAT_CODE_128` | Linear 1D | Independent | Mod-103 check | PASS (81/81 suite) | Overlaps with GS1-128 / HIBC / Swiss Post / DPD conventions. |
| 26 | `BARCODE_FORMAT_CODE_39` | Linear 1D | Independent | Start/stop `*` | PASS (81/81 suite) | Overlaps with Extended / LOGMARS / VIN / HIBC conventions. |
| 27 | `BARCODE_FORMAT_CODE_93` | Linear 1D | Independent | Dual C+K Mod-47 | PASS (81/81 suite) | Overlaps with Code 93 Extended mode. |
| 28 | `BARCODE_FORMAT_EAN_13` | Retail EAN/UPC | Independent | GS1 Mod-10 | PASS (81/81 suite) | Overlaps with ISBN-13 / ISSN / JAN-13 conventions. |
| 29 | `BARCODE_FORMAT_EAN_8` | Retail EAN/UPC | Independent | GS1 Mod-10 | PASS (81/81 suite) | Strict single-format match on clean fixture. |
| 30 | `BARCODE_FORMAT_UPC_A` | Retail EAN/UPC | Independent | GS1 Mod-10 | PASS (81/81 suite) | Standard 12-digit retail barcode. |
| 31 | `BARCODE_FORMAT_UPC_E` | Retail EAN/UPC | Independent | GS1 Mod-10 | PASS (81/81 suite) | Zero-compressed UPC. |
| 32 | `BARCODE_FORMAT_ITF` | Code 2 of 5 | Independent | Even digit count | PASS (81/81 suite) | Overlaps with ITF-14 / ITF-6 / Identcode / Leitcode. |
| 33 | `BARCODE_FORMAT_CODABAR` | Linear 1D | Independent | Start/stop A–D | PASS (81/81 suite) | Zero trailing quiet zone verified. |
| 34 | `BARCODE_FORMAT_TELEPEN` | Linear 1D | Independent | Mod-127 check | PASS (81/81 suite) | Full ASCII alpha mode. |
| 35 | `BARCODE_FORMAT_GS1_DATABAR_OMNIDIRECTIONAL` | GS1 DataBar | Independent | Mod-79 finder/data | PASS (81/81 suite) | Overlaps with DataBar Truncated. |
| 36 | `BARCODE_FORMAT_DX_FILM_EDGE` | Linear 1D | Independent | Clock/data parity | PASS (81/81 suite) | Photographic film edge code. |
| 37 | `BARCODE_FORMAT_GS1_DATABAR_LIMITED` | GS1 DataBar | Independent | Mod-89 check | PASS (81/81 suite) | Compact GS1 linear barcode. |
| 38 | `BARCODE_FORMAT_CODE_32` | Pharma | Variant | Code 39 base-32 | PASS (81/81 suite) | Italian pharmaceutical code (`A` prefix). |
| 39 | `BARCODE_FORMAT_PZN` | Pharma | Variant | Code 39 Mod-11 | PASS (81/81 suite) | German pharmaceutical code (`PZN -` prefix). |
| 40 | `BARCODE_FORMAT_MATRIX_2_OF_5` | Code 2 of 5 | Independent | Start/stop pattern | PASS (81/81 suite) | Narrow/wide matrix variant. |
| 41 | `BARCODE_FORMAT_ROYAL_MAIL_RM4SCC` | Postal 4-State | Independent | Row/col Mod-6 | PASS (81/81 suite) | Tier 1+2 `19/26`. |
| 42 | `BARCODE_FORMAT_POSTNET` | Postal 2-State | Independent | Mod-10 check | PASS (81/81 suite) | Tier 1+2 `19/26`. |
| 43 | `BARCODE_FORMAT_GS1_DATABAR_EXPANDED` | GS1 DataBar | Independent | Mod-211 check | PASS (81/81 suite) | Adaptive scanline fallback enabled. |
| 44 | `BARCODE_FORMAT_GS1_DATABAR_STACKED` | Stacked 1D | Independent | Mod-79 check | PASS (81/81 suite) | Tier 1+2 `18/26`. |
| 45 | `BARCODE_FORMAT_GS1_128` | Linear 1D | Convention | Code 128 Mod-103 | PASS (81/81 suite) | FNC1 / GS1 application convention over Code 128. |
| 46 | `BARCODE_FORMAT_ITF_14` | Code 2 of 5 | Variant | GS1 Mod-10 (14-digit) | PASS (81/81 suite) | Shipping carton variant of ITF. |
| 47 | `BARCODE_FORMAT_EAN_2` | Retail EAN/UPC | Variant | Parity Mod-4 | PASS (81/81 suite) | 2-digit supplement add-on. |
| 48 | `BARCODE_FORMAT_EAN_5` | Retail EAN/UPC | Variant | Weighted Mod-10 | PASS (81/81 suite) | 5-digit supplement add-on. |
| 49 | `BARCODE_FORMAT_ITF_6` | Code 2 of 5 | Variant | Mod-10 (6-digit) | PASS (81/81 suite) | Fixed 6-digit ITF variant. |
| 50 | `BARCODE_FORMAT_GS1_DATABAR_TRUNCATED` | GS1 DataBar | Variant | Mod-79 check | PASS (81/81 suite) | Reduced-height DataBar Omni. |
| 51 | `BARCODE_FORMAT_GS1_DATABAR_STACKED_OMNI` | Stacked 1D | Variant | Mod-79 check | PASS (81/81 suite) | Tier 1+2 `18/26`. |
| 52 | `BARCODE_FORMAT_GS1_DATABAR_EXPANDED_STACKED` | Stacked 1D | Variant | Mod-211 check | PASS (81/81 suite) | Multi-row adaptive fallback enabled. |
| 53 | `BARCODE_FORMAT_DEUTSCHE_POST_IDENTCODE` | Code 2 of 5 | Convention | Mod-10 (12-digit) | PASS (81/81 suite) | ITF convention for Deutsche Post. |
| 54 | `BARCODE_FORMAT_DEUTSCHE_POST_LEITCODE` | Code 2 of 5 | Convention | Mod-10 (14-digit) | PASS (81/81 suite) | ITF convention for Deutsche Post. |
| 55 | `BARCODE_FORMAT_CODABLOCK_F` | Stacked 1D | Independent | Mod-103 + row checks | PASS (81/81 suite) | Multi-row adaptive fallback enabled. |
| 56 | `BARCODE_FORMAT_CODE_16K` | Stacked 1D | Independent | Dual Mod-107 | PASS (81/81 suite) | Multi-row Code 128-derived stacked symbology. |
| 57 | `BARCODE_FORMAT_CODE_49` | Stacked 1D | Independent | Row + symbol Mod-49 | PASS (81/81 suite) | Multi-row stacked symbology. |
| 58 | `BARCODE_FORMAT_PATCH_CODE` | Document | Independent | 4-bar pattern | PASS (81/81 suite) | Kodak CAT 845 9380 patterns (1–6, T). |
| 59 | `BARCODE_FORMAT_POSTBAR_C10` | Postal 4-State | Variant | GF(64) Reed-Solomon | PASS (81/81 suite) | Canada Post PostBar C10 (US5602382A). |
| 60 | `BARCODE_FORMAT_POSTBAR_D22` | Postal 4-State | Variant | GF(64) Reed-Solomon | PASS (81/81 suite) | Tier 1+2 `16/26`. |
| 61 | `BARCODE_FORMAT_POSTBAR_G12` | Postal 4-State | Variant | GF(64) Reed-Solomon | PASS (81/81 suite) | Canada Post PostBar G12. |
| 62 | `BARCODE_FORMAT_SINGAPORE_POST` | Postal 4-State | Variant | Row/col Mod-6 | PASS (81/81 suite) | RM4SCC-family variant. |
| 63 | `BARCODE_FORMAT_TRI_OPTIC` | Linear 1D | Variant | Fixed 6-char format | PASS (81/81 suite) | Magnetic tape cartridge label variant. |
| 64 | `BARCODE_FORMAT_HIBC_CODE39` | Healthcare | Convention | Mod-43 (`+` prefix) | PASS (81/81 suite) | Code 39 healthcare convention. |
| 65 | `BARCODE_FORMAT_HIBC_CODE128` | Healthcare | Convention | Mod-43 (`+` prefix) | PASS (81/81 suite) | Code 128 healthcare convention. |
| 66 | `BARCODE_FORMAT_LOGMARS` | Defense | Variant | Code 39 Mod-43 | PASS (81/81 suite) | Military logistics Code 39 variant. |
| 67 | `BARCODE_FORMAT_VIN` | Automotive | Convention | Code 39 base | PASS (81/81 suite) | 17-char Vehicle Identification Number. |
| 68 | `BARCODE_FORMAT_CODE_39_EXTENDED` | Linear 1D | Encoding Mode | Code 39 base | PASS (81/81 suite) | Full ASCII shift pairs over Code 39. |
| 69 | `BARCODE_FORMAT_CODE_93_EXTENDED` | Linear 1D | Encoding Mode | Dual Mod-47 | PASS (81/81 suite) | Full ASCII shift pairs over Code 93. |
| 70 | `BARCODE_FORMAT_SWISS_POST` | Postal | Independent | Code 128 convention | PASS (81/81 suite) | Swiss parcel barcode format. |
| 71 | `BARCODE_FORMAT_CHINA_POST` | Postal | Independent | Mod-10 check | PASS (81/81 suite) | 2-of-5 postal symbology. |
| 72 | `BARCODE_FORMAT_TELEPEN_NUMERIC` | Linear 1D | Encoding Mode | Mod-127 check | PASS (81/81 suite) | Numeric-only Telepen packing mode. |
| 73 | `BARCODE_FORMAT_PLESSEY` | Plessey | Independent | CRC-8 | PASS (81/81 suite) | Standard Plessey family. |
| 74 | `BARCODE_FORMAT_DAFT` | Postal 4-State | Independent | None (raw bars) | PASS (81/81 suite) | Weak fallback; Tier 1+2 `16/23`. |
| 75 | `BARCODE_FORMAT_DPD` | Logistics | Convention | Code 128 base | PASS (81/81 suite) | DPD parcel label convention. |
| 76 | `BARCODE_FORMAT_ISBN_13` | Publishing | Convention | GS1 Mod-10 (`978`/`979`) | PASS (81/81 suite) | Bookland EAN-13 convention. |
| 77 | `BARCODE_FORMAT_ISSN` | Publishing | Convention | GS1 Mod-10 (`977`) | PASS (81/81 suite) | Serials EAN-13 convention. |
| 78 | `BARCODE_FORMAT_JAN_13` | Retail | Convention | GS1 Mod-10 (`45`/`49`) | PASS (81/81 suite) | Japanese EAN-13 convention. |
| 79 | `BARCODE_FORMAT_NEC_2_OF_5` | Code 2 of 5 | Independent | Start/stop pattern | PASS (81/81 suite) | COOP / NEC 2 of 5 variant. |
| 80 | `BARCODE_FORMAT_UPU_ID_TAG` | Postal 4-State | Convention | Reed-Solomon (57/75 bar) | PASS (81/81 suite) | Tier 1+2 `17/26`. |
| 81 | `BARCODE_FORMAT_POSICODE` | Linear 1D | Independent | CRC check | PASS (81/81 suite) | Position-modulated barcode. |

> **Clean Isolation Note**: On clean 81×81 testing, **48 / 81** formats return strictly 1 format ID; **33 / 81** emit expected family/application-convention overlaps (e.g., `EAN-13`/`ISBN-13`/`ISSN`/`JAN-13`, `Code 39`/`VIN`/`LOGMARS`/`HIBC_CODE39`, `Code 128`/`GS1-128`/`SwissPost`/`DPD`, `ITF`/`ITF-14`/`ITF-6`/`Identcode`/`Leitcode`).

---

## 2. Barcode Application-Use Table

| Barcode Family / Format | Typical Application | Common Industry | Example Use | Important Considerations |
|---|---|---|---|---|
| EAN-13, EAN-8, UPC-A, UPC-E, EAN-2/5 | Consumer product scanning | Retail, POS, publishing | Grocery checkout, magazines, ISBN books | EAN-13 overlaps with ISBN-13, ISSN, and JAN-13 prefixes. |
| Code 128, GS1-128 | General-purpose high-density ID | Logistics, warehouse, retail | Shipping labels, pallet IDs | Parse GS1 Application Identifiers in host app. |
| ITF, ITF-14, ITF-6 | Outer carton & case marking | Warehouse, distribution | Corrugated shipping boxes | Always require even digit counts; verify Mod-10 for ITF-14. |
| Code 39, Code 39 Extended, Code 93 | Asset & badge tracking | Manufacturing, defense, automotive | Equipment tags, VIN, LOGMARS | Extended modes emit both base and shift interpretations. |
| Codabar, Code 11, MSI, UK Plessey | Legacy & shelf-edge labeling | Libraries, blood banks, retail shelves | Shelf tags, telecom racks | Prefer checksum-enabled symbols where supported. |
| GS1 DataBar (Omni, Limited, Expanded, Stacked) | Compact & variable-measure goods | Retail, fresh produce, healthcare | Loose produce, coupon barcodes | Stacked variants need clear inter-row separation. |
| Telepen, Pharmacode 1/2-Track, Code 32, PZN, HIBC | Pharmaceutical & clinical ID | Healthcare, pharma manufacturing | Blister packs, medication bottles | Pharmacode lacks a checksum — treat as weak fallback. |
| POSTNET, PLANET, IMb, RM4SCC, Mailmark, KIX, AusPost, Japan/Korea/Singapore Post, PostBar, UPU ID-tag, CEPNet, China Post, Swiss Post | Automated mail sorting | Postal services | Envelopes, flat mail, parcel tags | More sensitive to skew/blur than linear 1D symbols. |
| Codablock F, Code 16K, Code 49 | High-density compact labels | Healthcare, electronics, logistics | Small-part serialized labels | Multi-row stacked formats require clean vertical alignment. |
| Patch Code, Flattermarken, FIM, DX Film Edge, BC412, Channel Code, PosiCode, Tri-Optic | Document, print, & industrial marks | Document imaging, semiconductor, printing | Batch separator pages, wafer IDs | Specialized formats used with domain-specific workflows. |

---

## 3. Image Input Compatibility Table

| Pixel Format (`barcode_pixel_format_t`) | Native Support | Conversion Required | Important Requirements |
|---|---|---|---|
| `BARCODE_PIXEL_FORMAT_GRAY8` (0) | Yes (zero-copy view) | None | `row_stride >= width`, `width > 0`, `height > 0`, ≤ 64 MP |
| `BARCODE_PIXEL_FORMAT_RGB888` (1) | Yes (internal BT.601) | Automatic inside C API | `row_stride >= width * 3` (64-bit overflow-checked) |
| `BARCODE_PIXEL_FORMAT_RGBA8888` (2) | Yes (internal BT.601) | Automatic inside C API | `row_stride >= width * 4` (alpha ignored) |
| `BARCODE_PIXEL_FORMAT_BGR888` (3) | Yes (internal BT.601) | Automatic inside C API | `row_stride >= width * 3` |
| `BARCODE_PIXEL_FORMAT_BGRA8888` (4) | Yes (internal BT.601) | Automatic inside C API | `row_stride >= width * 4` (alpha ignored) |
| PNG / JPEG / BMP / TIFF files | **No** (core library) | Decode in host app first | Core engine accepts raw pixel buffers only. |

---

## 4. Platform Compatibility Table

| Platform | Build Support | Native Integration | Application Integration | Verification Status |
|---|---|---|---|---|
| **Linux** (`ubuntu-latest`) | CMake (GCC/Clang), shared & static | `libuniversal_qr_barcode_reader.so` + CMake package | C / C++ consumers | **Verified in CI**: 23/23 CTest, 81/81 clean, smoke, install, ASan/UBSan |
| **Windows** (`windows-latest`) | CMake (MSVC), shared & static | `universal_qr_barcode_reader.dll` + `.lib` + CMake package | C / C++ consumers | **Verified in CI**: 23/23 CTest, 81/81 clean, smoke, install |
| **macOS** (`macos-latest`) | CMake (AppleClang), shared & static | `libuniversal_qr_barcode_reader.dylib` + CMake package | C / C++ consumers | **Verified in CI**: 23/23 CTest, 81/81 clean, smoke, install |
| **Android** (`arm64-v8a`) | Android NDK CMake | `libuniversal_qr_barcode_reader.so` via JNI / Dart FFI | Flutter scanner app | Native 22/22 unit tests & 3,031-case synthetic corpus measured; **camera/gallery app pending owner device testing** |
| **Flutter** | Dart FFI (`ffi`, `camera`, `image_picker`, `image`) | `BarcodeEngineFfi` in background isolate | Real-time scanner + gallery | `flutter test` (`2/2`) & `flutter build apk --debug` PASS; **physical-device testing pending owner** |
| **iOS** | Not verified in CI | Potential via CMake/Xcode | Not tested | **Unverified** (no macOS/iOS device or CI build configured) |

---

## 5. Validation and Robustness Table

| Test Category | Test Cases | Measured Results | Limitations |
|---|---:|---|---|
| **Clean-image validation** (`run_validation.py --all`) | 81 formats | **81 / 81 PASS** (Linux, Windows, macOS CI) | Synthetic/generator fixtures; 33/81 have expected family overlaps. |
| **Synthetic robustness Tier 1** (everyday) | 972 (12/format) | **900 / 972 (92.6%)** (Android ARM64) | Synthetic transforms, not real camera photos. |
| **Synthetic robustness Tier 2** (challenging) | 1,134 (14/format) | **914 / 1134 (80.6%)** (Android ARM64) | Postal/stacked codes weaker under skew/noise. |
| **Synthetic robustness Tier 3** (severe stress) | 810 (10/format) | **497 / 810 (61.4%)** (Android ARM64) | `scale_0.4_near` 0%, `motion_len5` 2.5%, `gauss_r2.2` 2.5%, `defocus_r2` 8.6%. |
| **Negative / safety rejection Tier 4** | 34 + globals | `random_noise` **17/17 (100%)** rejected; `truncated_65pct` **7/17 (41.2%)** | Truncated unchecksummed symbols can trigger weak fallbacks. |
| **Security & thread safety** (`test_security_threads`) | 250 fuzz + 8-thread + invalid args | **PASS** under **ASan + UBSan + leak check** (Linux CI) | Bounded deterministic fuzz corpus (not continuous AFL/libFuzzer run). |
| **Cross-format family isolation** | 81 × 81 clean matrix | **48 / 81** strictly single-format | **33 / 81** share expected family/application-convention overlaps. |
| **Real-world camera photographs** | **0** | **PENDING COLLECTION** | No physical photographs captured or evaluated yet (`tests/camera_corpus/`). |

---

## 6. Application Requirement Comparison Table

| Application Type | Camera Required | Gallery / File Input | Native Library | Additional Host Components |
|---|---|---|---|---|
| **Desktop C/C++ tool** | No | Yes | `UniversalQR::BarcodeReader` | Image file loader (`stb_image`, libpng, etc.), CLI/GUI |
| **Android native scanner** | Yes | Optional | `libuniversal_qr_barcode_reader.so` | CameraX/Camera2, permissions, Kotlin UI |
| **Flutter mobile scanner** | Yes | Yes (`image_picker`) | `libuniversal_qr_barcode_reader.so` (FFI) | `camera`, `image`, background isolate, Flutter UI |
| **Inventory / warehouse** | Usually | Optional | `UniversalQR::BarcodeReader` | Database, SKU lookup, GS1 AI parser, sync layer |
| **Retail / POS** | Yes (or USB scanner) | Rare | `UniversalQR::BarcodeReader` | Product catalog, cart/payment integration |
| **Offline batch processor** | No | Yes | `UniversalQR::BarcodeReader` | File enumerator, image decoder, thread pool, exporter |
