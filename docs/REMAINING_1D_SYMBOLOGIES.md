# Remaining 1D Barcode Symbologies Audit

Audit date: 2026-12-15  
Baseline commit: `35f7b0910d526b0c1330946b973d80d2136fc25f` (80 registered C API formats)

## Exhaustive Candidate Classification

| Candidate | Classification | Evidence / Notes |
|---|---|---|
| Code 412 SEMI | ALREADY_IMPLEMENTED | `BARCODE_FORMAT_BC412` |
| Code 2/5 3 Bars Datalogic | ALREADY_IMPLEMENTED | `BARCODE_FORMAT_CODE_2_OF_5_DATA_LOGIC` |
| Code 2/5 3 Bars Matrix | ALREADY_IMPLEMENTED | `BARCODE_FORMAT_MATRIX_2_OF_5` |
| Rational Codebar | ALREADY_IMPLEMENTED | `BARCODE_FORMAT_CODABAR` |
| Canadian Postal | ALREADY_IMPLEMENTED | `BARCODE_FORMAT_POSTBAR_C10`, `D22`, `G12` |
| British Postal | ALREADY_IMPLEMENTED | `BARCODE_FORMAT_ROYAL_MAIL_RM4SCC`, `BARCODE_FORMAT_ROYAL_MAIL_MAILMARK` |
| ISBT-128 | APPLICATION_CONVENTION | Blood/tissue application standard over Code 128 (`BARCODE_FORMAT_CODE_128`) |
| DUN-14 | APPLICATION_CONVENTION | Distribution Unit Number over ITF-14 (`BARCODE_FORMAT_ITF_14`) |
| SCC-14 | APPLICATION_CONVENTION | Shipping Container Code over ITF-14 / GS1-128 |
| NVE-18 | APPLICATION_CONVENTION | SSCC-18 over GS1-128 (`BARCODE_FORMAT_GS1_128`) |
| Code CIP | APPLICATION_CONVENTION | French pharmaceutical convention over Code 39 / Code 128 |
| Code 39 Reduced | CHARACTER_ENCODING_MODE | Standard 43-char Code 39 (`BARCODE_FORMAT_CODE_39`) |
| Code 93i | CONFIRMED_MISSING_VARIANT | Code 93 variant with FNC1 / extended mode |
| Code 2/5 Compressed | CONFIRMED_MISSING_VARIANT | Compressed 2 of 5 variant |
| Code 2/5 Inverted | CONFIRMED_MISSING_VARIANT | Inverted-polarity 2 of 5 variant |
| Code 2 of 7 | ALIAS_OR_DUPLICATE | Alias for Codabar (`BARCODE_FORMAT_CODABAR`) |
| BCD Matrix | ALIAS_OR_DUPLICATE | Alias for Matrix 2 of 5 (`BARCODE_FORMAT_MATRIX_2_OF_5`) |
| Postal-4i | ALIAS_OR_DUPLICATE | Generic term for 4-state postal barcodes already covered |
| PosiCode A / B | UNVERIFIED | Position-modulated 1D grid symbology; no open-source decoder in `third_party/` |
| ADS Anker / Code ABC Anker | BLOCKED | Proprietary legacy POS symbology; no public decoder or test vectors |
| Code 13 | BLOCKED | Proprietary/niche industrial profile; no public decoder or test vectors |
| Label Code IV / V | BLOCKED | Legacy industrial/library format; no open-source decoder or test vectors |
| IBM Delta Distance A | BLOCKED | Proprietary legacy IBM symbology; no public decoder or test vectors |
| Code STK | UNVERIFIED | No standardized 1D specification or open-source decoder found |
| Binary Code | NOT_A_1D_SYMBOLOGY | Generic non-standardized term |
