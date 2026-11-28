#!/usr/bin/env python3
"""Adapters between the native C of the PC build and the translated assembly.

    python tools/pc_port/recomp/gen_glue.py --manifest recomp/manifest.json
           --protos protos.json --list SOURCES.txt OUT_DIR

The translated code (dprecomp.py) works on an ARM register file: arguments in
r0-r3 then on the DS stack (SP), result in r0 (r0:r1 for 64 bits), soft
floating point (floats and doubles in integer registers). The native C uses
the host ABI. This script writes:

  OUT_DIR/w_<n>.c     one per C source: #include of the source, then for every
                      function it defines an adapter ad_<name>(void) that reads
                      the arguments from the registers, calls the function and
                      puts the result in r0; the adapters are registered with
                      the indirect-call table (call_addr) under the function's
                      host address. Static functions get one too: the game
                      passes them as callbacks to translated code.
  OUT_DIR/entries.c   for every translated function, a native entry point with
                      the C prototype the C code declares for it (or a generic
                      one): it loads the registers, runs rc_<name>() and
                      converts the result. Registered with call_addr as well.
  OUT_DIR/report.txt  what could not be typed (structures by value...).
  OUT_DIR/natives.txt names the translated code calls that native C defines.
"""
import argparse
import json
import os
import re
import sys
from collections import Counter, defaultdict

CTYPE = {"p": "void *", "i8": "signed char", "u8": "unsigned char", "i16": "short",
         "u16": "unsigned short", "i32": "int", "u32": "unsigned int", "i64": "long long",
         "u64": "unsigned long long", "f32": "float", "f64": "double", "v": "void"}


def cid(name):
    return re.sub(r"[^\w]", "_", name)


def words_of(cls):
    return 2 if cls in ("i64", "u64", "f64") else 1


# ------------------------------------------------------------ native adapters

