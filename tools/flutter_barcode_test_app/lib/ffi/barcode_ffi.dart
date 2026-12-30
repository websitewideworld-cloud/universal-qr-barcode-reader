import 'dart:ffi';
import 'dart:io';
import 'dart:typed_data';
import 'package:ffi/ffi.dart';

const int kBarcodePixelFormatGray8 = 0;
const int kBarcodePixelFormatRgb888 = 1;
const int kBarcodePixelFormatRgba8888 = 2;
const int kBarcodePixelFormatBgr888 = 3;
const int kBarcodePixelFormatBgra8888 = 4;

const int kBarcodeScanModeDefault = 0;
const int kBarcodeScanModeFast = 1;
const int kBarcodeScanModeBalanced = 2;
const int kBarcodeScanModeRobust = 3;

const int kBarcodeTextModePlain = 0;
const int kBarcodeTextModeEscaped = 1;
const int kBarcodeTextModeHex = 2;
const int kBarcodeTextModeHri = 3;
const int kBarcodeTextModeEci = 4;

const int kBarcodeCharsetAuto = 0;
const int kBarcodeCharsetUtf8 = 1;
const int kBarcodeCharsetIso88591 = 2;
const int kBarcodeCharsetAscii = 3;
const int kBarcodeCharsetBinary = 4;

const Map<int, String> kBarcodeFormatNames = {
  0: 'Unknown',
  1: 'Code 11',
  2: 'Code 2 of 5 (Standard)',
  3: 'Code 2 of 5 (IATA)',
  4: 'Code 2 of 5 (Data Logic)',
  5: 'Code 2 of 5 (Industrial)',
  6: 'MSI Plessey',
  7: 'UK Plessey',
  8: 'Channel Code',
  9: 'Flattermarken',
  10: 'BC412',
  11: 'Pharmacode One-Track',
  12: 'Pharmacode Two-Track',
  13: 'Australia Post Standard',
  14: 'Australia Post Reply Paid',
  15: 'Australia Post Routing',
  16: 'Australia Post Redirection',
  17: 'Dutch Post KIX',
  18: 'Japan Post',
  19: 'Korea Post',
  20: 'USPS PLANET',
  21: 'USPS Intelligent Mail',
  22: 'Royal Mail Mailmark',
  23: 'Brazilian CEPNet',
  24: 'FIM',
  25: 'Code 128',
  26: 'Code 39',
  27: 'Code 93',
  28: 'EAN-13',
  29: 'EAN-8',
  30: 'UPC-A',
  31: 'UPC-E',
  32: 'ITF',
  33: 'Codabar',
  34: 'Telepen',
  35: 'GS1 DataBar Omnidirectional',
  36: 'DX Film Edge',
  37: 'GS1 DataBar Limited',
  38: 'Code 32',
  39: 'PZN',
  40: 'Matrix 2 of 5',
  41: 'Royal Mail RM4SCC',
  42: 'POSTNET',
  43: 'GS1 DataBar Expanded',
  44: 'GS1 DataBar Stacked',
  45: 'GS1-128',
  46: 'ITF-14',
  47: 'EAN-2',
  48: 'EAN-5',
  49: 'ITF-6',
  50: 'GS1 DataBar Truncated',
  51: 'GS1 DataBar Stacked Omni',
  52: 'GS1 DataBar Expanded Stacked',
  53: 'Deutsche Post Identcode',
  54: 'Deutsche Post Leitcode',
  55: 'Codablock F',
  56: 'Code 16K',
  57: 'Code 49',
  58: 'Patch Code',
  59: 'PostBar C10',
  60: 'PostBar D22',
  61: 'PostBar G12',
  62: 'Singapore Post',
  63: 'Tri-Optic',
  64: 'HIBC Code 39',
  65: 'HIBC Code 128',
  66: 'LOGMARS',
  67: 'VIN',
  68: 'Code 39 Extended',
  69: 'Code 93 Extended',
  70: 'Swiss Post',
  71: 'China Post',
  72: 'Telepen Numeric',
  73: 'Plessey',
  74: 'DAFT',
  75: 'DPD',
  76: 'ISBN-13',
  77: 'ISSN',
  78: 'JAN-13',
  79: 'NEC 2 of 5',
  80: 'UPU ID Tag',
  81: 'PosiCode',
  82: 'QR Code',
  83: 'Micro QR Code',
  84: 'Data Matrix',
  85: 'Aztec Code',
  86: 'PDF417',
  87: 'Compact PDF417',
  88: 'MaxiCode',
  89: 'MicroPDF417',
  90: 'rMQR Code',
  91: 'DotCode',
  92: 'Han Xin Code',
  93: 'Grid Matrix',
  94: 'Code One',
  95: 'GS1 Composite CC-A',
  96: 'GS1 Composite CC-B',
  97: 'GS1 Composite CC-C',
  98: 'QR Code Model 1',
  99: 'Ultracode',
  100: 'JAB Code',
};

