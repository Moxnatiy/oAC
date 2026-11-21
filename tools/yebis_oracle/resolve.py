#!/usr/bin/env python3
"""A yebis_oracle script with symbol names turned into acs.exe addresses.

    tools/yebis_oracle/resolve.py <acs.pdb> <script.in> <script.out>

In `call <label> <function> ...` the function may be written as
`Class::method` (or `NS::Class::method`) — it must then name exactly one
public of acs.pdb — or as a mangled name (`?SetGlareShape@IPfxBaseContext@PPFX@@QEAAJW4EPFX_GLARESHAPE@2@@Z`)
for an overload; a `0x…` address is kept as it is. Everything else passes
through unchanged.
"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
from pdbfile import PDB  # noqa: E402

BASE = 0x140000000


def main():
    pdb = PDB(sys.argv[1])
    sections = pdb.sections()
    by_name = {}
    for name, seg, off, flags in pdb.publics():
        if 1 <= seg <= len(sections) and flags & 2:
            by_name[name] = BASE + sections[seg - 1][1] + off
    out = []
    for line in open(sys.argv[2]):
        parts = line.split()
        # call <label> <function> …  |  watch <function> <label> …
        at = 2 if len(parts) >= 3 and parts[0] == "call" else 1 if len(parts) >= 3 and parts[0] == "watch" else 0
        if at and not parts[at].startswith("0x"):
            fn = parts[at]
            if fn.startswith("?"):
                if fn not in by_name:
                    sys.exit(f"no public {fn}")
                va = by_name[fn]
            else:
                scope = fn.split("::")
                prefix = "?" + "@".join(reversed(scope)) + "@@"
                hits = [n for n in by_name if n.startswith(prefix)]
                if len(hits) != 1:
                    sys.exit(f"{fn}: {len(hits)} publics {hits[:4]} — write the mangled name")
                va = by_name[hits[0]]
            parts[at] = "0x%x" % va
            line = " ".join(parts) + "\n"
        out.append(line)
    open(sys.argv[3], "w").write("".join(out))


if __name__ == "__main__":
    main()
