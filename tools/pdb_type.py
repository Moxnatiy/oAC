#!/usr/bin/env python3
"""One class's layout from a PDB, as a notes table: offset, size, type, name.

    tools/pdb_type.py "Game Files/acs.pdb" PhysicsEngine
    tools/pdb_type.py "Game Files/acs.pdb" Car --methods
    tools/pdb_type.py "Game Files/acs.pdb" --list 'Tyre'      # names containing 'Tyre'

Prints markdown, ready for docs/. Base classes, the vtable pointer, every data
member (static ones marked), and with --methods every method with its signature.
"""
import argparse
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pdbfile as P  # noqa: E402


def layout(pdb, name, methods):
    ti = pdb.udt_by_name().get(name)
    if ti is None:
        print("no complete type named %r (try --list)" % name, file=sys.stderr)
        return 1
    u = pdb.udt(ti)
    kind = {P.LF_CLASS: "class", P.LF_STRUCTURE: "struct", P.LF_UNION: "union", P.LF_ENUM: "enum"}[u["kind"]]
    print("### `%s` (%s, size 0x%x = %d, type index 0x%x)" % (name, kind, u["size"], u["size"], ti))
    print()
    fields = pdb.fields(u["fields"]) if u["fields"] else []
    if u["kind"] == P.LF_ENUM:
        print("| value | name |")
        print("|---|---|")
        for f in fields:
            print("| %d | `%s` |" % (f["value"], f["name"]))
        return 0
    print("| offset | size | type | name |")
    print("|---|---|---|---|")
    for f in fields:
        leaf = f["leaf"]
        if leaf == P.LF_BCLASS:
            print("| 0x%x | 0x%x | `%s` | *(base class)* |" % (f["offset"], pdb.size_of(f["type"]), pdb.type_name(f["type"])))
        elif leaf in (P.LF_VBCLASS, P.LF_IVBCLASS):
            print("| — | — | `%s` | *(virtual base)* |" % pdb.type_name(f["type"]))
        elif leaf == P.LF_VFUNCTAB:
            print("| 0x0 | 0x8 | vtable | *(vfptr)* |")
        elif leaf == P.LF_MEMBER:
            print("| 0x%x | 0x%x | `%s` | `%s` |" % (f["offset"], pdb.size_of(f["type"]), pdb.type_name(f["type"]), f["name"]))
        elif leaf == P.LF_STMEMBER:
            print("| static | 0x%x | `%s` | `%s` |" % (pdb.size_of(f["type"]), pdb.type_name(f["type"]), f["name"]))
    if methods:
        print()
        print("| method | signature | virtual |")
        print("|---|---|---|")
        for f in fields:
            if f["leaf"] == P.LF_ONEMETHOD:
                entries = [(f["attr"], f["type"], f.get("vbaseoff"))]
            elif f["leaf"] == P.LF_METHOD:
                entries = pdb.methods(f["mlist"])
            else:
                continue
            for attr, typ, vb in entries:
                mprop = (attr >> 2) & 7
                virt = {1: "virtual", 2: "static", 3: "friend", 4: "intro virtual @0x%x" % (vb or 0),
                        5: "pure virtual", 6: "intro pure virtual @0x%x" % (vb or 0)}.get(mprop, "")
                print("| `%s` | `%s` | %s |" % (f["name"], pdb.signature(typ), virt))
    nested = [f for f in fields if f["leaf"] == P.LF_NESTTYPE]
    if nested:
        print()
        print("Nested types: " + ", ".join("`%s`" % f["name"] for f in nested))
    return 0


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("pdb")
    ap.add_argument("name", nargs="?")
    ap.add_argument("--methods", action="store_true")
    ap.add_argument("--list", metavar="SUBSTRING", help="list complete type names containing SUBSTRING")
    args = ap.parse_args()
    pdb = P.PDB(args.pdb)
    if args.list is not None:
        for n in sorted(pdb.udt_by_name()):
            if args.list in n:
                print(n)
        return 0
    if not args.name:
        ap.error("a type name is needed")
    return layout(pdb, args.name, args.methods)


if __name__ == "__main__":
    sys.exit(main())
