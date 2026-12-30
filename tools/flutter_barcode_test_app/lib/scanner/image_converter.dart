import 'dart:math' as math;
import 'dart:typed_data';
import 'package:camera/camera.dart';
import 'package:image/image.dart' as img;
import '../ffi/barcode_ffi.dart';

class PixelBufferPayload {
  PixelBufferPayload({
    required this.bytes,
    required this.width,
    required this.height,
    required this.stride,
    required this.pixelFormat,
  });

  final Uint8List bytes;
  final int width;
  final int height;
  final int stride;
  final int pixelFormat;
}

/// Extracts a centered square grayscale ROI from a live camera frame.
/// Supports YUV420/NV21 (Y plane luminance directly) and BGRA8888.
PixelBufferPayload? cameraImageToGraySquare(
  CameraImage image, {
  double roiFraction = 0.78,
}) {
  if (image.planes.isEmpty || image.width <= 0 || image.height <= 0) {
    return null;
  }

  final clampedFraction = roiFraction.clamp(0.2, 1.0);
  final plane = image.planes[0];
  final srcW = image.width;
  final srcH = image.height;
  final side = math.min(srcW, srcH);
  final cropSide = (side * clampedFraction).round().clamp(64, side);
  final startX = (srcW - cropSide) ~/ 2;
  final startY = (srcH - cropSide) ~/ 2;

  final isBgra = image.format.group == ImageFormatGroup.bgra8888;
  final dst = Uint8List(cropSide * cropSide);
  final bytes = plane.bytes;
  final rowStride = plane.bytesPerRow;

  if (!isBgra) {
    // YUV420 / NV21: plane 0 is Y (luma). Copy respecting rowStride.
    final pxStride = plane.bytesPerPixel ?? 1;
    for (var y = 0; y < cropSide; y++) {
      final srcRowOffset = (startY + y) * rowStride;
      final dstRowOffset = y * cropSide;
      if (pxStride == 1) {
        final srcStart = srcRowOffset + startX;
        if (srcStart + cropSide > bytes.length) return null;
        dst.setRange(dstRowOffset, dstRowOffset + cropSide, bytes, srcStart);
      } else {
        for (var x = 0; x < cropSide; x++) {
          final idx = srcRowOffset + (startX + x) * pxStride;
          if (idx >= bytes.length) return null;
          dst[dstRowOffset + x] = bytes[idx];
        }
      }
    }
  } else {
    // BGRA8888 -> GRAY8 using BT.601 integer approximation.
    for (var y = 0; y < cropSide; y++) {
      final srcRowOffset = (startY + y) * rowStride;
      final dstRowOffset = y * cropSide;
      for (var x = 0; x < cropSide; x++) {
        final idx = srcRowOffset + (startX + x) * 4;
        if (idx + 2 >= bytes.length) return null;
        final b = bytes[idx];
        final g = bytes[idx + 1];
        final r = bytes[idx + 2];
        dst[dstRowOffset + x] = (77 * r + 150 * g + 29 * b + 128) >> 8;
      }
    }
  }

  return PixelBufferPayload(
    bytes: dst,
    width: cropSide,
    height: cropSide,
    stride: cropSide,
    pixelFormat: kBarcodePixelFormatGray8,
  );
}

/// Decodes raw encoded gallery image bytes (PNG/JPEG/etc.) into RGBA8888 for the native library.
/// Downscales oversized images to keep decoding fast and memory bounded.
PixelBufferPayload? encodedImageToRgba(Uint8List encodedBytes, {int maxSide = 1600}) {
  final decoded = img.decodeImage(encodedBytes);
  if (decoded == null || decoded.width <= 0 || decoded.height <= 0) {
    return null;
  }

  img.Image target = img.bakeOrientation(decoded);
  if (math.max(target.width, target.height) > maxSide) {
    if (target.width >= target.height) {
      target = img.copyResize(target, width: maxSide);
    } else {
      target = img.copyResize(target, height: maxSide);
    }
  }

  final rgba = target.convert(numChannels: 4);
  final bytes = rgba.getBytes(order: img.ChannelOrder.rgba);
  return PixelBufferPayload(
    bytes: bytes,
    width: rgba.width,
    height: rgba.height,
    stride: rgba.width * 4,
    pixelFormat: kBarcodePixelFormatRgba8888,
  );
}
