# Real-World Camera Barcode Corpus

> **Status: PENDING COLLECTION.** Zero physical camera photographs have been collected or tested yet. Do **not** fabricate entries or claim real-camera validation has passed until legally usable photographs are added and evaluated through the public C API.

## Directory Layout (Proposed)

```text
tests/camera_corpus/
  README.md          # Collection criteria & schema
  manifest.json      # Ground-truth metadata (empty until photos are collected)
  images/            # (Ignored/external if large; legally usable photos only)
```

## Collection Criteria

When adding real photographic barcode samples, record:

- **Device**: Android model, camera sensor, resolution.
- **Distance**: Close (~10 cm), medium (~25 cm), far (~50 cm).
- **Angle**: Flat (0°), tilted (±15°–30°), perspective skew.
- **Lighting**: Daylight, indoor LED, low light, specular glare/shadow.
- **Surface / Print**: Matte paper, glossy label, thermal receipt, laser/inkjet print, packaging cardboard.
- **Focus / Motion**: Sharp, slight motion blur, mild autofocus softness.
- **Background**: Cluttered label, nearby border text, curved package.
- **Ground truth**: Exact expected `barcode_format_t`, expected payload string, license/provenance.

## `manifest.json` Entry Schema

```json
{
  "id": "cam_001",
  "image_path": "images/cam_001.jpg",
  "format": "BARCODE_FORMAT_EAN_13",
  "expected_payload": "4006381333931",
  "device": "Example Android Device",
  "distance_cm": 20,
  "angle_deg": 0,
  "lighting": "indoor_led",
  "surface": "matte_label",
  "print_method": "thermal",
  "blur": "none",
  "background": "packaging",
  "license": "CC0-1.0 / project-owned"
}
```
