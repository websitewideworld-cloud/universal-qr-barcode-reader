#!/usr/bin/env python3
"""Automated Universal QR Barcode Reader validation engine.

Discovers all registered C API formats in include/barcode/barcode_types.h,
generates independent test images (via zxing-cpp / reportlab / PGM fixtures),
decodes them through the compiled public C API shared library, and writes
machine-readable JSON + Markdown validation reports.
"""
from __future__ import annotations

import argparse
import base64
import ctypes
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time
from dataclasses import dataclass, asdict
from pathlib import Path
from typing import Optional

try:
    import zxingcpp  # type: ignore
except ImportError:
    zxingcpp = None

try:
    import numpy as np  # type: ignore
except ImportError:
    np = None

try:
    from reportlab.graphics.barcode import createBarcodeDrawing  # type: ignore
    from reportlab.graphics.shapes import Rect, Group  # type: ignore
    from PIL import Image, ImageDraw  # type: ignore
except ImportError:
    createBarcodeDrawing = None
    Rect = None
    Group = None
    Image = None
    ImageDraw = None

ROOT = Path(__file__).resolve().parents[2]
TYPES_H = ROOT / "include" / "barcode" / "barcode_types.h"
RESULTS_JSON = ROOT / "tools" / "barcode_validation" / "results" / "latest_results.json"
REPORT_MD = ROOT / "docs" / "COMPLETE_DECODER_VALIDATION_REPORT.md"
FLUTTER_FIXTURES = ROOT / "tools" / "flutter_barcode_test_app" / "assets" / "validation_fixtures.json"


@dataclass
class FormatResult:
    name: str
    c_api_id: int
    decoder_exists: bool
    generator_available: bool
    generator_name: str
    image_tests: int
    passed: int
    failed: int
    avg_decode_ms: float
    final_status: str
    notes: str = ""
    independent_generators: int = 0
    rot180_passed: int = 0
    oracle_agreements: int = 0


REFERENCE_UNAVAILABLE_FORMATS = {}


def parse_c_api_formats(header_path: Path) -> list[tuple[str, int]]:
    text = header_path.read_text(encoding="utf-8")
    formats: list[tuple[str, int]] = []
    next_val = 0
    for line in text.splitlines():
        m = re.match(r"^\s*(BARCODE_FORMAT_[A-Z0-9_]+)\s*(?:=\s*(0x[0-9a-fA-F]+|\d+))?\s*,?", line)
        if not m:
            continue
        name = m.group(1)
        if m.group(2) is not None:
            next_val = int(m.group(2), 0)
        val = next_val
        next_val += 1
        if name in ("BARCODE_FORMAT_UNKNOWN", "BARCODE_FORMAT_ALL"):
            continue
        formats.append((name, val))
    return formats


def find_shared_library(explicit: Optional[Path]) -> Optional[Path]:
    if explicit and explicit.exists():
        return explicit
    candidates = [
        ROOT / "build" / "universal_qr_barcode_reader.dll",
        ROOT / "build" / "Release" / "universal_qr_barcode_reader.dll",
        ROOT / "build" / "Debug" / "universal_qr_barcode_reader.dll",
        ROOT / "build" / "libuniversal_qr_barcode_reader.so",
        ROOT / "build" / "libuniversal_qr_barcode_reader.dylib",
    ]
    for c in candidates:
        if c.exists():
            return c
    return None


# Mapping of C API format -> (zxingcpp.BarcodeFormat name, [test payloads])
ZXING_GENERATORS: dict[str, tuple[str, list[str]]] = {
    "BARCODE_FORMAT_CODE_128": ("Code128", ["HELLO128", "ABC-12345"]),
    "BARCODE_FORMAT_CODE_39": ("Code39", ["CODE39TEST", "ABC123"]),
    "BARCODE_FORMAT_CODE_39_EXTENDED": ("Code39Ext", ["Hello123", "Test-39"]),
    "BARCODE_FORMAT_CODE_93": ("Code93", ["CODE93TEST", "123456"]),
    "BARCODE_FORMAT_CODABAR": ("Codabar", ["A123456B", "C9876D"]),
    "BARCODE_FORMAT_EAN_13": ("EAN13", ["4006381333931", "5901234123457"]),
    "BARCODE_FORMAT_EAN_8": ("EAN8", ["96385074", "12345670"]),
    "BARCODE_FORMAT_EAN_2": ("EAN2", ["12", "45"]),
    "BARCODE_FORMAT_EAN_5": ("EAN5", ["51295", "90000"]),
    "BARCODE_FORMAT_UPC_A": ("UPCA", ["036000291452", "012345678905"]),
    "BARCODE_FORMAT_UPC_E": ("UPCE", ["01234565", "04210007"]),
    "BARCODE_FORMAT_ITF": ("ITF", ["12345678", "001234567890"]),
    "BARCODE_FORMAT_ITF_6": ("ITF", ["123457", "987653"]),
    "BARCODE_FORMAT_ITF_14": ("ITF14", ["00012345678905", "10012345678902"]),
    "BARCODE_FORMAT_TRI_OPTIC": ("Code39", ["001234", "TAPE01"]),
    "BARCODE_FORMAT_SWISS_POST": ("Code128", ["994212345612345678", "980000123456789012"]),
    "BARCODE_FORMAT_CODE_32": ("Code32", ["12345678"]),
    "BARCODE_FORMAT_PZN": ("PZN", ["1234567"]),
    "BARCODE_FORMAT_DX_FILM_EDGE": ("DXFilmEdge", ["62-9"]),
    "BARCODE_FORMAT_TELEPEN": ("Telepen", ["HELLO", "TELEPEN"]),
    "BARCODE_FORMAT_TELEPEN_NUMERIC": ("TelepenNumeric", ["123456", "987654"]),
    "BARCODE_FORMAT_GS1_DATABAR_OMNIDIRECTIONAL": ("DataBar", ["0100012345678905"]),
    "BARCODE_FORMAT_GS1_DATABAR_LIMITED": ("DataBarLimited", ["0100012345678905"]),
    "BARCODE_FORMAT_GS1_DATABAR_EXPANDED": ("DataBarExpanded", ["(01)00012345678905(10)ABC"]),
    "BARCODE_FORMAT_GS1_DATABAR_STACKED": ("DataBarStk", ["0100012345678905"]),
    "BARCODE_FORMAT_GS1_DATABAR_STACKED_OMNI": ("DataBarStkOmni", ["0100012345678905"]),
    "BARCODE_FORMAT_GS1_DATABAR_EXPANDED_STACKED": ("DataBarExpStk", ["(01)00012345678905"]),
    "BARCODE_FORMAT_ISBN_13": ("ISBN", ["9780306406157"]),
    "BARCODE_FORMAT_ISSN": ("EAN13", ["9771234567003", "9770028083002"]),
    "BARCODE_FORMAT_JAN_13": ("EAN13", ["4901234567894"]),
    "BARCODE_FORMAT_QR_CODE": ("QRCode", ["HELLO QR 2026", "https://example.com"]),
    "BARCODE_FORMAT_MICRO_QR_CODE": ("MicroQRCode", ["12345", "AB123"]),
    "BARCODE_FORMAT_DATA_MATRIX": ("DataMatrix", ["123456", "DataMatrix-ECC200"]),
    "BARCODE_FORMAT_AZTEC_CODE": ("Aztec", ["AZTEC123", "Hello, Aztec 2026!"]),
    "BARCODE_FORMAT_PDF417": ("PDF417", ["HELLO PDF417 WORLD", "1234567890123456"]),
    "BARCODE_FORMAT_COMPACT_PDF417": ("CompactPDF417", ["HELLO COMPACT PDF417", "1234567890123456"]),
    "BARCODE_FORMAT_MICRO_PDF417": ("MicroPDF417", ["HELLO MICROPDF417", "1234567890123456"]),
}

