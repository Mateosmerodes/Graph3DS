#!/usr/bin/env python3
"""Genera assets/icon.png (48x48) sin dependencias externas.

Uso: python tools/make_icon.py assets/icon.png
"""
import math
import struct
import sys
import zlib

W = H = 48


def png(path, pixels):
    raw = b"".join(b"\x00" + bytes(c for px in row for c in px) for row in pixels)

    def chunk(tag, data):
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)

    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n")
        f.write(chunk(b"IHDR", struct.pack(">IIBBBBB", W, H, 8, 6, 0, 0, 0)))
        f.write(chunk(b"IDAT", zlib.compress(raw, 9)))
        f.write(chunk(b"IEND", b""))


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else "assets/icon.png"
    bg = (0x18, 0x1E, 0x2E, 255)
    grid = (0x2C, 0x36, 0x50, 255)
    axis = (0x8A, 0x96, 0xB4, 255)
    px = [[bg for _ in range(W)] for _ in range(H)]
    for y in range(H):
        for x in range(W):
            # esquinas redondeadas
            cx = min(x, W - 1 - x)
            cy = min(y, H - 1 - y)
            if cx < 4 and cy < 4 and (4 - cx) ** 2 + (4 - cy) ** 2 > 16:
                px[y][x] = (0, 0, 0, 0)
                continue
            if x % 8 == 0 or y % 8 == 0:
                px[y][x] = grid
            if x == 24 or y == 24:
                px[y][x] = axis

    def plot(f, color):
        prev = None
        for i in range(4 * W):
            x = i / 4.0
            y = f(x)
            if 0 <= y < H:
                for dy in (-1, 0, 1):
                    yy = int(round(y)) + dy
                    if 0 <= yy < H and px[yy][int(x)][3]:
                        px[yy][int(x)] = color
            prev = y

    plot(lambda x: 24 - 14 * math.sin((x - 24) / 6.0), (0x4F, 0xC3, 0xF7, 255))
    plot(lambda x: 24 - ((x - 24) / 5.0) ** 2 + 10, (0xFF, 0x8A, 0x50, 255))
    png(out, px)


if __name__ == "__main__":
    main()
