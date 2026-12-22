# Public Symbology Inventory

This inventory describes only decoder implementations and independent verification performed in this repository. It does not infer support from upstream ZXing-C++, AnyDCode, ZBar, Zint, or enum names.

Status meanings:

- `VERIFIED`: native implementation passes independent image and buffer regressions.
- `IMPLEMENTED_NOT_VERIFIED`: native implementation exists but independent image verification is incomplete.
- `NOT_IMPLEMENTED`: no native implementation exists in this repository.
- `GENERATOR_ONLY`: upstream data or tooling exists only as a generator/reference source.

| Format                           | Native implementation | Independent real-image verification | Status                   | Evidence                                                                 |
| -------------------------------- | --------------------: | ----------------------------------: | ------------------------ | ------------------------------------------------------------------------ |
| Code 128                         |                   Yes |                         In progress | IMPLEMENTED_NOT_VERIFIED | Native run-length decoder plus synthetic and independent PGM regressions |
| Code 11                          |                    No |                                  No | NOT_IMPLEMENTED          | Not imported or implemented from upstream                                |
| Standard Code 2 of 5             |                    No |                                  No | NOT_IMPLEMENTED          | Not imported or implemented from upstream                                |
| IATA Code 2 of 5                 |                    No |                                  No | NOT_IMPLEMENTED          | Not imported or implemented from upstream                                |
| Data Logic Code 2 of 5           |                    No |                                  No | NOT_IMPLEMENTED          | Not imported or implemented from upstream                                |
| Industrial Code 2 of 5           |                    No |                                  No | NOT_IMPLEMENTED          | Not imported or implemented from upstream                                |
| MSI Plessey                      |                    No |                                  No | NOT_IMPLEMENTED          | Not imported or implemented from upstream                                |
| UK Plessey                       |                    No |                                  No | NOT_IMPLEMENTED          | Not imported or implemented from upstream                                |
| Channel Code                     |                    No |                                  No | NOT_IMPLEMENTED          | Not imported or implemented from upstream                                |
| Flattermarken                    |                    No |                                  No | NOT_IMPLEMENTED          | Not imported or implemented from upstream                                |
| BC412                            |                    No |                                  No | NOT_IMPLEMENTED          | Not imported or implemented from upstream                                |
| Pharmacode One-Track             |                    No |                                  No | NOT_IMPLEMENTED          | Not imported or implemented from upstream                                |
| Pharmacode Two-Track             |                    No |                                  No | NOT_IMPLEMENTED          | Not imported or implemented from upstream                                |
| Australia Post Standard Customer |                    No |                                  No | NOT_IMPLEMENTED          | Not imported or implemented from upstream                                |
| Australia Post Reply Paid        |                    No |                                  No | NOT_IMPLEMENTED          | Not imported or implemented from upstream                                |
| Australia Post Routing           |                    No |                                  No | NOT_IMPLEMENTED          | Not imported or implemented from upstream                                |
| Australia Post Redirection       |                    No |                                  No | NOT_IMPLEMENTED          | Not imported or implemented from upstream                                |
| Dutch Post KIX                   |                    No |                                  No | NOT_IMPLEMENTED          | Not imported or implemented from upstream                                |
| Japan Post                       |                    No |                                  No | NOT_IMPLEMENTED          | Not imported or implemented from upstream                                |
| Korea Post                       |                    No |                                  No | NOT_IMPLEMENTED          | Not imported or implemented from upstream                                |
| USPS PLANET                      |                    No |                                  No | NOT_IMPLEMENTED          | Not imported or implemented from upstream                                |
| USPS Intelligent Mail            |                    No |                                  No | NOT_IMPLEMENTED          | Not imported or implemented from upstream                                |
| Royal Mail Mailmark 4-State      |                    No |                                  No | NOT_IMPLEMENTED          | Not imported or implemented from upstream                                |
| Brazilian CEPNet                 |                    No |                                  No | NOT_IMPLEMENTED          | Not imported or implemented from upstream                                |
| FIM                              |                    No |                                  No | NOT_IMPLEMENTED          | Not imported or implemented from upstream                                |
| Code 39                          |                    No |                                  No | NOT_IMPLEMENTED          | Enum/reserved identifier only                                            |
| Code 93                          |                    No |                                  No | NOT_IMPLEMENTED          | Enum/reserved identifier only                                            |
| EAN-13                           |                    No |                                  No | NOT_IMPLEMENTED          | Enum/reserved identifier only                                            |
| EAN-8                            |                    No |                                  No | NOT_IMPLEMENTED          | Enum/reserved identifier only                                            |
| UPC-A                            |                    No |                                  No | NOT_IMPLEMENTED          | Enum/reserved identifier only                                            |
| UPC-E                            |                    No |                                  No | NOT_IMPLEMENTED          | Enum/reserved identifier only                                            |
| ITF                              |                    No |                                  No | NOT_IMPLEMENTED          | Enum/reserved identifier only                                            |
| Codabar                          |                    No |                                  No | NOT_IMPLEMENTED          | Enum/reserved identifier only                                            |

## Verification boundary

ZXing-C++ and AnyDCode remain upstream references only. Their source, tests, licenses, or format lists do not establish support by this library.
