#!/usr/bin/env python3
"""The functions of one or more of acs.exe's libraries, for yebis_oracle's
`trace` (which functions a case reaches) and for naming its result.

    tools/yebis_oracle/functions.py <acs.pdb> <out> [library ...]        # "va size name" per line
    tools/yebis_oracle/functions.py <acs.pdb> --name <hits> [library ...] # the hit list with names

The library defaults to ppfx_dx11_x64 (YEBIS). A function is a public code
symbol of acs.pdb; its library is the object the DBI's section
contributions put at its address (tools/coverage.py). Names folded onto one
address (identical COMDAT folding) are listed once, with every name.
"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
from coverage import functions  # noqa: E402
from pdbfile import PDB  # noqa: E402


def collect(pdb_path, libs):
    by_va = {}
    for f in functions(PDB(pdb_path)):
        if f["lib"] in libs:
            e = by_va.setdefault(f["va"], {"size": f["size"], "names": []})
            e["names"].append(f["pretty"] or f["name"])
    return by_va


def name_stacks(pdb_path, stacks, log_path, first, last):
    """`--stacks <log.stacks> <log> <from> <to>`: each log line in the range
    with the functions on its stack, outermost last."""
    import bisect
    fs = sorted(functions(PDB(pdb_path)), key=lambda f: f["va"])
    starts = [f["va"] for f in fs]
    log = open(log_path, encoding="utf-8", errors="replace").read().replace("\r", "").split("\n")
    for line in open(stacks):
        p = line.split()
        n = int(p[0])
        if not first <= n <= last:
            continue
        names = []
        for a in p[1:]:
            va = int(a, 16)
            i = bisect.bisect_right(starts, va) - 1
            names.append((fs[i]["pretty"] or fs[i]["name"]) if i >= 0 else a)
        print(f"{n}: {log[n - 1][:110]}")
        print("    " + " < ".join(names))


def main():
    args = sys.argv[1:]
    if len(args) >= 5 and args[1] == "--stacks":
        name_stacks(args[0], args[2], args[3], int(args[4]), int(args[5]) if len(args) > 5 else 10**9)
        return
    if len(args) >= 3 and args[1] == "--name":
        pdb_path, hits = args[0], args[2]
        libs = set(args[3:]) or {"ppfx_dx11_x64"}
        by_va = collect(pdb_path, libs)
        for line in open(hits):
            p = line.split()
            if not p:
                continue
            va = int(p[0], 16)
            e = by_va.get(va)
            print(" ".join(p), " | ".join(e["names"]) if e else "?", e["size"] if e else 0)
        return
    pdb_path, out = args[0], args[1]
    libs = set(args[2:]) or {"ppfx_dx11_x64"}
    by_va = collect(pdb_path, libs)
    with open(out, "w") as f:
        for va in sorted(by_va):
            f.write("%x %d %s\n" % (va, by_va[va]["size"], " | ".join(by_va[va]["names"])))
    print(f"{len(by_va)} functions, {sum(e['size'] for e in by_va.values())} bytes")


if __name__ == "__main__":
    main()
