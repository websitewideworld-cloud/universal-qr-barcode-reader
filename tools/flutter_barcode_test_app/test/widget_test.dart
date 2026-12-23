import 'package:flutter_test/flutter_test.dart';
import 'package:universal_1d_barcode_test_app/ffi/barcode_ffi.dart';
import 'package:universal_1d_barcode_test_app/main.dart';

void main() {
  testWidgets('Scanner screen displays instruction and From Gallery button',
      (WidgetTester tester) async {
    await tester.pumpWidget(const BarcodeScannerApp());
    expect(find.text('Align barcode inside the square frame'), findsOneWidget);
    expect(find.text('From Gallery'), findsOneWidget);
  });

  test('Format name lookup covers all 100 registered formats', () {
    for (var id = 1; id <= 100; id++) {
      expect(kBarcodeFormatNames.containsKey(id), isTrue,
          reason: 'Missing format name for ID $id');
      expect(barcodeFormatName(id), isNotEmpty);
    }
  });
}
