#!/usr/bin/env python3
"""How much of acs.exe is read and ported, per engine library and per class.

    tools/coverage.py <acs.pdb> [--classes LIB] [--top N] [--markdown]

Every function is a public code symbol of acs.pdb in .text; its size is the
distance to the next public symbol (an upper bound: padding and unnamed
static functions in between count to it). Its library is the object file the
section contribution stream (DBI) puts at its address.

A function counts as
  * read   — when docs/ cites an address inside it (0x14xxxxxxx) or names it
             as Class::method;
  * ported — when src/ (or third_party/ode for ODE) does the same.
Both are what the notes and the code comments claim (rule 6a): a function
read but never cited is not counted, so the figures are a lower bound of
what is known and exactly what can be checked.

Library code that is identified, not reversed (rule 15) — ODE, the CRT/STL,
FMOD, YEBIS, Steamworks, the DirectX SDK — is listed apart.
"""
import collections
import pathlib
import re
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from pdbfile import PDB  # noqa: E402

IMAGE_BASE = 0x140000000
ROOT = pathlib.Path(__file__).resolve().parent.parent

# The engine's own libraries (CLAUDE.md, "The engine's own source tree"); the
# objects linked directly into acs.exe are reported as "acs".
KUNOS = ["ksPhysicsAC", "ksTyreModel", "ksPhysicsCoreODE", "KunosSim", "kgl", "ksCameraYebis",
         "ksACCamera", "ksNetwork", "ksGame", "SystemApps", "ksGUI", "ksPython", "ksAudioFMOD",
         "ksDI", "ksThreads", "ksParticleSystem", "kml", "ksCommon", "ksSecurity", "acs"]
ODE = "ode_single"


def demangle(name):
    """Class::method for the MSVC names this needs; None for compiler-generated."""
    if not name.startswith("?"):
        return name  # a C function (ODE, the CRT)
    if name.startswith("??_") or name.startswith("??$"):
        return None
    if name.startswith("??0") or name.startswith("??1"):
        scope = name[3:].split("@@")[0].split("@")
        cls = "::".join(reversed(scope))
        return f"{cls}::{'~' if name[2] == '1' else ''}{scope[0]}"
    if name.startswith("??"):
        return None  # operators
    parts = name[1:].split("@@")[0].split("@")
    if len(parts) == 1:
        return parts[0]
    return "::".join(reversed(parts[1:])) + "::" + parts[0]


def library_of(obj):
    m = re.search(r"\\([^\\]+)\.lib$", obj)
    if m:
        return m.group(1)
    return "acs" if obj.lower().endswith(".obj") else obj


def functions(pdb):
    secs = pdb.sections()
    text_va = secs[0][1]
    modules = pdb.dbi()["modules"]
    contrib = sorted((off, size, mod) for sec, off, size, mod in pdb.section_contributions() if sec == 1)
    # S_PUB32 flags: 2 = function (every .text public of acs.pdb has it).
    pubs = sorted((off, name) for name, seg, off, flags in pdb.publics() if seg == 1 and flags & 2)
    out = []
    ci = 0
    for i, (off, name) in enumerate(pubs):
        nxt = pubs[i + 1][0] if i + 1 < len(pubs) else off + 16
        while ci + 1 < len(contrib) and contrib[ci + 1][0] <= off:
            ci += 1
        c_off, c_size, mod = contrib[ci]
        lib = library_of(modules[mod]["obj"]) if c_off <= off < c_off + c_size else "?"
        # a function ends at the next symbol or at the end of its contribution
        end = min(nxt, c_off + c_size) if c_off <= off < c_off + c_size else nxt
        out.append({"va": IMAGE_BASE + text_va + off, "size": max(end - off, 1), "name": name,
                    "pretty": demangle(name), "lib": lib})
    return out


ADDR = re.compile(r"0x(14[0-9a-fA-F]{7})\b")
QUAL = re.compile(r"[A-Za-z_][A-Za-z0-9_]*(?:::[~A-Za-z_][A-Za-z0-9_]*)+")


# A line that says the thing is missing does not count for it.
NEGATIVE = re.compile(r"not (ported|read|reversed|implemented|established|audited)|not yet|absent", re.I)


WORD = re.compile(r"\b_?d[A-Z][A-Za-z0-9_]*\b")  # ODE's C functions: dWorldStep, _dSolveL1, …


# Generated checklists list every function: they are not notes. The register
# of functions not ported (rule 18) names them precisely because they are not.
GENERATED = {"acs-functions.md", "acs-objects.md", "coverage.md", "not-ported.md"}


