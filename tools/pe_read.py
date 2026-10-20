#!/usr/bin/env python3
"""Read a constant out of a PE by virtual address.

    tools/pe_read.py "Game Files/acs.exe" 0x1404ef5fc --wchar        # one UTF-16 code unit
    tools/pe_read.py "Game Files/acs.exe" 0x1404ef750 --wstr         # NUL-terminated UTF-16
    tools/pe_read.py "Game Files/acs.exe" 0x1404f5c68 --str          # NUL-terminated bytes
    tools/pe_read.py "Game Files/acs.exe" 0x1404ef5fc --f32 --f64 --hex 16
    tools/pe_read.py "Game Files/acs.exe" 0x1 0x2 0x3 --wchar        # several addresses

For the constants a decompiler shows only as labels (`u__`, `__real@...`).
Standard library only.
"""
import argparse
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from pe_info import PE  # noqa: E402


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("pe")
    ap.add_argument("va", nargs="+")
    ap.add_argument("--wchar", action="store_true")
    ap.add_argument("--wstr", action="store_true")
    ap.add_argument("--str", action="store_true")
    ap.add_argument("--f32", action="store_true")
    ap.add_argument("--f64", action="store_true")
    ap.add_argument("--i32", action="store_true")
    ap.add_argument("--hex", type=int, metavar="N")
    args = ap.parse_args()
    with open(args.pe, "rb") as f:
        pe = PE(f.read())
    d = pe.data
    for text in args.va:
        va = int(text, 0)
        off = pe.rva_to_off(va - pe.image_base)
        if off is None:
            print("0x%x: not in any section" % va)
            continue
        out = ["0x%x (%s)" % (va, pe.section_of(va - pe.image_base))]
        if args.wchar:
            (c,) = struct.unpack_from("<H", d, off)
            out.append("wchar 0x%04x %r" % (c, chr(c)))
        if args.wstr:
            end = off
            while d[end:end + 2] != b"\0\0":
                end += 2
            out.append("wstr %r" % d[off:end].decode("utf-16-le", "replace"))
        if args.str:
            end = d.index(b"\0", off)
            out.append("str %r" % d[off:end].decode("latin-1"))
        if args.f32:
            out.append("f32 %r" % struct.unpack_from("<f", d, off))
        if args.f64:
            out.append("f64 %r" % struct.unpack_from("<d", d, off))
        if args.i32:
            out.append("i32 %d" % struct.unpack_from("<i", d, off))
        if args.hex:
            out.append("hex " + d[off:off + args.hex].hex())
        print("  ".join(out))


if __name__ == "__main__":
    sys.exit(main())
