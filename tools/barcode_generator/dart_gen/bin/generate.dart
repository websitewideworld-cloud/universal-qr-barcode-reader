import 'dart:convert';
import 'dart:io';
import 'dart:typed_data';
import 'package:barcode/barcode.dart';
import 'package:barcode_gen/src/encoder/barcode_type.dart' as bgen;
import 'package:barcode_gen/src/encoder/msi.dart' as bgen show MsiCheckDigit;

void writePgm(String path, Barcode bc, String data, {int width = 440, int height = 80}) {
  final elements = bc.make(data, width: width.toDouble(), height: height.toDouble());
  const padX = 64;
  const padY = 8;
  final fullW = width + padX * 2;
  final fullH = height + padY * 2;
  final img = Uint8List(fullW * fullH)..fillRange(0, fullW * fullH, 255);
  for (final e in elements) {
    if (e is! BarcodeBar || !e.black) continue;
    final x0 = (e.left.round() + padX).clamp(0, fullW);
    final x1 = ((e.left + e.width).round() + padX).clamp(0, fullW);
    final y0 = (e.top.round() + padY).clamp(0, fullH);
    final y1 = ((e.top + e.height).round() + padY).clamp(0, fullH);
    for (var y = y0; y < y1; y++) {
      final row = y * fullW;
      for (var x = x0; x < x1; x++) {
        img[row + x] = 0;
      }
    }
  }
  final outFile = File(path);
  outFile.parent.createSync(recursive: true);
  final header = 'P5\n$fullW $fullH\n255\n'.codeUnits;
  final bytes = BytesBuilder()
    ..add(header)
    ..add(img);
  outFile.writeAsBytesSync(bytes.toBytes());
}

void writeBgenPgm(String path, bgen.BarcodeType enc, String data, {int scale = 2, int height = 64}) {
  final mods = enc.encode(data);
  var symWidth = 0;
  for (final w in mods.widths) {
    symWidth += w;
  }
  final leftQ = mods.quietZoneLeft < 10 ? 10 : mods.quietZoneLeft;
  final rightQ = mods.quietZoneRight < 10 ? 10 : mods.quietZoneRight;
  final width = (leftQ + symWidth + rightQ) * scale;
  final img = Uint8List(width * height)..fillRange(0, width * height, 255);
  var curX = leftQ * scale;
  for (var i = 0; i < mods.widths.length; i++) {
    final isBar = (i % 2) == 0;
    final pxW = mods.widths[i] * scale;
    if (isBar) {
      final x1 = (curX + pxW).clamp(0, width);
      for (var y = 0; y < height; y++) {
        final row = y * width;
        for (var x = curX; x < x1; x++) {
          img[row + x] = 0;
        }
      }
    }
    curX += pxW;
  }
  final outFile = File(path);
  outFile.parent.createSync(recursive: true);
  final header = 'P5\n$width $height\n255\n'.codeUnits;
  final bytes = BytesBuilder()
    ..add(header)
    ..add(img);
  outFile.writeAsBytesSync(bytes.toBytes());
}

