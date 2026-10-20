#!/usr/bin/env python3
"""Does a PDB match its PE; the type count; the module list (the engine's source tree).

    tools/pdb_info.py "Game Files/acs.exe" "Game Files/acs.pdb"
    tools/pdb_info.py "Game Files/acs.exe" "Game Files/acs.pdb" --modules
    tools/pdb_info.py "Game Files/acs.exe" "Game Files/acs.pdb" --libraries

--libraries groups the modules by the .lib they came from (the object path's
library), which is the engine's library list.
"""
import argparse
import collections
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from pdbfile import PDB  # noqa: E402
from pe_info import PE  # noqa: E402


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("pe")
    ap.add_argument("pdb")
    ap.add_argument("--modules", action="store_true", help="print every module: name and object/library")
    ap.add_argument("--libraries", action="store_true", help="print each library with its object files")
    args = ap.parse_args()

    with open(args.pe, "rb") as f:
        pe = PE(f.read())
    rsds = pe.rsds()
    pdb = PDB(args.pdb)
    info = pdb.info()
    dbi = pdb.dbi()
    print("PE RSDS:  guid %s age %d path %s" % rsds if rsds else "PE RSDS: none")
    print("PDB info: guid %s age %d (DBI age %d), version %d" % (info["guid"], info["age"], dbi["age"], info["version"]))
    match = rsds is not None and rsds[0] == info["guid"] and rsds[1] == dbi["age"]
    print("match: %s" % ("yes" if match else "NO"))
    print("streams: %d, block size %d" % (len(pdb.streams), pdb.block_size))
    print("type records: %d" % pdb.type_count())
    print("modules: %d" % len(dbi["modules"]))
    print("publics: %d" % len(pdb.publics()))

    if args.modules:
        for m in dbi["modules"]:
            print("%s\t%s" % (m["name"], m["obj"]))
    if args.libraries:
        libs = collections.OrderedDict()
        for m in dbi["modules"]:
            lib = m["obj"] if m["obj"] != m["name"] else "(objects linked directly)"
            libs.setdefault(lib, []).append(m["name"].replace("\\", "/").split("/")[-1])
        for lib, objs in libs.items():
            print("%s (%d)" % (lib, len(objs)))
            for o in objs:
                print("    " + o)


if __name__ == "__main__":
    sys.exit(main())
