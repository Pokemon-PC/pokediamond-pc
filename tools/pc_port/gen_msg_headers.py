#!/usr/bin/env python3
"""Message ID headers (msgdata/msg/narc_NNNN.h) from the .gmm files, as
`msgenc -H` writes them, without building msgenc.

    python tools/pc_port/gen_msg_headers.py OUT_DIR
"""
import os
import re
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))


def main():
    out = sys.argv[1]
    src = os.path.join(ROOT, "files", "msgdata", "msg")
    dst = os.path.join(out, "msgdata", "msg")
    os.makedirs(dst, exist_ok=True)
    n = 0
    for f in sorted(os.listdir(src)):
        if not f.endswith(".gmm"):
            continue
        text = open(os.path.join(src, f), encoding="utf-8").read()
        ids = re.findall(r'<row\s+id="([^"]+)"', text)
        stem = f[:-4]
        guard = "MSGENC_" + re.sub(r"\W", "_", stem.upper()) + "_H"
        body = f"#ifndef {guard}\n#define {guard}\n\n" + "".join(
            f"#define {i} {k}\n" for k, i in enumerate(ids)) + "\n#endif\n"
        path = os.path.join(dst, stem + ".h")
        if not os.path.exists(path) or open(path).read() != body:
            open(path, "w", newline="\n").write(body)
        n += 1
    print(f"{n} message headers")


if __name__ == "__main__":
    main()
