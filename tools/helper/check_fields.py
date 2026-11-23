#!/usr/bin/env python3
"""Check a directory of fields.md inventories (helper.py extract --each)
against the decompilation they came from — the review step of the pair.

  check_fields.py <decomp file> <inventory dir>

Per function and in total:
  * precision: the claim's name (the last part of `what`) is in its quote,
    and a `write` quote has an assignment to it (a quote cut down to the
    bare field name is counted as unproven);
  * recall: every `this->… =` assignment of the source appears in some
    write quote;
  * functions with no inventory, and inventories cut short (.partial).
"""

import json
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from helper import split_functions  # noqa: E402


def norm(s):
    return re.sub(r"[\s()]", "", s)


def main():
    src, inv = Path(sys.argv[1]), Path(sys.argv[2])
    funcs = {addr: (name, body) for name, addr, body in split_functions(src.read_text(errors="replace"))}
    tot = unproven = src_writes = missed = 0
    report = []
    for f in sorted(inv.glob("*.jsonl")):
        if f.name.endswith(".rejected.jsonl") or f.name.endswith(".cutshort.jsonl"):
            continue
        addr = f.name.split(".")[0]
        if addr not in funcs:
            continue
        name, body = funcs[addr]
        claims = [json.loads(l) for l in f.read_text().splitlines() if l.strip()]
        bad = 0
        for o in claims:
            w, q = norm(str(o.get("what", ""))), norm(o.get("quote", ""))
            last = re.split(r"->|\.|::", w)[-1] if w else ""
            ok = bool(last) and last in q
            if ok and o.get("kind") == "write" and not re.search(re.escape(last) + r"[^=]*=(?!=)", q):
                ok = False
            bad += not ok
        writes = {m.group(1).replace(" ", "") for m in re.finditer(r"(this->[\w.>\-()\[\]]+?)\s*=(?!=)", body)}
        got = " ".join(o["quote"].replace(" ", "") for o in claims if o.get("kind") == "write")
        miss = sorted(s for s in writes if s not in got)
        tot += len(claims)
        unproven += bad
        src_writes += len(writes)
        missed += len(miss)
        partial = ".partial" in f.name
        if bad or miss or partial:
            report.append(f"{addr} {name}: {len(claims)} claims, {bad} unproven, {len(miss)} of {len(writes)} "
                          f"this-> writes missed{' (CUT SHORT)' if partial else ''}"
                          + (f" — {', '.join(miss[:4])}" if miss else ""))
    done = {f.name.split(".")[0] for f in inv.glob("*.jsonl") if not f.name.endswith(".rejected.jsonl")}
    wanted = [a for a, (n, _) in funcs.items()
              if re.match(r"(RaceManager|RaceTimingServices)::", n) and "dtor$" not in n
              and "scalar_deleting" not in n and "lambda" not in n]
    print("\n".join(report))
    print(f"{tot} claims, {unproven} unproven; this-> writes {src_writes}, missed {missed}; "
          f"functions without an inventory: {len([a for a in wanted if a not in done])} of {len(wanted)}")


if __name__ == "__main__":
    main()
