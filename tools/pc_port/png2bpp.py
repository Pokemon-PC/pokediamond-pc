#!/usr/bin/env python3
"""Indexed PNG -> 4bpp/8bpp tile data (what nitrogfx makes for .incbin in the
asm), without libpng: the PC build makes graphics/*.4bpp with it.

    python tools/pc_port/png2bpp.py in.png out.4bpp
"""
import struct
import sys
import zlib


def read_png(path):
    data = open(path, "rb").read()
    assert data[:8] == b"\x89PNG\r\n\x1a\n", "not a PNG"
    pos = 8
    idat = b""
    w = h = depth = ctype = None
    while pos < len(data):
        n, typ = struct.unpack(">I4s", data[pos:pos + 8])
        body = data[pos + 8:pos + 8 + n]
        pos += 12 + n
        if typ == b"IHDR":
            w, h, depth, ctype, _, _, interlace = struct.unpack(">IIBBBBB", body)
            assert ctype in (0, 3) and interlace == 0, "indexed or grey, non-interlaced PNG expected"
        elif typ == b"IDAT":
            idat += body
        elif typ == b"IEND":
            break
    raw = zlib.decompress(idat)
    stride = (w * depth + 7) // 8
    rows = []
    prev = bytearray(stride)
    p = 0
    bpp = max(1, depth // 8)
    for _ in range(h):
        f = raw[p]
        line = bytearray(raw[p + 1:p + 1 + stride])
        p += 1 + stride
        for i in range(stride):
            a = line[i - bpp] if i >= bpp else 0
            b = prev[i]
            c = prev[i - bpp] if i >= bpp else 0
            if f == 1:
                line[i] = (line[i] + a) & 0xFF
            elif f == 2:
                line[i] = (line[i] + b) & 0xFF
            elif f == 3:
                line[i] = (line[i] + (a + b) // 2) & 0xFF
            elif f == 4:
                pa, pb, pc = abs(b - c), abs(a - c), abs(a + b - 2 * c)
                pr = a if pa <= pb and pa <= pc else b if pb <= pc else c
                line[i] = (line[i] + pr) & 0xFF
        prev = line
        px = []
        for x in range(w):
            bit = x * depth
            v = (line[bit // 8] >> (8 - depth - bit % 8)) & ((1 << depth) - 1)
            px.append(v)
        rows.append(px)
    return w, h, rows


def main():
    src, dst = sys.argv[1], sys.argv[2]
    bits = 8 if dst.endswith(".8bpp") else 4
    w, h, rows = read_png(src)
    out = bytearray()
    for ty in range(h // 8):
        for tx in range(w // 8):
            for y in range(8):
                r = rows[ty * 8 + y][tx * 8:tx * 8 + 8]
                if bits == 8:
                    out += bytes(r)
                else:
                    for x in range(0, 8, 2):
                        out.append((r[x] & 15) | (r[x + 1] & 15) << 4)
    open(dst, "wb").write(out)


if __name__ == "__main__":
    main()