# Mapping of C API format -> (zint symbology id, [payloads])
ZINT_GENERATORS: dict[str, tuple[int, list[str]]] = {
    "BARCODE_FORMAT_CODE_11": (1, ["123456", "987654", "12345678901"]),
    "BARCODE_FORMAT_CODE_2_OF_5_STANDARD": (7, ["123456", "987654"]),
    "BARCODE_FORMAT_ITF": (3, ["12345678", "001234567890"]),
    "BARCODE_FORMAT_ITF_6": (3, ["123457", "987653"]),
    "BARCODE_FORMAT_CODE_2_OF_5_IATA": (4, ["123456", "987654"]),
    "BARCODE_FORMAT_CODE_2_OF_5_DATA_LOGIC": (6, ["123456", "987654"]),
    "BARCODE_FORMAT_CHINA_POST": (6, ["12345678901", "98765432109"]),
    "BARCODE_FORMAT_CODE_2_OF_5_INDUSTRIAL": (7, ["123456", "987654"]),
    "BARCODE_FORMAT_CODE_39": (8, ["CODE39TEST", "ABC123"]),
    "BARCODE_FORMAT_TRI_OPTIC": (8, ["001234", "TAPE01"]),
    "BARCODE_FORMAT_CODE_39_EXTENDED": (9, ["Hello123", "Test-39"]),
    "BARCODE_FORMAT_EAN_8": (10, ["96385074", "12345670"]),
    "BARCODE_FORMAT_EAN_2": (11, ["12", "45"]),
    "BARCODE_FORMAT_EAN_5": (12, ["51295", "90000"]),
    "BARCODE_FORMAT_EAN_13": (15, ["4006381333931", "5901234123457"]),
    "BARCODE_FORMAT_ISSN": (15, ["9771234567003", "9770028083002"]),
    "BARCODE_FORMAT_JAN_13": (15, ["4901234567894"]),
    "BARCODE_FORMAT_GS1_128": (16, ["[01]00012345678905"]),
    "BARCODE_FORMAT_CODABAR": (18, ["A123456B", "C9876D"]),
    "BARCODE_FORMAT_CODE_128": (20, ["HELLO128", "ABC-12345"]),
    "BARCODE_FORMAT_SWISS_POST": (20, ["994212345612345678", "980000123456789012"]),
    "BARCODE_FORMAT_DEUTSCHE_POST_LEITCODE": (21, ["1234567890123"]),
    "BARCODE_FORMAT_DEUTSCHE_POST_IDENTCODE": (22, ["12345678901"]),
    "BARCODE_FORMAT_CODE_16K": (23, ["CODE16KTEST"]),
    "BARCODE_FORMAT_CODE_49": (24, ["CODE49TEST"]),
    "BARCODE_FORMAT_CODE_93": (25, ["CODE93TEST"]),
    "BARCODE_FORMAT_CODE_93_EXTENDED": (25, ["Hello93", "Test-93"]),
    "BARCODE_FORMAT_FLATTERMARKEN": (28, ["123456"]),
    "BARCODE_FORMAT_GS1_DATABAR_OMNIDIRECTIONAL": (29, ["0100012345678905"]),
    "BARCODE_FORMAT_GS1_DATABAR_TRUNCATED": (29, ["0100012345678905"]),
    "BARCODE_FORMAT_GS1_DATABAR_LIMITED": (30, ["0100012345678905"]),
    "BARCODE_FORMAT_GS1_DATABAR_EXPANDED": (31, ["[01]00012345678905"]),
    "BARCODE_FORMAT_TELEPEN": (32, ["HELLO"]),
    "BARCODE_FORMAT_UPC_A": (34, ["036000291452", "012345678905"]),
    "BARCODE_FORMAT_UPC_E": (37, ["01234565", "04210007"]),
    "BARCODE_FORMAT_MATRIX_2_OF_5": (2, ["123456", "987654"]),
    "BARCODE_FORMAT_POSTNET": (40, ["12345", "902101234"]),
    "BARCODE_FORMAT_BRAZILIAN_CEPNET": (40, ["12345678"]),
    "BARCODE_FORMAT_MSI_PLESSEY": (47, ["1234567", "987654"]),
    "BARCODE_FORMAT_FIM": (49, ["A", "C"]),
    "BARCODE_FORMAT_LOGMARS": (50, ["LOGMARS1K"]),
    "BARCODE_FORMAT_PHARMACODE_ONE_TRACK": (51, ["1234", "9999"]),
    "BARCODE_FORMAT_PZN": (52, ["1234562"]),
    "BARCODE_FORMAT_PHARMACODE_TWO_TRACK": (53, ["12345"]),
    "BARCODE_FORMAT_AUSTRALIA_POST_STANDARD": (63, ["12345678"]),
    "BARCODE_FORMAT_AUSTRALIA_POST_REPLY_PAID": (66, ["12345678"]),
    "BARCODE_FORMAT_AUSTRALIA_POST_ROUTING": (67, ["12345678"]),
    "BARCODE_FORMAT_AUSTRALIA_POST_REDIRECTION": (68, ["12345678"]),
    "BARCODE_FORMAT_ISBN_13": (69, ["9780306406157"]),
    "BARCODE_FORMAT_ROYAL_MAIL_RM4SCC": (70, ["BX11LT1A"]),
    "BARCODE_FORMAT_SINGAPORE_POST": (70, ["569933", "179098"]),
    "BARCODE_FORMAT_VIN": (73, ["1M8GDM9AXKP042788"]),
    "BARCODE_FORMAT_CODABLOCK_F": (74, ["CODABLOCKF"]),
    "BARCODE_FORMAT_JAPAN_POST": (76, ["1000001"]),
    "BARCODE_FORMAT_KOREA_POST": (77, ["123456"]),
    "BARCODE_FORMAT_GS1_DATABAR_STACKED": (79, ["0100012345678905"]),
    "BARCODE_FORMAT_GS1_DATABAR_STACKED_OMNI": (80, ["0100012345678905"]),
    "BARCODE_FORMAT_GS1_DATABAR_EXPANDED_STACKED": (81, ["[01]00012345678905"]),
    "BARCODE_FORMAT_USPS_PLANET": (82, ["12345678901"]),
    "BARCODE_FORMAT_USPS_INTELLIGENT_MAIL": (85, ["01234567094987654321-01234567891"]),
    "BARCODE_FORMAT_PLESSEY": (86, ["123456"]),
    "BARCODE_FORMAT_UK_PLESSEY": (86, ["123456", "ABCDEF"]),
    "BARCODE_FORMAT_TELEPEN_NUMERIC": (87, ["123456"]),
    "BARCODE_FORMAT_ITF_14": (89, ["00012345678905"]),
    "BARCODE_FORMAT_DUTCH_POST_KIX": (90, ["1234AB"]),
    "BARCODE_FORMAT_DAFT": (93, ["DAFTDAFT"]),
    "BARCODE_FORMAT_DPD": (96, ["%000123456789012345678901234"]),
    "BARCODE_FORMAT_HIBC_CODE39": (99, ["A123BJC5D6E71"]),
    "BARCODE_FORMAT_HIBC_CODE128": (98, ["A123BJC5D6E71"]),
    "BARCODE_FORMAT_ROYAL_MAIL_MAILMARK": (121, ["0110012345678EC1A1BB1A", "01100000112345678SW111AB1A"]),
    "BARCODE_FORMAT_CODE_32": (129, ["12345678"]),
    "BARCODE_FORMAT_CHANNEL_CODE": (140, ["123"]),
    "BARCODE_FORMAT_BC412": (146, ["BC41207", "IBM1234"]),
    "BARCODE_FORMAT_PDF417": (55, ["HELLO PDF417 WORLD", "1234567890123456"]),
    "BARCODE_FORMAT_QR_CODE": (58, ["HELLO QR 2026", "https://example.com"]),
    "BARCODE_FORMAT_DATA_MATRIX": (71, ["123456", "DataMatrix-ECC200"]),
    "BARCODE_FORMAT_AZTEC_CODE": (92, ["AZTEC123", "Hello, Aztec 2026!"]),
    "BARCODE_FORMAT_MICRO_QR_CODE": (97, ["12345", "AB123"]),
    "BARCODE_FORMAT_COMPACT_PDF417": (56, ["HELLO COMPACT PDF417", "1234567890123456"]),
    "BARCODE_FORMAT_MAXICODE": (57, ["HELLO MAXICODE MODE 4", "MODE 5 TEST 12345678"]),
    "BARCODE_FORMAT_MICRO_PDF417": (84, ["HELLO MICROPDF417", "1234567890123456"]),
    "BARCODE_FORMAT_RMQR_CODE": (145, ["HELLO RMQR", "1234567890"]),
    "BARCODE_FORMAT_DOTCODE": (115, ["HELLO DOTCODE 2026", "1234567890123456"]),
    "BARCODE_FORMAT_HAN_XIN": (116, ["HELLO HANXIN 2026", "1234567890123456"]),
    "BARCODE_FORMAT_GRID_MATRIX": (142, ["HELLO GRIDMATRIX", "1234567890123456"]),
    "BARCODE_FORMAT_CODE_ONE": (141, ["HELLO CODE ONE", "1234567890123456"]),
    "BARCODE_FORMAT_GS1_COMPOSITE_CCA": (130, ["10ABC123"]),
    "BARCODE_FORMAT_GS1_COMPOSITE_CCB": (130, ["10BATCHCCB2026\x1d17270630"]),
    "BARCODE_FORMAT_GS1_COMPOSITE_CCC": (131, ["10LONGCOMPOSITE2026\x1d219876543210"]),
}

