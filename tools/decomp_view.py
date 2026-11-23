#!/usr/bin/env python3
"""A DecompileByName file's functions, cut down to the lines that carry
behaviour — for reading many small functions without the decompiler's noise.

  decomp_view.py <decomp file> <name or address>...

Dropped: local declarations, the stack cookie, the wstring bookkeeping
(`_24_8_ = 7`, `_16_8_ = 0`, `_0_2_ = 0`, `if (7 < …)` frees),
operator_delete / _Orphan_all / _Container_base0 lines, empty lines and
lone braces. What stays is still the decompiler's text: grouping of float
expressions comes from the disassembly (CLAUDE.md rule 14).
"""

import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent / "helper"))
from helper import split_functions  # noqa: E402

DROP = [
    re.compile(r"^\s*$"),
    re.compile(r"^\s*[{}]\s*$"),
    re.compile(r"^  (?!return\b|goto\b)[\w:<>,*& ]+? \*?\w+(\s*\[\d+\])?;\s*$"),  # a declaration
    re.compile(r"__security_cookie|0xfffffffffffffffe|WARNING:"),
    re.compile(r"_24_8_ = 7;|_16_8_ = 0;|_0_2_ = 0;"),
    re.compile(r"if \(7 < "),
    re.compile(r"operator_delete|_Orphan_all|_Container_base0|_Swap_all"),
    re.compile(r"Subroutine does not return"),
]


def main():
    text = Path(sys.argv[1]).read_text(errors="replace")
    wanted = sys.argv[2:]
    for name, addr, body in split_functions(text):
        if not any(w == name or w == addr or (w.endswith(" @") and name == w[:-2]) for w in wanted):
            continue
        print(f"== {name} @ {addr}")
        for line in body.splitlines()[1:]:
            if line.startswith("// ===="):
                break
            keep = re.match(r"\s*(return|goto|break|continue)\b", line)
            if not keep and any(p.search(line) for p in DROP):
                continue
            print(line.rstrip())


if __name__ == "__main__":
    main()
