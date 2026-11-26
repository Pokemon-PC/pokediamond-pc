#!/usr/bin/env python3
"""Compile (syntax only) C files of the PC build with their exact flags.

    python tools/pc_port/cc_one.py BUILD_DIR [substring ...]

Reads BUILD_DIR/wrapped_sources.txt and the compiler from CMakeCache.txt;
prints the errors of every listed file whose path contains a substring
(all files when none is given).
"""
import os
import re
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

build = sys.argv[1]
subs = sys.argv[2:]
cc = re.search(r"^CMAKE_C_COMPILER:\w+=(.*)$", open(os.path.join(build, "CMakeCache.txt")).read(), re.M).group(1)
items = []
for l in open(os.path.join(build, "wrapped_sources.txt"), encoding="utf-8"):
    p = l.rstrip("\n").split("\t")
    if p[0] and (not subs or any(s in p[0] for s in subs)):
        items.append(p)


def run(p):
    r = subprocess.run([cc, "-fsyntax-only", "-ferror-limit=0"] + p[1:] + [p[0]], capture_output=True, text=True)
    errs = [x for x in r.stderr.splitlines() if "error:" in x]
    return p[0], errs


bad = 0
for f, errs in ThreadPoolExecutor(12).map(run, items):
    if errs:
        bad += 1
        print(f"== {f} ({len(errs)})")
        for e in errs[:40]:
            print("  " + e.split("pokediamond/")[-1])
print(f"{len(items)} files, {bad} with errors")