ZINT_CASE_ARGS: dict[tuple[str, int], list[str]] = {
    ("BARCODE_FORMAT_CODE_11", 0): ["--vers=1"],
    ("BARCODE_FORMAT_CODE_11", 1): ["--vers=1"],
    ("BARCODE_FORMAT_MSI_PLESSEY", 0): ["--vers=1"],
    ("BARCODE_FORMAT_MSI_PLESSEY", 1): ["--vers=3"],
    ("BARCODE_FORMAT_GS1_DATABAR_TRUNCATED", 0): ["--height=13"],
    ("BARCODE_FORMAT_CODABLOCK_F", 0): ["--rows=3"],
    ("BARCODE_FORMAT_GS1_DATABAR_EXPANDED_STACKED", 0): ["--cols=4"],
    ("BARCODE_FORMAT_PDF417", 0): ["--scale=3"],
    ("BARCODE_FORMAT_PDF417", 1): ["--scale=3"],
    ("BARCODE_FORMAT_QR_CODE", 0): ["--scale=4"],
    ("BARCODE_FORMAT_QR_CODE", 1): ["--scale=4"],
    ("BARCODE_FORMAT_DATA_MATRIX", 0): ["--scale=4"],
    ("BARCODE_FORMAT_DATA_MATRIX", 1): ["--scale=4"],
    ("BARCODE_FORMAT_AZTEC_CODE", 0): ["--scale=4"],
    ("BARCODE_FORMAT_AZTEC_CODE", 1): ["--scale=4"],
    ("BARCODE_FORMAT_MICRO_QR_CODE", 0): ["--scale=4"],
    ("BARCODE_FORMAT_MICRO_QR_CODE", 1): ["--scale=4"],
    ("BARCODE_FORMAT_COMPACT_PDF417", 0): ["--scale=3"],
    ("BARCODE_FORMAT_COMPACT_PDF417", 1): ["--scale=3"],
    ("BARCODE_FORMAT_MAXICODE", 0): ["--mode=4", "--scale=3"],
    ("BARCODE_FORMAT_MAXICODE", 1): ["--mode=5", "--scale=3"],
    ("BARCODE_FORMAT_MICRO_PDF417", 0): ["--scale=3"],
    ("BARCODE_FORMAT_MICRO_PDF417", 1): ["--scale=3"],
    ("BARCODE_FORMAT_RMQR_CODE", 0): ["--scale=4"],
    ("BARCODE_FORMAT_RMQR_CODE", 1): ["--scale=4"],
    ("BARCODE_FORMAT_DOTCODE", 0): ["--scale=4"],
    ("BARCODE_FORMAT_DOTCODE", 1): ["--scale=4"],
    ("BARCODE_FORMAT_HAN_XIN", 0): ["--scale=4"],
    ("BARCODE_FORMAT_HAN_XIN", 1): ["--scale=4"],
    ("BARCODE_FORMAT_GRID_MATRIX", 0): ["--scale=4"],
    ("BARCODE_FORMAT_GRID_MATRIX", 1): ["--scale=4"],
    ("BARCODE_FORMAT_CODE_ONE", 0): ["--scale=4"],
    ("BARCODE_FORMAT_CODE_ONE", 1): ["--scale=4"],
    ("BARCODE_FORMAT_GS1_COMPOSITE_CCA", 0): ["--mode=1", "--primary=123456789012", "--scale=3"],
    ("BARCODE_FORMAT_GS1_COMPOSITE_CCB", 0): ["--mode=2", "--primary=123456789012", "--scale=3"],
    ("BARCODE_FORMAT_GS1_COMPOSITE_CCC", 0): ["--mode=3", "--primary=[01]12345678901231", "--scale=3"],
}

# Zint 2.15 rejects 14-digit ITF-14 / 16-digit DataBar Limited inputs that Zint 2.16 accepts;
# supply the 13-digit GTIN body so Zint computes the check digit while keeping full expected output.
ZINT_INPUT_OVERRIDES: dict[tuple[str, int], str] = {
    ("BARCODE_FORMAT_GS1_DATABAR_LIMITED", 0): "0001234567890",
    ("BARCODE_FORMAT_ITF_14", 0): "0001234567890",
    ("BARCODE_FORMAT_GS1_COMPOSITE_CCA", 0): "[10]ABC123",
    ("BARCODE_FORMAT_GS1_COMPOSITE_CCB", 0): "[10]BATCHCCB2026[17]270630",
    ("BARCODE_FORMAT_GS1_COMPOSITE_CCC", 0): "[10]LONGCOMPOSITE2026[21]9876543210",
}


REPORTLAB_GENERATORS: dict[str, tuple[str, list[str]]] = {
    "BARCODE_FORMAT_CODE_11": ("Code11", ["123456", "987654"]),
    "BARCODE_FORMAT_CODE_39": ("Standard39", ["CODE39TEST", "ABC123"]),
    "BARCODE_FORMAT_TRI_OPTIC": ("Standard39", ["001234", "TAPE01"]),
    "BARCODE_FORMAT_CODE_39_EXTENDED": ("Extended39", ["Hello123", "Test-39"]),
    "BARCODE_FORMAT_CODE_93": ("Standard93", ["CODE93TEST", "123456"]),
    "BARCODE_FORMAT_CODE_93_EXTENDED": ("Extended93", ["Hello93", "Test-93"]),
    "BARCODE_FORMAT_CODE_128": ("Code128", ["HELLO128", "ABC-12345"]),
    "BARCODE_FORMAT_SWISS_POST": ("Code128", ["994212345612345678"]),
    "BARCODE_FORMAT_CODABAR": ("Codabar", ["A123456B", "C9876D"]),
    "BARCODE_FORMAT_ITF": ("I2of5", ["12345678"]),
    "BARCODE_FORMAT_ITF_6": ("I2of5", ["123457", "987653"]),
    "BARCODE_FORMAT_ITF_14": ("I2of5", ["00012345678905"]),
    "BARCODE_FORMAT_MSI_PLESSEY": ("MSI", ["123321", "456654"]),
    "BARCODE_FORMAT_POSTNET": ("POSTNET", ["12345", "902101234"]),
    "BARCODE_FORMAT_USPS_INTELLIGENT_MAIL": ("USPS_4State", ["01234567094987654321-01234567891"]),
    "BARCODE_FORMAT_FIM": ("FIM", ["A", "C"]),
    "BARCODE_FORMAT_EAN_5": ("EAN5", ["51295", "90000"]),
    "BARCODE_FORMAT_EAN_8": ("EAN8", ["96385074"]),
    "BARCODE_FORMAT_EAN_13": ("EAN13", ["4006381333931"]),
    "BARCODE_FORMAT_ISSN": ("EAN13", ["9771234567003"]),
    "BARCODE_FORMAT_JAN_13": ("EAN13", ["4901234567894"]),
    "BARCODE_FORMAT_ISBN_13": ("ISBN", ["9780306406157"]),
    "BARCODE_FORMAT_UPC_A": ("UPCA", ["036000291452"]),
}