def adapter(name, pr, cname, report):
    """C body of ad_<name>: registers -> call -> r0"""
    lines = [f"{'static ' if pr.get('static') else ''}void {cname}(void) {{"]
    args = []
    k = 0
    pre = []
    ok = True
    for i, c in enumerate(pr["params"]):
        if c == "p":
            args.append(f"(void *)(uintptr_t)RC_ARG({k})")
            k += 1
        elif c in ("i8", "u8", "i16", "u16", "i32", "u32"):
            args.append(f"({CTYPE[c]})RC_ARG({k})")
            k += 1
        elif c in ("i64", "u64"):
            args.append(f"({CTYPE[c]})((unsigned long long)RC_ARG({k}) | (unsigned long long)RC_ARG({k + 1}) << 32)")
            k += 2
        elif c == "f32":
            args.append(f"rc_u2f(RC_ARG({k}))")
            k += 1
        elif c == "f64":
            args.append(f"rc_u2d(RC_ARG({k}), RC_ARG({k + 1}))")
            k += 2
        elif c.startswith("S:"):
            spelled = c.split(":")[1]
            v = f"s{i}_"
            pre.append(f"    {spelled} {v}; {{ unsigned w_[(sizeof {v} + 3) / 4]; unsigned j_; "
                       f"for (j_ = 0; j_ < (sizeof {v} + 3) / 4; j_++) w_[j_] = RC_ARG(k_ + j_); "
                       f"memcpy(&{v}, w_, sizeof {v}); k_ += (sizeof {v} + 3) / 4; }}")
            args.append(v)
            ok = ok and True
        else:
            report.append(f"adapter {name}: parameter {i} of class {c}")
            return None
    # with a structure by value, the following words move: use a cursor
    if any(c.startswith("S:") for c in pr["params"]):
        k = 0
        body_args = []
        lines.append("    unsigned k_ = 0;")
        for i, c in enumerate(pr["params"]):
            if c.startswith("S:"):
                spelled = c.split(":")[1]
                v = f"s{i}_"
                lines.append(f"    {spelled} {v}; {{ unsigned w_[(sizeof({spelled}) + 3) / 4]; unsigned j_; "
                             f"for (j_ = 0; j_ < (sizeof({spelled}) + 3) / 4; j_++) w_[j_] = RC_ARG(k_ + j_); "
                             f"memcpy(&{v}, w_, sizeof {v}); k_ += (sizeof({spelled}) + 3) / 4; }}")
                body_args.append(v)
            elif c == "p":
                lines.append(f"    void *a{i}_ = (void *)(uintptr_t)RC_ARG(k_); k_ += 1;")
                body_args.append(f"a{i}_")
            elif c in ("i64", "u64", "f64"):
                lines.append(f"    unsigned long long a{i}_ = (unsigned long long)RC_ARG(k_) | (unsigned long long)RC_ARG(k_ + 1) << 32; k_ += 2;")
                body_args.append(f"rc_u2d((unsigned)a{i}_, (unsigned)(a{i}_ >> 32))" if c == "f64" else f"({CTYPE[c]})a{i}_")
            elif c == "f32":
                lines.append(f"    float a{i}_ = rc_u2f(RC_ARG(k_)); k_ += 1;")
                body_args.append(f"a{i}_")
            else:
                lines.append(f"    {CTYPE[c]} a{i}_ = ({CTYPE[c]})RC_ARG(k_); k_ += 1;")
                body_args.append(f"a{i}_")
        args = body_args
    if pr.get("variadic"):
        # integer varargs (cdecl): pass the next words as they are
        args += [f"RC_ARG({k + j})" for j in range(8)]
    call = f"{name}({', '.join(args)})"
    r = pr["ret"]
    if r == "v":
        lines.append(f"    {call};")
    elif r == "p":
        lines.append(f"    RC_R(0) = (unsigned)(uintptr_t){call};")
    elif r in ("i8", "u8", "i16", "u16", "i32", "u32"):
        lines.append(f"    RC_R(0) = (unsigned)({CTYPE[r]}){call};")
    elif r in ("i64", "u64"):
        lines.append(f"    unsigned long long r_ = (unsigned long long){call}; RC_R(0) = (unsigned)r_; RC_R(1) = (unsigned)(r_ >> 32);")
    elif r == "f32":
        lines.append(f"    RC_R(0) = rc_f2u({call});")
    elif r == "f64":
        lines.append(f"    unsigned long long r_ = rc_d2u({call}); RC_R(0) = (unsigned)r_; RC_R(1) = (unsigned)(r_ >> 32);")
    elif r.startswith("S:"):
        # structure result: the caller passes where to store it in r0 (ARM ABI)
        report.append(f"adapter {name}: returns a structure ({r}) - check the ABI")
        return None
    else:
        report.append(f"adapter {name}: return class {r}")
        return None
    lines.append("}")
    return "\n".join(lines)


# ------------------------------------------------------------ native entries

