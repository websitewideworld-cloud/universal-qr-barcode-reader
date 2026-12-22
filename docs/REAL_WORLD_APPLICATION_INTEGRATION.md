# Real-World Application Integration Guide

This library is a **pure offline 1D/stacked/postal barcode decoding engine** operating on raw pixel buffers. It does **not** include camera control, UI, database/inventory logic, networking, or JPEG/PNG file parsing. Host applications supply those components around the public C API.

| Application Type | Library Role | Required Host Components | Key Integration Notes |
|---|---|---|---|
| **Desktop Reader (C/C++)** | Decode raw image buffers via `UniversalQR::BarcodeReader` | File loader (e.g., `stb_image`/libpng), CLI or GUI | Reuse one `barcode_engine_t *`; link static or shared. |
| **Android Native App** | Decode YUV luma (`GRAY8`) or RGBA buffers via JNI/NDK | CameraX/Camera2, permissions, Kotlin UI | Pass plane-0 Y buffer directly with `row_stride` to avoid copies. |
| **Flutter App** | Decode via Dart FFI inside a background isolate | `camera`, `image_picker`, `image`, Flutter UI | Never call FFI on the UI isolate; see [FLUTTER_SCANNER_GUIDE.md](FLUTTER_SCANNER_GUIDE.md). |
| **iOS App** *(unverified)* | Standard CMake/C++17 library can compile for iOS | AVFoundation, Swift/Obj-C bridging header | No iOS CI runner or Xcode build has been verified yet. |
| **Inventory / Warehouse** | Decode ITF, ITF-14, Code 128, GS1-128, Code 39 | Scanner trigger UI, SKU database, GS1 AI parser | Parse GS1 Application Identifiers in app code from decoded text. |
| **Retail / POS** | Decode EAN-13, EAN-8, UPC-A, UPC-E, EAN-2/5 | Product catalog lookup, checkout state machine | Note family overlaps (`EAN-13`/`ISBN-13`/`ISSN`/`JAN-13`). |
| **Document / Label Scanning** | Decode Patch Code, Codablock F, Code 16K, Code 49 | PDF/TIFF rasterizer, page-splitting workflow | Crop to barcode ROI for faster throughput on high-DPI scans. |
| **Postal & Logistics** | Decode POSTNET, PLANET, IMb, RM4SCC, Mailmark, KIX, AusPost, Japan/Korea/Singapore Post, PostBar, UPU ID-tag, DPD, Swiss Post, China Post | Mail-piece imaging, address verification backend | Postal 4-state codes are more sensitive to skew/blur than linear 1D. |
| **Industrial / Healthcare** | Decode Code 11, MSI, UK Plessey, Telepen, Pharmacode, HIBC, BC412, PZN, Code 32 | Industrial camera trigger, PLC/EHR integration | Apply strict checksum validation and reject ambiguous short reads. |
| **Offline Batch Recognition** | Multi-threaded decoding across shared or per-thread engine | Directory scanner, image loader, CSV/JSON exporter | Safe to call concurrently from a worker thread pool. |

## Recommended Architecture

```text
Host App (UI / DB / Network / Camera / File I/O)
  └── Image Acquisition (file bytes or camera frame)
        └── Pixel Conversion (GRAY8 / RGB888 / RGBA8888 / BGR888 / BGRA8888)
              └── Universal QR Barcode Reader (public C API)
                    └── Format ID + Payload Text → App Business Logic
```
