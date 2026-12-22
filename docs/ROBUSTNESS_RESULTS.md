# Real-World Barcode Robustness Results

Measured on **Android ARM64** (device `68976633`, NDK `28.2.13676358`, Clang `19.0.1`, `-UNDEBUG -O2 -Wall -Wextra -Wpedantic -Werror -D_LIBCPP_HARDENED_MODE=4`) using the deterministic **3,031-case** full corpus exported from [`tools/barcode_validation/robustness.py`](../tools/barcode_validation/robustness.py) across all **81 registered C API formats**.

## 1. Baseline (`3c44282`) vs Improved Pipeline (V4)

| Metric | Baseline (`3c44282`) | Improved (V4) | Delta |
|---|---:|---:|---:|
| **Tier 0** (clean) | 81 / 81 (100.0%) | 81 / 81 (100.0%) | +0.0% |
| **Tier 1** (everyday) | 814 / 972 (83.7%) | 900 / 972 (92.6%) | **+8.9%** |
| **Tier 1** (capable-format scoped) | — | 897 / 957 (93.7%) | — |
| **Tier 2** (challenging) | 653 / 1134 (57.6%) | 914 / 1134 (80.6%) | **+23.0%** |
| **Tier 3** (severe stress) | 485 / 810 (59.9%) | 497 / 810 (61.4%) | +1.5% |
| **Tier 4** (safety rejection) | 8 / 34 (23.5%) | 24 / 34 (70.6%) | **+47.1%** |
| — `random_noise` rejected | 0 / 17 (0.0%) | 17 / 17 (100.0%) | **+100.0%** |
| — `truncated_65pct` rejected | 8 / 17 (47.1%) | 7 / 17 (41.2%) | -5.9% |
| `neg_fp` (Tier 4 false positives) | 26 | 10 | **-16** |
| `cross_fp` (cross-format misidentifications) | 219 | 232 | +13 |

## 2. Largest Transform-Level Improvements (81 formats each)

| Transform | Baseline (`3c44282`) | Improved (V4) | Delta |
|---|---:|---:|---:|
| `shadow_0.28` | 0.0% | 96.3% | **+96.3%** |
| `uneven_light` | 0.0% | 81.5% | **+81.5%** |
| `inverted` | 3.7% | 86.4% | **+82.7%** |
| `synthetic_label` | 30.9% | 66.7% | **+35.8%** |
| `nearby_border` | 56.8% | 91.4% | **+34.6%** |
| `rot_90` | 59.3% | 90.1% | **+30.8%** |
| `rot_270` | 69.1% | 92.6% | **+23.5%** |
| `rot_180` | 76.5% | 90.1% | **+13.6%** |
| `scale_0.75_bilin` | 65.4% | 81.5% | **+16.1%** |
| `random_noise` rejection | 0.0% | 100.0% | **+100.0%** |

## 3. Native Pipeline Changes Behind the Gains

1. **Image geometry & preprocessing** (`src/image/gray_image.{hpp,cpp}`): Added `make_rotated_90/180/270`, `make_inverted`, `estimate_skew_angles` (1 px-bin projection energy gated on `score > score_0 * 1.005`), `make_rotated_angle` (bilinear), and `try_strip_outer_border` (requires solid top & bottom rules plus left or right rule to protect zero-quiet-zone symbols).
2. **Adaptive scanline & postal sampling** (`src/detection/scanline.{hpp,cpp}`, `src/detection/postal_sampler.{hpp,cpp}`): Added `ScanlineMode` (`GlobalMidpoint`, `LocalAdaptive`, `LocalAdaptiveMedian3`, `Subpixel4xSharpen`) and `compute_adaptive_column_thresholds()`, replacing hardcoded `128` thresholds in `POSTNET`, `DAFT`, `PHARMACODE_TWO_TRACK`, and `PHARMACODE_ONE_TRACK`.
3. **Stacked & DataBar adaptive fallback**: Added `LocalAdaptive` fallback to `DataBarExpanded`, `DataBarStacked`, `DataBarVariants`, `CodablockF`, and `Stacked1D` decoders.
4. **Noise & false-positive hardening**: Tightened bimodal bar/space ratio checks in `MSI` and `DataLogic 2 of 5`, raised consensus hit requirement (`4` hits) for short unchecksummed 2-of-5 / 1-char text, and ordered Stage 5 unchecksummed fallbacks by specificity (`PHARMACODE_TWO_TRACK` → `PHARMACODE_ONE_TRACK` → `DAFT`).

## 4. Differential Comparison vs ZXing-C++ (Tier 0–2, 2,187 Valid Cases)

| Outcome | Count | Notes |
|---|---:|---|
| `(our_ok=True, zxing_ok=False)` | 1,367 | Formats/conditions decoded by our library where ZXing-C++ did not decode. |
| `(our_ok=True, zxing_ok=True)` | 528 | Mutual passes. |
| `(our_ok=False, zxing_ok=False)` | 278 | Mutual misses (severe blur/warp/truncation). |
| `(our_ok=False, zxing_ok=True)` | 14 | Remaining cases where ZXing-C++ succeeded and our decoder missed. |

## 5. Clean 81×81 Single-Format Isolation

- **48 / 81** formats return strictly 1 matching format on clean fixtures.
- The remaining **33 / 81** share expected family/application-convention overlaps (e.g., `EAN-13`/`ISBN-13`/`ISSN`/`JAN-13`, `Code 39`/`VIN`/`LOGMARS`/`HIBC_CODE39`, `Code 128`/`GS1-128`/`SwissPost`/`DPD`, `ITF`/`ITF-14`/`ITF-6`/`Identcode`/`Leitcode`, and `DataBar Omni`/`Truncated`/`Stacked`).

## 6. Known Weak Transforms & Lowest-Scoring Formats

See [`docs/KNOWN_LIMITATIONS.md`](KNOWN_LIMITATIONS.md) for the exact failure envelope (`motion_len5`, `defocus_r2`, `gauss_r2.2`, `scale_0.4_near`, `truncated_65pct`, and lowest-scoring postal/stacked formats).
