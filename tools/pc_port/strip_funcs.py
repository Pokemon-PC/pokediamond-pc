#!/usr/bin/env python3
"""Copies of C files without some of their functions (PC build).

    python tools/pc_port/strip_funcs.py OUT_DIR --defined-in a.c b.c ... -- src1.c src2.c ...

Removes from each source:
  - Metrowerks `asm` functions (ARM/Thumb bodies inside C files of the SDK);
  - functions that the PC layer defines (files given after --defined-in).
Writes OUT_DIR/<basename> (same name, so #line-less diagnostics stay readable)
and OUT_DIR/removed.txt (file: functions) for review. A #line directive keeps
compiler messages pointing at the original file.
"""
import os
import re
import sys

KEYWORDS = {"if", "for", "while", "switch", "return", "sizeof"}


def top_level_blocks(text):
    """yields (start, header_start, open_brace, end) of top-level {...} blocks"""
    i, n = 0, len(text)
    depth = 0
    stmt_start = 0
    while i < n:
        c = text[i]
        if text.startswith("//", i):
            j = text.find("\n", i)
            i = n if j < 0 else j
            continue
        if text.startswith("/*", i):
            j = text.find("*/", i + 2)
            i = n if j < 0 else j + 2
            continue
        if c in "\"'":
            j = i + 1
            while j < n and text[j] != c:
                j += 2 if text[j] == "\\" else 1
            i = j + 1
            continue
        if c == "#" and depth == 0 and (i == 0 or text[i - 1] == "\n"):
            j = text.find("\n", i)
            while j > 0 and text[j - 1] == "\\":
                j = text.find("\n", j + 1)
            i = n if j < 0 else j
            stmt_start = i
            continue
        if c == "{":
            if depth == 0:
                open_at = i
            depth += 1
        elif c == "}":
            depth -= 1
            if depth == 0:
                yield stmt_start, open_at, i + 1
                stmt_start = i + 1
        elif c == ";" and depth == 0:
            stmt_start = i + 1
        i += 1


def func_name(header):
    h = re.sub(r"/\*.*?\*/|//[^\n]*", " ", header, flags=re.S)
    m = re.search(r"\b([A-Za-z_]\w*)\s*\([^;{}]*\)\s*$", h.strip(), flags=re.S)
    if not m or m.group(1) in KEYWORDS:
        return None, h
    return m.group(1), h


def defined_functions(path):
    text = open(path, encoding="utf-8", errors="replace").read()
    out = set()
    for s, o, e in top_level_blocks(text):
        name, h = func_name(text[s:o])
        if name and "=" not in h:
            out.add(name)
    return out


def main():
    args = sys.argv[1:]
    out_dir = args[0]
    k = args.index("--defined-in")
    sep = args.index("--")
    remove = set()
    for f in args[k + 1:sep]:
        remove |= defined_functions(f)
    os.makedirs(out_dir, exist_ok=True)
    report = []
    for src in args[sep + 1:]:
        text = open(src, encoding="utf-8", errors="replace").read()
        cuts = []
        for s, o, e in top_level_blocks(text):
            name, h = func_name(text[s:o])
            if not name or "=" in h:
                continue
            if re.search(r"\basm\b", h) or name in remove:
                cuts.append((s, e, name))
        out = []
        pos = 0
        for s, e, name in cuts:
            out.append(text[pos:s])
            out.append("\n" * text.count("\n", s, e))   # keep line numbers
            pos = e
        out.append(text[pos:])
        body = f'#line 1 "{src.replace(chr(92), "/")}"\n' + "".join(out)
        dst = os.path.join(out_dir, os.path.basename(src))
        if not os.path.exists(dst) or open(dst, encoding="utf-8").read() != body:
            open(dst, "w", encoding="utf-8", newline="\n").write(body)
        if cuts:
            report.append(f"{os.path.basename(src)}: " + " ".join(c[2] for c in cuts))
    open(os.path.join(out_dir, "removed.txt"), "w", newline="\n").write("\n".join(report) + "\n")


if __name__ == "__main__":
    main()