String barcodeFormatName(int formatId) =>
    kBarcodeFormatNames[formatId] ?? 'Format #$formatId';

final class BarcodeRect extends Struct {
  @Int32()
  external int x;
  @Int32()
  external int y;
  @Int32()
  external int width;
  @Int32()
  external int height;
}

final class BarcodeResultNative extends Struct {
  @Int32()
  external int format;
  external Pointer<Uint8> payload;
  @Size()
  external int payloadLength;
  external Pointer<Utf8> text;
  @Int32()
  external int orientationDegrees;
  external BarcodeRect boundingBox;
  external Pointer<Utf8> decoderId;
}

/// ABI-compatible mirror of `barcode_decode_options_t`.
final class BarcodeDecodeOptionsNative extends Struct {
  @Uint32()
  external int structSize;
  @Int32()
  external int maxResults;
  @Int32()
  external int enableInverted;
  @Int32()
  external int enableDownscale;
  @Int32()
  external int enableAdaptive;
  @Int32()
  external int minContrastRange;
  @Int32()
  external int orientationHint;
  @Int32()
  external int flags;
  @Int32()
  external int scanMode;
  external BarcodeRect roi;
  external Pointer<Int32> allowedFormats;
  @Size()
  external int allowedFormatCount;
  @Int32()
  external int enableDenoise;
  @Int32()
  external int isPure;
  @Int32()
  external int textMode;
  @Int32()
  external int characterSet;
  @Int32()
  external int minConfidence;
}

/// Dart-side decode options passed to native `_with_options` entry points.
class BarcodeDecodeOptions {
  const BarcodeDecodeOptions({
    this.maxResults = 0,
    this.enableInverted = true,
    this.enableDownscale = true,
    this.enableAdaptive = true,
    this.minContrastRange = 10,
    this.orientationHint = 0,
    this.scanMode = kBarcodeScanModeDefault,
    this.allowedFormats,
    this.enableDenoise = false,
    this.isPure = false,
    this.textMode = kBarcodeTextModePlain,
    this.characterSet = kBarcodeCharsetAuto,
    this.minConfidence = 0,
  });

  final int maxResults;
  final bool enableInverted;
  final bool enableDownscale;
  final bool enableAdaptive;
  final int minContrastRange;
  final int orientationHint;
  final int scanMode;
  final List<int>? allowedFormats;
  final bool enableDenoise;
  final bool isPure;
  final int textMode;
  final int characterSet;
  final int minConfidence;
}

class DecodedBarcode {
  DecodedBarcode({
    required this.format,
    required this.text,
    required this.orientationDegrees,
    required this.decoderId,
    this.boxWidth = 0,
    this.boxHeight = 0,
    this.confidence = 0,
  });

  final int format;
  final String text;
  final int orientationDegrees;
  final String decoderId;
  final int boxWidth;
  final int boxHeight;
  final int confidence;

  String get formatName => barcodeFormatName(format);
}

