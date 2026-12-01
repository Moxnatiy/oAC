#!/usr/bin/env python3
"""What a set of functions calls, and which of those callees have no port:
Callees.java's output annotated with coverage.py's library, size, read and
ported marks.

    tools/callee_status.py <acs.pdb> <callees.txt> [--missing] [--skip-libs CRT,STL]

Per caller: its direct callees (library, size, read / ported) and its
indirect calls (the instruction, to resolve by hand). --missing keeps only
the callees not ported. The tail sums the distinct unported callees per
library. Library code (rule 15) is listed with its library name, so it can
be told apart from Kunos's own.
"""
import collections
import pathlib
import re
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import coverage  # noqa: E402
from pdbfile import PDB  # noqa: E402

ROOT = coverage.ROOT


def main():
    if len(sys.argv) < 3:
        print(__doc__)
        return 2
    pdb = PDB(sys.argv[1])
    text = pathlib.Path(sys.argv[2]).read_text().splitlines()
    args = sys.argv[3:]
    missing_only = "--missing" in args
    skip = set(args[args.index("--skip-libs") + 1].split(",")) if "--skip-libs" in args else set()

    funcs = coverage.functions(pdb)
    coverage.mark(funcs, *coverage.citations([ROOT / "docs"], {".md"}), "read")
    coverage.mark(funcs, *coverage.citations([ROOT / "src", ROOT / "tools"], {".cpp", ".h", ".c"}), "ported")
    by_va = {}
    for f in funcs:
        prev = by_va.get(f["va"])
        # Folded functions share an address: keep the marked / larger one.
        if prev is None or (bool(f.get("ported")), f["size"]) > (bool(prev.get("ported")), prev["size"]):
            by_va[f["va"]] = f

    def status(va):
        f = by_va.get(va)
        if f is None:
            return None
        return f

    unported = {}
    for line in text:
        m = re.match(r"F (\w+) (.*)", line)
        if m:
            va = int(m.group(1), 16)
            f = status(va)
            mark = "ported" if f and f.get("ported") else ("read" if f and f.get("read") else "-")
            print(f"\n## 0x{va:x} {m.group(2)} [{mark}]")
            continue
        m = re.match(r"\s+C (\w+) (\w+) (.*)", line)
        if m:
            va = int(m.group(2), 16)
            f = status(va)
            lib = f["lib"] if f else "?"
            if lib in skip:
                continue
            ported = bool(f and f.get("ported"))
            read = bool(f and (f.get("read") or ported))
            if not ported:
                unported[va] = (lib, f["size"] if f else 0, (f["pretty"] if f else None) or m.group(3), read)
            if missing_only and ported:
                continue
            tag = "P" if ported else ("r" if read else " ")
            print(f"  [{tag}] 0x{va:x} {lib:<16} {f['size'] if f else 0:>6}  {(f['pretty'] if f else None) or m.group(3)}")
            continue
        m = re.match(r"\s+I (\w+) (.*)", line)
        if m:
            print(f"  [I] at {m.group(1)}: {m.group(2)}")

    per_lib = collections.defaultdict(lambda: [0, 0])
    for lib, size, _, _ in unported.values():
        per_lib[lib][0] += 1
        per_lib[lib][1] += size
    print("\n## distinct unported callees by library")
    for lib, (n, size) in sorted(per_lib.items(), key=lambda kv: -kv[1][1]):
        print(f"  {lib:<20} {n:>4} functions {size:>8} bytes")
    return 0


if __name__ == "__main__":
    sys.exit(main())