void main(List<String> args) {
  final outDir = args.isNotEmpty ? args[0] : 'tests/test_vectors/generated/dart_barcode';
  final manifest = <Map<String, String>>[];

  final specs = <String, (Barcode, String, String)>{
    'BARCODE_FORMAT_CODE_128': (Barcode.code128(), 'HELLO128', 'HELLO128'),
    'BARCODE_FORMAT_SWISS_POST': (Barcode.code128(), '994212345612345678', '994212345612345678'),
    'BARCODE_FORMAT_GS1_128': (Barcode.gs128(), '(01)00012345678905', '(01)00012345678905'),
    'BARCODE_FORMAT_CODE_39': (Barcode.code39(), 'CODE39TEST', 'CODE39TEST'),
    'BARCODE_FORMAT_TRI_OPTIC': (Barcode.code39(), '001234', '001234'),
    'BARCODE_FORMAT_CODE_93': (Barcode.code93(), 'CODE93TEST', 'CODE93TEST'),
    'BARCODE_FORMAT_CODABAR': (
      Barcode.codabar(start: BarcodeCodabarStartStop.A, stop: BarcodeCodabarStartStop.B),
      '123456',
      'A123456B'
    ),
    'BARCODE_FORMAT_ITF': (Barcode.itf(), '12345678', '12345678'),
    'BARCODE_FORMAT_ITF_6': (Barcode.itf(), '123457', '123457'),
    'BARCODE_FORMAT_ITF_14': (Barcode.itf14(), '00012345678905', '00012345678905'),
    'BARCODE_FORMAT_EAN_13': (Barcode.ean13(), '4006381333931', '4006381333931'),
    'BARCODE_FORMAT_EAN_8': (Barcode.ean8(), '96385074', '96385074'),
    'BARCODE_FORMAT_EAN_5': (Barcode.ean5(), '51295', '51295'),
    'BARCODE_FORMAT_EAN_2': (Barcode.ean2(), '12', '12'),
    'BARCODE_FORMAT_ISBN_13': (Barcode.isbn(), '9780306406157', '9780306406157'),
    'BARCODE_FORMAT_ISSN': (Barcode.ean13(), '9771234567003', '9771234567003'),
    'BARCODE_FORMAT_JAN_13': (Barcode.ean13(), '4901234567894', '4901234567894'),
    'BARCODE_FORMAT_UPC_A': (Barcode.upcA(), '036000291452', '036000291452'),
    'BARCODE_FORMAT_UPC_E': (Barcode.upcE(), '01234565', '01234565'),
    'BARCODE_FORMAT_TELEPEN': (Barcode.telepen(), 'HELLO', 'HELLO'),
    'BARCODE_FORMAT_ROYAL_MAIL_RM4SCC': (Barcode.rm4scc(), 'BX11LT1A', 'BX11LT1A'),
    'BARCODE_FORMAT_SINGAPORE_POST': (Barcode.rm4scc(), '569933', '569933'),
    'BARCODE_FORMAT_POSTNET': (Barcode.postnet(), '12345', '12345'),
  };

  for (final entry in specs.entries) {
    try {
      final fn = '${entry.key}__dart.pgm';
      writePgm('$outDir/$fn', entry.value.$1, entry.value.$2);
      manifest.add({
        'name': entry.key,
        'gen': 'dart_barcode:2.2.9',
        'payload': entry.value.$3,
        'fn': fn,
      });
    } catch (e) {
      stderr.writeln('SKIP dart_barcode ${entry.key}: $e');
    }
  }

  final bgenSpecs = <String, (bgen.BarcodeType, String, String)>{
    'BARCODE_FORMAT_CODE_128': (const bgen.BarcodeType.code128(), 'DARTGEN128', 'DARTGEN128'),
    'BARCODE_FORMAT_SWISS_POST': (
      const bgen.BarcodeType.code128(),
      '994212345612345678',
      '994212345612345678'
    ),
    'BARCODE_FORMAT_GS1_128': (
      const bgen.BarcodeType.gs1128(),
      '(01)00012345678905',
      '(01)00012345678905'
    ),
    'BARCODE_FORMAT_CODE_39': (const bgen.BarcodeType.code39(), 'CODE39GEN', 'CODE39GEN'),
    'BARCODE_FORMAT_CODE_39_EXTENDED': (
      const bgen.BarcodeType.code39(fullAscii: true),
      'Hello39',
      'Hello39'
    ),
    'BARCODE_FORMAT_TRI_OPTIC': (const bgen.BarcodeType.code39(), 'TAPE99', 'TAPE99'),
    'BARCODE_FORMAT_CODE_93': (const bgen.BarcodeType.code93(), 'CODE93GEN', 'CODE93GEN'),
    'BARCODE_FORMAT_CODABAR': (
      const bgen.BarcodeType.codabar(start: 'C', stop: 'D'),
      '98765',
      'C98765D'
    ),
    'BARCODE_FORMAT_ITF': (const bgen.BarcodeType.itf(), '87654321', '87654321'),
    'BARCODE_FORMAT_ITF_6': (const bgen.BarcodeType.itf(), '987653', '987653'),
    'BARCODE_FORMAT_ITF_14': (const bgen.BarcodeType.itf14(), '00012345678905', '00012345678905'),
    'BARCODE_FORMAT_EAN_13': (const bgen.BarcodeType.ean13(), '5901234123457', '5901234123457'),
    'BARCODE_FORMAT_ISSN': (const bgen.BarcodeType.ean13(), '9770028083002', '9770028083002'),
    'BARCODE_FORMAT_EAN_8': (const bgen.BarcodeType.ean8(), '12345670', '12345670'),
    'BARCODE_FORMAT_EAN_5': (const bgen.BarcodeType.ean5(), '90000', '90000'),
    'BARCODE_FORMAT_EAN_2': (const bgen.BarcodeType.ean2(), '45', '45'),
    'BARCODE_FORMAT_UPC_A': (const bgen.BarcodeType.upcA(), '012345678905', '012345678905'),
    'BARCODE_FORMAT_UPC_E': (const bgen.BarcodeType.upcE(), '04210007', '04210007'),
    'BARCODE_FORMAT_MSI_PLESSEY': (
      const bgen.BarcodeType.msi(checkDigit: bgen.MsiCheckDigit.mod10),
      '2468135',
      '2468135'
    ),
  };

  for (final entry in bgenSpecs.entries) {
    try {
      final fn = '${entry.key}__bgen.pgm';
      writeBgenPgm('$outDir/$fn', entry.value.$1, entry.value.$2);
      manifest.add({
        'name': entry.key,
        'gen': 'barcode_gen:0.1.0',
        'payload': entry.value.$3,
        'fn': fn,
      });
    } catch (e) {
      stderr.writeln('SKIP barcode_gen ${entry.key}: $e');
    }
  }

  File('$outDir/dart_manifest.json').writeAsStringSync(jsonEncode(manifest));
  print('Generated ${manifest.length} Dart/barcode_gen PGM fixtures in $outDir');
}
