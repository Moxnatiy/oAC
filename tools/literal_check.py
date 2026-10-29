#!/usr/bin/env python3
"""Check the floating-point literals in src/ against the binary's own constants.

    tools/literal_check.py "Game Files/acs.pdb" src tools --pe "Game Files/acs.exe" \
        --exclude src/core/src/msvcrt_math.cpp                     # near misses
    tools/literal_check.py "Game Files/acs.pdb" src --absent 5     # also literals of >= 5
                                                                    # significant digits found nowhere

MSVC names every float and double constant it emits `__real@<bits>` in the
PDB's publics (`__real@3dd0da0b` is the float 0.101978384f). A literal in our
code whose bits are not among them, while a constant 1..4 ulp away is, is
almost always a decimal written with too few digits: `0.10197838f` rounds to
0x3dd0da0a, the binary's constant is 0x3dd0da0b (found 2026-10-28 in
Car::step's accG). `f`-suffixed literals are compared with the float
constants, the rest with the doubles. Comments are skipped. A constant the
compiler put in an instruction as an immediate (`MOV dword ptr [RDI+0x850],
0x3e23d70a`, Tyre::Tyre's 0.16f) has no `__real@`: with `--pe`, a literal
whose bytes occur in `.text` counts as found (a heuristic: the bytes may be
anything else there too). msvcrt_math.cpp's constants are the CRT's, not
acs.exe's: `--exclude` it.

Standard library only.
"""
import argparse
import os
import re
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from pdbfile import PDB  # noqa: E402
from pe_info import PE  # noqa: E402

LITERAL = re.compile(r"(?<![\w.])((?:\d+\.\d*|\.\d+)(?:[eE][+-]?\d+)?|\d+[eE][+-]?\d+)([fF]?)(?![\w.])")


def strip_comment(line, in_block):
    out = []
    i = 0
    while i < len(line):
        if in_block:
            end = line.find("*/", i)
            if end < 0:
                return "".join(out), True
            i = end + 2
            in_block = False
        elif line.startswith("//", i):
            break
        elif line.startswith("/*", i):
            in_block = True
            i += 2
        elif line[i] == '"':
            end = i + 1
            while end < len(line) and line[end] != '"':
                end += 2 if line[end] == "\\" else 1
            out.append(" ")
            i = end + 1
        else:
            out.append(line[i])
            i += 1
    return "".join(out), in_block


def f32_bits(text):
    return struct.unpack("<I", struct.pack("<f", float(text)))[0]


def f64_bits(text):
    return struct.unpack("<Q", struct.pack("<d", float(text)))[0]


def significant_digits(text):
    mantissa = re.split(r"[eE]", text)[0].replace(".", "").lstrip("0")
    return len(mantissa.rstrip("0")) if mantissa else 0


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("pdb")
    ap.add_argument("paths", nargs="+")
    ap.add_argument("--ulp", type=int, default=4, help="the largest gap reported as a near miss")
    ap.add_argument("--absent", type=int, metavar="DIGITS",
                    help="also list literals of at least DIGITS significant digits found nowhere")
    ap.add_argument("--pe", help="the exe: a literal whose bytes occur in .text counts as an immediate")
    ap.add_argument("--exclude", action="append", default=[], help="a file to skip (repeatable)")
    args = ap.parse_args()

    text_bytes = b""
    if args.pe:
        with open(args.pe, "rb") as f:
            pe = PE(f.read())
        for name, _va, vsize, rptr, rsize, _chars in pe.sections:
            if name == ".text":
                text_bytes = pe.data[rptr:rptr + min(vsize, rsize)]

    def immediate(bits, width):
        return bool(text_bytes) and bits.to_bytes(width // 2, "little") in text_bytes

    floats, doubles = set(), set()
    for name, _seg, _off, _flags in PDB(args.pdb).publics():
        if name.startswith("__real@"):
            h = name[len("__real@"):]
            (floats if len(h) == 8 else doubles).add(int(h, 16))

    files = []
    for p in args.paths:
        if os.path.isfile(p):
            files.append(p)
        for root, _dirs, names in os.walk(p):
            files += [os.path.join(root, n) for n in names if n.endswith((".cpp", ".h"))]
    excluded = {os.path.normpath(p) for p in args.exclude}

    near = absent = checked = 0
    for path in sorted(f for f in files if os.path.normpath(f) not in excluded):
        in_block = False
        with open(path, encoding="utf-8") as f:
            for lineno, raw in enumerate(f, 1):
                code, in_block = strip_comment(raw, in_block)
                for m in LITERAL.finditer(code):
                    text, suffix = m.group(1), m.group(2)
                    if float(text) == 0.0:
                        continue
                    checked += 1
                    if suffix:
                        bits, table, width = f32_bits(text), floats, 8
                    else:
                        bits, table, width = f64_bits(text), doubles, 16
                    if bits in table or immediate(bits, width):
                        continue
                    hit = next((k for d in range(1, args.ulp + 1) for k in (d, -d) if bits + k in table), None)
                    if hit is not None:
                        near += 1
                        print("%s:%d  %s%s  0x%0*x  binary has __real@%0*x (%+d ulp)"
                              % (path, lineno, text, suffix, width, bits, width, bits + hit, hit))
                    elif args.absent and significant_digits(text) >= args.absent:
                        absent += 1
                        print("%s:%d  %s%s  0x%0*x  not among the binary's constants"
                              % (path, lineno, text, suffix, width, bits))
    print("%d literals checked: %d near misses%s"
          % (checked, near, ", %d absent" % absent if args.absent else ""), file=sys.stderr)
    return 1 if near else 0


if __name__ == "__main__":
    sys.exit(main())