def _draw_rl_node(node: object, draw: object, scale: float, height: int) -> None:
    if Group is not None and isinstance(node, Group):
        for child in node.contents:
            _draw_rl_node(child, draw, scale, height)
    elif Rect is not None and isinstance(node, Rect):
        if node.fillColor is not None:
            x0 = int(round(node.x * scale))
            x1 = max(x0, int(round((node.x + node.width) * scale)) - 1)
            y0 = int(round(height - (node.y + node.height) * scale))
            y1 = max(y0, int(round(height - node.y * scale)) - 1)
            draw.rectangle([x0, y0, x1, y1], fill=0)  # type: ignore[attr-defined]
    elif hasattr(node, "draw") and callable(getattr(node, "draw")):
        _draw_rl_node(node.draw(), draw, scale, height)  # type: ignore[attr-defined]


def generate_reportlab_gray(rl_name: str, payload: str) -> Optional[tuple[bytes, int, int]]:
    if createBarcodeDrawing is None or Image is None or ImageDraw is None or np is None:
        return None
    if rl_name == "USPS_4State":
        parts = payload.split("-", 1)
        d = createBarcodeDrawing(rl_name, value=parts[0], routing=parts[1] if len(parts) > 1 else "")
    else:
        kw: dict[str, object] = {"barHeight": 60, "quiet": True}
        if rl_name == "MSI":
            kw["checksum"] = 1
        elif rl_name in ("I2of5", "Standard39", "Extended39"):
            kw["checksum"] = 0
        d = createBarcodeDrawing(rl_name, value=payload, **kw)
    scale = 6.0
    w = max(1, int(round(d.width * scale)))
    h = max(1, int(round(d.height * scale)))
    img = Image.new("L", (w, h), 255)
    draw = ImageDraw.Draw(img)
    for item in d.contents:
        _draw_rl_node(item, draw, scale, h)
    arr = np.pad(np.asarray(img, dtype=np.uint8), pad_width=12, mode="constant", constant_values=255)
    ph, pw = arr.shape
    return arr.tobytes(), pw, ph


def query_zint_supported_ids() -> set[int]:
    zint_bin = shutil.which("zint")
    if zint_bin is None:
        return set()
    proc = subprocess.run([zint_bin, "-t"], capture_output=True, text=True)
    if proc.returncode != 0:
        return set()
    supported: set[int] = set()
    combined = (proc.stdout or "") + "\n" + (proc.stderr or "")
    for m in re.finditer(r"(?:^|\s)(\d+)\s+[A-Z0-9_]{2,}", combined):
        supported.add(int(m.group(1)))
    if not supported:
        for line in combined.splitlines():
            m = re.match(r"^\s*(\d+)\s*:", line)
            if m:
                supported.add(int(m.group(1)))
    return supported


def generate_zint_gray(
    zint_id: int, payload: str, extra_args: Optional[list[str]] = None
) -> Optional[tuple[bytes, int, int]]:
    zint_bin = shutil.which("zint")
    if zint_bin is None or Image is None or np is None:
        return None
    with tempfile.TemporaryDirectory() as td:
        out_bmp = Path(td) / "out.bmp"
        cmd = [zint_bin, "-b", str(zint_id), "-d", payload]
        if extra_args:
            cmd.extend(extra_args)
        cmd.extend(["--filetype=BMP", "-o", str(out_bmp)])
        proc = subprocess.run(cmd, capture_output=True, text=True)
        if proc.returncode != 0 or not out_bmp.exists():
            err_msg = (proc.stderr or proc.stdout or "").strip()
            if err_msg:
                print(f"    zint -b {zint_id} rc={proc.returncode}: {err_msg}", file=sys.stderr)
            return None
        pil_img = Image.open(out_bmp).convert("L")
        arr = np.asarray(pil_img, dtype=np.uint8)
        h, w = arr.shape
        return arr.tobytes(), w, h


def generate_zxing_gray(fmt_name: str, payload: str) -> Optional[tuple[bytes, int, int]]:
    if zxingcpp is None or np is None:
        return None
    zfmt = getattr(zxingcpp.BarcodeFormat, fmt_name, None)
    if zfmt is None:
        return None
    if hasattr(zxingcpp, "create_barcode") and hasattr(zxingcpp, "write_barcode_to_image"):
        bc = zxingcpp.create_barcode(payload, zfmt)
        is_2d = fmt_name in ("QRCode", "MicroQRCode", "DataMatrix", "Aztec", "PDF417")
        sc = 4 if (is_2d or fmt_name in ("DataBarStk", "DataBarStkOmni", "DataBarExpStk", "DXFilmEdge")) else 3
        img = zxingcpp.write_barcode_to_image(bc, scale=sc)
    else:
        img = zxingcpp.write_barcode(zfmt, payload, width=320, height=80)
    arr = np.asarray(img, dtype=np.uint8)
    if arr.ndim == 3:
        arr = arr[:, :, 0]
    if fmt_name in ("QRCode", "MicroQRCode", "DataMatrix", "Aztec", "PDF417"):
        arr = np.pad(arr, ((16, 16), (16, 16)), mode="constant", constant_values=255)
    h, w = arr.shape
    return arr.tobytes(), w, h


def load_pgm_gray(pgm_path: Path) -> Optional[tuple[bytes, int, int]]:
    raw = pgm_path.read_bytes()
    idx = 0
    tokens: list[str] = []
    while len(tokens) < 4 and idx < len(raw):
        while idx < len(raw) and chr(raw[idx]).isspace():
            idx += 1
        start = idx
        while idx < len(raw) and not chr(raw[idx]).isspace():
            idx += 1
        tokens.append(raw[start:idx].decode("ascii"))
    if len(tokens) != 4 or tokens[0] != "P5":
        return None
    idx += 1
    w, h = int(tokens[1]), int(tokens[2])
    return raw[idx : idx + w * h], w, h


class BarcodeRect(ctypes.Structure):
    _fields_ = [
        ("x", ctypes.c_int32),
        ("y", ctypes.c_int32),
        ("width", ctypes.c_int32),
        ("height", ctypes.c_int32),
    ]


class BarcodeResultNative(ctypes.Structure):
    _fields_ = [
        ("format", ctypes.c_int32),
        ("payload", ctypes.POINTER(ctypes.c_uint8)),
        ("payload_length", ctypes.c_size_t),
        ("text", ctypes.c_char_p),
        ("orientation_degrees", ctypes.c_int32),
        ("bounding_box", BarcodeRect),
        ("decoder_id", ctypes.c_char_p),
    ]


def bind_c_api(lib: ctypes.CDLL) -> None:
    lib.barcode_engine_create.restype = ctypes.c_void_p
    lib.barcode_engine_destroy.argtypes = [ctypes.c_void_p]
    lib.barcode_engine_decode_gray.argtypes = [
        ctypes.c_void_p,
        ctypes.POINTER(ctypes.c_uint8),
        ctypes.c_int32,
        ctypes.c_int32,
        ctypes.c_int32,
        ctypes.POINTER(ctypes.c_void_p),
    ]
    lib.barcode_engine_decode_gray.restype = ctypes.c_int32
    lib.barcode_engine_decode_image.argtypes = [
        ctypes.c_void_p,
        ctypes.POINTER(ctypes.c_uint8),
        ctypes.c_int32,
        ctypes.c_int32,
        ctypes.c_int32,
        ctypes.c_int32,
        ctypes.POINTER(ctypes.c_void_p),
    ]
    lib.barcode_engine_decode_image.restype = ctypes.c_int32
    lib.barcode_engine_get_result_count.argtypes = [ctypes.c_void_p]
    lib.barcode_engine_get_result_count.restype = ctypes.c_size_t
    lib.barcode_engine_get_result.argtypes = [
        ctypes.c_void_p,
        ctypes.c_size_t,
        ctypes.POINTER(BarcodeResultNative),
    ]
    lib.barcode_engine_get_result.restype = ctypes.c_int32
    lib.barcode_engine_free_results.argtypes = [ctypes.c_void_p]


