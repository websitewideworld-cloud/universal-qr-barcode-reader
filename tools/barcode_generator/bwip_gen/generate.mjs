import bwipjs from 'bwip-js';
import fs from 'node:fs';
import path from 'node:path';

// Usage: node generate.mjs <out_dir>
// Generates independent PNG fixtures + bwip_manifest.json for all supported 1D/stacked/postal formats.
const outDir = process.argv[2] || path.resolve('bwip_out');
fs.mkdirSync(outDir, { recursive: true });

const CASES = [
  { format: 'BARCODE_FORMAT_CODE_11', bcid: 'code11', payload: '123456', expected: '123456', opts: { includecheck: true } },
  { format: 'BARCODE_FORMAT_CODE_2_OF_5_STANDARD', bcid: 'code2of5', payload: '123456', expected: '123456', opts: {} },
  { format: 'BARCODE_FORMAT_CODE_2_OF_5_IATA', bcid: 'iata2of5', payload: '123456', expected: '123456', opts: {} },
  { format: 'BARCODE_FORMAT_CODE_2_OF_5_DATA_LOGIC', bcid: 'datalogic2of5', payload: '123456', expected: '123456', opts: {} },
  { format: 'BARCODE_FORMAT_CODE_2_OF_5_INDUSTRIAL', bcid: 'industrial2of5', payload: '123456', expected: '123456', opts: {} },
  { format: 'BARCODE_FORMAT_MSI_PLESSEY', bcid: 'msi', payload: '123456', expected: '123456', opts: { includecheck: true, checktype: 'mod10' } },
  { format: 'BARCODE_FORMAT_CHANNEL_CODE', bcid: 'channelcode', payload: '123', expected: '123', opts: {} },
  { format: 'BARCODE_FORMAT_FLATTERMARKEN', bcid: 'flattermarken', payload: '123456', expected: '123456', opts: {} },
  { format: 'BARCODE_FORMAT_BC412', bcid: 'bc412', payload: 'BC41207', expected: 'BC41207', opts: { semi: true } },
  { format: 'BARCODE_FORMAT_PHARMACODE_ONE_TRACK', bcid: 'pharmacode', payload: '1234', expected: '1234', opts: {} },
  { format: 'BARCODE_FORMAT_PHARMACODE_TWO_TRACK', bcid: 'pharmacode2', payload: '12345', expected: '12345', opts: {} },
  { format: 'BARCODE_FORMAT_AUSTRALIA_POST_STANDARD', bcid: 'auspost', payload: '1139549554', expected: '39549554', opts: {} },
  { format: 'BARCODE_FORMAT_DUTCH_POST_KIX', bcid: 'kix', payload: '1234AB', expected: '1234AB', opts: {} },
  { format: 'BARCODE_FORMAT_JAPAN_POST', bcid: 'japanpost', payload: '1000001', expected: '1000001', opts: {} },
  { format: 'BARCODE_FORMAT_USPS_INTELLIGENT_MAIL', bcid: 'onecode', payload: '0123456709498765432101234567891', expected: '01234567094987654321-01234567891', opts: {} },
  { format: 'BARCODE_FORMAT_CODE_128', bcid: 'code128', payload: 'HELLO128', expected: 'HELLO128', opts: {} },
  { format: 'BARCODE_FORMAT_CODE_39', bcid: 'code39', payload: 'CODE39', expected: 'CODE39', opts: {} },
  { format: 'BARCODE_FORMAT_CODE_93', bcid: 'code93', payload: 'CODE93', expected: 'CODE93', opts: { includecheck: true } },
  { format: 'BARCODE_FORMAT_EAN_13', bcid: 'ean13', payload: '5901234123457', expected: '5901234123457', opts: {} },
  { format: 'BARCODE_FORMAT_EAN_8', bcid: 'ean8', payload: '96385074', expected: '96385074', opts: {} },
  { format: 'BARCODE_FORMAT_UPC_A', bcid: 'upca', payload: '012345678905', expected: '012345678905', opts: {} },
  { format: 'BARCODE_FORMAT_UPC_E', bcid: 'upce', payload: '01234565', expected: '01234565', opts: {} },
  { format: 'BARCODE_FORMAT_ITF', bcid: 'interleaved2of5', payload: '12345678', expected: '12345678', opts: {} },
  { format: 'BARCODE_FORMAT_CODABAR', bcid: 'rationalizedCodabar', payload: 'A123456B', expected: '123456', opts: {} },
  { format: 'BARCODE_FORMAT_TELEPEN', bcid: 'telepen', payload: 'TELEPEN', expected: 'TELEPEN', opts: {} },
  { format: 'BARCODE_FORMAT_TELEPEN_NUMERIC', bcid: 'telepennumeric', payload: '123456', expected: '123456', opts: {} },
  { format: 'BARCODE_FORMAT_GS1_DATABAR_OMNIDIRECTIONAL', bcid: 'databaromni', payload: '(01)00012345678905', expected: '0100012345678905', opts: {} },
  { format: 'BARCODE_FORMAT_GS1_DATABAR_LIMITED', bcid: 'databarlimited', payload: '(01)00012345678905', expected: '0100012345678905', opts: {} },
  { format: 'BARCODE_FORMAT_GS1_DATABAR_EXPANDED', bcid: 'databarexpanded', payload: '(01)00012345678905', expected: '0100012345678905', opts: {} },
  { format: 'BARCODE_FORMAT_GS1_DATABAR_TRUNCATED', bcid: 'databartruncated', payload: '(01)00012345678905', expected: '0100012345678905', opts: {} },
  { format: 'BARCODE_FORMAT_GS1_DATABAR_EXPANDED_STACKED', bcid: 'databarexpandedstacked', payload: '(01)00012345678905', expected: '0100012345678905', opts: { segments: 4 } },
  { format: 'BARCODE_FORMAT_CODE_32', bcid: 'code32', payload: '01234567', expected: 'A012345676', opts: {} },
  { format: 'BARCODE_FORMAT_PZN', bcid: 'pzn', payload: '1234562', expected: 'PZN -1234562', opts: {} },
  { format: 'BARCODE_FORMAT_MATRIX_2_OF_5', bcid: 'matrix2of5', payload: '123456', expected: '123456', opts: {} },
  { format: 'BARCODE_FORMAT_ROYAL_MAIL_RM4SCC', bcid: 'royalmail', payload: 'BX11LT1A', expected: 'BX11LT1A', opts: {} },
  { format: 'BARCODE_FORMAT_POSTNET', bcid: 'postnet', payload: '12345', expected: '12345', opts: {} },
  { format: 'BARCODE_FORMAT_GS1_128', bcid: 'gs1-128', payload: '(01)00012345678905', expected: '0100012345678905', opts: {} },
  { format: 'BARCODE_FORMAT_ITF_14', bcid: 'itf14', payload: '00012345678905', expected: '00012345678905', opts: {} },
  { format: 'BARCODE_FORMAT_EAN_2', bcid: 'ean2', payload: '12', expected: '12', opts: {} },
  { format: 'BARCODE_FORMAT_EAN_5', bcid: 'ean5', payload: '12345', expected: '12345', opts: {} },
  { format: 'BARCODE_FORMAT_DEUTSCHE_POST_IDENTCODE', bcid: 'identcode', payload: '56310243031', expected: '563102430313', opts: {} },
  { format: 'BARCODE_FORMAT_DEUTSCHE_POST_LEITCODE', bcid: 'leitcode', payload: '2134807501640', expected: '21348075016401', opts: {} },
  { format: 'BARCODE_FORMAT_CODABLOCK_F', bcid: 'codablockf', payload: 'CODABLOCKF', expected: 'CODABLOCKF', opts: { rows: 3 } },
  { format: 'BARCODE_FORMAT_CODE_16K', bcid: 'code16k', payload: 'CODE16KTEST', expected: 'CODE16KTEST', opts: {} },
  { format: 'BARCODE_FORMAT_CODE_49', bcid: 'code49', payload: 'CODE49TEST', expected: 'CODE49TEST', opts: {} },
  { format: 'BARCODE_FORMAT_HIBC_CODE39', bcid: 'hibccode39', payload: 'A99912345', expected: '+A99912345', opts: {} },
  { format: 'BARCODE_FORMAT_HIBC_CODE128', bcid: 'hibccode128', payload: 'A99912345', expected: '+A99912345', opts: {} },
  { format: 'BARCODE_FORMAT_CODE_39_EXTENDED', bcid: 'code39ext', payload: 'Hello39', expected: 'Hello39', opts: {} },
  { format: 'BARCODE_FORMAT_CODE_93_EXTENDED', bcid: 'code93ext', payload: 'Hello93', expected: 'Hello93', opts: { includecheck: true } },
  { format: 'BARCODE_FORMAT_ISBN_13', bcid: 'isbn', payload: '978-0-306-40615-7', expected: '9780306406157', opts: {} },
  { format: 'BARCODE_FORMAT_ISSN', bcid: 'issn', payload: '0378-5955', expected: '9770378595002', opts: {} },
  { format: 'BARCODE_FORMAT_DAFT', bcid: 'daft', payload: 'DAFTDAFT', expected: 'DAFTDAFT', opts: {} },
  { format: 'BARCODE_FORMAT_NEC_2_OF_5', bcid: 'coop2of5', payload: '123456', expected: '123456', opts: {} },
  { format: 'BARCODE_FORMAT_POSICODE', bcid: 'posicode', payload: '123456', expected: '123456', opts: {} },
  { format: 'BARCODE_FORMAT_LOGMARS', bcid: 'code39', payload: 'LOGMARS1', expected: 'LOGMARS1', opts: { includecheck: true } },
  { format: 'BARCODE_FORMAT_VIN', bcid: 'code39', payload: '1M8GDM9AXKP042788', expected: '1M8GDM9AXKP042788', opts: {} },
  { format: 'BARCODE_FORMAT_DPD', bcid: 'code128', payload: '%001234567890123456789012345', expected: '%001234567890123456789012345', opts: {} },
  { format: 'BARCODE_FORMAT_AUSTRALIA_POST_REPLY_PAID', bcid: 'auspost', payload: '4539549554', expected: '39549554', opts: {} },
  { format: 'BARCODE_FORMAT_AUSTRALIA_POST_ROUTING', bcid: 'auspost', payload: '8739549554', expected: '39549554', opts: {} },
  { format: 'BARCODE_FORMAT_AUSTRALIA_POST_REDIRECTION', bcid: 'auspost', payload: '9239549554', expected: '39549554', opts: {} },
  { format: 'BARCODE_FORMAT_SINGAPORE_POST', bcid: 'royalmail', payload: '569933', expected: '569933', opts: {} },
  { format: 'BARCODE_FORMAT_CHINA_POST', bcid: 'datalogic2of5', payload: '12345678901', expected: '12345678901', opts: {} },
  { format: 'BARCODE_FORMAT_COMPACT_PDF417', bcid: 'pdf417compact', payload: 'HELLO COMPACT PDF417', expected: 'HELLO COMPACT PDF417', noHeight: true, opts: { scale: 3 } },
  { format: 'BARCODE_FORMAT_MAXICODE', bcid: 'maxicode', payload: 'HELLO MAXICODE MODE 4', expected: 'HELLO MAXICODE MODE 4', noHeight: true, opts: { mode: 4, scale: 3 } },
  { format: 'BARCODE_FORMAT_MICRO_PDF417', bcid: 'micropdf417', payload: 'HELLO MICROPDF417', expected: 'HELLO MICROPDF417', noHeight: true, opts: { scale: 3 } },
  { format: 'BARCODE_FORMAT_RMQR_CODE', bcid: 'rectangularmicroqrcode', payload: 'HELLO RMQR', expected: 'HELLO RMQR', noHeight: true, opts: { version: 'R11x43', eclevel: 'M', scale: 4 } },
  { format: 'BARCODE_FORMAT_DOTCODE', bcid: 'dotcode', payload: 'HELLO DOTCODE 2026', expected: 'HELLO DOTCODE 2026', noHeight: true, opts: { scale: 4 } },
  { format: 'BARCODE_FORMAT_HAN_XIN', bcid: 'hanxin', payload: 'HELLO HANXIN 2026', expected: 'HELLO HANXIN 2026', noHeight: true, opts: { scale: 4 } },
  { format: 'BARCODE_FORMAT_CODE_ONE', bcid: 'codeone', payload: 'HELLO CODE ONE', expected: 'HELLO CODE ONE', noHeight: true, opts: { scale: 4 } },
  { format: 'BARCODE_FORMAT_GS1_COMPOSITE_CCA', bcid: 'ean13composite', payload: '123456789012|(10)ABC123', expected: '10ABC123', noHeight: true, opts: { scale: 3 } },
  { format: 'BARCODE_FORMAT_GS1_COMPOSITE_CCB', bcid: 'ean13composite', payload: '123456789012|(10)BATCHCCB2026(17)270630', expected: '10BATCHCCB2026\x1D17270630', noHeight: true, opts: { scale: 3, ccversion: 'b' } },
  { format: 'BARCODE_FORMAT_GS1_COMPOSITE_CCC', bcid: 'gs1-128composite', payload: '(01)12345678901231|(10)LONGCOMPOSITE2026(21)9876543210', expected: '10LONGCOMPOSITE2026\x1D219876543210', noHeight: true, opts: { scale: 3, ccversion: 'c' } }
];

const manifest = [];
for (let i = 0; i < CASES.length; i++) {
  const c = CASES[i];
  const file = `${String(i).padStart(3, '0')}_${c.format}_${c.bcid}.png`;
  const outPath = path.join(outDir, file);
  try {
    const req = {
      bcid: c.bcid,
      text: c.payload,
      scale: 2,
      paddingwidth: 12,
      paddingheight: 10,
      backgroundcolor: 'ffffff',
      barcolor: '000000',
      ...c.opts,
    };
    if (!c.noHeight) {
      req.height = 12;
    }
    const png = await bwipjs.toBuffer(req);
    fs.writeFileSync(outPath, png);
    manifest.push({
      format: c.format,
      generator: `bwip-js:${c.bcid}`,
      payload: c.payload,
      expected: c.expected,
      file,
    });
  } catch (err) {
    console.error(`WARN bwip-js ${c.format} (${c.bcid}): ${err.message}`);
  }
}
fs.writeFileSync(path.join(outDir, 'bwip_manifest.json'), JSON.stringify(manifest, null, 2));
console.log(`Generated ${manifest.length}/${CASES.length} bwip-js fixtures in ${outDir}`);
