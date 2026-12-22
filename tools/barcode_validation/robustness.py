#!/usr/bin/env python3
"""Deterministic real-world robustness, differential, cross-format, and benchmark suite."""

from __future__ import annotations

import argparse
import base64
import ctypes
import hashlib
import io
import json
import math
import statistics
import subprocess
import sys
import tempfile
import time
from dataclasses import asdict, dataclass, field
from pathlib import Path
from typing import Callable, Optional

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

try:
    import zxingcpp  # type: ignore
except Exception:
    zxingcpp = None  # type: ignore

ROOT = Path(__file__).resolve().parents[2]
SHARED_MANIFEST = ROOT / "tools" / "flutter_barcode_test_app" / "assets" / "validation_fixtures.json"
DEFAULT_JSON_OUT = ROOT / "tools" / "barcode_validation" / "results" / "robustness_results.json"
DEFAULT_MD_OUT = ROOT / "docs" / "ROBUSTNESS_RESULTS.md"

sys.path.insert(0, str(Path(__file__).resolve().parent))
from run_validation import (  # noqa: E402
    BarcodeResultNative,
    bind_c_api,
    decode_buffer,
    find_shared_library,
    payload_matches,
)

# Per-symbology structural geometry class so transformations respect real-world semantics.
SYMBOLOGY_CLASSES: dict[str, str] = {
    "BARCODE_FORMAT_AUSTRALIA_POST_STANDARD": "postal_4state",
    "BARCODE_FORMAT_AUSTRALIA_POST_REPLY_PAID": "postal_4state",
    "BARCODE_FORMAT_AUSTRALIA_POST_ROUTING": "postal_4state",
    "BARCODE_FORMAT_AUSTRALIA_POST_REDIRECTION": "postal_4state",
    "BARCODE_FORMAT_DUTCH_POST_KIX": "postal_4state",
    "BARCODE_FORMAT_JAPAN_POST": "postal_4state",
    "BARCODE_FORMAT_ROYAL_MAIL_RM4SCC": "postal_4state",
    "BARCODE_FORMAT_ROYAL_MAIL_MAILMARK": "postal_4state",
    "BARCODE_FORMAT_USPS_INTELLIGENT_MAIL": "postal_4state",
    "BARCODE_FORMAT_POSTBAR_C10": "postal_4state",
    "BARCODE_FORMAT_POSTBAR_D22": "postal_4state",
    "BARCODE_FORMAT_POSTBAR_G12": "postal_4state",
    "BARCODE_FORMAT_SINGAPORE_POST": "postal_4state",
    "BARCODE_FORMAT_UPU_ID_TAG": "postal_4state",
    "BARCODE_FORMAT_DAFT": "postal_4state",
    "BARCODE_FORMAT_POSTNET": "postal_2state",
    "BARCODE_FORMAT_USPS_PLANET": "postal_2state",
    "BARCODE_FORMAT_BRAZILIAN_CEPNET": "postal_2state",
    "BARCODE_FORMAT_PHARMACODE_TWO_TRACK": "postal_2state",
    "BARCODE_FORMAT_CODABLOCK_F": "stacked",
    "BARCODE_FORMAT_CODE_16K": "stacked",
    "BARCODE_FORMAT_CODE_49": "stacked",
    "BARCODE_FORMAT_GS1_DATABAR_STACKED": "stacked",
    "BARCODE_FORMAT_GS1_DATABAR_STACKED_OMNI": "stacked",
    "BARCODE_FORMAT_GS1_DATABAR_EXPANDED_STACKED": "stacked",
}


def get_symbology_class(name: str) -> str:
    return SYMBOLOGY_CLASSES.get(name, "linear_1d")


def arr_to_pil(arr: np.ndarray) -> Image.Image:
    return Image.fromarray(np.clip(arr, 0, 255).astype(np.uint8), mode="L")


def pil_to_arr(img: Image.Image) -> np.ndarray:
    return np.asarray(img.convert("L"), dtype=np.uint8)


def pad_white(arr: np.ndarray, pad: int) -> np.ndarray:
    if pad <= 0:
        return arr
    return np.pad(arr, ((pad, pad), (pad, pad)), mode="constant", constant_values=255)


