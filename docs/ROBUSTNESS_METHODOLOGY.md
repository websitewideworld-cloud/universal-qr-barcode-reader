# Real-World Barcode Robustness Methodology

This document defines the deterministic robustness evaluation methodology implemented in [`tools/barcode_validation/robustness.py`](../tools/barcode_validation/robustness.py) for the Universal QR Barcode Reader (`include/barcode/`).

## 1. Design Principles

1. **Public C API only**: Every evaluation calls `barcode_engine_decode_gray()` on the compiled production library. No internal C++ classes or external decoders are used to score results.
2. **Unmodified ground-truth fixtures**: All transformations are generated deterministically from the shared 81-format manifest [`tools/flutter_barcode_test_app/assets/validation_fixtures.json`](../tools/flutter_barcode_test_app/assets/validation_fixtures.json).
3. **Deterministic seeding**: Each case derives its PRNG seed deterministically from `base_seed + c_api_id * 1000`, making every failure reproducible.
4. **Symbology-class awareness**: Transformations account for real-world geometry (`linear_1d`, `postal_4state`, `postal_2state`, `stacked`).
5. **Strict negative safety**: Blank, black, tiny, random-noise, and heavily truncated buffers are evaluated separately so false positives are explicitly counted rather than hidden.

## 2. Evaluation Tiers

| Tier | Description | Count (Full Suite, 81 formats) | Expected Outcome |
|---|---|---:|---|
| **Tier 0** | Clean unmodified baseline fixtures | 81 | Exact format ID and payload match (mandatory 100%). |
| **Tier 1** | Everyday degradations (mild scaling, low contrast, shadows, uneven lighting, moderate JPEG/noise, 90°/180°/270° rotation, inverted reflectance) | 972 (12/format) | High recall; tracked per transform and format. |
| **Tier 2** | Challenging realistic conditions (small-angle skew/rotation, mild perspective/trapezoid, mild blur, nearby borders, synthetic label frames, salt-and-pepper noise) | 1,134 (14/format) | Measured recall and failure boundary identification. |
| **Tier 3** | Severe stress conditions (heavy Gaussian/motion/defocus blur, extreme downscaling `0.4x`, strong perspective, heavy occlusion/scratches) | 810 (10/format) | Honest failure-envelope characterization. |
| **Tier 4** | Negative / safety buffers (`random_noise`, `truncated_65pct`, plus global `blank_64x32`, `black_64x32`, `tiny_1x1`) | 34 per-format + 3 global | Zero results returned (0 false positives). |

Total full-suite corpus exported via `--export-bundle`: **3,031 cases** (61.92 MiB raw `GRAY8`).

## 3. Suites

- `--suite clean`: Runs Tier 0 only (81 formats + global negatives).
- `--suite smoke`: Fast deterministic subset used in desktop GitHub Actions CI (`ci.yml`), checking Tier 0, representative Tier 1/2 transforms, and Tier 4 negative safety.
- `--suite full`: Full 3,031-case degradation matrix (run natively via `robustness.py --export-bundle` and the Android ARM64 C harness).

## 4. Differential Reference Oracle

When `--differential` is enabled and `zxing-cpp` is installed, the exact same degraded grayscale images are decoded by ZXing-C++ for comparison only:

- `(our_ok=True, zxing_ok=False)`: Formats/cases decoded by Universal QR Barcode Reader that ZXing-C++ does not decode.
- `(our_ok=True, zxing_ok=True)`: Mutual passes.
- `(our_ok=False, zxing_ok=False)`: Mutual misses.
- `(our_ok=False, zxing_ok=True)`: Genuine gaps where ZXing-C++ succeeds and our decoder misses.

External decoders are never used to override or substitute for our C API pass/fail status.

## 5. Flutter In-App Smoke Validation

The Flutter validation app ([`tools/flutter_barcode_test_app/lib/main.dart`](../tools/flutter_barcode_test_app/lib/main.dart)) includes a **Run Robustness Smoke** button that executes in-memory pure-Dart transforms (`rot180`, `rot90`, `inv`, `shadow`, `lowc`, `sp`) plus `blank`, `black`, and deterministic `noise` negative checks directly through `BarcodeEngineFfi`.
