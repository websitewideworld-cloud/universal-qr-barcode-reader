# Flutter Camera Barcode Scanner

The Flutter application in [`tools/flutter_barcode_test_app/`](../tools/flutter_barcode_test_app/) is a real-time barcode scanner that uses **exclusively** the native Universal QR Barcode Reader C++ library through Dart FFI (`BarcodeEngineFfi`).

## Pipeline

```text
Camera Preview (camera plugin) / Gallery Picker (image_picker)
  → Pixel conversion to GRAY8 / RGBA8888
  → Background Isolate (non-blocking UI)
  → Dart FFI (barcode_engine_decode_gray / barcode_engine_decode_image)
  → Native C++17 Decoder (100 registered formats, grayscale + color-preserving RGBA8888)
  → Result card (decoded payload + format name)
```

No third-party barcode-decoding package is used anywhere in the application.

## Features

- Opens the device camera directly on launch (requests `CAMERA` permission).
- Displays a centered **square scanning frame** aligned with the live preview.
- Automatically scans frames continuously (throttled, duplicate-result suppression, off the UI thread).
- Displays the decoded payload and format name when a barcode is detected.
- Bottom-positioned **From Gallery** button to pick an image and decode it through the same native C++ library.

## Running on Android

```bash
cd tools/flutter_barcode_test_app
flutter pub get
flutter run -d <DEVICE_ID>
```

> **Note**: Physical-device camera and gallery scanning validation is **pending manual testing by the project owner**. The agent builds the debug APK and verifies Dart/widget tests only.