class BarcodeEngineFfi {
  BarcodeEngineFfi._(this._lib) {
    _getVersion = _lib.lookupFunction<Pointer<Utf8> Function(), Pointer<Utf8> Function()>(
        'barcode_engine_get_version');
    _create = _lib.lookupFunction<Pointer<Void> Function(), Pointer<Void> Function()>(
        'barcode_engine_create');
    _destroy = _lib.lookupFunction<Void Function(Pointer<Void>), void Function(Pointer<Void>)>(
        'barcode_engine_destroy');
    _decodeGray = _lib.lookupFunction<
        Int32 Function(Pointer<Void>, Pointer<Uint8>, Int32, Int32, Int32,
            Pointer<Pointer<Void>>),
        int Function(Pointer<Void>, Pointer<Uint8>, int, int, int,
            Pointer<Pointer<Void>>)>('barcode_engine_decode_gray');
    _decodeImage = _lib.lookupFunction<
        Int32 Function(Pointer<Void>, Pointer<Uint8>, Int32, Int32, Int32, Int32,
            Pointer<Pointer<Void>>),
        int Function(Pointer<Void>, Pointer<Uint8>, int, int, int, int,
            Pointer<Pointer<Void>>)>('barcode_engine_decode_image');
    try {
      _decodeGrayWithOptions = _lib.lookupFunction<
          Int32 Function(Pointer<Void>, Pointer<Uint8>, Int32, Int32, Int32,
              Pointer<BarcodeDecodeOptionsNative>, Pointer<Pointer<Void>>),
          int Function(Pointer<Void>, Pointer<Uint8>, int, int, int,
              Pointer<BarcodeDecodeOptionsNative>,
              Pointer<Pointer<Void>>)>('barcode_engine_decode_gray_with_options');
      _decodeImageWithOptions = _lib.lookupFunction<
          Int32 Function(Pointer<Void>, Pointer<Uint8>, Int32, Int32, Int32, Int32,
              Pointer<BarcodeDecodeOptionsNative>, Pointer<Pointer<Void>>),
          int Function(Pointer<Void>, Pointer<Uint8>, int, int, int, int,
              Pointer<BarcodeDecodeOptionsNative>,
              Pointer<Pointer<Void>>)>('barcode_engine_decode_image_with_options');
    } on ArgumentError {
      _decodeGrayWithOptions = null;
      _decodeImageWithOptions = null;
    }
    _getResultCount = _lib.lookupFunction<Size Function(Pointer<Void>), int Function(Pointer<Void>)>(
        'barcode_engine_get_result_count');
    _getResult = _lib.lookupFunction<
        Int32 Function(Pointer<Void>, Size, Pointer<BarcodeResultNative>),
        int Function(Pointer<Void>, int, Pointer<BarcodeResultNative>)>(
        'barcode_engine_get_result');
    try {
      _getResultConfidence = _lib.lookupFunction<
          Int32 Function(Pointer<Void>, Size, Pointer<Int32>),
          int Function(Pointer<Void>, int, Pointer<Int32>)>(
          'barcode_engine_get_result_confidence');
    } on ArgumentError {
      _getResultConfidence = null;
    }
    _freeResults = _lib.lookupFunction<Void Function(Pointer<Void>), void Function(Pointer<Void>)>(
        'barcode_engine_free_results');
    _getSupportedFormats = _lib.lookupFunction<
        Size Function(Pointer<Int32>, Size), int Function(Pointer<Int32>, int)>(
        'barcode_engine_get_supported_formats');
    _engine = _create();
    if (_engine == nullptr) {
      throw StateError('Failed to create native barcode engine');
    }
  }

