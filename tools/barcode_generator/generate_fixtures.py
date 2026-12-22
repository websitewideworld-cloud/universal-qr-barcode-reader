#!/usr/bin/env python3
"""Development-time P5 PGM barcode fixture generator (zero runtime dependency)."""
import argparse
from pathlib import Path


def write_pgm(path: Path, widths: list[int], scale: int = 2, height: int = 32) -> None:
    row = bytearray()
    for i, w in enumerate(widths):
        val = 0 if (i % 2 == 1) else 255
        row.extend([val] * (w * scale))
    header = f"P5\n{len(row)} {height}\n255\n".encode("ascii")
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(header + bytes(row) * height)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description="Generate deterministic P5 PGM barcode fixtures.")
    parser.add_argument("--out", type=Path, default=Path("tests/test_vectors/generated"))
    args = parser.parse_args()
    # Example: Patch Code 1
    write_pgm(args.out / "patch_code_1.pgm", [10, 1, 1, 3, 1, 3, 1, 1, 1, 1, 1, 1, 10])
    print(f"Generated fixtures in {args.out}")
