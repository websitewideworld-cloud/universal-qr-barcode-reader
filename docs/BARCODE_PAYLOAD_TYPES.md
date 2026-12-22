# Barcode Payload Types vs. Barcode Symbologies

**Universal QR Barcode Reader** strictly separates **symbology decoding** (native C++17 core) from **payload interpretation** (optional host application layer).

## Core Principle

A barcode symbology defines how data bits are visually encoded and error-corrected in an image (e.g., QR Code, Data Matrix, Aztec Code, PDF417, EAN-13, Code 128).

A **payload type** is an application convention written inside the decoded text or byte string:

```
QR Code image  ──►  Native decoder (src/2d/qr/)  ──►  format = BARCODE_FORMAT_QR_CODE
                                                      payload = "WIFI:T:WPA;S:MyNet;P:secret;;"
                                                      ──►  App parser classifies as Wi-Fi configuration
```

**Never create separate `BARCODE_FORMAT_*` enum identifiers for payload types.**

## Common Payload Conventions (Host Application Layer)

| Payload Category | Typical Prefix / Syntax | Common Symbology | Handled By |
|---|---|---|---|
| **Plain Text** | Arbitrary UTF-8 / Latin-1 text | Any 1D/2D | Host app (default) |
| **Website URL** | `http://`, `https://` | QR Code, Data Matrix, Aztec | Host app |
| **Wi-Fi Configuration** | `WIFI:T:<type>;S:<ssid>;P:<pass>;H:<hidden>;;` | QR Code | Host app |
| **vCard Contact** | `BEGIN:VCARD` … `END:VCARD` | QR Code | Host app |
| **MeCard Contact** | `MECARD:N:...;TEL:...;;` | QR Code | Host app |
| **Email** | `mailto:<addr>?subject=...` or `MATMSG:` | QR Code | Host app |
| **Telephone** | `tel:+1234567890` | QR Code | Host app |
| **SMS** | `smsto:<number>:<message>` or `sms:` | QR Code | Host app |
| **Geographic Location** | `geo:<lat>,<lon>` | QR Code | Host app |
| **Calendar Event** | `BEGIN:VEVENT` … `END:VEVENT` | QR Code | Host app |
| **Payment URI** | `upi://pay?...`, `BCD\n002\n...` (EPC), `bitcoin:...` | QR Code | Host app |
| **App Store / Deep Link** | `https://play.google.com/...`, custom URI scheme | QR Code | Host app |
| **GS1 Element String** | FNC1 / `]Q3`, `]d2`, `]C1` + Application Identifiers `(01)...(17)...` | GS1-128, QR Code, Data Matrix, Aztec | Host app (native decoder preserves raw bytes/text & FNC1 metadata) |
| **AAMVA Driver License** | `@\n\x1e\rANSI ...` | PDF417 | Host app |
| **Boarding Pass (BCBP)** | `M1...` (IATA Res 792) | PDF417, Aztec, Data Matrix, QR Code | Host app |

## Contract for the Native C API

1. `barcode_result_t::format` always reports the **actual barcode symbology** (`BARCODE_FORMAT_QR_CODE`, `BARCODE_FORMAT_DATA_MATRIX`, `BARCODE_FORMAT_AZTEC_CODE`, `BARCODE_FORMAT_PDF417`, etc.).
2. `barcode_result_t::payload` / `payload_length` contains the exact decoded bytes.
3. `barcode_result_t::text` contains a null-terminated string representation of the decoded payload.
4. No network calls, URL fetching, Wi-Fi auto-joining, or payment execution ever occur inside the native decoder.
