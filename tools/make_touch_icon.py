#!/usr/bin/env python3
"""Draw the Lumen mark (same as mkapp/app/www/favicon.svg) as the 180x180
iPhone home-screen icon, with no image libraries.
Usage: tools/make_touch_icon.py mkapp/app/www/apple-touch-icon.png"""
import math, struct, sys, zlib

N, SS = 180, 4                 # size, supersampling per axis
K = N / 64.0                   # svg units -> pixels
BG = (0x0b, 0x0b, 0x0d)        # iOS rounds the corners itself: fill edge to edge
TILE = (0x1f, 0x1f, 0x24)
C1, C2 = (0x64, 0xd2, 0xff), (0x0a, 0x84, 0xff)

def mix(a, b, t):
    return tuple(a[i] + (b[i] - a[i]) * t for i in range(3))

def over(dst, src, alpha):
    return mix(dst, src, alpha)

def sample(x, y):
    u, v = x / K, y / K                     # svg coordinates
    col = TILE
    d = math.hypot(u - 32, v - 32)
    # ring: r 19, width 5.5, diagonal gradient
    if abs(d - 19) <= 2.75:
        col = mix(C1, C2, max(0, min(1, (u + v) / 128)))
    # glow: radial, r 11
    if d < 11:
        t = d / 11
        if t < .45:
            c, a = mix((255, 255, 255), C1, t / .45), 1 - (t / .45) * .1
        else:
            s = (t - .45) / .55
            c, a = mix(C1, C2, s), .9 * (1 - s)
        col = over(col, c, a)
    return col

rows = []
for py in range(N):
    row = bytearray([0])
    for px in range(N):
        acc = [0.0, 0.0, 0.0]
        for sy in range(SS):
            for sx in range(SS):
                c = sample(px + (sx + .5) / SS, py + (sy + .5) / SS)
                for i in range(3):
                    acc[i] += c[i]
        row += bytes(int(round(a / (SS * SS))) for a in acc)
    rows.append(bytes(row))

def chunk(kind, data):
    return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data) & 0xffffffff)

png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", N, N, 8, 2, 0, 0, 0)) + \
      chunk(b"IDAT", zlib.compress(b"".join(rows), 9)) + chunk(b"IEND", b"")
open(sys.argv[1], "wb").write(png)
print(sys.argv[1], len(png), "bytes")
