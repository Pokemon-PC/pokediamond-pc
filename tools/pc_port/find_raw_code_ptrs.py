#!/usr/bin/env python3
"""Find function addresses hidden in raw data bytes of the assembly.

Some tables of the asm are written as ".byte 0xF5, 0x22, 0x04, 0x02" instead
of ".word sub_020422F4": the translator cannot turn them into host
addresses, so the game calls a DS address. The runtime dispatches DS
addresses of the main ARM9 program's translated functions
(gen_glue.py, rc_entries_), not those of overlays (they share addresses).

    python tools/pc_port/find_raw_code_ptrs.py [--manifest build-pc/recomp/manifest.json]

Lists every aligned 32-bit word of .byte data that equals the address of a
translated function (+1 for Thumb): "main" ones are handled, "overlay" ones
are not (each needs a look), and words in the main program's code range that
match no translated function (a decompiled C function, or plain data).
"""
import argparse
import json
import pathlib
import re

ROOT = pathlib.Path(__file__).resolve().parents[2]


def data_blocks(path):
    """(DS address, bytes) of each labelled .byte block of an asm file."""
    blocks, cur = [], None
    for line in open(path, encoding="utf-8", errors="replace"):
        m = re.match(r"^(\w+):\s*;\s*0x([0-9A-Fa-f]{8})", line)
        if m:
            cur = [int(m.group(2), 16), bytearray()]
            blocks.append(cur)
            continue
        m = re.match(r"^\s*\.byte\s+(.*)", line)
        if m and cur is not None:
            for v in m.group(1).split(","):
                v = v.split(";")[0].strip()
                if v:
                    cur[1].append(int(v, 0) & 0xFF)
        elif line.strip().startswith(("thumb_func_start", "arm_func_start", ".text")):
            cur = None
    return blocks


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--manifest", default=str(ROOT / "build-pc" / "recomp" / "manifest.json"))
    a = ap.parse_args()
    man = json.load(open(a.manifest, encoding="utf-8"))
    funcs = {}
    for f in man["functions"]:
        if f.get("addr"):
            funcs.setdefault(f["addr"] & ~1, []).append((f["name"], f["module"], f["thumb"]))
    files = sorted((ROOT / "arm9" / "asm").glob("*.s")) + sorted((ROOT / "arm9" / "overlays").glob("*/asm/*.s"))
    counts = {"main": 0, "overlay": 0, "unknown": 0}
    for p in files:
        for base, data in data_blocks(p):
            for off in range((-base) % 4, len(data) - 3, 4):
                w = int.from_bytes(data[off:off + 4], "little")
                if not 0x02000000 <= w < 0x02400000:
                    continue
                hit = funcs.get(w & ~1)
                where = f"{p.relative_to(ROOT)} @0x{base + off:08X}: 0x{w:08X}"
                if hit:
                    name, module, thumb = hit[0]
                    if thumb != bool(w & 1):
                        continue
                    kind = "main" if module == "main" else "overlay"
                    counts[kind] += 1
                    print(f"{kind:8} {where} -> {name}" + (f" (+{len(hit) - 1} other overlays)" if len(hit) > 1 else ""))
                elif w < 0x020F0000 and w & 1:
                    counts["unknown"] += 1
                    print(f"unknown  {where} (odd address in the main code range)")
    print(f"main (dispatched by DS address): {counts['main']}, overlay (not handled): {counts['overlay']}, "
          f"unknown odd words: {counts['unknown']}")


if __name__ == "__main__":
    main()
