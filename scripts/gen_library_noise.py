#!/usr/bin/env python3
import argparse
import struct
import sys
import zlib
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import py_utf8  # noqa: E402

TARGET = Path(__file__).resolve().parent.parent / "engine" / "material" / "library" / "noise.png"
SIDE = 64
OCTAVES = ((8, 4), (4, 2), (2, 1))
SEED = 30
SIGNATURE = b"\x89PNG\r\n\x1a\n"


def scramble(*parts):
    h = 0x811C9DC5
    for part in parts:
        for shift in (0, 8, 16, 24):
            h = ((h ^ ((part >> shift) & 0xFF)) * 0x01000193) & 0xFFFFFFFF
    h ^= h >> 15
    h = (h * 0x2C1B3C6D) & 0xFFFFFFFF
    h ^= h >> 12
    h = (h * 0x297A2D39) & 0xFFFFFFFF
    return h ^ (h >> 15)


def weight(offset, cell):
    span = 2 * cell
    at = 2 * offset + 1
    return at * at * (3 * span - 2 * at), span**3


def octave(x, y, cell):
    cells = SIDE // cell
    left, top = x // cell, y // cell
    right, bottom = (left + 1) % cells, (top + 1) % cells
    wx, whole = weight(x % cell, cell)
    wy, _ = weight(y % cell, cell)

    def corner(column, row):
        return scramble(SEED, cell, column, row) & 0xFFFF

    upper = corner(left, top) * (whole - wx) + corner(right, top) * wx
    lower = corner(left, bottom) * (whole - wx) + corner(right, bottom) * wx
    return upper * (whole - wy) + lower * wy


def pixels():
    coarsest = OCTAVES[0][0]
    values = []
    for y in range(SIDE):
        for x in range(SIDE):
            total = sum(share * octave(x, y, cell) * (coarsest // cell) ** 6 for cell, share in OCTAVES)
            values.append((total, scramble(SEED, x, y), y * SIDE + x))
    out = bytearray(SIDE * SIDE)
    for rank, (_, _, at) in enumerate(sorted(values)):
        out[at] = rank * 256 // len(values)
    return bytes(out)


def chunk(kind, data):
    return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))


def encode(grey):
    rows = b"".join(b"\x00" + grey[y * SIDE : (y + 1) * SIDE] for y in range(SIDE))
    header = struct.pack(">IIBBBBB", SIDE, SIDE, 8, 0, 0, 0, 0)
    return SIGNATURE + chunk(b"IHDR", header) + chunk(b"IDAT", zlib.compress(rows, 9)) + chunk(b"IEND", b"")


def decode(png):
    if not png.startswith(SIGNATURE):
        raise ValueError("not a PNG file")
    at, header, data = len(SIGNATURE), b"", b""
    while at + 8 <= len(png):
        size = struct.unpack(">I", png[at : at + 4])[0]
        kind, body = png[at + 4 : at + 8], png[at + 8 : at + 8 + size]
        header = body if kind == b"IHDR" else header
        data += body if kind == b"IDAT" else b""
        at += 12 + size
    if header != struct.pack(">IIBBBBB", SIDE, SIDE, 8, 0, 0, 0, 0):
        raise ValueError(f"expected {SIDE}x{SIDE} grey, 8 bits")
    rows = zlib.decompress(data)
    lines = [rows[y * (SIDE + 1) : (y + 1) * (SIDE + 1)] for y in range(SIDE)]
    if any(line[:1] != b"\x00" for line in lines):
        raise ValueError("a row filter this script never writes")
    return b"".join(line[1:] for line in lines)


def check(path):
    try:
        same = decode(path.read_bytes()) == pixels()
        reason = "pixels differ from the generator"
    except (OSError, ValueError, zlib.error) as error:
        same, reason = False, str(error)
    print(f"library-noise: {'PASS' if same else f'FAIL {path}: {reason}'}")
    return 0 if same else 1


def main():
    py_utf8.enable()
    parser = argparse.ArgumentParser()
    parser.add_argument("--check", action="store_true")
    parser.add_argument("path", nargs="?", type=Path, default=TARGET)
    options = parser.parse_args()
    if options.check:
        return check(options.path)
    options.path.write_bytes(encode(pixels()))
    print(f"{options.path}: {SIDE}x{SIDE}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