def entry(name, host, body, pr, report):
    """native entry point `host` of translated function rc body"""
    generic = pr is None or pr.get("variadic") or pr.get("noproto") or \
        any(c.startswith(("S:", "?:")) for c in pr["params"]) or pr["ret"].startswith(("S:", "?:"))
    if pr is not None and generic and not pr.get("variadic") and not pr.get("noproto"):
        report.append(f"entry {name}: untyped ({pr['type']})")
    if generic:
        return (f"unsigned long long {host}(unsigned a0, unsigned a1, unsigned a2, unsigned a3, "
                f"unsigned a4, unsigned a5, unsigned a6, unsigned a7) {{\n"
                f"    unsigned sp_ = RC_R(13);\n"
                f"    RC_R(0) = a0; RC_R(1) = a1; RC_R(2) = a2; RC_R(3) = a3;\n"
                f"    RC_R(13) = sp_ - 16; RC_W32(sp_ - 16, a4); RC_W32(sp_ - 12, a5); RC_W32(sp_ - 8, a6); RC_W32(sp_ - 4, a7);\n"
                f"    {body}();\n"
                f"    RC_R(13) = sp_;\n"
                f"    return (unsigned long long)RC_R(0) | (unsigned long long)RC_R(1) << 32;\n}}")
    params = []
    words = []
    for i, c in enumerate(pr["params"]):
        params.append(f"{CTYPE[c]} p{i}")
        if c == "p":
            words.append(f"(unsigned)(uintptr_t)p{i}")
        elif c in ("i8", "u8", "i16", "u16", "i32", "u32"):
            words.append(f"(unsigned)p{i}")
        elif c in ("i64", "u64"):
            words += [f"(unsigned)p{i}", f"(unsigned)((unsigned long long)p{i} >> 32)"]
        elif c == "f32":
            words.append(f"rc_f2u(p{i})")
        elif c == "f64":
            words += [f"(unsigned)rc_d2u(p{i})", f"(unsigned)(rc_d2u(p{i}) >> 32)"]
    r = pr["ret"]
    out = [f"{CTYPE[r]} {host}({', '.join(params) or 'void'}) {{", "    unsigned sp_ = RC_R(13);"]
    for i, w in enumerate(words[:4]):
        out.append(f"    RC_R({i}) = {w};")
    extra = words[4:]
    if extra:
        n = (len(extra) + 1) & ~1
        out.append(f"    RC_R(13) = sp_ - {4 * n};")
        for j, w in enumerate(extra):
            out.append(f"    RC_W32(sp_ - {4 * n} + {4 * j}, {w});")
    out.append(f"    {body}();")
    out.append("    RC_R(13) = sp_;")
    if r == "v":
        pass
    elif r == "p":
        out.append("    return (void *)(uintptr_t)RC_R(0);")
    elif r in ("i64", "u64"):
        out.append(f"    return ({CTYPE[r]})((unsigned long long)RC_R(0) | (unsigned long long)RC_R(1) << 32);")
    elif r == "f32":
        out.append("    return rc_u2f(RC_R(0));")
    elif r == "f64":
        out.append("    return rc_u2d(RC_R(0), RC_R(1));")
    else:
        out.append(f"    return ({CTYPE[r]})RC_R(0);")
    out.append("}")
    return "\n".join(out)


HDR = """/* generated by tools/pc_port/recomp/gen_glue.py */
#include <stdint.h>
#include <string.h>
#include "rcglue.h"
"""


