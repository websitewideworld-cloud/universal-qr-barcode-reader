# Code 128 independent image provenance

The PGM fixtures in this directory were converted from independent ZXing Java Code 128 black-box test PNG images.

- Source repository: https://github.com/zxing/zxing
- Source revision used for the repository audit: `1ef99b74a35fd8bd9ab509359fd1083f221e1a63`
- Source test directory: `core/src/test/resources/blackbox/code128-1/`
- Source files:
  - `1.png` -> `code128_168901.pgm`, expected payload `168901`
  - `2.png` -> `code128_code128.pgm`, expected payload `Code 128`
  - `3.png` -> `code128_digits.pgm`, expected payload `102030405060708090`
- License: upstream ZXing Java image fixtures are subject to the repository Apache-2.0 and bundled component terms. These PGM conversions contain no upstream source code.
- Processing: PNG pixels were converted to 8-bit grayscale PGM P5 files. No ZXing or Zint decoder participated in conversion or expected-payload selection.
- Use: independent real-image-buffer regressions through the public C API.
