# Thread Safety and Security Testing

## 1. Thread-Safety Audit

A source-wide scan of `src/` verified:
- **Zero** mutable global variables or shared scratch buffers.
- The only function-local static tables (`src/decoders/postal/imb_decoder.cpp`: `lut5`, `lut2`, `rev5`, `rev2`) are initialized once via a C++11 thread-safe `static const bool` initializer lambda and are strictly read-only thereafter.
- `barcode_engine_t` holds only immutable decoder instances after `barcode_engine_create()` returns; all per-frame scanlines, histograms, rotated buffers, and result lists are allocated locally per call.
- **Guarantee**: Concurrent calls to `barcode_engine_decode_gray()` / `barcode_engine_decode_image()` on either **one shared `barcode_engine_t *`** or **independent engines per thread** are thread-safe. Do not call `barcode_engine_destroy()` concurrently with active decode calls on that same handle.

## 2. Security & Input Hardening

- **Signed integer overflow fixed** in `src/image/gray_image.cpp`: `row_stride < width * bpp` now uses 64-bit arithmetic (`int64_t`).
- **Allocation DoS guard**: Images exceeding `64 MP` (`64 * 1024 * 1024` pixels) are rejected with `BARCODE_STATUS_INVALID_ARGUMENT`.
- **Exception boundary safety**: `barcode_engine_decode_gray()` and `barcode_engine_decode_image()` catch `std::bad_alloc` (`BARCODE_STATUS_OUT_OF_MEMORY`) and unexpected exceptions (`BARCODE_STATUS_INTERNAL_ERROR`) before crossing `extern "C"`.

## 3. Permanent Verification (`test_security_threads`)

[`tests/unit/test_security_threads.cpp`](../tests/unit/test_security_threads.cpp) exercises:
- Null pointers, zero/negative dimensions, invalid strides, unsupported pixel format enums.
- Signed 32-bit overflow boundaries and >64 MP image dimensions.
- All 5 supported pixel formats (`GRAY8`, `RGB888`, `RGBA8888`, `BGR888`, `BGRA8888`) with unaligned row padding.
- 250 deterministic pseudo-random fuzz buffers (noise, checkerboard, gradients, varied dimensions/strides).
- Concurrent decoding (4 threads sharing one engine + 4 threads with independent engines).

GitHub Actions CI also builds and executes `test_security_threads` under **AddressSanitizer + UndefinedBehaviorSanitizer** (`-fsanitize=address,undefined`) on Linux (`ubuntu-latest`).