def payload_matches(name: str, decoded: str, expected: str) -> bool:
    if decoded == expected:
        return True
    if name == "BARCODE_FORMAT_CODABAR" and len(expected) >= 2 and decoded == expected[1:-1]:
        return True
    if name in (
        "BARCODE_FORMAT_GS1_128",
        "BARCODE_FORMAT_GS1_DATABAR_EXPANDED",
        "BARCODE_FORMAT_GS1_DATABAR_EXPANDED_STACKED",
    ):
        clean = expected.replace("(", "").replace(")", "").replace("[", "").replace("]", "")
        if decoded == clean:
            return True
    if name == "BARCODE_FORMAT_CODE_39_EXTENDED" and (
        decoded == expected or (len(decoded) == len(expected) + 1 and decoded[:-1] == expected)
    ):
        return True
    if name == "BARCODE_FORMAT_CODE_32" and decoded.startswith("A" + expected) and len(decoded) == 10:
        return True
    if name == "BARCODE_FORMAT_PZN" and decoded.startswith("PZN -" + expected) and len(decoded) == 13:
        return True
    if name == "BARCODE_FORMAT_LOGMARS" and decoded == expected[:-1]:
        return True
    if name in ("BARCODE_FORMAT_HIBC_CODE39", "BARCODE_FORMAT_HIBC_CODE128") and decoded == "+" + expected:
        return True
    if name in ("BARCODE_FORMAT_DEUTSCHE_POST_IDENTCODE", "BARCODE_FORMAT_DEUTSCHE_POST_LEITCODE"):
        if decoded.startswith(expected) and len(decoded) == len(expected) + 1:
            return True
    if name == "BARCODE_FORMAT_ROYAL_MAIL_MAILMARK" and decoded.rstrip() == expected.rstrip():
        return True
    return False


def decode_buffer(
    lib: ctypes.CDLL, engine: ctypes.c_void_p, img_bytes: bytes, w: int, h: int
) -> list[tuple[int, str]]:
    buf = (ctypes.c_uint8 * len(img_bytes)).from_buffer_copy(img_bytes)
    results_ptr = ctypes.c_void_p()
    if len(img_bytes) == w * h * 3:
        rc = lib.barcode_engine_decode_image(
            engine, buf, w, h, w * 3, 1, ctypes.byref(results_ptr)
        )
    else:
        rc = lib.barcode_engine_decode_gray(engine, buf, w, h, w, ctypes.byref(results_ptr))
    if rc != 0 or not results_ptr:
        return []
    out: list[tuple[int, str]] = []
    count = lib.barcode_engine_get_result_count(results_ptr)
    for idx in range(count):
        res = BarcodeResultNative()
        if lib.barcode_engine_get_result(results_ptr, idx, ctypes.byref(res)) == 0:
            decoded = res.text.decode("utf-8", errors="replace") if res.text else ""
            out.append((int(res.format), decoded))
    lib.barcode_engine_free_results(results_ptr)
    return out


def run_negative_safety_checks(lib: ctypes.CDLL, engine: ctypes.c_void_p) -> list[str]:
    errors: list[str] = []
    blank = bytes([255] * (64 * 32))
    if decode_buffer(lib, engine, blank, 64, 32):
        errors.append("Blank white 64x32 image produced false positive")
    black = bytes([0] * (64 * 32))
    if decode_buffer(lib, engine, black, 64, 32):
        errors.append("Solid black 64x32 image produced false positive")
    tiny = bytes([128])
    if decode_buffer(lib, engine, tiny, 1, 1):
        errors.append("1x1 image produced false positive")
    if np is not None:
        rng = np.random.default_rng(42)
        noise = rng.integers(0, 256, size=(48, 128), dtype=np.uint8)
        if decode_buffer(lib, engine, noise.tobytes(), 128, 48):
            errors.append("Random noise 128x48 image produced false positive")
    return errors


def load_dart_manifests(extra_dirs: list[Path]) -> dict[str, list[tuple[str, str, bytes, int, int]]]:
    loaded: dict[str, list[tuple[str, str, bytes, int, int]]] = {}
    for d in extra_dirs:
        for mf_name in ("dart_manifest.json", "manifest.json"):
            mf = d / mf_name
            if not mf.exists():
                continue
            for item in json.loads(mf.read_text(encoding="utf-8")):
                pgm = d / item["fn"]
                if not pgm.exists():
                    continue
                g = load_pgm_gray(pgm)
                if g is None:
                    continue
                gbytes, w, h = g
                loaded.setdefault(item["name"], []).append(
                    (item["gen"], item["payload"], gbytes, w, h)
                )
    return loaded


def _render_runs_gray(runs: list[int], scale: int = 3, height: int = 40, pad_x: int = 24, pad_y: int = 12) -> tuple[bytes, int, int]:
    width = pad_x * 2 + sum(runs) * scale
    total_h = pad_y * 2 + height
    buf = bytearray([255] * (width * total_h))
    x = pad_x
    is_bar = True
    for r in runs:
        w = r * scale
        if is_bar:
            for y in range(pad_y, pad_y + height):
                row_off = y * width + x
                buf[row_off:row_off + w] = b"\x00" * w
        x += w
        is_bar = not is_bar
    return bytes(buf), width, total_h


def _render_4state_gray(states: str, pitch: int = 4, bar_w: int = 2, height: int = 30, pad_x: int = 16, pad_y: int = 8) -> tuple[bytes, int, int]:
    width = pad_x * 2 + len(states) * pitch
    total_h = pad_y * 2 + height
    buf = bytearray([255] * (width * total_h))
    t0 = pad_y + height // 3
    t1 = pad_y + (2 * height) // 3
    for idx, ch in enumerate(states):
        x = pad_x + idx * pitch
        y0 = pad_y if ch in ("F", "H", "A") else t0
        y1 = (pad_y + height) if ch in ("F", "H", "D") else t1
        for y in range(y0, y1):
            row_off = y * width + x
            buf[row_off:row_off + bar_w] = b"\x00" * bar_w
    return bytes(buf), width, total_h


