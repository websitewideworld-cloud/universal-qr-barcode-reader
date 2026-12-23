# Public C API, Packaging, and External Integration

## 1. Public Headers (`include/barcode/`)

- [`barcode.h`](../include/barcode/barcode.h): C11/C++17-compatible public API (`extern "C"`).
- [`barcode_types.h`](../include/barcode/barcode_types.h): Status codes, pixel formats, 100 registered `barcode_format_t` identifiers (`1..100`), `barcode_rect_t`, `barcode_result_t`, `barcode_macro_pdf417_info_t`.
- [`barcode_version.h`](../include/barcode/barcode_version.h): Version macros (`BARCODE_VERSION_STRING`).

## 2. Error Codes (`barcode_status_t`)

| Code | Value | Meaning |
|---|---:|---|
| `BARCODE_STATUS_OK` | `0` | One or more symbols decoded. |
| `BARCODE_STATUS_INVALID_ARGUMENT` | `-1` | Null pointer, non-positive dimension, invalid stride, unsupported pixel format, or >64 MP image. |
| `BARCODE_STATUS_OUT_OF_MEMORY` | `-2` | Allocation failure (`std::bad_alloc` caught at C API boundary). |
| `BARCODE_STATUS_NOT_FOUND` | `-3` | Valid input processed, no barcode detected. |
| `BARCODE_STATUS_UNSUPPORTED_FORMAT` | `-4` | Reserved for unsupported symbology requests. |
| `BARCODE_STATUS_INTERNAL_ERROR` | `-5` | Unexpected internal exception caught at C API boundary. |

## 3. Supported Pixel Buffers (`barcode_pixel_format_t`)

The core native library operates strictly on caller-owned **raw pixel buffers** (it has **no** built-in JPEG/PNG/BMP file parser and zero third-party runtime dependencies):

- `BARCODE_PIXEL_FORMAT_GRAY8` (`1` byte/pixel, `row_stride >= width`)
- `BARCODE_PIXEL_FORMAT_RGB888` (`3` bytes/pixel, `row_stride >= width * 3`)
- `BARCODE_PIXEL_FORMAT_RGBA8888` (`4` bytes/pixel, `row_stride >= width * 4`)
- `BARCODE_PIXEL_FORMAT_BGR888` (`3` bytes/pixel, `row_stride >= width * 3`)
- `BARCODE_PIXEL_FORMAT_BGRA8888` (`4` bytes/pixel, `row_stride >= width * 4`)

Image file decoding (e.g., gallery PNG/JPEG photos) is performed by the host application before calling `barcode_engine_decode_image()` or `barcode_engine_decode_gray()`.

## 4. Memory Ownership

- `barcode_engine_create()` allocates an engine handle; release with `barcode_engine_destroy()`. Passing `NULL` is safe.
- `barcode_engine_decode_gray()` / `barcode_engine_decode_image()` return an allocated `barcode_result_list_t *` via `*out_results` (set to `NULL` on error). Release with `barcode_engine_free_results()`. Passing `NULL` is safe.
- Pointers inside `barcode_result_t` (`payload`, `text`, `decoder_id`) remain valid until `barcode_engine_free_results()` is called on the owning list.

## 5. CMake Installation and External Consumption

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release -DBARCODE_BUILD_SHARED=ON -DCMAKE_WINDOWS_EXPORT_ALL_SYMBOLS=ON
cmake --build build --config Release
cmake --install build --prefix ./install
```

External C and C++ consumer projects are provided in:
- [`examples/c_consumer/`](../examples/c_consumer/)
- [`examples/cpp_consumer/`](../examples/cpp_consumer/)

```bash
cmake -B build_c examples/c_consumer -DCMAKE_PREFIX_PATH=./install
cmake --build build_c --config Release
```

Both examples locate `UniversalQR::BarcodeReader` via `find_package(UniversalQRBarcodeReader REQUIRED)`.
