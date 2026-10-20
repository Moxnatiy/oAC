#!/usr/bin/env python3
"""Which ini key lands in which field: read off a function's disassembly.

    tools/ini_keymap.py "Game Files/acs.exe" ghidra_projects/decomp/x.asm [--function "Tyre::init"]

The disassembly is DisassembleByName.java's output. For every INIReader /
ACINIReader getter call, the last wide-string literal loaded before it (LEA of
an address holding UTF-16 text) is taken as the key, the one before that as
the section when it is upper case, and the first store of a float/int
register to `[reg + off]` after the call is taken as the destination. Also
lists immediate stores (defaults). A reading aid — every row is to be checked
in the decompilation before it goes into docs/ (stores through other
pointers, or a value transformed before it is stored, show up as gaps).
"""
import argparse
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from pe_info import PE  # noqa: E402


def wstr(pe, va):
    off = pe.rva_to_off(va - pe.image_base)
    if off is None:
        return None
    end = off
    while end + 1 < len(pe.data) and pe.data[end:end + 2] != b"\0\0":
        end += 2
        if end - off > 200:
            return None
    try:
        s = pe.data[off:end].decode("utf-16-le")
    except UnicodeDecodeError:
        return None
    return s if s and all(32 <= ord(c) < 127 for c in s) else None


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("pe")
    ap.add_argument("asm")
    ap.add_argument("--function")
    args = ap.parse_args()
    with open(args.pe, "rb") as f:
        pe = PE(f.read())
    lines = open(args.asm).read().splitlines()
    if args.function:
        start = next(i for i, l in enumerate(lines) if l.startswith("// ==== %s @" % args.function))
        end = next((i for i in range(start + 1, len(lines)) if lines[i].startswith("// ====")), len(lines))
        lines = lines[start:end]
    strings = []
    pending = None
    for l in lines:
        m = re.search(r"LEA R(?:8|DX|CX|9),\[(0x14[0-9a-f]+)\]", l)
        if m:
            s = wstr(pe, int(m.group(1), 16))
            if s:
                strings.append(s)
        if re.search(r"INIReader::(get\w+|hasKey|hasSection)", l):
            name = re.search(r"INIReader::(\w+)", l).group(1)
            key = strings[-1] if strings else "?"
            sec = strings[-2] if len(strings) > 1 else "?"
            pending = (sec, key, name)
            if name in ("hasKey", "hasSection"):
                print("%-14s %-28s %-12s" % (sec, key, name))
                pending = None
            strings = []
        m2 = re.search(r"(MOVSS|MOV|MOVSD) (?:dword|qword) ptr \[(R\w+) \+ (0x[0-9a-f]+)\],(XMM\d+|E[A-Z]X|R\d+D)", l)
        if m2 and pending:
            print("%-14s %-28s %-12s -> [%s+%s]" % (pending[0], pending[1], pending[2], m2.group(2), m2.group(3)))
            pending = None
        m3 = re.search(r"MOV dword ptr \[(R\w+) \+ (0x[0-9a-f]+)\],(0x[0-9a-f]+)$", l)
        if m3:
            print("%-14s %-28s %-12s -> [%s+%s] = 0x%s" % ("", "(immediate)", "", m3.group(1), m3.group(2), m3.group(3)[2:]))
    return 0


if __name__ == "__main__":
    sys.exit(main())
