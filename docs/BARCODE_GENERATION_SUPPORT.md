# Barcode Generation Support Matrix

Development-time test-vector generation is strictly separated from the zero-dependency C/C++ runtime decoder library.

| Symbology | Decoder | Generator | Generator Source | Round-Trip Test |
|---|---|---|---|---|
| Code 128 | Implemented | Available | `tools/barcode_generator/generate_fixtures.py` / Zint | Passed |
| Code 39 | Implemented | Available | Zint / `generate_fixtures.py` | Passed |
| Code 93 | Implemented | Available | Zint | Passed |
| ITF | Implemented | Available | Zint | Passed |
| EAN-13 / EAN-8 / UPC-A / UPC-E | Implemented | Available | Zint | Passed |
| USPS POSTNET / PLANET / IMb | Implemented | Available | Zint | Passed |
| Royal Mail RM4SCC / KIX / Mailmark | Implemented | Available | Zint | Passed |
| Australia Post / Japan Post | Implemented | Available | Zint | Passed |
| Pharmacode 1T / 2T | Implemented | Available | Zint | Passed |
| GS1 DataBar Family | Implemented | Available | Zint | Passed |
