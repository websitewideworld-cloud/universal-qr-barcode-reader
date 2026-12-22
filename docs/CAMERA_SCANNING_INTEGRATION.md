# Camera Scanning Integration Guide

The native Universal QR Barcode Reader library **does not control device cameras**. This guide describes everything a host application must implement to build reliable real-time camera and gallery barcode scanning on top of the public C API.

## 1. End-to-End Pipeline

```text
Camera Permission & Preview (Host Plugin / OS API)
  → Live Camera Image Frame (YUV420 / NV21 / BGRA8888)
  → Center Square ROI Crop + Pixel Conversion (GRAY8 / RGBA8888)
  → Throttling Gate & Single In-Flight Guard
  → Background Thread / Isolate
  → Dart FFI / JNI → barcode_engine_decode_gray() / barcode_engine_decode_image()
  → Duplicate Result Suppression
  → Application UI (Payload + Format Name)
```

## 2. Camera Input Requirements

- **Permissions**: Request `android.permission.CAMERA` on Android (and equivalent camera usage description on other platforms). Handle denial gracefully with a retry action.
- **Pixel formats**:
  - **Android `YUV_420_888` / NV21**: Use **plane 0 (Y luminance)** directly as `BARCODE_PIXEL_FORMAT_GRAY8`. Always pass `plane.bytesPerRow` as `row_stride` and handle `pixelStride != 1` when present.
  - **iOS / desktop `BGRA8888`**: Either pass directly to `barcode_engine_decode_image(..., BARCODE_PIXEL_FORMAT_BGRA8888, ...)` or convert to `GRAY8` (`(77*R + 150*G + 29*B + 128) >> 8`).
- **Orientation & rotation**: The native pipeline automatically tries `0°`, `180°`, `90°`, `270°`, and small-angle projection deskew (`±15°`), so barcodes held horizontally or vertically inside the square frame can be decoded without rotating the buffer on the caller side.
- **ROI cropping**: Cropping to a centered square region matching the visible viewfinder reduces pixel count and speeds up per-frame decoding.

## 3. Scanning Behavior

- **Automatic continuous scanning**: Stream camera frames automatically without requiring a shutter button.
- **Frame throttling**: Limit submissions (e.g., every ~200–250 ms) and enforce a **single in-flight decode** guard so slow fallback frames never pile up in memory.
- **Duplicate suppression**: Suppress identical `(format, text)` notifications for a short cooldown (e.g., 2–3 seconds) while continuing to scan for new barcodes.
- **Quiet failure handling**: Do not show error dialogs when individual frames return `BARCODE_STATUS_NOT_FOUND`.
- **Lifecycle safety**: Stop the image stream and dispose the camera controller on app pause/background; reinitialize on resume.

## 4. Gallery / File Scanning

1. Open the system image picker and read encoded file bytes (PNG, JPEG, etc.).
2. Decode the image file into raw pixels using an image library (the core C++ decoder has **no** built-in JPEG/PNG parser).
3. Apply EXIF orientation baking and cap oversized dimensions (e.g., max side `1600 px`) to bound memory and latency.
4. Call the exact same native engine via `barcode_engine_decode_image(..., BARCODE_PIXEL_FORMAT_RGBA8888, ...)`.
5. Handle invalid/corrupt files and `BARCODE_STATUS_NOT_FOUND` cleanly in the UI.

## 5. Performance & Resource Management

- Always run native decode calls on a **background thread or isolate** so preview rendering stays smooth.
- Reuse one `barcode_engine_t *` per worker instead of recreating it per frame.
- Always free native pixel buffers and `barcode_result_list_t *` inside `finally`/RAII blocks.
- Keep `p99` worst-case latency in mind (`~89 ms` on ARM64 for hard negative frames in synthetic testing); ROI cropping significantly reduces runtime.
