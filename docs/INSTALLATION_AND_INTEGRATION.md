# Installation and Integration Guide

This guide covers building, installing, and integrating **Universal QR Barcode Reader** (`v0.0.0`) into C, C++, desktop, Android NDK, and Flutter applications.

## 1. Requirements & Compilers

- **Core library dependencies**: **None** (zero third-party runtime dependencies; standard C11/C++17 library only).
- **Build system**: CMake **3.16+**
- **Supported compilers**:
  - Linux: GCC 9+ or Clang 11+
  - Windows: MSVC 2019+ (Visual Studio 16+)
  - macOS: AppleClang 12+
  - Android: Android NDK r25+ (tested on NDK `28.2.13676358`, `arm64-v8a`)

## 2. Building from Source

### Shared library (for FFI / dynamic linking)

```bash
cmake -B build \
  -DCMAKE_BUILD_TYPE=Release \
  -DBARCODE_BUILD_SHARED=ON \
  -DCMAKE_WINDOWS_EXPORT_ALL_SYMBOLS=ON \
  -DBARCODE_BUILD_TESTS=ON \
  -DBARCODE_BUILD_EXAMPLES=ON
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

### Static library

```bash
cmake -B build-static \
  -DCMAKE_BUILD_TYPE=Release \
  -DBARCODE_BUILD_SHARED=OFF \
  -DBARCODE_BUILD_TESTS=ON
cmake --build build-static --config Release
ctest --test-dir build-static -C Release --output-on-failure
```

## 3. Installing via CMake

```bash
cmake --install build --config Release --prefix ./install_prefix
```

Installed layout:

```text
install_prefix/
  include/barcode/
    barcode.h
    barcode_types.h
    barcode_version.h
  lib/
    libuniversal_qr_barcode_reader.so | .dylib | .a  (or universal_qr_barcode_reader.lib on Windows)
    cmake/UniversalQRBarcodeReader/
      UniversalQRBarcodeReaderConfig.cmake
      UniversalQRBarcodeReaderConfigVersion.cmake
      UniversalQRBarcodeReaderTargets.cmake
  bin/                                                 (Windows DLL: universal_qr_barcode_reader.dll)
```

## 4. Consuming from an External CMake Project

### C Consumer (`examples/c_consumer/`)

```cmake
cmake_minimum_required(VERSION 3.16)
project(c_consumer_example LANGUAGES C)

find_package(UniversalQRBarcodeReader REQUIRED)

add_executable(c_consumer_example main.c)
target_link_libraries(c_consumer_example PRIVATE UniversalQR::BarcodeReader)
```

```bash
cmake -B build_c examples/c_consumer -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$PWD/install_prefix"
cmake --build build_c --config Release
```

### C++ Consumer (`examples/cpp_consumer/`)

```cmake
cmake_minimum_required(VERSION 3.16)
project(cpp_consumer_example LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(UniversalQRBarcodeReader REQUIRED)

add_executable(cpp_consumer_example main.cpp)
target_link_libraries(cpp_consumer_example PRIVATE UniversalQR::BarcodeReader)
```

```bash
cmake -B build_cpp examples/cpp_consumer -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$PWD/install_prefix"
cmake --build build_cpp --config Release
```

### Runtime library path

- **Linux**: `LD_LIBRARY_PATH=/path/to/install_prefix/lib ./c_consumer_example`
- **macOS**: `DYLD_LIBRARY_PATH=/path/to/install_prefix/lib ./c_consumer_example`
- **Windows**: Copy `universal_qr_barcode_reader.dll` next to the executable or add `install_prefix/bin` to `PATH`.

## 5. Android NDK Integration

```bash
cmake -B build-android-arm64 \
  -DCMAKE_TOOLCHAIN_FILE="$ANDROID_NDK/build/cmake/android.toolchain.cmake" \
  -DANDROID_ABI=arm64-v8a \
  -DANDROID_PLATFORM=android-24 \
  -DCMAKE_BUILD_TYPE=Release \
  -DBARCODE_BUILD_SHARED=ON \
  -DBARCODE_BUILD_TESTS=OFF \
  -DBARCODE_BUILD_EXAMPLES=OFF
cmake --build build-android-arm64
```

Place the resulting `libuniversal_qr_barcode_reader.so` inside your Android app's `jniLibs/<abi>/` directory and load it via JNI or Dart FFI.

## 6. Flutter FFI Integration

See [docs/FLUTTER_SCANNER_GUIDE.md](FLUTTER_SCANNER_GUIDE.md) for the complete Dart FFI wrapper, background isolate worker, camera frame conversion, and gallery image decoding pipeline.
