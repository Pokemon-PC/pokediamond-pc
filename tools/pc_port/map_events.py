#!/usr/bin/env python3
"""Warps of a map, from the repository's event data (scripted tests).

    python tools/pc_port/map_events.py MAP_ID
Prints each warp: its tile (x, z) and where it leads (map, warp number).
"""
import os
import re
import struct
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))


def events_file(map_id):
    src = open(os.path.join(ROOT, "arm9", "src", "map_header.c"), encoding="utf-8").read()
    body = src[src.index("sMapHeaders[] = {"):]
    rows = re.findall(r"^\s*\{([^\n]*)\},\s*// (MAP_\w+)", body, re.M)
    fields, name = rows[map_id]
    m = re.search(r"NARC_zone_event_release_narc_(\d+)_bin", fields)
    return name, os.path.join(ROOT, "files", "fielddata", "eventdata", "zone_event_release", f"narc_{m.group(1)}.bin")


def main():
    map_id = int(sys.argv[1])
    name, path = events_file(map_id)
    d = open(path, "rb").read()
    o = 0
    n = struct.unpack_from("<I", d, o)[0]
    o += 4 + n * 20
    n = struct.unpack_from("<I", d, o)[0]
    o += 4 + n * 32
    n = struct.unpack_from("<I", d, o)[0]
    o += 4
    print(f"{name} ({map_id}): {n} warps")
    for i in range(n):
        x, z, dm, dw = struct.unpack_from("<HHHH", d, o + 12 * i)
        print(f"  warp {i}: tile ({x}, {z}) -> map {dm} warp {dw}")


if __name__ == "__main__":
    main()