def write_if_changed(path, text):
    if os.path.exists(path) and open(path, encoding="utf-8").read() == text:
        return
    with open(path, "w", encoding="utf-8", newline="\n") as o:
        o.write(text)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("out")
    ap.add_argument("--manifest", required=True)
    ap.add_argument("--protos", required=True)
    ap.add_argument("--list", required=True)
    a = ap.parse_args()
    man = json.load(open(a.manifest))
    protos = json.load(open(a.protos))["files"]
    sources = [l.split("\t")[0] for l in open(a.list, encoding="utf-8") if l.strip()]
    os.makedirs(a.out, exist_ok=True)
    report = []

    translated = {f["name"]: f for f in man["functions"]}
    native_defs = {}          # global name -> source
    for src in sources:
        for d in protos.get(src, {}).get("defs", []):
            if not d.get("static") and not d.get("in_header"):
                native_defs[d["name"]] = src
    both = sorted(set(native_defs) & {n for n, f in translated.items() if f["global"]})
    if both:
        report.append("defined both in C and translated (native wins): " + " ".join(both))

    # ---- wrappers
    seen_global = set()
    for i, src in enumerate(sources):
        data = protos.get(src)
        out = [HDR.replace('#include "rcglue.h"', ""), f'#include "{src.replace(chr(92), "/")}"', "",
               '#include "rcglue.h"', ""]
        table = []
        for d in (data or {}).get("defs", []):
            if d.get("in_header") or d.get("inline"):
                continue
            name = d["name"]
            if d.get("static"):
                cname = f"ad_s_{cid(name)}"
            else:
                if name in seen_global:
                    continue
                seen_global.add(name)
                cname = f"ad_{cid(name)}"
            body = adapter(name, d, cname, report)
            if body is None:
                continue
            out.append(body)
            table.append((name, cname))
        if table:
            out.append("static const RcDispatch rc_tab_[] = {")
            for name, cname in table:
                out.append(f"    {{ (unsigned)(uintptr_t){name}, {cname} }},")
            out.append("};")
            out.append("__attribute__((constructor)) static void rc_reg_(void) { "
                       "rc_register(rc_tab_, sizeof rc_tab_ / sizeof rc_tab_[0]); }")
        write_if_changed(os.path.join(a.out, f"w_{i:03d}_{cid(os.path.basename(src))}.c"), "\n".join(out) + "\n")

    # wrappers of sources that left the list (or were renumbered)
    keep = {f"w_{i:03d}_{cid(os.path.basename(src))}.c" for i, src in enumerate(sources)}
    for n in os.listdir(a.out):
        if n.startswith("w_") and n not in keep:
            os.remove(os.path.join(a.out, n))

    # ---- native entries of translated functions, typed by the C declarations
    decls = defaultdict(list)
    for src in sources:
        for d in protos.get(src, {}).get("decls", []):
            decls[d["name"]].append(d)
    ent = [HDR, ""]
    tab = []
    for f in man["functions"]:
        name = f["name"]
        if f["global"]:
            if name in native_defs:
                continue
            host = name
            cands = decls.get(name)
            pr = None
            if cands:
                cnt = Counter(json.dumps({k: c[k] for k in ("ret", "params", "variadic")}, sort_keys=True) for c in cands)
                if len(cnt) > 1:
                    report.append(f"entry {name}: {len(cnt)} different declarations, using the most common")
                # the declaration with the most parameters wins: a C file that
                # declares (void) relies on registers set by its caller (DS)
                best = json.loads(max(cnt, key=lambda k: (len(json.loads(k)["params"]), cnt[k])))
                pr = dict(best, type=cands[0]["type"], noproto=False)
        else:
            host = f"rcn_{cid(f['file'])}__{cid(name)}"
            pr = None
        ent.append(f"void {f['body']}(void);")
        ent.append(entry(name, host, f["body"], pr, report))
        tab.append((host, f["body"]))
    ent.append("static const RcDispatch rc_entries_[] = {")
    for host, body in tab:
        ent.append(f"    {{ (unsigned)(uintptr_t){host}, {body} }},")
    # Also by DS address, for the functions of the main ARM9 program: some
    # tables of the asm are raw bytes (".byte 0xF5, 0x22, 0x04, 0x02"), not
    # ".word sub_020422F4", so the game calls the DS address (e.g. the
    # script-command table UNK_020F4270, scrcmd_9.s). The DS RAM range
    # (0x02000000-0x023FFFFF) never holds a host function, so the two kinds
    # of keys cannot collide. Overlay functions share their DS addresses
    # with other overlays: not registered.
    for f in man["functions"]:
        if f.get("module") == "main" and f.get("addr"):
            ent.append(f"    {{ 0x{f['addr'] & ~1:08X}u, {f['body']} }},")
    ent.append("};")
    ent.append("__attribute__((constructor)) static void rc_reg_entries_(void) { "
               "rc_register(rc_entries_, sizeof rc_entries_ / sizeof rc_entries_[0]); }")
    ovl = [f for f in man["functions"] if f.get("addr") and re.fullmatch(r"ovl\d+", f.get("module", ""))]
    ent.append("static const RcOvlDispatch rc_ovl_entries_[] = {")
    for f in ovl:
        ent.append(f"    {{ 0x{f['addr'] & ~1:08X}u, {int(f['module'][3:])}u, {f['body']} }},")
    if not ovl:
        ent.append("    { 0u, 0u, 0 },")
    ent.append("};")
    ent.append("__attribute__((constructor)) static void rc_reg_ovl_entries_(void) { "
               "rc_register_overlays(rc_ovl_entries_, sizeof rc_ovl_entries_ / sizeof rc_ovl_entries_[0]); }")
    write_if_changed(os.path.join(a.out, "entries.c"), "\n".join(ent) + "\n")

    calls = {n for n, u in man["refs"].items() if "call" in u}
    write_if_changed(os.path.join(a.out, "natives.txt"),
                     "\n".join(sorted(calls - set(translated) | (calls & set(native_defs)))) + "\n")
    missing = sorted(n for n in calls if n not in translated and n not in native_defs)
    write_if_changed(os.path.join(a.out, "report.txt"),
                     "\n".join(report) + "\n\n# called by the translated code, defined nowhere in C:\n"
                     + "\n".join(missing) + "\n")
    print(f"glue: {len(sources)} wrappers, {len(tab)} native entries, {len(report)} notes, "
          f"{len(missing)} calls without a C definition")


if __name__ == "__main__":
    main()