def citations(paths, suffixes):
    addrs, names = set(), set()
    for base in paths:
        files = [base] if base.is_file() else base.rglob("*")
        for f in files:
            if (f.is_file() and f.suffix in suffixes and f.name not in GENERATED
                    and not f.name.endswith(("-functions.md", "-objects.md"))):
                for line in f.read_text(errors="ignore").splitlines():
                    if NEGATIVE.search(line):
                        continue
                    addrs.update(int(a, 16) for a in ADDR.findall(line))
                    names.update(QUAL.findall(line))
                    names.update(WORD.findall(line))
    return addrs, names


def mark(funcs, addrs, names, key):
    starts = [f["va"] for f in funcs]
    import bisect
    for a in addrs:
        i = bisect.bisect_right(starts, a) - 1
        if i >= 0 and a < funcs[i]["va"] + funcs[i]["size"]:
            funcs[i][key] = True
    for f in funcs:
        p = f["pretty"]
        # Qualified names everywhere; bare C names only for ODE (a bare `step`
        # would match anything).
        if p and ("::" in p or f["lib"] == ODE) and p in names:
            f[key] = True


def table(rows, header):
    lines = ["| " + " | ".join(header) + " |", "|" + "---|" * len(header)]
    lines += ["| " + " | ".join(str(c) for c in r) + " |" for r in rows]
    return "\n".join(lines)


def pct(a, b):
    return f"{100.0 * a / b:.1f} %" if b else "—"


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        return 2
    pdb = PDB(sys.argv[1])
    top = 25
    classes_lib = None
    args = sys.argv[2:]
    for i, a in enumerate(args):
        if a == "--top":
            top = int(args[i + 1])
        if a == "--classes":
            classes_lib = args[i + 1]
    funcs = [f for f in functions(pdb) if f["pretty"]]
    # read: the notes, and ODE's change log (its "audited" list); ported: our
    # code and tools. Upstream ODE's own sources name every ODE function, so
    # they do not count — for ODE "read" means audited against the binary.
    mark(funcs, *citations([ROOT / "docs", ROOT / "third_party" / "ode" / "OPENASETTO_CHANGES.md"], {".md"}), "read")
    mark(funcs, *citations([ROOT / "src", ROOT / "tools"], {".cpp", ".h", ".c"}), "ported")

    by_lib = collections.defaultdict(list)
    for f in funcs:
        by_lib[f["lib"]].append(f)

    def summary(name, fs):
        n, size = len(fs), sum(f["size"] for f in fs)
        r = [f for f in fs if f.get("read") or f.get("ported")]
        p = [f for f in fs if f.get("ported")]
        rs, ps = sum(f["size"] for f in r), sum(f["size"] for f in p)
        return [name, n, f"{size // 1024} KB", f"{len(r)} ({pct(len(r), n)})", pct(rs, size),
                f"{len(p)} ({pct(len(p), n)})", pct(ps, size)]

    header = ["library", "functions", "code", "read", "read, by size", "ported", "ported, by size"]
    rows = [summary(lib, by_lib[lib]) for lib in KUNOS if lib in by_lib]
    allk = [f for lib in KUNOS for f in by_lib.get(lib, [])]
    rows.append(summary("**all Kunos code**", allk))
    print("## The engine's own code\n")
    print(table(rows, header))
    print("\n## Library code (identified, not reversed — rule 15)\n")
    # For library code "ported" means nothing (ODE is vendored whole, our code
    # calls its API): only what the notes name or audit is shown.
    others = sorted((lib for lib in by_lib if lib not in KUNOS), key=lambda l: -sum(f["size"] for f in by_lib[l]))
    print(table([summary(lib, by_lib[lib])[:5] for lib in others[:12]],
                ["library", "functions", "code", "named or audited in the notes", "by size"]))

    if "--functions" in args:
        # One class's functions, largest first, each with its status.
        wanted = set(args[args.index("--functions") + 1:])
        for cls in sorted(wanted):
            fs = [f for f in funcs if "::" in f["pretty"] and f["pretty"].rsplit("::", 1)[0] == cls]
            print(f"\n## {cls}\n")
            print(table([[f"0x{f['va']:x}", f["pretty"], f["size"],
                          "ported" if f.get("ported") else "read" if f.get("read") else "—"]
                         for f in sorted(fs, key=lambda f: -f["size"])],
                        ["address", "function", "bytes", "status"]))
        return 0

    lib = classes_lib or "ksPhysicsAC"
    print(f"\n## {lib} by class (largest {top})\n")
    by_cls = collections.defaultdict(list)
    for f in by_lib.get(lib, []):
        by_cls[f["pretty"].rsplit("::", 1)[0] if "::" in f["pretty"] else "(free functions)"].append(f)
    cls_rows = sorted(by_cls.items(), key=lambda kv: -sum(f["size"] for f in kv[1]))[:top]
    print(table([summary(c, fs) for c, fs in cls_rows], ["class"] + header[1:]))
    return 0


if __name__ == "__main__":
    sys.exit(main())
