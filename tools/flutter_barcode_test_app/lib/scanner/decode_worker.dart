import 'dart:async';
import 'dart:isolate';
import '../ffi/barcode_ffi.dart';
import 'image_converter.dart';

class _DecodeRequest {
  _DecodeRequest({
    required this.id,
    required this.bytes,
    required this.width,
    required this.height,
    required this.stride,
    required this.pixelFormat,
    this.options,
  });

  final int id;
  final TransferableTypedData bytes;
  final int width;
  final int height;
  final int stride;
  final int pixelFormat;
  final BarcodeDecodeOptions? options;
}

class _DecodeResponse {
  _DecodeResponse({
    required this.id,
    required this.results,
    this.error,
  });

  final int id;
  final List<DecodedBarcode> results;
  final String? error;
}

/// Persistent background isolate hosting a single native BarcodeEngineFfi instance.
class DecodeWorker {
  DecodeWorker._(this._isolate, this._sendPort, this._receivePort);

  final Isolate _isolate;
  final SendPort _sendPort;
  final ReceivePort _receivePort;
  final Map<int, Completer<List<DecodedBarcode>>> _pending = {};
  int _nextId = 1;
  bool _disposed = false;

  static Future<DecodeWorker> spawn() async {
    final initPort = ReceivePort();
    final isolate = await Isolate.spawn(_workerEntry, initPort.sendPort);
    final workerSendPort = await initPort.first as SendPort;
    initPort.close();

    final responsePort = ReceivePort();
    workerSendPort.send(responsePort.sendPort);
    final worker = DecodeWorker._(isolate, workerSendPort, responsePort);
    responsePort.listen(worker._onMessage);
    return worker;
  }

  void _onMessage(dynamic msg) {
    if (msg is _DecodeResponse) {
      final completer = _pending.remove(msg.id);
      if (completer != null) {
        if (msg.error != null) {
          completer.completeError(StateError(msg.error!));
        } else {
          completer.complete(msg.results);
        }
      }
    }
  }

  Future<List<DecodedBarcode>> decode(
    PixelBufferPayload payload, {
    BarcodeDecodeOptions? options,
  }) {
    if (_disposed) {
      return Future.value(const []);
    }
    final id = _nextId++;
    final completer = Completer<List<DecodedBarcode>>();
    _pending[id] = completer;
    _sendPort.send(_DecodeRequest(
      id: id,
      bytes: TransferableTypedData.fromList([payload.bytes]),
      width: payload.width,
      height: payload.height,
      stride: payload.stride,
      pixelFormat: payload.pixelFormat,
      options: options,
    ));
    return completer.future;
  }

  void dispose() {
    if (_disposed) return;
    _disposed = true;
    for (final c in _pending.values) {
      c.complete(const []);
    }
    _pending.clear();
    _sendPort.send(null);
    _receivePort.close();
    _isolate.kill(priority: Isolate.beforeNextEvent);
  }
}

void _workerEntry(SendPort initSendPort) {
  final commandPort = ReceivePort();
  initSendPort.send(commandPort.sendPort);

  SendPort? replyPort;
  BarcodeEngineFfi? engine;

  try {
    engine = BarcodeEngineFfi.open();
  } catch (_) {
    engine = null;
  }

  commandPort.listen((dynamic message) {
    if (message is SendPort) {
      replyPort = message;
      return;
    }
    if (message == null) {
      engine?.dispose();
      engine = null;
      commandPort.close();
      return;
    }
    if (message is _DecodeRequest && replyPort != null) {
      if (engine == null) {
        replyPort!.send(_DecodeResponse(
          id: message.id,
          results: const [],
          error: 'Native barcode engine failed to initialize.',
        ));
        return;
      }
      try {
        final data = message.bytes.materialize().asUint8List();
        final List<DecodedBarcode> results;
        if (message.pixelFormat == kBarcodePixelFormatGray8) {
          results = engine!.decodeGray(
            data,
            message.width,
            message.height,
            message.stride,
            options: message.options,
          );
        } else {
          results = engine!.decodeImage(
            data,
            message.width,
            message.height,
            message.stride,
            message.pixelFormat,
            options: message.options,
          );
        }
        replyPort!.send(_DecodeResponse(id: message.id, results: results));
      } catch (e) {
        replyPort!.send(_DecodeResponse(
          id: message.id,
          results: const [],
          error: e.toString(),
        ));
      }
    }
  });
}
