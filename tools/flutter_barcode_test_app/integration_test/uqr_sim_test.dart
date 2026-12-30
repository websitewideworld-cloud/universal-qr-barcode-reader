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
    } finally {
      engine.dispose();
    }
  });
}