def ensure_quiet_pad(arr: np.ndarray, min_pad: int = 16) -> np.ndarray:
    """Ensure sufficient white border so rotations/warps do not clip barcode modules."""
    h, w = arr.shape
    top = 0
    while top < h and np.min(arr[top, :]) >= 240:
        top += 1
    bot = 0
    while bot < h and np.min(arr[h - 1 - bot, :]) >= 240:
        bot += 1
    left = 0
    while left < w and np.min(arr[:, left]) >= 240:
        left += 1
    right = 0
    while right < w and np.min(arr[:, w - 1 - right]) >= 240:
        right += 1
    pt = max(0, min_pad - top)
    pb = max(0, min_pad - bot)
    pl = max(0, min_pad - left)
    pr = max(0, min_pad - right)
    if pt or pb or pl or pr:
        return np.pad(arr, ((pt, pb), (pl, pr)), mode="constant", constant_values=255)
    return arr


def tx_scale(arr: np.ndarray, factor: float, resample: Image.Resampling) -> np.ndarray:
    h, w = arr.shape
    nw = max(4, int(round(w * factor)))
    nh = max(4, int(round(h * factor)))
    return pil_to_arr(arr_to_pil(arr).resize((nw, nh), resample=resample))


def tx_down_up(arr: np.ndarray, factor: float) -> np.ndarray:
    h, w = arr.shape
    dw = max(4, int(round(w * factor)))
    dh = max(4, int(round(h * factor)))
    small = arr_to_pil(arr).resize((dw, dh), resample=Image.Resampling.BILINEAR)
    return pil_to_arr(small.resize((w, h), resample=Image.Resampling.BICUBIC))


