import 'dart:async';
import 'dart:io';
import 'package:camera/camera.dart';
import 'package:flutter/material.dart';
import 'package:image_picker/image_picker.dart';
import 'ffi/barcode_ffi.dart';
import 'scanner/decode_worker.dart';
import 'scanner/image_converter.dart';
import 'scanner/scan_filter.dart';

void main() {
  WidgetsFlutterBinding.ensureInitialized();
  runApp(const BarcodeScannerApp());
}

class BarcodeScannerApp extends StatelessWidget {
  const BarcodeScannerApp({super.key});

  @override
  Widget build(BuildContext context) {
    return MaterialApp(
      title: 'Universal QR Barcode Reader',
      debugShowCheckedModeBanner: false,
      theme: ThemeData(
        colorSchemeSeed: Colors.indigo,
        brightness: Brightness.dark,
        useMaterial3: true,
      ),
      home: const ScannerPage(),
    );
  }
}

class ScannerPage extends StatefulWidget {
  const ScannerPage({
    super.key,
    this.cameraConfig = ScanConfig.cameraFast,
    this.galleryConfig = ScanConfig.galleryRobust,
  });

  final ScanConfig cameraConfig;
  final ScanConfig galleryConfig;

  @override
  State<ScannerPage> createState() => _ScannerPageState();
}

class _ScannerPageState extends State<ScannerPage> with WidgetsBindingObserver {
  CameraController? _cameraController;
  DecodeWorker? _worker;
  final ImagePicker _picker = ImagePicker();

  bool _initializing = true;
  bool _isDecodingFrame = false;
  bool _isGalleryBusy = false;
  String? _cameraError;

  List<DecodedBarcode> _lastResults = const [];
  late final ScanStabilityGate _stabilityGate;
  int _sessionEpoch = 0;
  DateTime _lastDecodeAt = DateTime.fromMillisecondsSinceEpoch(0);
  String? _statusNote;

  static const Duration _frameThrottle = Duration(milliseconds: 220);

  @override
  void initState() {
    super.initState();
    _stabilityGate = ScanStabilityGate(
      requiredConsecutiveHits: widget.cameraConfig.requiredStableFrames,
      stabilityWindow: widget.cameraConfig.stabilityWindow,
      duplicateCooldown: widget.cameraConfig.duplicateCooldown,
    );
    WidgetsBinding.instance.addObserver(this);
    _initScanner();
  }

  Future<void> _initScanner() async {
    try {
      _worker ??= await DecodeWorker.spawn();
      await _startCamera();
    } catch (e) {
      if (!mounted) return;
      setState(() {
        _cameraError = 'Unable to initialize camera: $e';
        _initializing = false;
      });
    }
  }

  Future<void> _startCamera() async {
    setState(() {
      _initializing = true;
      _cameraError = null;
    });

    final cameras = await availableCameras();
    if (cameras.isEmpty) {
      if (!mounted) return;
      setState(() {
        _cameraError = 'No camera available on this device.';
        _initializing = false;
      });
      return;
    }

    final back = cameras.firstWhere(
      (c) => c.lensDirection == CameraLensDirection.back,
      orElse: () => cameras.first,
    );

    final controller = CameraController(
      back,
      ResolutionPreset.medium,
      enableAudio: false,
      imageFormatGroup:
          Platform.isAndroid ? ImageFormatGroup.yuv420 : ImageFormatGroup.bgra8888,
    );

    try {
      await controller.initialize();
      if (!mounted) {
        await controller.dispose();
        return;
      }
      await controller.startImageStream(_onCameraFrame);
      setState(() {
        _cameraController = controller;
        _initializing = false;
      });
    } on CameraException catch (e) {
      await controller.dispose();
      if (!mounted) return;
      setState(() {
        _cameraError = e.code == 'CameraAccessDenied'
            ? 'Camera permission denied. Please grant camera access to scan barcodes.'
            : 'Camera error: ${e.description ?? e.code}';
        _initializing = false;
      });
    }
  }

