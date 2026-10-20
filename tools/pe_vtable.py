#!/usr/bin/env python3
"""A class's vtable: every slot's offset, target address and the public symbol there.

    tools/pe_vtable.py "Game Files/acs.exe" "Game Files/acs.pdb" PhysicsCore
    tools/pe_vtable.py "Game Files/acs.exe" "Game Files/acs.pdb" PhysicsCore --slots 0x28 0x30

Finds the vtable by its public `??_7<Class>@@6B@` and reads slots until a
value that is not in the code section. For resolving `(**(code **)(*p + 0x30))`
in a decompilation to a function. Names are the decorated publics; a target
with no public symbol is shown with the nearest public before it.
"""
import argparse
import bisect
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from pdbfile import PDB  # noqa: E402
from pe_info import PE  # noqa: E402


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("pe")
    ap.add_argument("pdb")
    ap.add_argument("cls")
    ap.add_argument("--slots", nargs="*", help="only these slot offsets")
    args = ap.parse_args()
    with open(args.pe, "rb") as f:
        pe = PE(f.read())
    pdb = PDB(args.pdb)
    sections = pdb.sections()
    syms = []
    for name, seg, off, flags in pdb.publics():
        if 1 <= seg <= len(sections):
            syms.append((pe.image_base + sections[seg - 1][1] + off, name))
    syms.sort()
    addrs = [s[0] for s in syms]
    want = "??_7%s@@6B@" % args.cls
    vt = next((a for a, n in syms if n == want), None)
    if vt is None:
        print("no %s" % want)
        return 1
    print("vtable %s at 0x%x" % (want, vt))
    text = next(s for s in pe.sections if s[0] == ".text")
    lo, hi = pe.image_base + text[1], pe.image_base + text[1] + text[2]
    only = {int(s, 0) for s in args.slots} if args.slots else None
    slot = 0
    while True:
        off = pe.rva_to_off(vt + slot - pe.image_base)
        (target,) = struct.unpack_from("<Q", pe.data, off)
        if not (lo <= target < hi):
            break
        if only is None or slot in only:
            i = bisect.bisect_right(addrs, target) - 1
            name = syms[i][1] if i >= 0 else "?"
            exact = i >= 0 and addrs[i] == target
            print("  +0x%-4x 0x%x  %s%s" % (slot, target, name, "" if exact else " (+0x%x)" % (target - addrs[i])))
        slot += 8
    return 0


if __name__ == "__main__":
    sys.exit(main())
