# Practical API Usage Guide

All public entry points live in [`include/barcode/barcode.h`](../include/barcode/barcode.h), types/enums in [`include/barcode/barcode_types.h`](../include/barcode/barcode_types.h), and version macros in [`include/barcode/barcode_version.h`](../include/barcode/barcode_version.h).

## 1. Lifecycle & Basic Workflow

1. Create an engine once with `barcode_engine_create()`.
2. Pass caller-owned raw pixel buffers to `barcode_engine_decode_gray()` or `barcode_engine_decode_image()`.
3. Inspect results via `barcode_engine_get_result_count()` and `barcode_engine_get_result()`.
4. Always release each result list with `barcode_engine_free_results()`.
5. Destroy the engine on shutdown with `barcode_engine_destroy()`.

## 2. Function Reference

| Function | Purpose |
|---|---|
| `barcode_engine_get_version()` | Returns version string (e.g. `"0.0.0"`). |
| `barcode_engine_get_supported_formats(out, max)` | Writes supported `barcode_format_t` IDs into `out` and returns total count (`81`). |
| `barcode_engine_create()` | Allocates and initializes an immutable engine handle (`NULL` on OOM). |
| `barcode_engine_destroy(engine)` | Frees the engine handle (`NULL`-safe). |
| `barcode_engine_decode_gray(engine, px, w, h, stride, &out)` | Decodes an 8-bit grayscale (`GRAY8`) buffer. |
| `barcode_engine_decode_image(engine, px, w, h, stride, fmt, &out)` | Converts `GRAY8`/`RGB888`/`RGBA8888`/`BGR888`/`BGRA8888` to grayscale and decodes. |
| `barcode_engine_get_result_count(results)` | Returns number of decoded symbols (`0` if `NULL`). |
| `barcode_engine_get_result(results, idx, &out)` | Copies the `idx`-th `barcode_result_t` into `out`. |
| `barcode_engine_free_results(results)` | Frees a result list (`NULL`-safe). |

## 3. Complete C Example

```c
#include <barcode/barcode.h>
#include <stdio.h>
#include <stdlib.h>

int decode_gray_buffer(const uint8_t *gray, int32_t width, int32_t height, int32_t stride) {
    barcode_engine_t *engine = barcode_engine_create();
    if (!engine) {
        fprintf(stderr, "Failed to allocate decoder engine\n");
        return -1;
    }

    barcode_result_list_t *results = NULL;
    barcode_status_t status =
        barcode_engine_decode_gray(engine, gray, width, height, stride, &results);

    if (status == BARCODE_STATUS_OK && results) {
        size_t count = barcode_engine_get_result_count(results);
        for (size_t i = 0; i < count; ++i) {
            barcode_result_t item;
            if (barcode_engine_get_result(results, i, &item) == BARCODE_STATUS_OK) {
                printf("Format=%d Text=%s Orient=%d\n",
                       (int)item.format,
                       item.text ? item.text : "",
                       (int)item.orientation_degrees);
            }
        }
    } else if (status == BARCODE_STATUS_NOT_FOUND) {
        printf("No barcode detected.\n");
    } else {
        fprintf(stderr, "Decode error: %d\n", (int)status);
    }

    barcode_engine_free_results(results);
    barcode_engine_destroy(engine);
    return (status == BARCODE_STATUS_OK || status == BARCODE_STATUS_NOT_FOUND) ? 0 : -1;
}
```

## 4. Complete C++17 Example (RAII Wrapper)

```cpp
#include <barcode/barcode.h>
#include <iostream>
#include <memory>
#include <vector>

struct EngineDeleter {
    void operator()(barcode_engine_t *e) const { barcode_engine_destroy(e); }
};
struct ResultsDeleter {
    void operator()(barcode_result_list_t *r) const { barcode_engine_free_results(r); }
};

int main() {
    std::unique_ptr<barcode_engine_t, EngineDeleter> engine(barcode_engine_create());
    if (!engine) return 1;

    std::vector<uint8_t> rgba(64 * 16 * 4, 255);
    barcode_result_list_t *raw_results = nullptr;
    barcode_status_t st = barcode_engine_decode_image(
        engine.get(), rgba.data(), 64, 16, 64 * 4, BARCODE_PIXEL_FORMAT_RGBA8888, &raw_results);
    std::unique_ptr<barcode_result_list_t, ResultsDeleter> results(raw_results);

    if (st == BARCODE_STATUS_OK) {
        for (size_t i = 0; i < barcode_engine_get_result_count(results.get()); ++i) {
            barcode_result_t item{};
            if (barcode_engine_get_result(results.get(), i, &item) == BARCODE_STATUS_OK) {
                std::cout << "Format=" << item.format << " Text=" << item.text << "\n";
            }
        }
    }
    return 0;
}
```

## 5. Error Handling & Limits

- `BARCODE_STATUS_OK (0)`: At least one barcode decoded.
- `BARCODE_STATUS_INVALID_ARGUMENT (-1)`: Null pointer, `width <= 0`, `height <= 0`, `row_stride < width * bytes_per_pixel`, unsupported `barcode_pixel_format_t`, or image > **64 MP**.
- `BARCODE_STATUS_OUT_OF_MEMORY (-2)`: Allocation failure (`std::bad_alloc` caught at C API boundary).
- `BARCODE_STATUS_NOT_FOUND (-3)`: Valid image processed, no barcode detected.
- `BARCODE_STATUS_UNSUPPORTED_FORMAT (-4)`: Reserved.
- `BARCODE_STATUS_INTERNAL_ERROR (-5)`: Unexpected exception caught at C API boundary.

## 6. Memory Ownership & Thread Safety

- Caller owns the input pixel buffer for the duration of the decode call.
- `barcode_result_t::payload`, `text`, and `decoder_id` remain valid only until `barcode_engine_free_results()` is called on the owning `barcode_result_list_t *`.
- Concurrent decode calls across multiple threads are safe on either a **shared** `barcode_engine_t *` or **per-thread** engines (see [docs/THREAD_SAFETY_AND_SECURITY.md](THREAD_SAFETY_AND_SECURITY.md)). Never call `barcode_engine_destroy()` while another thread is actively decoding with that handle.
