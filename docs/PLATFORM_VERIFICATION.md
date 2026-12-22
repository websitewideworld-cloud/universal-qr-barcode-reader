# Platform Verification Summary

This document records verified build, unit-test, clean-image validation, and robustness-testing status across supported platforms.

## 1. Platform Matrix

| Platform | Toolchain | Unit Tests (CTest) | Clean 81-Format Validation | Robustness Validation |
|---|---|---|---|---|
| **Linux** (`ubuntu-latest`) | CMake + GCC/Clang (GitHub Actions) | 22 / 22 passing (`ci.yml`) | 81 / 81 passing (`run_validation.py --all`) | Smoke suite enforced in `ci.yml` (`robustness.py --suite smoke`) |
| **Windows** (`windows-latest`) | CMake + MSVC (GitHub Actions) | 22 / 22 passing (`ci.yml`) | 81 / 81 passing (`run_validation.py --all`) | Smoke suite enforced in `ci.yml` (`robustness.py --suite smoke`) |
| **macOS** (`macos-latest`) | CMake + AppleClang (GitHub Actions) | 22 / 22 passing (`ci.yml`) | 81 / 81 passing (`run_validation.py --all`) | Smoke suite enforced in `ci.yml` (`robustness.py --suite smoke`) |
| **Android** (`arm64-v8a`, device `68976633`) | NDK `28.2.13676358`, Clang `19.0.1`, `-UNDEBUG -O2 -Werror -D_LIBCPP_HARDENED_MODE=4` | 22 / 22 passing (incl. updated `test_batch13_regressions` group 12) | 81 / 81 via Flutter FFI (`BarcodeEngineFfi`) | Full 3,031-case corpus measured + in-app Flutter smoke: **448 / 486 (92.2%)**, `NegSafety: PASS (FP:0)` |

## 2. Local Host Toolchain Note

On the development Windows host, `C:\MinGW\bin\g++.exe` fails with `{Illegal System DLL Relocation}`. Local C/C++ builds and assertion-enabled unit tests (`-UNDEBUG -Werror -D_LIBCPP_HARDENED_MODE=4`) were therefore executed using Android NDK `28.2.13676358` targeting `arm64-v8a` on device `68976633`. Desktop Windows/MSVC, Linux, and macOS builds are verified via GitHub Actions CI.

## 3. Baseline Commit Reference

- Clean-image 81/81 baseline across Linux, Windows, macOS: commit `3c44282a98bc3f47e812fca98c74cbd74d8f3be0`.
- All 3 required GitHub Actions workflows (`CI`, `Code Quality`, `License and Repository Hygiene Check`) must pass on every production commit.
