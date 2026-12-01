#!/usr/bin/env python3
"""A reading aid for the GameObject tree: in a DecompileByName.java file,
every `GameObject::addGameObject<…>(parent, child)` line of each function,
with its parent expression and the class of the nearest constructor call
before it (`X::X(`) — the object being added, as a candidate.

    tools/tree_adds.py <decompiled.c> [function substring]

addGameObject is one folded body for 115 types (0x140191cf0), so the
decompiler's template argument (`<CameraFacing>`) says nothing; the child's
class is the constructor that made the pointer. The candidate is what the
nearest constructor line says: check every line whose constructor does
not return the pointer passed (the "?" mark), and the branch it sits in —
the order of the lines is the order of the source, not of every run.
"""
import re
import sys

ADD = re.compile(r"GameObject::addGameObject<\w+>\(\s*\(GameObject \*\)([^,]+),\s*\(\w+ \*\)(\w+)\)")
CTOR_BARE = re.compile(r"((?:\w+::)*(\w+))::\2\s*(?:\(|$)")
HEADER = re.compile(r"^// ==== (.*) @ (\w+) ====")


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        return 2
    want = sys.argv[2] if len(sys.argv) > 2 else None
    func, lines = None, []
    out = []

    def flush():
        if func and (want is None or want in func):
            n = 0
            for i, line in enumerate(lines):
                m = ADD.search(line)
                if not m:
                    continue
                n += 1
                parent, var = m.group(1).strip(), m.group(2)
                cls, mark = "?", "?"
                # The nearest constructor line above; "?" when it is more
                # than a few lines up (something else may sit between).
                for j in range(i - 1, max(i - 60, -1), -1):
                    b = CTOR_BARE.search(lines[j])
                    if b and "~" not in lines[j]:
                        cls, mark = b.group(1), ("" if i - j <= 8 else "?")
                        break
                indent = len(line) - len(line.lstrip())
                out.append(f"{n:3} L{i:<5} depth{indent // 2:<3} parent={parent:<28} {cls}{mark}")
            print(f"## {func}")
            print("\n".join(out) if out else "   (none)")
            out.clear()

    for raw in open(sys.argv[1], errors="ignore"):
        h = HEADER.match(raw)
        if h:
            flush()
            func, lines = h.group(1), []
            continue
        lines.append(raw.rstrip("\n"))
    flush()
    return 0


if __name__ == "__main__":
    sys.exit(main())
