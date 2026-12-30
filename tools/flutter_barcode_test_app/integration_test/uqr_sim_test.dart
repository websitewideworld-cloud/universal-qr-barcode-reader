import 'dart:typed_data';

import 'package:flutter_test/flutter_test.dart';
import 'package:integration_test/integration_test.dart';
import 'package:universal_1d_barcode_test_app/ffi/barcode_ffi.dart';

/// Renders Code 39 "*A1*" (narrow=1, wide=3, inter-char space=1), matching
/// tests/unit/test_code39.c.
Uint8List _renderCode39A1(int width, int height, int scale, {bool reverse = false}) {
  const widths = <int>[
    10, 1, 3, 1, 1, 3, 1, 3, 1, 1, 1, 3, 1, 1, 1, 1, 3, 1, 1, 3, 1,
    3, 1, 1, 3, 1, 1, 1, 1, 3, 1, 1, 3, 1, 1, 3, 1, 3, 1, 1, 10,
  ];
  final buf = Uint8List(width * height)..fillRange(0, width * height, 255);

  var x = 0;
  for (var i = 0; i < widths.length; i++) {
    final idx = reverse ? (widths.length - 1 - i) : i;
    final isBar = idx.isOdd;
    final w = widths[idx] * scale;
    for (var dx = 0; dx < w && x < width; dx++, x++) {
      if (isBar) {
        for (var y = 0; y < height; y++) {
          buf[y * width + x] = 0;
        }
      }
    }
  }
  return buf;
}

void main() {
  IntegrationTestWidgetsFlutterBinding.ensureInitialized();

  testWidgets('Universal QR native FFI decodes Code 39 and rejects blank frame in iOS Simulator',
      (WidgetTester tester) async {
    final engine = BarcodeEngineFfi.open();
    try {
      expect(engine.version, isNotEmpty);
      expect(engine.supportedFormatCount, greaterThanOrEqualTo(100));

      // Forward 1x Code 39 "*A1*"
      const w = 96;
      const h = 16;
      final img = _renderCode39A1(w, h, 1);
      final results = engine.decodeGray(img, w, h, w);
      expect(results.length, 1);
      expect(results.first.format, 26); // BARCODE_FORMAT_CODE_39
      expect(results.first.formatName, 'Code 39');
      expect(results.first.text, 'A1');
      expect(results.first.orientationDegrees, 0);

      // Blank frame rejection
      final blank = Uint8List(64 * 16)..fillRange(0, 64 * 16, 255);
      final blankResults = engine.decodeGray(blank, 64, 16, 64);
      expect(blankResults, isEmpty);

      // Options-based decodeGray: maxResults=1, enableAdaptive=false (fast mode)
      final fastResults = engine.decodeGray(
        img,
        w,
        h,
        w,
        options: const BarcodeDecodeOptions(maxResults: 1, enableAdaptive: false),
      );
      expect(fastResults.length, 1);
      expect(fastResults.first.format, 26); // BARCODE_FORMAT_CODE_39
      expect(fastResults.first.text, 'A1');

      // Inverted Code 39: enableInverted=false rejects, enableInverted=true decodes
      final invImg = Uint8List.fromList(img.map((v) => 255 - v).toList(growable: false));
      final noInvResults = engine.decodeGray(
        invImg,
        w,
        h,
        w,
        options: const BarcodeDecodeOptions(enableInverted: false),
      );
      expect(noInvResults, isEmpty);

      final invResults = engine.decodeGray(
        invImg,
        w,
        h,
        w,
        options: const BarcodeDecodeOptions(enableInverted: true),
      );
      expect(invResults.length, 1);
      expect(invResults.first.format, 26); // BARCODE_FORMAT_CODE_39
      expect(invResults.first.text, 'A1');

      // Low-contrast uniform frame (range 7) rejected by minContrastRange=10
      final lowContrast = Uint8List(64 * 64);
      for (var i = 0; i < lowContrast.length; i++) {
        lowContrast[i] = 120 + (i % 8);
      }
      final lowContrastResults = engine.decodeGray(
        lowContrast,
        64,
        64,
        64,
        options: const BarcodeDecodeOptions(minContrastRange: 10),
      );
      expect(lowContrastResults, isEmpty);

      // RGBA8888 decodeImage with options
      final rgba = Uint8List(w * h * 4);
      for (var i = 0; i < img.length; i++) {
        rgba[i * 4 + 0] = img[i];
        rgba[i * 4 + 1] = img[i];
        rgba[i * 4 + 2] = img[i];
        rgba[i * 4 + 3] = 255;
      }
      final rgbaResults = engine.decodeImage(
        rgba,
        w,
        h,
        w * 4,
        2, // BARCODE_PIXEL_FORMAT_RGBA8888
        options: const BarcodeDecodeOptions(maxResults: 1),
      );
      expect(rgbaResults.length, 1);
      expect(rgbaResults.first.format, 26); // BARCODE_FORMAT_CODE_39
      expect(rgbaResults.first.text, 'A1');
    } finally {
      engine.dispose();
    }
  });
}
