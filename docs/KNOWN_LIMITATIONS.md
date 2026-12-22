# Known Limitations

This document records verified limitations of the current Universal QR Barcode Reader release honestly and without exaggeration.

## 1. Severe Blur and Extreme Downscaling

From the 3,031-case Android ARM64 robustness evaluation (81 formats per transform):

| Transform | Decode Rate (V4) | Root Cause / Limitation |
|---|---:|---|
| `scale_0.4_near` | 0 / 81 (0.0%) | Narrow modules collapse below 1 pixel Nyquist sampling. |
| `motion_len5` | 2 / 81 (2.5%) | Strong horizontal motion blur merges adjacent narrow bars/spaces. |
| `gauss_r2.2` | 2 / 81 (2.5%) | Heavy isotropic blur eliminates bar edge transitions. |
| `defocus_r2` | 7 / 81 (8.6%) | Out-of-focus kernel suppresses high-frequency contrast. |

## 2. Truncated Unchecksummed Symbols (Tier 4)

- `random_noise` rejection: **17 / 17 (100.0%)** safely rejected.
- `truncated_65pct` rejection: **7 / 17 (41.2%)** safely rejected. The remaining **10 / 17** trigger unchecksummed fallback decoders (`PHARMACODE_ONE_TRACK`, `DAFT`, or short 2-of-5 variants) because those symbologies lack mandatory check digits in their specifications.

## 3. Lowest-Scoring Formats Under Tier 1 + Tier 2 Degradations

| Format | Tier 1 + Tier 2 Pass Count |
|---|---:|
| `BARCODE_FORMAT_POSTBAR_D22` | 16 / 26 |
| `BARCODE_FORMAT_UPU_ID_TAG` | 17 / 26 |
| `BARCODE_FORMAT_GS1_DATABAR_STACKED` | 18 / 26 |
| `BARCODE_FORMAT_GS1_DATABAR_STACKED_OMNI` | 18 / 26 |
| `BARCODE_FORMAT_DAFT` | 16 / 23 |
| `BARCODE_FORMAT_PHARMACODE_ONE_TRACK` | 17 / 23 |
| `BARCODE_FORMAT_JAPAN_POST` | 19 / 26 |
| `BARCODE_FORMAT_BRAZILIAN_CEPNET` | 19 / 26 |
| `BARCODE_FORMAT_ROYAL_MAIL_RM4SCC` | 19 / 26 |
| `BARCODE_FORMAT_POSTNET` | 19 / 26 |

4-state postal symbols and multi-row stacked symbols are inherently more sensitive to skew, vertical perspective warp, and salt-and-pepper noise than linear 1D symbols.

## 4. Real-World Camera Photograph Testing (Not Yet Captured)

No genuine handheld smartphone/camera photographs of physical printed barcodes are currently included in this repository. All robustness numbers above come from **deterministic synthetic degradations** applied to independently generated barcode images. Physical camera capture testing remains future work.

## 5. Differential Reference Gaps

- Against ZXing-C++ across 2,187 Tier 0–2 valid cases: **14** cases were decoded by ZXing-C++ but missed by our decoder (compared to **1,367** decoded by our decoder and missed by ZXing-C++).
- Local host Python environment did not have `pyzbar` or `scipy` installed; differential comparison was therefore executed against `zxing-cpp`.

## 6. Clean Cross-Format Family Overlaps

On clean 81×81 testing, **48 / 81** formats return strictly 1 format ID; the remaining **33 / 81** emit expected family/application-convention overlaps (e.g., `EAN-13`/`ISBN-13`/`ISSN`/`JAN-13`, `Code 39`/`VIN`/`LOGMARS`/`HIBC_CODE39`, `Code 128`/`GS1-128`/`SwissPost`/`DPD`, `ITF`/`ITF-14`/`ITF-6`/`Identcode`/`Leitcode`).

## 7. Latency Trade-off on Worst-Case Negative Images

The multi-stage fallback pipeline raised worst-case `p99` latency from **18.464 ms** to **88.892 ms** on ARM64 (average `3.275 ms` → `10.996 ms`, peak RSS `+120 KB`). Callers requiring strict real-time frame budgets should apply region-of-interest cropping or downscale oversized camera frames before calling `barcode_engine_decode_gray()`.
