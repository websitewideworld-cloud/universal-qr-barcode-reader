# Flutter Camera Scanner Guide

The Flutter application in [`tools/flutter_barcode_test_app/`](../tools/flutter_barcode_test_app/) is a clean real-time barcode scanner that uses **exclusively** the native Universal QR Barcode Reader C++ library through Dart FFI.

## 1. Dependencies (`pubspec.yaml`)

- `ffi`: Calls the compiled native shared library (`libuniversal_qr_barcode_reader.so`).
- `camera`: Live camera preview and frame streaming **only** (not a decoder).
- `image_picker`: System gallery image selection **only**.
- `image`: Decodes selected PNG/JPEG gallery files into raw RGBA8888 pixel buffers.

Zero third-party barcode-decoding packages are used.

## 2. Project Layout

```text
tools/flutter_barcode_test_app/
  lib/
    main.dart                       # Live camera preview, square frame, result card, From Gallery button
    ffi/barcode_ffi.dart            # Dart FFI bindings + 81-format name lookup (kBarcodeFormatNames)
    scanner/image_converter.dart    # Camera YUV420/BGRA -> GRAY8 ROI; gallery bytes -> RGBA8888
    scanner/decode_worker.dart      # Persistent background isolate hosting BarcodeEngineFfi
  android/app/src/main/
    AndroidManifest.xml             # CAMERA permission
    jniLibs/                        # Prebuilt native .so per ABI (arm64-v8a, x86_64, etc.)
  test/widget_test.dart             # UI smoke & 81-format name coverage tests
```

## 3. Android Setup & Permissions

- `android.permission.CAMERA` is declared in `AndroidManifest.xml`.
- Native library `libuniversal_qr_barcode_reader.so` must be bundled for the target ABI (e.g., `arm64-v8a`).

## 4. How Camera & Gallery Paths Work

- **Camera path**: Opens the back camera on launch → displays a centered square frame → extracts a centered 78% grayscale ROI from each YUV420 Y-plane (or BGRA8888) → throttles to `220 ms` with a single in-flight guard → decodes on `DecodeWorker` isolate via `barcode_engine_decode_gray()` → suppresses identical `(format, text)` hits for `3 s`.
- **Gallery path**: Taps **From Gallery** → picks an image → bakes EXIF orientation & caps max side to `1600 px` → converts to `RGBA8888` → sends to the same `DecodeWorker` isolate via `barcode_engine_decode_image()`.

## 5. Build & Run Commands

```bash
cd tools/flutter_barcode_test_app
flutter pub get
flutter test
flutter build apk --debug
flutter run -d <DEVICE_ID>
```

> **Verification Status**: `flutter pub get`, `flutter test` (`2/2`), and `flutter build apk --debug` succeeded. **Physical-device camera and gallery scanning verification is pending manual testing by the project owner.**
