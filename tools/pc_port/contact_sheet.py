#!/usr/bin/env python3
"""Contact sheet of PC-port screenshots (both screens, half size), no PIL.

    python tools/pc_port/contact_sheet.py frame_*.png sheet.png
"""
import struct
import sys
import zlib


def load(path):
    d = open(path, "rb").read()
    pos, idat = 8, b""
    while pos < len(d):
        n, t = struct.unpack(">I4s", d[pos:pos + 8])
        b = d[pos + 8:pos + 8 + n]
        pos += 12 + n
        if t == b"IHDR":
            w, h, _, ct = struct.unpack(">IIBB", b[:10])
        elif t == b"IDAT":
            idat += b
    bpp = 4 if ct == 6 else 3
    r = zlib.decompress(idat)
    st = w * bpp
    rows, prev, p = [], bytearray(st), 0
    for _ in range(h):
        ft = r[p]
        line = bytearray(r[p + 1:p + 1 + st])
        p += 1 + st
        for i in range(st):
            a = line[i - bpp] if i >= bpp else 0
            b = prev[i]
            c = prev[i - bpp] if i >= bpp else 0
            if ft == 1:
                line[i] = (line[i] + a) & 255
            elif ft == 2:
                line[i] = (line[i] + b) & 255
            elif ft == 3:
                line[i] = (line[i] + (a + b) // 2) & 255
            elif ft == 4:
                pa, pb, pc = abs(b - c), abs(a - c), abs(a + b - 2 * c)
                line[i] = (line[i] + (a if pa <= pb and pa <= pc else b if pb <= pc else c)) & 255
        rows.append(bytes(line))
        prev = line
    return w, h, bpp, rows


def main():
    frames, out = sys.argv[1:-1], sys.argv[-1]
    if not frames or "*" in frames[0]:
        return
    cols, W, H = 7, 128, 192
    nrows = (len(frames) + cols - 1) // cols
    img = [bytearray(W * cols * 3) for _ in range(H * nrows)]
    for k, f in enumerate(frames):
        w, h, bpp, rows = load(f)
        ox, oy = (k % cols) * W, (k // cols) * H
        for y in range(H):
            src = rows[min(y * 2, h - 1)]
            for x in range(W):
                o, s = (ox + x) * 3, x * 2 * bpp
                img[oy + y][o:o + 3] = src[s:s + 3]
    raw = b"".join(b"\0" + bytes(r) for r in img)

    def chunk(t, d):
        return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d) & 0xFFFFFFFF)
    png = (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", W * cols, H * nrows, 8, 2, 0, 0, 0))
           + chunk(b"IDAT", zlib.compress(raw)) + chunk(b"IEND", b""))
    open(out, "wb").write(png)
    print(f"{out}: {len(frames)} frames")


if __name__ == "__main__":
    main()