  static BarcodeEngineFfi open() {
    DynamicLibrary lib;
    if (Platform.isAndroid || Platform.isLinux) {
      lib = DynamicLibrary.open('libuniversal_qr_barcode_reader.so');
    } else if (Platform.isWindows) {
      lib = DynamicLibrary.open('universal_qr_barcode_reader.dll');
    } else if (Platform.isMacOS) {
      lib = DynamicLibrary.open('libuniversal_qr_barcode_reader.dylib');
    } else if (Platform.isIOS) {
      try {
        lib = DynamicLibrary.open('libuniversal_qr_barcode_reader.dylib');
      } on ArgumentError {
        // Statically linked into the iOS Runner executable via -force_load.
        lib = DynamicLibrary.process();
      }
    } else {
      throw UnsupportedError('Unsupported platform');
    }
    return BarcodeEngineFfi._(lib);
  }

  final DynamicLibrary _lib;
  late final Pointer<Void> _engine;

  late final Pointer<Utf8> Function() _getVersion;
  late final Pointer<Void> Function() _create;
  late final void Function(Pointer<Void>) _destroy;
  late final int Function(
          Pointer<Void>, Pointer<Uint8>, int, int, int, Pointer<Pointer<Void>>)
      _decodeGray;
  late final int Function(
          Pointer<Void>, Pointer<Uint8>, int, int, int, int, Pointer<Pointer<Void>>)
      _decodeImage;
  late final int Function(Pointer<Void>, Pointer<Uint8>, int, int, int,
      Pointer<BarcodeDecodeOptionsNative>, Pointer<Pointer<Void>>)?
      _decodeGrayWithOptions;
  late final int Function(Pointer<Void>, Pointer<Uint8>, int, int, int, int,
      Pointer<BarcodeDecodeOptionsNative>, Pointer<Pointer<Void>>)?
      _decodeImageWithOptions;
  late final int Function(Pointer<Void>) _getResultCount;
  late final int Function(Pointer<Void>, int, Pointer<BarcodeResultNative>) _getResult;
  late final int Function(Pointer<Void>, int, Pointer<Int32>)? _getResultConfidence;
  late final void Function(Pointer<Void>) _freeResults;
  late final int Function(Pointer<Int32>, int) _getSupportedFormats;

  String get version => _getVersion().toDartString();

  int get supportedFormatCount => _getSupportedFormats(nullptr, 0);

  List<DecodedBarcode> _extractResults(int status, Pointer<Void> listPtr) {
    final results = <DecodedBarcode>[];
    if (status == 0 && listPtr != nullptr) {
      final resPtr = calloc<BarcodeResultNative>();
      final confPtr = (_getResultConfidence != null) ? calloc<Int32>() : nullptr;
      try {
        final count = _getResultCount(listPtr);
        for (int i = 0; i < count; i++) {
          if (_getResult(listPtr, i, resPtr) == 0 && resPtr.ref.text != nullptr) {
            int confidence = 0;
            if (confPtr != nullptr && _getResultConfidence != null) {
              confPtr.value = 0;
              if (_getResultConfidence(listPtr, i, confPtr) == 0) {
                confidence = confPtr.value;
              }
            }
            results.add(DecodedBarcode(
              format: resPtr.ref.format,
              text: resPtr.ref.text.toDartString(),
              orientationDegrees: resPtr.ref.orientationDegrees,
              decoderId: resPtr.ref.decoderId != nullptr
                  ? resPtr.ref.decoderId.toDartString()
                  : '',
              boxWidth: resPtr.ref.boundingBox.width,
              boxHeight: resPtr.ref.boundingBox.height,
              confidence: confidence,
            ));
          }
        }
      } finally {
        if (confPtr != nullptr) calloc.free(confPtr);
        calloc.free(resPtr);
      }
    }
    if (listPtr != nullptr) {
      _freeResults(listPtr);
    }
    return results;
  }