def generate_spec_cases() -> dict[str, list[tuple[str, str, bytes, int, int]]]:
    """Specification-backed fixture generators for formats lacking third-party encoders."""
    cases: dict[str, list[tuple[str, str, bytes, int, int]]] = {}

    # 1. Kodak CAT No. 845 9380 4-bar Patch Code (1, 2, 3, 4, 6, T)
    patch_patterns = {
        "1": [2, 2, 2, 2, 5, 2, 5],
        "2": [5, 2, 2, 2, 2, 2, 5],
        "3": [2, 2, 5, 2, 2, 2, 5],
        "4": [2, 2, 5, 2, 5, 2, 2],
        "6": [5, 2, 5, 2, 2, 2, 2],
        "T": [5, 2, 2, 2, 5, 2, 2],
    }
    for name, pat in patch_patterns.items():
        gb, w, h = _render_runs_gray(pat, scale=2, height=32, pad_x=20, pad_y=8)
        cases.setdefault("BARCODE_FORMAT_PATCH_CODE", []).append(("spec:kodak_cat8459380", name, gb, w, h))

    # 2. Canada Post PostBar C10 / D22 / G12 (US Patent 5,602,382)
    hadt = "HADT"
    zchars = " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789"
    zbars = [
        "HHT","HHH","HHA","HHD","HAH","HAA","HAD","HDH","HDA","HDD","AHH","AHA","AHD","AAH",
        "AAA","AAD","ADH","ADA","ADD","DHH","DHA","DHD","DAH","DAA","DAD","DDH","DDA","DDD",
        "THH","THA","THD","TAH","TAA","TAD","TDH","TDA","TDD",
    ]
    achars = "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
    abars = [
        "HHD","HAH","HAA","HAD","HDH","HDA","HDD","HHA","AHA","AHD","AAH","AAA","HHH",
        "ADH","ADA","ADD","DHH","DHA","DHD","DAH","DAA","DAD","DDH","DDA","DDD","AHH",
    ]
    nbars = ["HH","HA","HD","AH","AA","AD","DH","DA","DD","TH"]
    alog = [0] * 128
    logt = [0] * 64
    v = 1
    for i in range(63):
        alog[i] = v
        logt[v] = i
        v *= 2
        if v >= 64:
            v ^= 67

    def gf_rs(syms: list[int], nc: int) -> list[int]:
        g = [1] + [0] * nc
        for i in range(1, nc + 1):
            g[i] = g[i - 1]
            for j in range(i - 1, 0, -1):
                g[j] = (alog[(logt[g[j]] + i) % 63] if g[j] else 0) ^ g[j - 1]
            g[0] = alog[(logt[g[0]] + i) % 63] if g[0] else 0
        reg = [0] * nc
        for s in syms:
            fb = s ^ reg[-1]
            for j in range(nc - 1, 0, -1):
                reg[j] = reg[j - 1] ^ (alog[(logt[fb] + logt[g[j]]) % 63] if (fb and g[j]) else 0)
            reg[0] = alog[(logt[fb] + logt[g[0]]) % 63] if (fb and g[0]) else 0
        return [reg[nc - 1 - i] for i in range(nc)]

    def enc_postbar(code: str, kind: str) -> str:
        b = "AT" + zbars[zchars.index(code[0])]
        if kind == "C10":
            for i in range(3):
                b += abars[achars.index(code[1 + 2 * i])] + nbars[int(code[2 + 2 * i])]
            nc, tail = 10, "".join(hadt[int(c)] for c in code[7:])
        elif kind == "G12":
            for c in code[1:4]:
                b += nbars[int(c)]
            for c in code[4:]:
                b += zbars[zchars.index(c)]
            nc, tail = 4, ""
        else:
            for i in range(3):
                b += abars[achars.index(code[1 + 2 * i])] + nbars[int(code[2 + 2 * i])]
            for c in code[7:]:
                b += zbars[zchars.index(c)]
            nc, tail = 4, ""
        syms = [hadt.index(b[2 + 3 * i]) * 16 + hadt.index(b[3 + 3 * i]) * 4 + hadt.index(b[4 + 3 * i]) for i in range((len(b) - 2) // 3)]
        for p in gf_rs(syms, nc):
            b += hadt[(p >> 4) & 3] + hadt[(p >> 2) & 3] + hadt[p & 3]
        return b + tail + "AT"

    for fmt_name, kind, payloads in [
        ("BARCODE_FORMAT_POSTBAR_C10", "C10", ["ZK1A0B10123"]),
        ("BARCODE_FORMAT_POSTBAR_D22", "D22", ["CH0H0H01420NOTEPAPER01"]),
        ("BARCODE_FORMAT_POSTBAR_G12", "G12", ["9826AB12 3CD"]),
    ]:
        for pl in payloads:
            gb, w, h = _render_4state_gray(enc_postbar(pl, kind))
            cases.setdefault(fmt_name, []).append(("spec:postbar_us5602382", pl, gb, w, h))

    # 3. UPU S18d 4-State ID-tag (official UPU S18d 57-bar and 75-bar vectors)
    s18_vectors = [
        ("J18CUSA8E6N062315014880T", "FDFDFFAADATFADFTDADFATFDDTDDTDDADFDFDFFDFTFTAFDFFATATTFAD"),
        ("J18DUSA8E6N000000123456T", "FTFDFFAADATFADFTDADFFFFFFFATDFDADFDAFFFFFFDAFAFTTAFDTFDADDTFADTADFFTTDATTFF"),
    ]
    for pl, bars in s18_vectors:
        gb, w, h = _render_4state_gray(bars)
        cases.setdefault("BARCODE_FORMAT_UPU_ID_TAG", []).append(("spec:upu_s18d", pl, gb, w, h))

    # 5. AIMD014 Grid Matrix Layer 1 (18x18) reference vector for "AB12cd34" (via Zint -b 142)
    gm_rows = [
        0x3F03F, 0x2F329, 0x390BD, 0x23329, 0x3903B, 0x3F03F,
        0x00FC0, 0x0C8CC, 0x108CE, 0x16952, 0x04CD0, 0x00FC0,
        0x3F03F, 0x2F3AB, 0x232A1, 0x3F1AD, 0x295A1, 0x3F03F,
    ]
    gm_scale, gm_pad = 6, 12
    gm_w = 18 * gm_scale + 2 * gm_pad
    gm_h = gm_w
    gm_buf = bytearray([255] * (gm_w * gm_h))
    for r, row_bits in enumerate(gm_rows):
        for c in range(18):
            if (row_bits >> (17 - c)) & 1:
                for dy in range(gm_scale):
                    ry = (gm_pad + r * gm_scale + dy) * gm_w
                    for dx in range(gm_scale):
                        gm_buf[ry + gm_pad + c * gm_scale + dx] = 0
    cases.setdefault("BARCODE_FORMAT_GRID_MATRIX", []).append(
        ("spec:aimd014_zint142", "AB12cd34", bytes(gm_buf), gm_w, gm_h)
    )

    # 6. ISO/IEC 18004:2000 Annex M QR Code Model 1 V1 (21x21) spec vectors (mask 0x2825)
    for spec_name, payload, m1_rows in [
        (
            "spec:iso18004_2000_m1_v1_num",
            "123456789012",
            [
                0x1FD67F, 0x104F41, 0x17545D, 0x17495D, 0x174C5D, 0x105741, 0x1FD57F,
                0x000900, 0x0A4D25, 0x198721, 0x12C7DF, 0x1A8C92, 0x12E625, 0x001225,
                0x1FCDD5, 0x10499E, 0x174225, 0x1752A4, 0x174D5D, 0x105966, 0x1FC251,
            ],
        ),
        (
            "spec:iso18004_2000_m1_v1_byte",
            "Hello M1!",
            [
                0x1FCB7F, 0x105B41, 0x17465D, 0x175B5D, 0x17405D, 0x105341, 0x1FD57F,
                0x000100, 0x0153AA, 0x191124, 0x004A44, 0x1EA716, 0x136E6E, 0x001ACB,
                0x1FCC5F, 0x104A90, 0x175561, 0x174C9A, 0x17416E, 0x1041BD, 0x1FC3FA,
            ],
        ),
    ]:
        m1_scale, m1_pad = 6, 24
        m1_w = 21 * m1_scale + 2 * m1_pad
        m1_buf = bytearray([255] * (m1_w * m1_w))
        for r, row_bits in enumerate(m1_rows):
            for c in range(21):
                if (row_bits >> (20 - c)) & 1:
                    for dy in range(m1_scale):
                        ry = (m1_pad + r * m1_scale + dy) * m1_w
                        for dx in range(m1_scale):
                            m1_buf[ry + m1_pad + c * m1_scale + dx] = 0
        cases.setdefault("BARCODE_FORMAT_QR_CODE_MODEL_1", []).append(
            (spec_name, payload, bytes(m1_buf), m1_w, m1_w)
        )

    # 7. AIMD/TSC15032-43 Ultracode (20x13 color modules, RGB888) spec vector for "HELLO_ULTRACODE"
    # Generated via Zint -b 144 (BSD-3-Clause); requires real RGB888 color input.
    ultra_rows = [
        "KKKKKKKKKKKKKKKKKKKK",
        "KWYKWGYCCYYMMMMMCMCK",
        "KKGKWMMGMGGCCCCCGCGK",
        "KWCKWGCMYMYMYYGYYYYK",
        "KKYKWYYGCYGYCMCGMMGK",
        "KWMKWCGCMMYCMCMYYCYK",
        "KKWKWKWKWKWKWKWKWKWK",
        "KWGKWCGYMCCCMMMMCCCK",
        "KKMKWMMGYYMGCYCCGGMK",
        "KWYKWGYMGCCYYCYYYYYK",
        "KKMKWMMCYMGGCMCGGGCK",
        "KWCKWCCGCGMYMGMCCMYK",
        "KKKKKKKKKKKKKKKKKKKK",
    ]
    ultra_rgb = {
        "C": (0, 255, 255),
        "M": (255, 0, 255),
        "Y": (255, 255, 0),
        "G": (0, 255, 0),
        "K": (0, 0, 0),
        "W": (255, 255, 255),
    }
    u_scale, u_pad = 6, 12
    u_w = 20 * u_scale + 2 * u_pad
    u_h = 13 * u_scale + 2 * u_pad
    u_buf = bytearray([255] * (u_w * u_h * 3))
    for r, row_str in enumerate(ultra_rows):
        for c, ch in enumerate(row_str):
            rr, gg, bb = ultra_rgb[ch]
            for dy in range(u_scale):
                base = ((u_pad + r * u_scale + dy) * u_w + u_pad + c * u_scale) * 3
                for dx in range(u_scale):
                    off = base + dx * 3
                    u_buf[off] = rr
                    u_buf[off + 1] = gg
                    u_buf[off + 2] = bb
    cases.setdefault("BARCODE_FORMAT_ULTRACODE", []).append(
        ("spec:aimd_ultracode_zint144", "HELLO_ULTRACODE", bytes(u_buf), u_w, u_h)
    )

    # 8. ISO/IEC 23634:2022 JAB Code 4-color V1 (21x21 color modules, RGB888) for "HELLO 4 COLOR"
    # Generated via Fraunhofer SIT libjabcode (MIT); requires real RGB888 color input.
    jab_rows = [
        "MYKCCCYMYYKMYKMKMMKKC",
        "KKKKYCCMMKCCMMKKKKMCM",
        "CKCCCKMMKMCCCMMKYYYMY",
        "MKCKCKYMKKCKKYCKYKYKC",
        "KKKCCKMKMKCMMYYCCYYKY",
        "YMKKKKKKCKYMCKKYCKKKM",
        "YMYKYKMMMYCKKKYKYCYYK",
        "MCCMYYYMMYMYCYKMCMYMY",
        "KMKMYMCKKMMYYKMKKCMKK",
        "KYMYYYYMCMCCCMCYCKKKM",
        "MMCYMCKCCKYKKKYKYYYYM",
        "KMYYKCKCKYCMYMCKCMMMY",
        "YKMCCKMKMKKCMMKCKKMYK",
        "YCMMKYCKMYKYKKYKMKKCY",
        "YMMMYMKMKKKYKCKMCYCMM",
        "KCMCCCKKMYCYMCMYKYYYM",
        "MYKKKCYCCYCCYKCKCKKYK",
        "KCKCKCYKCYCKMCCYKYKYK",
        "KCKKYMMCYKMCCCMYKKYKY",
        "CCCCMKCKCCCCMMKYYYCMY",
        "YKYMYCMYMYYCYCYYMMMKM",
    ]
    j_scale, j_pad = 6, 12
    j_w = 21 * j_scale + 2 * j_pad
    j_buf = bytearray([255] * (j_w * j_w * 3))
    for r, row_str in enumerate(jab_rows):
        for c, ch in enumerate(row_str):
            rr, gg, bb = ultra_rgb[ch]
            for dy in range(j_scale):
                base = ((j_pad + r * j_scale + dy) * j_w + j_pad + c * j_scale) * 3
                for dx in range(j_scale):
                    off = base + dx * 3
                    j_buf[off] = rr
                    j_buf[off + 1] = gg
                    j_buf[off + 2] = bb
    cases.setdefault("BARCODE_FORMAT_JAB_CODE", []).append(
        ("spec:iso23634_jabcode_4c", "HELLO 4 COLOR", bytes(j_buf), j_w, j_w)
    )

    return cases


def load_shared_manifest(manifest_path: Path) -> dict[str, tuple[str, str, bytes, int, int]]:
    loaded: dict[str, tuple[str, str, bytes, int, int]] = {}
    if not manifest_path.exists():
        return loaded
    for item in json.loads(manifest_path.read_text(encoding="utf-8")):
        if item.get("status", "TESTABLE") != "TESTABLE":
            continue
        raw = base64.b64decode(item["gray_b64"])
        expected_hash = item.get("sha256")
        if expected_hash:
            actual_hash = hashlib.sha256(raw).hexdigest()
            if actual_hash != expected_hash:
                raise ValueError(
                    f"Shared fixture SHA-256 mismatch for {item['name']}: expected {expected_hash}, got {actual_hash}"
                )
        loaded[item["name"]] = (
            item["generator"],
            item["expected"],
            raw,
            int(item["width"]),
            int(item["height"]),
        )
    return loaded


def load_bwip_cases() -> dict[str, list[tuple[str, str, bytes, int, int]]]:
    loaded: dict[str, list[tuple[str, str, bytes, int, int]]] = {}
    node = shutil.which("node")
    script = ROOT / "tools" / "barcode_generator" / "bwip_gen" / "generate.mjs"
    pkg = ROOT / "tools" / "barcode_generator" / "bwip_gen" / "node_modules" / "bwip-js"
    if not node or Image is None or not script.exists() or not pkg.exists():
        return loaded
    with tempfile.TemporaryDirectory(prefix="u1d_bwip_") as td:
        td_path = Path(td)
        proc = subprocess.run([node, str(script), str(td_path)], capture_output=True, text=True)
        mf = td_path / "bwip_manifest.json"
        if proc.returncode != 0 or not mf.exists():
            return loaded
        for item in json.loads(mf.read_text(encoding="utf-8")):
            p = td_path / item["file"]
            if not p.exists():
                continue
            im = Image.open(p).convert("L")
            loaded.setdefault(item["format"], []).append(
                (item["generator"], item["expected"], im.tobytes(), im.width, im.height)
            )
    return loaded


def run_validation(
    lib_path: Optional[Path],
    extra_dirs: Optional[list[Path]] = None,
    export_flutter: bool = True,
) -> int:
    formats = parse_c_api_formats(TYPES_H)
    lib = None
    engine = None
    if lib_path:
        lib = ctypes.CDLL(str(lib_path))
        bind_c_api(lib)
        engine = lib.barcode_engine_create()

    zint_supported = query_zint_supported_ids()
    shared_cases = load_shared_manifest(FLUTTER_FIXTURES)
    dart_cases = load_dart_manifests(extra_dirs or [])
    bwip_cases = load_bwip_cases()
    spec_cases = generate_spec_cases()
    results: list[FormatResult] = []
    flutter_candidates: dict[str, tuple[int, str, bytes, int, int, str]] = {}

    for name, cid in formats:
        # Collect all available independent generators for this format
        # Each case: (gen_family, gen_label, payload, lazy_fn)
        cases: list[tuple[str, str, str, object]] = []

        if name in ZXING_GENERATORS and zxingcpp is not None and np is not None:
            zfmt_name, payloads = ZXING_GENERATORS[name]
            for p in payloads:
                cases.append(
                    ("zxing-cpp", f"zxing-cpp:{zfmt_name}", p, lambda zn=zfmt_name, pl=p: generate_zxing_gray(zn, pl))
                )

        if name in REPORTLAB_GENERATORS and createBarcodeDrawing is not None:
            rl_name, payloads = REPORTLAB_GENERATORS[name]
            for p in payloads:
                cases.append(
                    ("reportlab", f"reportlab:{rl_name}", p, lambda rn=rl_name, pl=p: generate_reportlab_gray(rn, pl))
                )

        if name in ZINT_GENERATORS and zint_supported:
            zid, payloads = ZINT_GENERATORS[name]
            if zid in zint_supported:
                for p_idx, p in enumerate(payloads):
                    extra = ZINT_CASE_ARGS.get((name, p_idx))
                    z_input = ZINT_INPUT_OVERRIDES.get((name, p_idx), p)
                    cases.append(
                        (
                            "zint",
                            f"zint:{zid}",
                            p,
                            lambda zi=zid, zi_in=z_input, ex=extra: generate_zint_gray(zi, zi_in, ex),
                        )
                    )

        for gen_label, p, gbytes, w, h in dart_cases.get(name, []):
            fam = gen_label.split(":", 1)[0]
            cases.append((fam, gen_label, p, lambda gb=gbytes, ww=w, hh=h: (gb, ww, hh)))

        for gen_label, p, gbytes, w, h in bwip_cases.get(name, []):
            cases.append(("bwip-js", gen_label, p, lambda gb=gbytes, ww=w, hh=h: (gb, ww, hh)))

        for gen_label, p, gbytes, w, h in spec_cases.get(name, []):
            cases.append(("spec", gen_label, p, lambda gb=gbytes, ww=w, hh=h: (gb, ww, hh)))

        if name in shared_cases:
            s_lbl, s_exp, s_gb, s_w, s_h = shared_cases[name]
            s_fam = s_lbl.split(":", 1)[0]
            already = any(lbl == s_lbl and pl == s_exp for _, lbl, pl, _ in cases)
            if not already:
                cases.append((s_fam, s_lbl, s_exp, lambda gb=s_gb, ww=s_w, hh=s_h: (gb, ww, hh)))

        if not cases:
            if name in REFERENCE_UNAVAILABLE_FORMATS:
                status = "REFERENCE_UNAVAILABLE"
                notes = REFERENCE_UNAVAILABLE_FORMATS[name]
            else:
                status = "GENERATOR_UNAVAILABLE"
                notes = "No independent generator available in current environment"
            results.append(
                FormatResult(
                    name=name,
                    c_api_id=cid,
                    decoder_exists=(status != "REFERENCE_UNAVAILABLE"),
                    generator_available=False,
                    generator_name="none",
                    image_tests=0,
                    passed=0,
                    failed=0,
                    avg_decode_ms=0.0,
                    final_status=status,
                    notes=notes,
                )
            )
            continue

        used_labels = sorted({lbl for _, lbl, _, _ in cases})
        used_families = len({fam for fam, _, _, _ in cases})
        gen_summary = ", ".join(used_labels)

        if lib is None:
            results.append(
                FormatResult(
                    name=name,
                    c_api_id=cid,
                    decoder_exists=True,
                    generator_available=True,
                    generator_name=gen_summary,
                    image_tests=0,
                    passed=0,
                    failed=0,
                    avg_decode_ms=0.0,
                    final_status="IMPLEMENTED_NOT_VERIFIED",
                    notes="Native shared library not found in build/",
                    independent_generators=used_families,
                )
            )
            continue

        passed = 0
        failed = 0
        rot180_ok = 0
        oracle_ok = 0
        t0 = time.perf_counter()

        for fam, gen_label, p, gen_fn in cases:
            gen = gen_fn()  # type: ignore[operator]
            if gen is None:
                failed += 1
                print(f"  FAIL {name} [{gen_label}] payload='{p}' -> generator failed")
                continue
            gray_bytes, w, h = gen
            decoded_list = decode_buffer(lib, engine, gray_bytes, w, h)
            matched = any(f == cid and payload_matches(name, txt, p) for f, txt in decoded_list)

            # Differential oracle check with ZXing-C++ reader (informational only)
            if zxingcpp is not None and np is not None and len(gray_bytes) == w * h:
                arr = np.frombuffer(gray_bytes, dtype=np.uint8).reshape((h, w))
                zx_reads = zxingcpp.read_barcodes(arr)
                if any(payload_matches(name, r.text, p) for r in zx_reads):
                    oracle_ok += 1

            if matched:
                passed += 1
                is_rgb = len(gray_bytes) == w * h * 3
                if not is_rgb and name not in flutter_candidates:
                    flutter_candidates[name] = (cid, p, gray_bytes, w, h, gen_label)
                if np is not None:
                    if is_rgb:
                        arr = np.frombuffer(gray_bytes, dtype=np.uint8).reshape((h, w, 3))
                        rot = np.ascontiguousarray(np.rot90(arr, 2))
                    else:
                        arr = np.frombuffer(gray_bytes, dtype=np.uint8).reshape((h, w))
                        rot = np.ascontiguousarray(np.rot90(arr, 2))
                    rot_list = decode_buffer(lib, engine, rot.tobytes(), rot.shape[1], rot.shape[0])
                    if any(f == cid and payload_matches(name, txt, p) for f, txt in rot_list):
                        rot180_ok += 1
            else:
                failed += 1
                got_desc = ", ".join(f"{f}:'{txt}'" for f, txt in decoded_list)
                print(f"  FAIL {name} [{gen_label}] payload='{p}' (w={w},h={h}) -> got=[{got_desc}]")

        elapsed_ms = (time.perf_counter() - t0) * 1000.0 / max(1, len(cases))
        if failed > 0 and passed > 0:
            status = "PARTIAL"
        elif failed > 0:
            status = "FAILED"
        elif used_families >= 2:
            status = "VERIFIED_MULTI_GEN"
        elif passed > 1:
            status = "VERIFIED_MULTIPLE"
        else:
            status = "VERIFIED"

        results.append(
            FormatResult(
                name=name,
                c_api_id=cid,
                decoder_exists=True,
                generator_available=True,
                generator_name=gen_summary,
                image_tests=len(cases),
                passed=passed,
                failed=failed,
                avg_decode_ms=round(elapsed_ms, 3),
                final_status=status,
                notes=f"gens={used_families}, rot180={rot180_ok}/{len(cases)}, zxing_oracle={oracle_ok}/{len(cases)}",
                independent_generators=used_families,
                rot180_passed=rot180_ok,
                oracle_agreements=oracle_ok,
            )
        )

    neg_errors: list[str] = []
    if lib is not None and engine:
        neg_errors = run_negative_safety_checks(lib, engine)
        lib.barcode_engine_destroy(engine)
        for err in neg_errors:
            print(f"  NEGATIVE CHECK FAIL: {err}")

    if export_flutter and flutter_candidates:
        fixtures = []
        for name, _cid in formats:
            cand = flutter_candidates.get(name)
            if cand is None:
                continue
            cid, exp, gbytes, w, h, gen_label = cand
            fixtures.append({
                "name": name,
                "c_api_id": cid,
                "expected": exp,
                "generator": gen_label,
                "width": w,
                "height": h,
                "gray_b64": base64.b64encode(gbytes).decode("ascii"),
            })
        FLUTTER_FIXTURES.parent.mkdir(parents=True, exist_ok=True)
        FLUTTER_FIXTURES.write_text(json.dumps(fixtures), encoding="utf-8")

    RESULTS_JSON.parent.mkdir(parents=True, exist_ok=True)
    RESULTS_JSON.write_text(json.dumps([asdict(r) for r in results], indent=2), encoding="utf-8")

    passed_fmts = sum(1 for r in results if r.failed == 0 and r.passed > 0)
    multi_gen_fmts = sum(1 for r in results if r.failed == 0 and r.independent_generators >= 2)
    failed_fmts = sum(1 for r in results if r.failed > 0)
    unavail_fmts = sum(1 for r in results if not r.generator_available)

    lines = [
        "# Complete Decoder Validation Report",
        "",
        f"- **Registered C API formats**: {len(results)}",
        f"- **Passing formats**: {passed_fmts} ({multi_gen_fmts} with >=2 independent generators)",
        f"- **Failing formats**: {failed_fmts}",
        f"- **Generator / Reference unavailable**: {unavail_fmts}",
        f"- **Negative buffer/noise checks**: {'PASS (0 false positives)' if not neg_errors else 'FAIL'}",
        f"- **Native library**: `{lib_path}`" if lib_path else "- **Native library**: Not built in `build/`",
        "",
        "| Barcode format | C API ID | Generators | Tests | Passed | Failed | Final status | Notes |",
        "|---|---|---|---:|---:|---:|---|---|",
    ]
    for r in results:
        lines.append(
            f"| `{r.name}` | {r.c_api_id} | "
            f"{r.generator_name if r.generator_available else 'None'} | {r.image_tests} | {r.passed} | {r.failed} | {r.final_status} | {r.notes} |"
        )
    REPORT_MD.write_text("\n".join(lines) + "\n", encoding="utf-8")
    for r in results:
        if r.failed > 0 or r.passed > 0:
            print(f"[{r.final_status}] {r.name}: passed={r.passed}/{r.image_tests} ({r.notes})")
    print(
        f"Validated {len(results)} formats: passing={passed_fmts} (multi_gen={multi_gen_fmts}), "
        f"failing={failed_fmts}, unavailable={unavail_fmts}, neg_errors={len(neg_errors)} -> {RESULTS_JSON}"
    )
    if len(results) != len(formats) or unavail_fmts > 0 or failed_fmts > 0 or neg_errors:
        return 1
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(description="Run automated 1D barcode decoder validation.")
    parser.add_argument("--all", action="store_true", help="Validate all registered C API formats")
    parser.add_argument("--lib", type=Path, default=None, help="Path to compiled shared library")
    parser.add_argument(
        "--extra-dir",
        type=Path,
        action="append",
        default=[],
        help="Optional directory with dart_manifest.json or manifest.json + PGM fixtures",
    )
    parser.add_argument(
        "--export-flutter",
        action="store_true",
        help="Overwrite tools/flutter_barcode_test_app/assets/validation_fixtures.json from live results",
    )
    args = parser.parse_args()
    return run_validation(
        find_shared_library(args.lib),
        extra_dirs=args.extra_dir,
        export_flutter=args.export_flutter,
    )


if __name__ == "__main__":
    sys.exit(main())