  void _onCameraFrame(CameraImage image) {
    if (!mounted || _isDecodingFrame || _isGalleryBusy || _worker == null) {
      return;
    }
    final now = DateTime.now();
    if (now.difference(_lastDecodeAt) < _frameThrottle) {
      return;
    }
    _lastDecodeAt = now;

    final payload = cameraImageToGraySquare(
      image,
      roiFraction: widget.cameraConfig.roiFraction,
    );
    if (payload == null) return;

    _isDecodingFrame = true;
    final epoch = _sessionEpoch;
    final sensorOrientation = _cameraController?.description.sensorOrientation ?? 0;
    final opts = widget.cameraConfig.toNativeOptions(
      orientationHintOverride: sensorOrientation,
    );
    _worker!.decode(payload, options: opts).then((results) {
      // Drop stale results if camera was paused/stopped or gallery scan started.
      if (!mounted || epoch != _sessionEpoch || _isGalleryBusy || results.isEmpty) return;
      final sized = filterByMinSize(
        results,
        minSizePx: widget.cameraConfig.minBarcodeSizePx,
      );
      final filtered = filterByFormats(sized, widget.cameraConfig.allowedFormats);
      if (filtered.isEmpty) return;
      if (!_stabilityGate.accept(filtered)) return;
      setState(() {
        _lastResults = filtered;
        _statusNote = null;
      });
    }).catchError((Object _) {
      // Suppress transient per-frame errors to keep scanning smooth.
    }).whenComplete(() {
      _isDecodingFrame = false;
    });
  }

  Future<void> _pickFromGallery() async {
    if (_isGalleryBusy || _worker == null) return;
    _sessionEpoch++;
    setState(() {
      _isGalleryBusy = true;
      _statusNote = 'Decoding image...';
    });

    try {
      final picked = await _picker.pickImage(source: ImageSource.gallery);
      if (picked == null) {
        if (mounted) {
          setState(() => _statusNote = null);
        }
        return;
      }

      final bytes = await picked.readAsBytes();
      final payload = encodedImageToRgba(bytes);
      if (payload == null) {
        if (mounted) {
          setState(() => _statusNote = 'Unsupported or invalid image.');
        }
        return;
      }

      final results = await _worker!.decode(
        payload,
        options: widget.galleryConfig.toNativeOptions(),
      );
      if (!mounted) return;
      final filtered = filterByFormats(results, widget.galleryConfig.allowedFormats);
      if (filtered.isEmpty) {
        setState(() => _statusNote = 'No barcode found in selected image.');
      } else {
        _stabilityGate.markConfirmed(filtered);
        setState(() {
          _lastResults = filtered;
          _statusNote = null;
        });
      }
    } catch (e) {
      if (mounted) {
        setState(() => _statusNote = 'Failed to load image: $e');
      }
    } finally {
      if (mounted) {
        setState(() => _isGalleryBusy = false);
      }
    }
  }

  Future<void> _stopCamera() async {
    _sessionEpoch++;
    _stabilityGate.reset();
    final controller = _cameraController;
    _cameraController = null;
    if (controller != null) {
      try {
        if (controller.value.isStreamingImages) {
          await controller.stopImageStream();
        }
      } catch (_) {}
      await controller.dispose();
    }
  }

  @override
  void didChangeAppLifecycleState(AppLifecycleState state) {
    if (state == AppLifecycleState.inactive || state == AppLifecycleState.paused) {
      _stopCamera();
    } else if (state == AppLifecycleState.resumed && _cameraController == null) {
      _startCamera();
    }
  }

  @override
  void dispose() {
    WidgetsBinding.instance.removeObserver(this);
    _stopCamera();
    _worker?.dispose();
    super.dispose();
  }

