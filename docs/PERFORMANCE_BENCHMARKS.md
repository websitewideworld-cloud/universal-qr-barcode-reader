# Performance Benchmarks

Measured on **Android ARM64** (device `68976633`, NDK `28.2.13676358`, Clang `19.0.1`, `-UNDEBUG -O2`) across the full **3,031-case** deterministic robustness corpus (Tier 0–4, all 81 registered formats).

## 1. Full-Corpus Latency & Memory (Android ARM64)

| Metric | Baseline (`3c44282`) | Improved Pipeline (V4) | Change |
|---|---:|---:|---:|
| Cases evaluated | 3,031 | 3,031 | — |
| Average latency | 3.275 ms | 10.996 ms | +7.721 ms |
| Median (`p50`) latency | 2.136 ms | 5.824 ms | +3.688 ms |
| `p95` latency | 9.190 ms | 36.081 ms | +26.891 ms |
| `p99` latency | 18.464 ms | 88.892 ms | +70.428 ms |
| Peak RSS (`MAX_RSS_KB`) | 4,136 KB | 4,256 KB | +120 KB (+2.9%) |

### Latency Trade-off Explanation

- **Clean images (Stage 0)** return immediately on the fast path with minimal overhead.
- **Hard degraded images** (strong shadows, 90°/180°/270° rotations, skewed labels, inverted reflectance, or negative buffers) proceed through Stages 1–5 (adaptive thresholding, median3, 4× subpixel sharpening, outer-border strip, rotation, gated projection deskew, inversion, and ordered weak fallbacks).
- Gating `estimate_skew_angles()` on `score > score_0 * 1.005` reduced average latency from **14.16 ms** (V2) down to **10.996 ms** (V4) without sacrificing skew recall.
- Peak memory overhead increased by only **120 KB** (~4.16 MiB total process RSS including the test harness).

## 2. Reproducing

```bash
python tools/barcode_validation/robustness.py --suite full --export-bundle /tmp/u1d_bundle
```

For fast desktop CI checks, use:

```bash
python tools/barcode_validation/robustness.py --suite smoke --json-out build/robustness_smoke.json
```
