#!/usr/bin/env python3
"""Public symbols of a PDB with their virtual addresses.

    tools/pdb_sym.py "Game Files/acs.pdb" 'PhysicsEngine::'      # substring of the undecorated-ish name
    tools/pdb_sym.py "Game Files/acs.pdb" --address 0x140123456  # which public covers this address

Names are the decorated (mangled) public names; the substring is matched against
them as they are, so `PhysicsEngine` finds `?step@PhysicsEngine@@...`.
The image base defaults to acs.exe's 0x140000000.
"""
import argparse
import bisect
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from pdbfile import PDB  # noqa: E402


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("pdb")
    ap.add_argument("substring", nargs="?")
    ap.add_argument("--address", help="find the public at or before this VA")
    ap.add_argument("--base", default="0x140000000")
    args = ap.parse_args()
    base = int(args.base, 0)
    pdb = PDB(args.pdb)
    sections = pdb.sections()
    syms = []
    for name, seg, off, flags in pdb.publics():
        if 1 <= seg <= len(sections):
            syms.append((base + sections[seg - 1][1] + off, name, flags))
    syms.sort()
    if args.address:
        va = int(args.address, 0)
        i = bisect.bisect_right([s[0] for s in syms], va) - 1
        if i >= 0:
            print("0x%x  %s  (+0x%x)" % (syms[i][0], syms[i][1], va - syms[i][0]))
        return 0
    needle = (args.substring or "").replace("::", "@")
    if "@" in needle:
        # 'Class@method' in mangled form is 'method@Class'
        parts = needle.split("@")
        needle = "@".join(reversed([p for p in parts if p]))
    for va, name, flags in syms:
        if needle in name:
            print("0x%x  %s%s" % (va, name, "  [code]" if flags & 2 else ""))
    return 0


if __name__ == "__main__":
    sys.exit(main())
