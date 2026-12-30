import '../ffi/barcode_ffi.dart';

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
