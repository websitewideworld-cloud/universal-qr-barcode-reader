import 'package:flutter_test/flutter_test.dart';
import 'package:universal_1d_barcode_test_app/ffi/barcode_ffi.dart';
import 'package:universal_1d_barcode_test_app/scanner/scan_filter.dart';

DecodedBarcode _code(int format, String text, {int w = 120, int h = 120}) =>
    DecodedBarcode(
      format: format,
      text: text,
      orientationDegrees: 0,
      decoderId: 'test',
      boxWidth: w,
      boxHeight: h,
    );

void main() {
  test('ScanStabilityGate rejects single noisy frame and confirms 2 consecutive hits', () {
    final gate = ScanStabilityGate(
      requiredConsecutiveHits: 2,
      stabilityWindow: const Duration(milliseconds: 1500),
      duplicateCooldown: const Duration(seconds: 3),
    );
    final t0 = DateTime(2026, 1, 1, 12, 0, 0);
    final qr = [_code(82, 'https://example.com')];

    expect(gate.accept(qr, now: t0), isFalse);
    expect(gate.accept(qr, now: t0.add(const Duration(milliseconds: 250))), isTrue);
    // Duplicate within cooldown must be suppressed.
    expect(gate.accept(qr, now: t0.add(const Duration(milliseconds: 500))), isFalse);
    expect(gate.accept(qr, now: t0.add(const Duration(milliseconds: 750))), isFalse);
    // After cooldown expires, 2 consecutive frames confirm again.
    expect(gate.accept(qr, now: t0.add(const Duration(seconds: 4))), isFalse);
    expect(gate.accept(qr, now: t0.add(const Duration(seconds: 4, milliseconds: 250))), isTrue);
  });

  test('ScanStabilityGate resets on mismatched payload or expired stability window', () {
    final gate = ScanStabilityGate(
      requiredConsecutiveHits: 2,
      stabilityWindow: const Duration(milliseconds: 1000),
    );
    final t0 = DateTime(2026, 1, 1, 12, 0, 0);
    expect(gate.accept([_code(82, 'A')], now: t0), isFalse);
    expect(gate.accept([_code(82, 'B')], now: t0.add(const Duration(milliseconds: 200))), isFalse);
    expect(gate.accept([_code(82, 'B')], now: t0.add(const Duration(milliseconds: 2000))), isFalse);
    expect(gate.accept([_code(82, 'B')], now: t0.add(const Duration(milliseconds: 2200))), isTrue);
  });

  test('filterByMinSize drops tiny background barcodes and keeps unknown bounds', () {
    final results = [
      _code(82, 'tiny', w: 12, h: 12),
      _code(82, 'valid', w: 80, h: 80),
      _code(82, 'nobounds', w: 0, h: 0),
    ];
    final filtered = filterByMinSize(results, minSizePx: 24);
    expect(filtered.map((r) => r.text).toList(), equals(['valid', 'nobounds']));
  });

  test('filterByFormats restricts to configured allow-list', () {
    final results = [
      _code(82, 'qr'),
      _code(26, 'c39'),
    ];
    final filtered = filterByFormats(results, {82});
    expect(filtered.map((r) => r.text).toList(), equals(['qr']));
  });

  test('ScanConfig presets map to expected native BarcodeDecodeOptions', () {
    final fast = ScanConfig.cameraFast.toNativeOptions(orientationHintOverride: 90);
    expect(fast.maxResults, equals(1));
    expect(fast.enableAdaptive, isFalse);
    expect(fast.enableInverted, isTrue);
    expect(fast.enableDownscale, isTrue);
    expect(fast.minContrastRange, equals(10));
    expect(fast.orientationHint, equals(90));

    final robust = ScanConfig.galleryRobust.toNativeOptions();
    expect(robust.maxResults, equals(0));
    expect(robust.enableAdaptive, isTrue);
    expect(robust.enableInverted, isTrue);
    expect(robust.enableDownscale, isTrue);
    expect(robust.orientationHint, equals(0));
    expect(robust.enableDenoise, isFalse);
    expect(robust.isPure, isFalse);
    expect(robust.textMode, equals(kBarcodeTextModePlain));
    expect(robust.characterSet, equals(kBarcodeCharsetAuto));
    expect(robust.minConfidence, equals(0));

    const custom = ScanConfig(
      enableDenoise: true,
      isPure: true,
      textMode: kBarcodeTextModeHex,
      characterSet: kBarcodeCharsetUtf8,
      minConfidence: 60,
    );
    final customOpts = custom.toNativeOptions();
    expect(customOpts.enableDenoise, isTrue);
    expect(customOpts.isPure, isTrue);
    expect(customOpts.textMode, equals(kBarcodeTextModeHex));
    expect(customOpts.characterSet, equals(kBarcodeCharsetUtf8));
    expect(customOpts.minConfidence, equals(60));
  });

  test('DecodedBarcode defaults confidence to 0', () {
    final code = _code(26, 'A1');
    expect(code.confidence, equals(0));
  });
}