  @override
  Widget build(BuildContext context) {
    final controller = _cameraController;
    return Scaffold(
      backgroundColor: Colors.black,
      body: Stack(
        fit: StackFit.expand,
        children: [
          if (controller != null && controller.value.isInitialized)
            Center(child: CameraPreview(controller))
          else if (_initializing)
            const Center(child: CircularProgressIndicator())
          else
            Center(
              child: Padding(
                padding: const EdgeInsets.all(24),
                child: Column(
                  mainAxisSize: MainAxisSize.min,
                  children: [
                    const Icon(Icons.videocam_off, size: 48, color: Colors.white54),
                    const SizedBox(height: 12),
                    Text(
                      _cameraError ?? 'Camera unavailable.',
                      textAlign: TextAlign.center,
                      style: const TextStyle(color: Colors.white70),
                    ),
                    const SizedBox(height: 16),
                    FilledButton.tonal(
                      onPressed: _startCamera,
                      child: const Text('Retry'),
                    ),
                  ],
                ),
              ),
            ),

          // Centered square scanning frame overlay
          IgnorePointer(
            child: _SquareScannerOverlay(roiFraction: widget.cameraConfig.roiFraction),
          ),

          // Top instruction
          SafeArea(
            child: Align(
              alignment: Alignment.topCenter,
              child: Padding(
                padding: const EdgeInsets.only(top: 20),
                child: Container(
                  padding: const EdgeInsets.symmetric(horizontal: 16, vertical: 8),
                  decoration: BoxDecoration(
                    color: Colors.black54,
                    borderRadius: BorderRadius.circular(20),
                  ),
                  child: const Text(
                    'Align barcode inside the square frame',
                    style: TextStyle(color: Colors.white, fontSize: 14),
                  ),
                ),
              ),
            ),
          ),

          // Bottom result + From Gallery button
          SafeArea(
            child: Align(
              alignment: Alignment.bottomCenter,
              child: Padding(
                padding: const EdgeInsets.fromLTRB(16, 0, 16, 20),
                child: Column(
                  mainAxisSize: MainAxisSize.min,
                  children: [
                    if (_statusNote != null)
                      Container(
                        width: double.infinity,
                        margin: const EdgeInsets.only(bottom: 12),
                        padding: const EdgeInsets.all(12),
                        decoration: BoxDecoration(
                          color: Colors.black87,
                          borderRadius: BorderRadius.circular(12),
                        ),
                        child: Text(
                          _statusNote!,
                          textAlign: TextAlign.center,
                          style: const TextStyle(color: Colors.white70),
                        ),
                      ),
                    if (_lastResults.isNotEmpty)
                      Container(
                        width: double.infinity,
                        margin: const EdgeInsets.only(bottom: 12),
                        padding: const EdgeInsets.all(16),
                        constraints: const BoxConstraints(maxHeight: 200),
                        decoration: BoxDecoration(
                          color: Colors.grey.shade900.withValues(alpha: 0.92),
                          borderRadius: BorderRadius.circular(16),
                          border: Border.all(color: Colors.greenAccent.withValues(alpha: 0.7)),
                        ),
                        child: SingleChildScrollView(
                          child: Column(
                            crossAxisAlignment: CrossAxisAlignment.start,
                            children: [
                              for (var i = 0; i < _lastResults.length; i++) ...[
                                if (i > 0) const Divider(color: Colors.white24, height: 16),
                                Text(
                                  _lastResults[i].formatName,
                                  style: const TextStyle(
                                    color: Colors.greenAccent,
                                    fontSize: 13,
                                    fontWeight: FontWeight.w600,
                                  ),
                                ),
                                const SizedBox(height: 4),
                                SelectableText(
                                  _lastResults[i].text,
                                  style: const TextStyle(
                                    color: Colors.white,
                                    fontSize: 17,
                                    fontWeight: FontWeight.w500,
                                  ),
                                ),
                              ],
                            ],
                          ),
                        ),
                      ),
                    SizedBox(
                      width: double.infinity,
                      child: FilledButton.icon(
                        onPressed: _isGalleryBusy ? null : _pickFromGallery,
                        icon: const Icon(Icons.photo_library_outlined),
                        label: const Text('From Gallery'),
                        style: FilledButton.styleFrom(
                          padding: const EdgeInsets.symmetric(vertical: 14),
                        ),
                      ),
                    ),
                  ],
                ),
              ),
            ),
          ),
        ],
      ),
    );
  }
}

class _SquareScannerOverlay extends StatelessWidget {
  const _SquareScannerOverlay({this.roiFraction = 0.78});

  final double roiFraction;

  @override
  Widget build(BuildContext context) {
    return CustomPaint(
      painter: _OverlayPainter(roiFraction: roiFraction),
    );
  }
}

class _OverlayPainter extends CustomPainter {
  const _OverlayPainter({required this.roiFraction});

  final double roiFraction;

  @override
  void paint(Canvas canvas, Size size) {
    final frameSide = size.shortestSide * roiFraction;
    final rect = Rect.fromCenter(
      center: Offset(size.width / 2, size.height / 2 - 20),
      width: frameSide,
      height: frameSide,
    );

    final maskPath = Path()
      ..addRect(Offset.zero & size)
      ..addRRect(RRect.fromRectAndRadius(rect, const Radius.circular(16)))
      ..fillType = PathFillType.evenOdd;
    canvas.drawPath(maskPath, Paint()..color = Colors.black.withValues(alpha: 0.45));

    final borderPaint = Paint()
      ..color = Colors.white.withValues(alpha: 0.9)
      ..style = PaintingStyle.stroke
      ..strokeWidth = 3;
    canvas.drawRRect(RRect.fromRectAndRadius(rect, const Radius.circular(16)), borderPaint);
  }

  @override
  bool shouldRepaint(covariant _OverlayPainter oldDelegate) =>
      oldDelegate.roiFraction != roiFraction;
}
