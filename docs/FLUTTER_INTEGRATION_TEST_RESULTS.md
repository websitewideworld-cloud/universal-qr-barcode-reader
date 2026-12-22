# Flutter Integration & Device Test Results

- **App Location**: `tools/flutter_barcode_test_app/`
- **Integration**: Dart FFI (`lib/ffi/barcode_ffi.dart`) loading `libuniversal_1d_barcode_decoder.so` built via Android NDK CMake (`-DBARCODE_BUILD_SHARED=ON`) from the root `CMakeLists.txt`.
- **Public C API**: Consumes `barcode_engine_get_version`, `barcode_engine_create`, `barcode_engine_destroy`, `barcode_engine_decode_gray`, `barcode_engine_get_result_count`, `barcode_engine_get_result`, `barcode_engine_free_results`, `barcode_engine_get_supported_formats`.
- **Connected Device**: `68976633` (Android).

- **APK Build**: `app-debug.apk` built with Android NDK CMake (`libuniversal_1d_barcode_decoder.so` bundled).
- **Device Installation & Launch**: Installed on device `68976633` (`com.example.universal_1d_barcode_test_app`) and launched cleanly (`pidof` verified running).
- **Flutter Widget Tests**: `flutter test` passed (1/1).
