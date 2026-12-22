# Permanent Project Rules

This document defines the permanent rules for the **Universal QR Barcode Reader** project. Every contributor and AI coding agent must follow these rules without exception.

## Project Identity

- This is a **new, independent open-source project** (`UniversalQRBarcodeReader`), originally branched from the `universal-1d-barcode-decoder` 1D decoding foundation.
- It is **not** QRNova. Never access, modify, or copy production code from QRNova.
- The objective is to build an independent, cross-platform C/C++ 1D and 2D (including QR) barcode decoding library with a stable C API. Do not claim 2D/QR decoding works until the native implementation and independent test vectors pass.

## Rule 1 — Public Source vs. Private Working Material

The public GitHub repository must contain **only**:
- Original production source code (`src/`)
- Public API headers (`include/`)
- CMake build files (`CMakeLists.txt`, `CMakePresets.json`, `cmake/`)
- Approved documentation (`docs/`, `README.md`, `CHANGELOG.md`, `CONTRIBUTING.md`, `SECURITY.md`, `CODE_OF_CONDUCT.md`)
- Approved license and attribution notices (`LICENSE`, `NOTICE`)
- Unit, integration, and regression tests (`tests/unit/`, `tests/integration/`, `tests/regression/`, `tests/test_vectors/`)
- CI configuration (`.github/workflows/`)
- Examples (`examples/`)

The public GitHub repository must **NOT** contain:
- Research reports, private research notes, or license investigation notes
- Downloaded upstream repositories or unapproved third-party source
- Experimental implementations, scratch code, or temporary logs
- Local build directories, compiler outputs, or IDE files
- Private or unapproved external test images or benchmark outputs

All private working material must stay under `private/` (or other explicitly ignored directories) and be excluded by `.gitignore`.

## Rule 2 — Always Update `.gitignore`

Whenever a new type of private working file, downloaded repository, report, build output, or research asset is introduced:
1. Determine whether it belongs in the public repository.
2. If not, add an appropriate rule to `.gitignore`.
3. Verify with `git check-ignore <path>` and `git status`.

## Rule 3 — Do Not Depend on Upstream Decoders by Default

- Existing open-source projects are **research references** only.
- Do not automatically integrate an upstream decoder into the production dependency graph.
- Study their algorithms, pattern tables, checksums, guard patterns, scanline processing, and edge cases, then implement compatible functionality in our own native C/C++ source tree.
- Do not copy code unless the license explicitly permits the intended use and all conditions are satisfied.
- Maintain an implementation provenance record for every decoder.

## Rule 4 — GitHub Actions CI Is Mandatory

- Every production change must be validated by automated CI.
- Never claim a library is buildable or stable merely because its source code exists.
- Never merge a production change if required CI checks fail.
- Never silently skip a failing test; any exclusion must have a documented reason and issue.

## Rule 5 — Technical Requirements Are Hard Constraints

The final production library must satisfy:
1. Cross-platform C11 / C++17 compatibility.
2. CMake-based builds.
3. Stable, versioned C API using fixed-width integers, opaque handles, and explicit memory ownership.
4. Zero third-party runtime dependencies.
5. Fully offline decoding (no cloud APIs, no internet requirement).
6. No mandatory camera framework; caller supplies grayscale/image pixel buffers.
7. Thread-safe decoding where supported.
8. Compatibility with Android NDK, iOS, Windows, Linux, and macOS.