  Pointer<BarcodeDecodeOptionsNative>? _allocOptions(BarcodeDecodeOptions? options) {
    if (options == null) return null;
    final ptr = calloc<BarcodeDecodeOptionsNative>();
    Pointer<Int32> formatsPtr = nullptr;
    int formatCount = 0;
    try {
      final fmts = options.allowedFormats;
      if (fmts != null && fmts.isNotEmpty) {
        formatsPtr = calloc<Int32>(fmts.length);
        formatsPtr.asTypedList(fmts.length).setAll(0, fmts);
        formatCount = fmts.length;
      }
      ptr.ref.structSize = sizeOf<BarcodeDecodeOptionsNative>();
      ptr.ref.maxResults = options.maxResults;
      ptr.ref.enableInverted = options.enableInverted ? 1 : 0;
      ptr.ref.enableDownscale = options.enableDownscale ? 1 : 0;
      ptr.ref.enableAdaptive = options.enableAdaptive ? 1 : 0;
      ptr.ref.minContrastRange = options.minContrastRange;
      ptr.ref.orientationHint = options.orientationHint;
      ptr.ref.flags = 0;
      ptr.ref.scanMode = options.scanMode;
      ptr.ref.roi.x = 0;
      ptr.ref.roi.y = 0;
      ptr.ref.roi.width = 0;
      ptr.ref.roi.height = 0;
      ptr.ref.allowedFormats = formatsPtr;
      ptr.ref.allowedFormatCount = formatCount;
      ptr.ref.enableDenoise = options.enableDenoise ? 1 : 0;
      ptr.ref.isPure = options.isPure ? 1 : 0;
      ptr.ref.textMode = options.textMode;
      ptr.ref.characterSet = options.characterSet;
      ptr.ref.minConfidence = options.minConfidence;
      return ptr;
    } catch (_) {
      if (formatsPtr != nullptr) calloc.free(formatsPtr);
      calloc.free(ptr);
      rethrow;
    }
  }

  void _freeOptions(Pointer<BarcodeDecodeOptionsNative> optPtr) {
    final formatsPtr = optPtr.ref.allowedFormats;
    if (formatsPtr != nullptr) calloc.free(formatsPtr);
    calloc.free(optPtr);
  }

  List<DecodedBarcode> decodeGray(
    Uint8List grayPixels,
    int width,
    int height,
    int stride, {
    BarcodeDecodeOptions? options,
  }) {
    final pxPtr = calloc<Uint8>(grayPixels.length);
    final outListPtr = calloc<Pointer<Void>>();
    final optPtr = (_decodeGrayWithOptions != null) ? _allocOptions(options) : null;
    try {
      pxPtr.asTypedList(grayPixels.length).setAll(0, grayPixels);
      final int status;
      if (optPtr != null && _decodeGrayWithOptions != null) {
        status =
            _decodeGrayWithOptions(_engine, pxPtr, width, height, stride, optPtr, outListPtr);
      } else {
        status = _decodeGray(_engine, pxPtr, width, height, stride, outListPtr);
      }
      return _extractResults(status, outListPtr.value);
    } finally {
      if (optPtr != null) _freeOptions(optPtr);
      calloc.free(pxPtr);
      calloc.free(outListPtr);
    }
  }

  List<DecodedBarcode> decodeImage(
    Uint8List pixels,
    int width,
    int height,
    int stride,
    int pixelFormat, {
    BarcodeDecodeOptions? options,
  }) {
    final pxPtr = calloc<Uint8>(pixels.length);
    final outListPtr = calloc<Pointer<Void>>();
    final optPtr = (_decodeImageWithOptions != null) ? _allocOptions(options) : null;
    try {
      pxPtr.asTypedList(pixels.length).setAll(0, pixels);
      final int status;
      if (optPtr != null && _decodeImageWithOptions != null) {
        status = _decodeImageWithOptions(
            _engine, pxPtr, width, height, stride, pixelFormat, optPtr, outListPtr);
      } else {
        status = _decodeImage(_engine, pxPtr, width, height, stride, pixelFormat, outListPtr);
      }
      return _extractResults(status, outListPtr.value);
    } finally {
      if (optPtr != null) _freeOptions(optPtr);
      calloc.free(pxPtr);
      calloc.free(outListPtr);
    }
  }

  void dispose() => _destroy(_engine);
}
