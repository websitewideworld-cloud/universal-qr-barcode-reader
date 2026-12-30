import '../ffi/barcode_ffi.dart';

/// Scanning speed vs thoroughness preset for live camera and gallery modes.
enum ScanMode {
  fast,
  balanced,
  robust,
}

/// Configurable, backward-compatible scanning options for camera and gallery.
class ScanConfig {
  const ScanConfig({
    this.mode = ScanMode.balanced,
    this.roiFraction = 0.78,
    this.maxResults = 1,
    this.minBarcodeSizePx = 24,
    this.requiredStableFrames = 2,
    this.stabilityWindow = const Duration(milliseconds: 1500),
    this.duplicateCooldown = const Duration(seconds: 3),
    this.enableInverted = true,
    this.enableDownscale = true,
    this.enableAdaptive = true,
    this.minContrastRange = 10,
    this.orientationHint = 0,
    this.allowedFormats,
    this.enableDenoise = false,
    this.isPure = false,
    this.textMode = kBarcodeTextModePlain,
    this.characterSet = kBarcodeCharsetAuto,
    this.minConfidence = 0,
  });

  final ScanMode mode;
  final double roiFraction;
  final int maxResults;
  final int minBarcodeSizePx;
  final int requiredStableFrames;
  final Duration stabilityWindow;
  final Duration duplicateCooldown;
  final bool enableInverted;
  final bool enableDownscale;
  final bool enableAdaptive;
  final int minContrastRange;
  final int orientationHint;
  final Set<int>? allowedFormats;
  final bool enableDenoise;
  final bool isPure;
  final int textMode;
  final int characterSet;
  final int minConfidence;

  /// Fast preset optimized for low-latency live camera scanning.
  static const ScanConfig cameraFast = ScanConfig(
    mode: ScanMode.fast,
    maxResults: 1,
    enableAdaptive: false,
    enableInverted: true,
    enableDownscale: true,
    minContrastRange: 10,
  );

  /// Thorough preset for full-image gallery scanning.
  static const ScanConfig galleryRobust = ScanConfig(
    mode: ScanMode.robust,
    roiFraction: 1.0,
    maxResults: 0,
    minBarcodeSizePx: 0,
    requiredStableFrames: 1,
    enableAdaptive: true,
    enableInverted: true,
    enableDownscale: true,
    minContrastRange: 10,
  );

  BarcodeDecodeOptions toNativeOptions({int? orientationHintOverride}) {
    final effAdaptive = mode == ScanMode.fast ? false : enableAdaptive;
    final int nativeScanMode = switch (mode) {
      ScanMode.fast => kBarcodeScanModeFast,
      ScanMode.balanced => kBarcodeScanModeBalanced,
      ScanMode.robust => kBarcodeScanModeRobust,
    };
    return BarcodeDecodeOptions(
      maxResults: maxResults,
      enableInverted: enableInverted,
      enableDownscale: enableDownscale,
      enableAdaptive: effAdaptive,
      minContrastRange: minContrastRange,
      orientationHint: orientationHintOverride ?? orientationHint,
      scanMode: nativeScanMode,
      allowedFormats: allowedFormats?.toList(growable: false),
      enableDenoise: enableDenoise,
      isPure: isPure,
      textMode: textMode,
      characterSet: characterSet,
      minConfidence: minConfidence,
    );
  }
}

/// Filters camera detections by minimum bounding-box side length.
/// Results without populated bounds (0x0) are preserved so valid detections
/// from decoders that omit bounding boxes are not dropped.
List<DecodedBarcode> filterByMinSize(
  List<DecodedBarcode> results, {
  int minSizePx = 24,
}) {
  if (minSizePx <= 0) return results;
  return results.where((r) {
    if (r.boxWidth <= 0 && r.boxHeight <= 0) return true;
    final longest = r.boxWidth >= r.boxHeight ? r.boxWidth : r.boxHeight;
    return longest >= minSizePx;
  }).toList(growable: false);
}

/// Filters detections to an optional allow-list of format IDs.
List<DecodedBarcode> filterByFormats(
  List<DecodedBarcode> results,
  Set<int>? allowedFormats,
) {
  if (allowedFormats == null || allowedFormats.isEmpty) return results;
  return results
      .where((r) => allowedFormats.contains(r.format))
      .toList(growable: false);
}

/// Confirms camera detections across consecutive frames and suppresses
/// duplicate emissions during a cooldown window.
class ScanStabilityGate {
  ScanStabilityGate({
    this.requiredConsecutiveHits = 2,
    this.stabilityWindow = const Duration(milliseconds: 1500),
    this.duplicateCooldown = const Duration(seconds: 3),
  });

  final int requiredConsecutiveHits;
  final Duration stabilityWindow;
  final Duration duplicateCooldown;

  String? _candidateKey;
  int _candidateHits = 0;
  DateTime _candidateAt = DateTime.fromMillisecondsSinceEpoch(0);

  String? _lastConfirmedKey;
  DateTime _lastConfirmedAt = DateTime.fromMillisecondsSinceEpoch(0);

  static String keyFor(List<DecodedBarcode> results) =>
      results.map((r) => '${r.format}:${r.text}').join('|');

  /// Evaluates a non-empty list of detections from one camera frame.
  /// Returns `true` only when the detection is stable and not in cooldown.
  bool accept(List<DecodedBarcode> results, {DateTime? now}) {
    if (results.isEmpty) return false;
    final ts = now ?? DateTime.now();
    final key = keyFor(results);

    if (key == _candidateKey && ts.difference(_candidateAt) <= stabilityWindow) {
      _candidateHits++;
    } else {
      _candidateKey = key;
      _candidateHits = 1;
    }
    _candidateAt = ts;

    if (_candidateHits < requiredConsecutiveHits) {
      return false;
    }
    if (key == _lastConfirmedKey && ts.difference(_lastConfirmedAt) < duplicateCooldown) {
      return false;
    }

    _lastConfirmedKey = key;
    _lastConfirmedAt = ts;
    _candidateHits = 0;
    return true;
  }

  /// Records a confirmed gallery scan so immediate camera frames don't re-emit it.
  void markConfirmed(List<DecodedBarcode> results, {DateTime? now}) {
    if (results.isEmpty) return;
    _lastConfirmedKey = keyFor(results);
    _lastConfirmedAt = now ?? DateTime.now();
    _candidateKey = null;
    _candidateHits = 0;
  }

  void reset() {
    _candidateKey = null;
    _candidateHits = 0;
    _lastConfirmedKey = null;
  }
}
