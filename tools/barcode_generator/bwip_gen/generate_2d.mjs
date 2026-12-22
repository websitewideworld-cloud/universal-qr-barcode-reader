import bwipjs from 'bwip-js';
import fs from 'node:fs';
import path from 'node:path';
import crypto from 'node:crypto';

// Usage: node generate_2d.mjs <out_dir>
// Generates independent 2D barcode PNG fixtures + manifest_2d.json using bwip-js.
const outDir = process.argv[2] || path.resolve('bwip_2d_out');
fs.mkdirSync(outDir, { recursive: true });

const CASES = [
  // QR Code Model 2 (Numeric, Alphanumeric, Byte, EC L/M/Q/H, URL, Wi-Fi payload, vCard payload, GS1)
  { format: 'BARCODE_FORMAT_QR_CODE', variant: 'numeric-v1-L', bcid: 'qrcode', payload: '12345678901234567890', expected: '12345678901234567890', opts: { eclevel: 'L' } },
  { format: 'BARCODE_FORMAT_QR_CODE', variant: 'alnum-M', bcid: 'qrcode', payload: 'HELLO QR CODE 2026', expected: 'HELLO QR CODE 2026', opts: { eclevel: 'M' } },
  { format: 'BARCODE_FORMAT_QR_CODE', variant: 'byte-Q', bcid: 'qrcode', payload: 'https://github.com/websitewideworld-cloud/universal-qr-barcode-reader', expected: 'https://github.com/websitewideworld-cloud/universal-qr-barcode-reader', opts: { eclevel: 'Q' } },
  { format: 'BARCODE_FORMAT_QR_CODE', variant: 'byte-H-wifi-payload', bcid: 'qrcode', payload: 'WIFI:T:WPA;S:TestNet;P:Secret123;;', expected: 'WIFI:T:WPA;S:TestNet;P:Secret123;;', opts: { eclevel: 'H' } },
  { format: 'BARCODE_FORMAT_QR_CODE', variant: 'byte-vcard-payload', bcid: 'qrcode', payload: 'BEGIN:VCARD\nVERSION:3.0\nFN:Ada Lovelace\nTEL:+1234567890\nEND:VCARD', expected: 'BEGIN:VCARD\nVERSION:3.0\nFN:Ada Lovelace\nTEL:+1234567890\nEND:VCARD', opts: { eclevel: 'M' } },
  { format: 'BARCODE_FORMAT_QR_CODE', variant: 'long-byte-v6', bcid: 'qrcode', payload: 'Universal QR Barcode Reader validates native C++17 QR decoding across multiple versions, modes, and error correction levels L/M/Q/H.', expected: 'Universal QR Barcode Reader validates native C++17 QR decoding across multiple versions, modes, and error correction levels L/M/Q/H.', opts: { eclevel: 'M' } },

  // Micro QR Code (M1-M4)
  { format: 'BARCODE_FORMAT_MICRO_QR_CODE', variant: 'M1', bcid: 'microqrcode', payload: '12345', expected: '12345', opts: { version: 'M1' } },
  { format: 'BARCODE_FORMAT_MICRO_QR_CODE', variant: 'M2-L', bcid: 'microqrcode', payload: 'AB123', expected: 'AB123', opts: { version: 'M2', eclevel: 'L' } },
  { format: 'BARCODE_FORMAT_MICRO_QR_CODE', variant: 'M3-M', bcid: 'microqrcode', payload: 'MICROQR3', expected: 'MICROQR3', opts: { version: 'M3', eclevel: 'M' } },
  { format: 'BARCODE_FORMAT_MICRO_QR_CODE', variant: 'M4-Q', bcid: 'microqrcode', payload: 'TEST1234', expected: 'TEST1234', opts: { version: 'M4', eclevel: 'Q' } },

  // Data Matrix ECC 200 (Square, Rectangular, DMRE, ASCII, C40/Text, Base256)
  { format: 'BARCODE_FORMAT_DATA_MATRIX', variant: 'square-small-digits', bcid: 'datamatrix', payload: '123456', expected: '123456', opts: {} },
  { format: 'BARCODE_FORMAT_DATA_MATRIX', variant: 'square-ascii', bcid: 'datamatrix', payload: 'DataMatrix-ECC200', expected: 'DataMatrix-ECC200', opts: {} },
  { format: 'BARCODE_FORMAT_DATA_MATRIX', variant: 'square-long', bcid: 'datamatrix', payload: 'Universal QR Barcode Reader DataMatrix ECC200 test payload 2026!', expected: 'Universal QR Barcode Reader DataMatrix ECC200 test payload 2026!', opts: {} },
  { format: 'BARCODE_FORMAT_DATA_MATRIX', variant: 'rect-12x26', bcid: 'datamatrixrectangular', payload: 'RECTDM1234', expected: 'RECTDM1234', opts: {} },
  { format: 'BARCODE_FORMAT_DATA_MATRIX', variant: 'dmre-8x48', bcid: 'datamatrixrectangularextension', payload: 'DMRE-2026-TEST', expected: 'DMRE-2026-TEST', opts: {} },

  // Aztec Code (Compact, Full Range, Rune)
  { format: 'BARCODE_FORMAT_AZTEC_CODE', variant: 'compact-short', bcid: 'azteccode', payload: 'AZTEC123', expected: 'AZTEC123', opts: { format: 'compact' } },
  { format: 'BARCODE_FORMAT_AZTEC_CODE', variant: 'compact-mixed', bcid: 'azteccode', payload: 'Hello, Aztec 2026!', expected: 'Hello, Aztec 2026!', opts: { format: 'compact' } },
  { format: 'BARCODE_FORMAT_AZTEC_CODE', variant: 'full-range', bcid: 'azteccode', payload: 'Universal QR Barcode Reader Aztec Full Range decoding verification payload!', expected: 'Universal QR Barcode Reader Aztec Full Range decoding verification payload!', opts: { format: 'full' } },
  { format: 'BARCODE_FORMAT_AZTEC_CODE', variant: 'rune-042', bcid: 'aztecrune', payload: '42', expected: '042', opts: {} },

  // PDF417 (Text, Numeric, Byte, EC levels)
  { format: 'BARCODE_FORMAT_PDF417', variant: 'text-ec2', bcid: 'pdf417', payload: 'HELLO PDF417 WORLD 2026', expected: 'HELLO PDF417 WORLD 2026', opts: { eclevel: 2, columns: 4 } },
  { format: 'BARCODE_FORMAT_PDF417', variant: 'numeric-ec2', bcid: 'pdf417', payload: '12345678901234567890123456', expected: '12345678901234567890123456', opts: { eclevel: 2, columns: 3 } },
  { format: 'BARCODE_FORMAT_PDF417', variant: 'mixed-ec4', bcid: 'pdf417', payload: 'Universal QR Barcode Reader PDF417 test @ 2026!', expected: 'Universal QR Barcode Reader PDF417 test @ 2026!', opts: { eclevel: 4, columns: 5 } },
];

const manifest = [];
for (let i = 0; i < CASES.length; i++) {
  const c = CASES[i];
  const file = `${String(i).padStart(3, '0')}_${c.format}_${c.variant}.png`;
  const outPath = path.join(outDir, file);
  try {
    const png = await bwipjs.toBuffer({
      bcid: c.bcid,
      text: c.payload,
      scale: 4,
      paddingwidth: 16,
      paddingheight: 16,
      backgroundcolor: 'ffffff',
      barcolor: '000000',
      ...c.opts,
    });
    fs.writeFileSync(outPath, png);
    const sha256 = crypto.createHash('sha256').update(png).digest('hex');
    manifest.push({
      format: c.format,
      variant: c.variant,
      generator: `bwip-js:${c.bcid}`,
      payload: c.payload,
      expected: c.expected,
      file,
      sha256,
    });
  } catch (err) {
    console.error(`WARN bwip-js ${c.format} (${c.variant}): ${err.message}`);
  }
}
fs.writeFileSync(path.join(outDir, 'manifest_2d.json'), JSON.stringify(manifest, null, 2));
console.log(`Generated ${manifest.length}/${CASES.length} bwip-js 2D fixtures in ${outDir}`);