def tx_rotate_90s(arr: np.ndarray, deg: int) -> np.ndarray:
    k = (deg // 90) % 4
    return np.ascontiguousarray(np.rot90(arr, k=k))


def tx_rotate_angle(arr: np.ndarray, angle_deg: float) -> np.ndarray:
    padded = ensure_quiet_pad(arr, 20)
    rot = arr_to_pil(padded).rotate(
        angle_deg, resample=Image.Resampling.BICUBIC, expand=True, fillcolor=255
    )
    return pil_to_arr(rot)


def _solve_perspective_coeffs(
    src_pts: list[tuple[float, float]], dst_pts: list[tuple[float, float]]
) -> tuple[float, ...]:
    matrix = []
    for (x, y), (X, Y) in zip(dst_pts, src_pts):
        matrix.append([x, y, 1, 0, 0, 0, -X * x, -X * y])
        matrix.append([0, 0, 0, x, y, 1, -Y * x, -Y * y])
    a = np.asarray(matrix, dtype=np.float64)
    b = np.asarray([c for pt in src_pts for c in pt], dtype=np.float64)
    res = np.linalg.solve(a, b)
    return tuple(float(v) for v in res)


def tx_perspective(arr: np.ndarray, strength: float, horizontal_tilt: bool = True) -> np.ndarray:
    padded = ensure_quiet_pad(arr, 20)
    h, w = padded.shape
    dx = w * strength
    dy = h * strength
    src = [(0.0, 0.0), (float(w), 0.0), (float(w), float(h)), (0.0, float(h))]
    if horizontal_tilt:
        dst = [(dx, dy * 0.5), (w - dx, 0.0), (w - dx * 0.4, float(h)), (dx * 0.4, h - dy * 0.5)]
    else:
        dst = [(0.0, dy), (w - dx * 0.5, 0.0), (float(w), h - dy), (dx * 0.5, float(h))]
    coeffs = _solve_perspective_coeffs(src, dst)
    out = arr_to_pil(padded).transform(
        (w, h), Image.Transform.PERSPECTIVE, coeffs, resample=Image.Resampling.BICUBIC, fillcolor=255
    )
    return pil_to_arr(out)


def tx_shear(arr: np.ndarray, shear_x: float = 0.0, shear_y: float = 0.0) -> np.ndarray:
    padded = ensure_quiet_pad(arr, 24)
    h, w = padded.shape
    nw = int(math.ceil(w + abs(shear_x) * h)) + 8
    nh = int(math.ceil(h + abs(shear_y) * w)) + 8
    tx = -min(0.0, shear_x * h) - 4.0
    ty = -min(0.0, shear_y * w) - 4.0
    out = arr_to_pil(padded).transform(
        (nw, nh),
        Image.Transform.AFFINE,
        (1.0, -shear_x, tx, -shear_y, 1.0, ty),
        resample=Image.Resampling.BICUBIC,
        fillcolor=255,
    )
    return pil_to_arr(out)


def tx_curved_warp(arr: np.ndarray, amp_frac: float) -> np.ndarray:
    padded = ensure_quiet_pad(arr, 18)
    h, w = padded.shape
    amp = max(1.0, h * amp_frac)
    nh = int(math.ceil(h + 2 * amp))
    out = np.full((nh, w), 255, dtype=np.uint8)
    xs = np.arange(w, dtype=np.float64)
    offsets = amp * np.sin(np.pi * xs / max(1, w - 1))
    for y in range(nh):
        sy = np.rint(y - amp - offsets * 0.35 + amp * 0.5).astype(np.int32)
        valid = (sy >= 0) & (sy < h)
        out[y, valid] = padded[sy[valid], np.where(valid)[0]]
    return out


def tx_gaussian_blur(arr: np.ndarray, radius: float) -> np.ndarray:
    return pil_to_arr(arr_to_pil(arr).filter(ImageFilter.GaussianBlur(radius=radius)))


def tx_motion_blur(arr: np.ndarray, length: int, angle_deg: float = 0.0) -> np.ndarray:
    if length <= 1:
        return arr
    f = arr.astype(np.float32)
    h, w = f.shape
    acc = np.zeros_like(f)
    rad = math.radians(angle_deg)
    dx = math.cos(rad)
    dy = math.sin(rad)
    half = (length - 1) / 2.0
    for i in range(length):
        ox = int(round((i - half) * dx))
        oy = int(round((i - half) * dy))
        ys = np.clip(np.arange(h) + oy, 0, h - 1)
        xs = np.clip(np.arange(w) + ox, 0, w - 1)
        acc += f[np.ix_(ys, xs)]
    return np.clip(acc / float(length), 0, 255).astype(np.uint8)


def tx_defocus_blur(arr: np.ndarray, radius: int) -> np.ndarray:
    """Box/disk average defocus approximation with pure numpy."""
    if radius <= 0:
        return arr
    k = 2 * radius + 1
    f = np.pad(arr.astype(np.float32), radius, mode="edge")
    # Separable uniform box pass approximated to disk feel
    csum_x = np.cumsum(f, axis=1, dtype=np.float32)
    bx = (csum_x[:, k - 1 :] - np.pad(csum_x[:, :-k], ((0, 0), (1, 0)))) / float(k)
    # Simpler exact shifted sum for small radii
    h, w = arr.shape
    acc = np.zeros((h, w), dtype=np.float32)
    cnt = 0
    for dy in range(-radius, radius + 1):
        for dx in range(-radius, radius + 1):
            if dx * dx + dy * dy <= radius * radius + 1:
                acc += f[radius + dy : radius + dy + h, radius + dx : radius + dx + w]
                cnt += 1
    return np.clip(acc / max(1, cnt), 0, 255).astype(np.uint8)


def tx_contrast(arr: np.ndarray, factor: float, brightness_shift: float = 0.0) -> np.ndarray:
    f = arr.astype(np.float32)
    mid = 128.0
    out = (f - mid) * factor + mid + brightness_shift
    return np.clip(out, 0, 255).astype(np.uint8)


def tx_uneven_lighting(arr: np.ndarray, min_gain: float = 0.35, max_gain: float = 1.05) -> np.ndarray:
    h, w = arr.shape
    gx = np.linspace(min_gain, max_gain, w, dtype=np.float32)[None, :]
    gy = np.linspace(0.92, 1.05, h, dtype=np.float32)[:, None]
    out = arr.astype(np.float32) * (gx * gy)
    return np.clip(out, 0, 255).astype(np.uint8)


def tx_shadow(arr: np.ndarray, dark_gain: float = 0.28) -> np.ndarray:
    h, w = arr.shape
    ramp = 1.0 - (1.0 - dark_gain) * (1.0 / (1.0 + np.exp(-np.linspace(-6.0, 6.0, w, dtype=np.float32))))
    return np.clip(arr.astype(np.float32) * ramp[None, :], 0, 255).astype(np.uint8)


def tx_spotlight(arr: np.ndarray, boost: float = 95.0) -> np.ndarray:
    h, w = arr.shape
    yy, xx = np.mgrid[0:h, 0:w]
    cx, cy = w * 0.55, h * 0.45
    sx, sy = max(8.0, w * 0.22), max(6.0, h * 0.35)
    spot = boost * np.exp(-(((xx - cx) ** 2) / (2 * sx * sx) + ((yy - cy) ** 2) / (2 * sy * sy)))
    return np.clip(arr.astype(np.float32) + spot, 0, 255).astype(np.uint8)


def tx_invert(arr: np.ndarray) -> np.ndarray:
    return (255 - arr).astype(np.uint8)


def tx_gaussian_noise(arr: np.ndarray, sigma: float, rng: np.random.Generator) -> np.ndarray:
    noise = rng.normal(0.0, sigma, size=arr.shape)
    return np.clip(arr.astype(np.float32) + noise, 0, 255).astype(np.uint8)


def tx_salt_pepper(arr: np.ndarray, prob: float, rng: np.random.Generator) -> np.ndarray:
    out = arr.copy()
    u = rng.random(arr.shape)
    out[u < (prob * 0.5)] = 0
    out[(u >= prob * 0.5) & (u < prob)] = 255
    return out


def tx_jpeg(arr: np.ndarray, quality: int) -> np.ndarray:
    buf = io.BytesIO()
    arr_to_pil(arr).save(buf, format="JPEG", quality=quality)
    buf.seek(0)
    return pil_to_arr(Image.open(buf))


def tx_quiet_zone_trim(arr: np.ndarray, keep_margin: int) -> np.ndarray:
    """Trim whitespace around dark ink down to keep_margin px on left/right."""
    dark_cols = np.where(np.min(arr, axis=0) < 200)[0]
    if dark_cols.size == 0:
        return arr
    x0 = max(0, int(dark_cols[0]) - keep_margin)
    x1 = min(arr.shape[1], int(dark_cols[-1]) + 1 + keep_margin)
    return np.ascontiguousarray(arr[:, x0:x1])


def tx_scratch_occlusion(arr: np.ndarray, count: int, thickness: int, rng: np.random.Generator) -> np.ndarray:
    img = arr_to_pil(arr)
    draw = ImageDraw.Draw(img)
    h, w = arr.shape
    for _ in range(count):
        y0 = int(rng.integers(0, max(1, h)))
        y1 = int(np.clip(y0 + rng.integers(-max(2, h // 4), max(3, h // 4)), 0, h - 1))
        x0 = int(rng.integers(max(4, w // 6), max(8, 5 * w // 6)))
        x1 = int(np.clip(x0 + rng.integers(-max(4, w // 12), max(5, w // 12)), 0, w - 1))
        draw.line([(x0, y0), (x1, y1)], fill=255, width=thickness)
    return pil_to_arr(img)


def tx_nearby_border_text(arr: np.ndarray) -> np.ndarray:
    padded = pad_white(ensure_quiet_pad(arr, 14), 8)
    img = arr_to_pil(padded)
    draw = ImageDraw.Draw(img)
    h, w = padded.shape
    draw.rectangle([2, 2, w - 3, h - 3], outline=0, width=2)
    return pil_to_arr(img)


def tx_photographic_label(arr: np.ndarray, rng: np.random.Generator) -> np.ndarray:
    """Realistic synthetic label: slight paper grain + 1.5deg skew + uneven light + mild blur + JPEG q65."""
    out = tx_rotate_angle(arr, 1.5)
    h, w = out.shape
    grain = rng.normal(0.0, 5.0, size=(h, w)).astype(np.float32)
    # Soft off-white paper tint
    out_f = np.clip(out.astype(np.float32) * 0.94 + grain, 0, 250).astype(np.uint8)
    out_u = tx_uneven_lighting(out_f, 0.55, 1.0)
    out_b = tx_gaussian_blur(out_u, 0.65)
    return tx_jpeg(out_b, 65)


@dataclass
class RobustCase:
    case_id: str
    format_name: str
    c_api_id: int
    expected: str
    fixture_generator: str
    tier: str
    category: str
    transform: str
    params: dict[str, object]
    seed: int
    expect_valid: bool
    symbology_class: str
    gray: np.ndarray


def build_cases_for_fixture(
    fix: dict[str, object], suite: str, base_seed: int = 20261216
) -> list[RobustCase]:
    name = str(fix["name"])
    cid = int(fix["c_api_id"])
    expected = str(fix["expected"])
    gen = str(fix.get("generator", "unknown"))
    sclass = get_symbology_class(name)
    w = int(fix["width"])
    h = int(fix["height"])
    base_bytes = base64.b64decode(str(fix["gray_b64"]))
    base_arr = np.frombuffer(base_bytes, dtype=np.uint8).reshape((h, w)).copy()
    seed0 = base_seed + cid * 1000
    rng = np.random.default_rng(seed0)

    out: list[RobustCase] = []

    def add(
        idx: int,
        tier: str,
        cat: str,
        label: str,
        params: dict[str, object],
        arr: np.ndarray,
        expect_valid: bool = True,
    ) -> None:
        out.append(
            RobustCase(
                case_id=f"{name}__{tier}__{label}",
                format_name=name,
                c_api_id=cid,
                expected=expected,
                fixture_generator=gen,
                tier=tier,
                category=cat,
                transform=label,
                params=params,
                seed=seed0 + idx,
                expect_valid=expect_valid,
                symbology_class=sclass,
                gray=np.ascontiguousarray(arr),
            )
        )

    # Tier 0: clean baseline (all 81)
    add(0, "Tier0", "clean", "clean_baseline", {}, base_arr, True)

    if suite == "clean":
        return out

    # Tier 1: mild real-world degradation
    add(1, "Tier1", "rotation", "rot_180", {"deg": 180}, tx_rotate_90s(base_arr, 180))
    add(2, "Tier1", "rotation", "rot_90", {"deg": 90}, tx_rotate_90s(base_arr, 90))
    if sclass in ("linear_1d", "stacked"):
        add(3, "Tier1", "rotation", "skew_pos2", {"angle": 2.0}, tx_rotate_angle(base_arr, 2.0))
    else:
        add(3, "Tier1", "rotation", "skew_pos1", {"angle": 1.0}, tx_rotate_angle(base_arr, 1.0))
    add(4, "Tier1", "blur", "gauss_r0.7", {"radius": 0.7}, tx_gaussian_blur(base_arr, 0.7))
    add(5, "Tier1", "noise", "gauss_s8", {"sigma": 8}, tx_gaussian_noise(base_arr, 8.0, rng))
    add(6, "Tier1", "lighting", "contrast_0.6", {"factor": 0.6}, tx_contrast(base_arr, 0.6))
    add(7, "Tier1", "scaling", "scale_0.75_bilin", {"factor": 0.75}, tx_scale(base_arr, 0.75, Image.Resampling.BILINEAR))
    add(8, "Tier1", "noise", "jpeg_q70", {"quality": 70}, tx_jpeg(base_arr, 70))

    if suite == "smoke":
        # Light smoke coverage per format (+ Tier 2 shadow / inverted sample on representative set)
        if cid % 4 == 1:
            add(9, "Tier2", "lighting", "uneven_light", {"min_gain": 0.35}, tx_uneven_lighting(base_arr, 0.35, 1.05))
            add(10, "Tier2", "lighting", "inverted", {"invert": True}, tx_invert(base_arr))
            add(11, "Tier2", "noise", "salt_pepper_0.01", {"prob": 0.01}, tx_salt_pepper(base_arr, 0.01, rng))
        return out

    # Full Tier 1 extras
    add(12, "Tier1", "rotation", "rot_270", {"deg": 270}, tx_rotate_90s(base_arr, 270))
    add(13, "Tier1", "rotation", "skew_neg2", {"angle": -2.0}, tx_rotate_angle(base_arr, -2.0))
    add(14, "Tier1", "scaling", "scale_1.5_bicub", {"factor": 1.5}, tx_scale(base_arr, 1.5, Image.Resampling.BICUBIC))
    add(15, "Tier1", "quiet_zone", "qz_min_2px", {"margin": 2}, tx_quiet_zone_trim(base_arr, 2))

    # Tier 2: moderate degradation
    add(20, "Tier2", "rotation", "skew_pos5", {"angle": 5.0}, tx_rotate_angle(base_arr, 5.0))
    add(21, "Tier2", "blur", "gauss_r1.2", {"radius": 1.2}, tx_gaussian_blur(base_arr, 1.2))
    add(22, "Tier2", "blur", "motion_len5", {"length": 5}, tx_motion_blur(base_arr, 5, 0.0))
    add(23, "Tier2", "noise", "gauss_s16", {"sigma": 16}, tx_gaussian_noise(base_arr, 16.0, rng))
    add(24, "Tier2", "noise", "salt_pepper_0.01", {"prob": 0.01}, tx_salt_pepper(base_arr, 0.01, rng))
    add(25, "Tier2", "lighting", "uneven_light", {"min_gain": 0.35}, tx_uneven_lighting(base_arr, 0.35, 1.05))
    add(26, "Tier2", "lighting", "shadow_0.28", {"dark_gain": 0.28}, tx_shadow(base_arr, 0.28))
    add(27, "Tier2", "lighting", "inverted", {"invert": True}, tx_invert(base_arr))
    add(28, "Tier2", "lighting", "contrast_0.35", {"factor": 0.35}, tx_contrast(base_arr, 0.35))
    add(29, "Tier2", "noise", "jpeg_q35", {"quality": 35}, tx_jpeg(base_arr, 35))
    add(30, "Tier2", "perspective", "persp_mild", {"strength": 0.06}, tx_perspective(base_arr, 0.06))
    add(31, "Tier2", "quiet_zone", "nearby_border", {"border": 2}, tx_nearby_border_text(base_arr))
    add(32, "Tier2", "photographic", "synthetic_label", {"seed": seed0 + 32}, tx_photographic_label(base_arr, rng))
    add(33, "Tier2", "scaling", "down_up_0.5", {"factor": 0.5}, tx_down_up(base_arr, 0.5))

    # Tier 3: severe degradation / operating-limit probe
    add(40, "Tier3", "rotation", "skew_pos12", {"angle": 12.0}, tx_rotate_angle(base_arr, 12.0))
    add(41, "Tier3", "blur", "gauss_r2.2", {"radius": 2.2}, tx_gaussian_blur(base_arr, 2.2))
    add(42, "Tier3", "blur", "defocus_r2", {"radius": 2}, tx_defocus_blur(base_arr, 2))
    add(43, "Tier3", "noise", "gauss_s28", {"sigma": 28}, tx_gaussian_noise(base_arr, 28.0, rng))
    add(44, "Tier3", "perspective", "persp_strong", {"strength": 0.14}, tx_perspective(base_arr, 0.14))
    add(45, "Tier3", "perspective", "curved_0.15", {"amp": 0.15}, tx_curved_warp(base_arr, 0.15))
    add(46, "Tier3", "lighting", "overexposed", {"shift": 85}, tx_contrast(base_arr, 0.55, 70.0))
    add(47, "Tier3", "damage", "scratch_mild", {"count": 2}, tx_scratch_occlusion(base_arr, 2, 2, rng))
    add(48, "Tier3", "scaling", "scale_0.4_near", {"factor": 0.4}, tx_scale(base_arr, 0.4, Image.Resampling.NEAREST))
    add(49, "Tier3", "quiet_zone", "qz_zero", {"margin": 0}, tx_quiet_zone_trim(base_arr, 0))

    # Tier 4: invalid / information-destroying inputs -> expect safe rejection (0 decoded symbols or no match)
    if cid % 5 == 1:
        # Crop out left 65% of symbol -> must reject safely
        cut_arr = np.ascontiguousarray(base_arr[:, int(w * 0.65) :])
        add(60, "Tier4", "invalid", "truncated_65pct", {"keep_right": 0.35}, cut_arr, expect_valid=False)
        # Heavy noise storm
        noise_arr = rng.integers(0, 256, size=(max(24, h), max(64, w)), dtype=np.uint8)
        add(61, "Tier4", "invalid", "random_noise", {"size": f"{w}x{h}"}, noise_arr, expect_valid=False)
    return out


def load_shared_fixtures() -> list[dict[str, object]]:
    data = json.loads(SHARED_MANIFEST.read_text(encoding="utf-8"))
    for item in data:
        raw = base64.b64decode(item["gray_b64"])
        digest = hashlib.sha256(raw).hexdigest()
        if item.get("sha256") and item["sha256"] != digest:
            raise ValueError(f"SHA256 mismatch for fixture {item['name']}")
    return data


def percentile(sorted_vals: list[float], p: float) -> float:
    if not sorted_vals:
        return 0.0
    idx = (len(sorted_vals) - 1) * (p / 100.0)
    lo = int(math.floor(idx))
    hi = min(len(sorted_vals) - 1, lo + 1)
    frac = idx - lo
    return sorted_vals[lo] * (1.0 - frac) + sorted_vals[hi] * frac


def run_suite(
    suite: str,
    lib_path: Optional[Path],
    json_out: Optional[Path],
    md_out: Optional[Path],
    with_differential: bool = False,
    limit_formats: int = 0,
) -> int:
    fixtures = load_shared_fixtures()
    if limit_formats > 0:
        fixtures = fixtures[:limit_formats]

    cases: list[RobustCase] = []
    for fix in fixtures:
        cases.extend(build_cases_for_fixture(fix, suite))

    if lib_path is None:
        print(f"Generated {len(cases)} deterministic robustness cases ({suite}), no native lib built.")
        return 1

    lib = ctypes.CDLL(str(lib_path))
    bind_c_api(lib)
    engine = lib.barcode_engine_create()

    records: list[dict[str, object]] = []
    tier_stats: dict[str, dict[str, int]] = {}
    cat_stats: dict[str, dict[str, int]] = {}
    latencies_ms: list[float] = []
    mp_times: list[float] = []
    cross_format_fp = 0
    neg_fp = 0
    zx_disagreements = 0

    for c in cases:
        h, w = c.gray.shape
        raw_bytes = c.gray.tobytes()
        t0 = time.perf_counter()
        decoded = decode_buffer(lib, engine, raw_bytes, w, h)
        elapsed_ms = (time.perf_counter() - t0) * 1000.0
        latencies_ms.append(elapsed_ms)
        mp = max(1e-6, (w * h) / 1_000_000.0)
        mp_times.append(elapsed_ms / mp)

        matched = any(f == c.c_api_id and payload_matches(c.format_name, txt, c.expected) for f, txt in decoded)
        if c.expect_valid:
            passed = matched
            wrong_fmt = (not matched) and any(f != c.c_api_id for f, _ in decoded)
            if wrong_fmt:
                cross_format_fp += 1
        else:
            passed = len(decoded) == 0
            if not passed:
                neg_fp += 1

        zx_txt = ""
        if with_differential and zxingcpp is not None and c.expect_valid:
            try:
                zx_res = zxingcpp.read_barcodes(c.gray)
                if zx_res:
                    zx_txt = "|".join(f"{r.format.name}:{r.text}" for r in zx_res)
                    zx_match = any(payload_matches(c.format_name, r.text, c.expected) for r in zx_res)
                    if zx_match != matched:
                        zx_disagreements += 1
            except Exception:
                zx_txt = "error"

        t_bucket = tier_stats.setdefault(c.tier, {"total": 0, "passed": 0, "failed": 0})
        t_bucket["total"] += 1
        t_bucket["passed" if passed else "failed"] += 1

        c_bucket = cat_stats.setdefault(c.category, {"total": 0, "passed": 0, "failed": 0})
        c_bucket["total"] += 1
        c_bucket["passed" if passed else "failed"] += 1

        records.append(
            {
                "case_id": c.case_id,
                "format_name": c.format_name,
                "c_api_id": c.c_api_id,
                "tier": c.tier,
                "category": c.category,
                "transform": c.transform,
                "params": c.params,
                "seed": c.seed,
                "width": w,
                "height": h,
                "expect_valid": c.expect_valid,
                "passed": passed,
                "actual": [f"{f}:{txt}" for f, txt in decoded],
                "elapsed_ms": round(elapsed_ms, 3),
                "zxing_oracle": zx_txt,
            }
        )

    # Extra global Tier 4 buffer safety checks
    for neg_label, buf, w, h in [
        ("blank_64x32", bytes([255] * (64 * 32)), 64, 32),
        ("black_64x32", bytes([0] * (64 * 32)), 64, 32),
        ("tiny_1x1", bytes([128]), 1, 1),
    ]:
        dec = decode_buffer(lib, engine, buf, w, h)
        ok = len(dec) == 0
        if not ok:
            neg_fp += 1
        b = tier_stats.setdefault("Tier4", {"total": 0, "passed": 0, "failed": 0})
        b["total"] += 1
        b["passed" if ok else "failed"] += 1

    lib.barcode_engine_destroy(engine)

    lat_sorted = sorted(latencies_ms)
    perf = {
        "cases": len(records),
        "avg_ms": round(statistics.fmean(lat_sorted), 3) if lat_sorted else 0.0,
        "median_ms": round(percentile(lat_sorted, 50), 3),
        "p95_ms": round(percentile(lat_sorted, 95), 3),
        "p99_ms": round(percentile(lat_sorted, 99), 3),
        "avg_ms_per_mp": round(statistics.fmean(mp_times), 2) if mp_times else 0.0,
    }

    summary = {
        "suite": suite,
        "formats": len(fixtures),
        "tiers": tier_stats,
        "categories": cat_stats,
        "cross_format_false_positives": cross_format_fp,
        "negative_safety_false_positives": neg_fp,
        "zxing_oracle_disagreements": zx_disagreements,
        "performance": perf,
        "records": records,
    }

    if json_out:
        json_out.parent.mkdir(parents=True, exist_ok=True)
        json_out.write_text(json.dumps(summary, indent=2), encoding="utf-8")

    if md_out:
        lines = [
            "# Real-World Barcode Robustness & Performance Report",
            "",
            f"- **Suite**: `{suite}` ({len(fixtures)} formats, {len(records)} test evaluations)",
            f"- **Cross-format misidentifications**: {cross_format_fp}",
            f"- **Tier 4 / Negative-safety false positives**: {neg_fp}",
            f"- **Performance**: avg={perf['avg_ms']} ms, p50={perf['median_ms']} ms, "
            f"p95={perf['p95_ms']} ms, p99={perf['p99_ms']} ms, avg={perf['avg_ms_per_mp']} ms/MP",
            "",
            "## Tier Breakdown",
            "",
            "| Tier | Total | Passed | Failed | Pass Rate |",
            "|---|---:|---:|---:|---:|",
        ]
        for t in sorted(tier_stats.keys()):
            st = tier_stats[t]
            rate = (100.0 * st["passed"] / st["total"]) if st["total"] else 0.0
            lines.append(f"| {t} | {st['total']} | {st['passed']} | {st['failed']} | {rate:.1f}% |")
        lines.extend(
            [
                "",
                "## Category Breakdown",
                "",
                "| Category | Total | Passed | Failed | Pass Rate |",
                "|---|---:|---:|---:|---:|",
            ]
        )
        for cat in sorted(cat_stats.keys()):
            st = cat_stats[cat]
            rate = (100.0 * st["passed"] / st["total"]) if st["total"] else 0.0
            lines.append(f"| {cat} | {st['total']} | {st['passed']} | {st['failed']} | {rate:.1f}% |")
        md_out.parent.mkdir(parents=True, exist_ok=True)
        md_out.write_text("\n".join(lines) + "\n", encoding="utf-8")

    print(
        f"Robustness ({suite}): tiers={tier_stats} neg_fp={neg_fp} cross_fp={cross_format_fp} "
        f"avg={perf['avg_ms']}ms p95={perf['p95_ms']}ms"
    )
    t0_fail = tier_stats.get("Tier0", {}).get("failed", 0)
    t4_fail = tier_stats.get("Tier4", {}).get("failed", 0)
    return 0 if (t0_fail == 0 and t4_fail == 0 and neg_fp == 0) else 1


def export_bundle(suite: str, out_dir: Path, limit_formats: int = 0) -> None:
    """Export deterministic raw GRAY8 binary bundle + index JSON for fast native/Android C harness evaluation."""
    fixtures = load_shared_fixtures()
    if limit_formats > 0:
        fixtures = fixtures[:limit_formats]
    out_dir.mkdir(parents=True, exist_ok=True)
    index_lines: list[str] = []
    blob_path = out_dir / "cases.bin"
    meta_path = out_dir / "cases_meta.json"
    meta: list[dict[str, object]] = []
    offset = 0
    with blob_path.open("wb") as bf:
        for fix in fixtures:
            for c in build_cases_for_fixture(fix, suite):
                h, w = c.gray.shape
                raw = c.gray.tobytes()
                bf.write(raw)
                exp_val = 1 if c.expect_valid else 0
                index_lines.append(
                    f"{c.case_id}\t{c.format_name}\t{c.c_api_id}\t{c.tier}\t{c.category}\t"
                    f"{c.transform}\t{exp_val}\t{w}\t{h}\t{offset}\t{len(raw)}\t{c.expected}"
                )
                meta.append(
                    {
                        "case_id": c.case_id,
                        "format_name": c.format_name,
                        "c_api_id": c.c_api_id,
                        "tier": c.tier,
                        "category": c.category,
                        "transform": c.transform,
                        "params": c.params,
                        "seed": c.seed,
                        "expect_valid": c.expect_valid,
                        "width": w,
                        "height": h,
                        "expected": c.expected,
                    }
                )
                offset += len(raw)
    (out_dir / "index.tsv").write_text("\n".join(index_lines) + "\n", encoding="utf-8")
    meta_path.write_text(json.dumps(meta), encoding="utf-8")
    print(f"Exported {len(meta)} cases ({offset / (1024 * 1024):.2f} MiB) -> {out_dir}")


def main() -> int:
    parser = argparse.ArgumentParser(description="Real-world robustness framework for Universal QR Barcode Reader")
    parser.add_argument("--suite", choices=["clean", "smoke", "full"], default="smoke")
    parser.add_argument("--lib", type=Path, default=None)
    parser.add_argument("--json-out", type=Path, default=DEFAULT_JSON_OUT)
    parser.add_argument("--md-out", type=Path, default=None)
    parser.add_argument("--export-bundle", type=Path, default=None)
    parser.add_argument("--differential", action="store_true")
    parser.add_argument("--limit-formats", type=int, default=0)
    args = parser.parse_args()

    if args.export_bundle is not None:
        export_bundle(args.suite, args.export_bundle, args.limit_formats)
        return 0

    lib_path = find_shared_library(args.lib)
    return run_suite(
        args.suite,
        lib_path,
        args.json_out,
        args.md_out,
        with_differential=args.differential,
        limit_formats=args.limit_formats,
    )


if __name__ == "__main__":
    raise SystemExit(main())
