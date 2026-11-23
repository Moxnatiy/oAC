#!/usr/bin/env python3
"""A second, cheaper model as a reading assistant — never as a source.

The helper (an OpenAI-compatible endpoint) reads big files so the main
session does not have to: a decompilation of 17 000 lines, a dossier, a log.
What it returns is a *candidate*. Nothing it says enters docs/ or src/ until
it is checked, and the checks are mechanical where they can be:

  extract  — the helper must answer in JSON lines, each claim carrying a
             verbatim `quote` from the context; every quote is looked up in
             the context (whitespace-normalised) and the claim is kept only
             if it is there. Hallucinated lines fall out without anyone
             reading them.
  ask      — free text (summaries, "where is X"); for orientation only.

The context comes from files, optionally cut down to named functions of a
DecompileByName/DisassembleByName output (`--func`, the `// ==== name @
addr ====` headers), so one task sends one function, not the whole file.

Output goes to files (default under ghidra_projects/helper/, not in git);
stdout gets one status line per run. The endpoint, key and model come from
the environment or ~/.config/openasetto/helper.env (OAC_HELPER_URL,
OAC_HELPER_KEY, OAC_HELPER_MODEL) — never from the repository.

  helper.py extract <task.md> --ctx <file> [--func <name>]... [--out <path>]
  helper.py ask <task.md|"text"> --ctx <file> [--func <name>]... [--out <path>]
  helper.py extract <task.md> --ctx <file> --each [--func <name>]... --out <dir>
                                     one request per function, resumable
  helper.py funcs <decomp file>      list the functions a file holds
  helper.py who <dir>                the field inventories (task fields.md) of a
                                     --each run → per field, who writes and reads it

What the checks do not cover: a quote proves the claim is *about* a real
line, not that the sentence says it right ("set to lapTime minus itself" for
`x = lapTime - x`). Spot-check the steps you use against the line, and take
every float grouping from the disassembly (CLAUDE.md rule 14) — never from
the helper.
"""

import argparse
import json
import os
import re
import sys
import time
import urllib.request
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
DEFAULT_OUT = ROOT / "ghidra_projects" / "helper"
ENV_FILE = Path.home() / ".config" / "openasetto" / "helper.env"
HEADER = re.compile(r"^// ==== (.+?) @ ([0-9a-fA-F]+) ====\s*$")

SYSTEM = """You are a careful reading assistant for a reverse-engineering project \
(a clean-room port of a game engine). You read decompiled C, disassembly, logs \
and notes that are given to you, and you report ONLY what is literally in them.
Rules:
- Never guess. If the text does not say it, do not claim it. Say "not in the text".
- Do not explain what code "probably" does; report what it does, line by line.
- Keep addresses, offsets, constants and names exactly as written in the text.
- Ghidra prints float products without their real grouping: never state a grouping.
- Be terse."""

EXTRACT_RULES = """
Answer ONLY with JSON Lines: one JSON object per line, no prose, no code fences.
Every object MUST have a "quote" field: an exact, contiguous copy of one line \
(or a part of one line) of the given text that proves the claim. Copy it \
character for character. Objects without an exact quote are discarded.
"""


def load_env():
    cfg = {}
    if ENV_FILE.is_file():
        for line in ENV_FILE.read_text().splitlines():
            if "=" in line and not line.lstrip().startswith("#"):
                k, v = line.split("=", 1)
                cfg[k.strip()] = v.strip()
    for k in ("OAC_HELPER_URL", "OAC_HELPER_KEY", "OAC_HELPER_MODEL"):
        if os.environ.get(k):
            cfg[k] = os.environ[k]
    missing = [k for k in ("OAC_HELPER_URL", "OAC_HELPER_MODEL") if k not in cfg]
    if missing:
        sys.exit(f"helper: {', '.join(missing)} not set (environment or {ENV_FILE})")
    return cfg


def split_functions(text):
    """A DecompileByName/DisassembleByName file → [(name, addr, body)]."""
    out, cur, buf = [], None, []
    for line in text.splitlines(keepends=True):
        m = HEADER.match(line)
        if m:
            if cur:
                out.append((cur[0], cur[1], "".join(buf)))
            cur, buf = (m.group(1), m.group(2)), [line]
        elif cur:
            buf.append(line)
    if cur:
        out.append((cur[0], cur[1], "".join(buf)))
    return out


def gather_context(paths, funcs):
    parts = []
    for p in paths:
        text = Path(p).read_text(errors="replace")
        if funcs:
            chosen = [f for f in split_functions(text) if any(n == f[0] or n == f[1] for n in funcs)]
            if not chosen:
                sys.exit(f"helper: none of {funcs} in {p} (helper.py funcs {p})")
            for name, addr, body in chosen:
                parts.append(f"===== {p} :: {name} @ {addr} =====\n{body}")
        else:
            parts.append(f"===== {p} =====\n{text}")
    return "\n".join(parts)


def chat(cfg, messages, max_tokens, think=True):
    req_body = {
        "model": cfg["OAC_HELPER_MODEL"],
        "messages": messages,
        "max_tokens": max_tokens,
        "temperature": 0,
    }
    if not think:
        # The model's own reasoning off (the server's chat template flag):
        # ~10× fewer tokens on mechanical inventories.
        req_body["chat_template_kwargs"] = {"enable_thinking": False}
    body = json.dumps(req_body).encode()
    req = urllib.request.Request(cfg["OAC_HELPER_URL"].rstrip("/") + "/chat/completions", data=body,
                                 headers={"Content-Type": "application/json",
                                          "Authorization": "Bearer " + cfg.get("OAC_HELPER_KEY", "")})
    with urllib.request.urlopen(req, timeout=1800) as r:
        resp = json.load(r)
    msg = resp["choices"][0]["message"]
    return msg.get("content") or "", msg.get("reasoning_content") or "", resp.get("usage", {}), \
        resp["choices"][0].get("finish_reason")


def norm(s):
    return re.sub(r"\s+", " ", s).strip()


def verify(lines_text, context):
    """Keep the JSON objects whose quote is verbatim in the context."""
    ctx = norm(context)
    kept, rejected = [], []
    for raw in lines_text.splitlines():
        raw = raw.strip().rstrip(",")
        if not raw or raw.startswith("```"):
            continue
        try:
            obj = json.loads(raw)
        except json.JSONDecodeError:
            rejected.append({"reason": "not json", "line": raw})
            continue
        q = obj.get("quote") if isinstance(obj, dict) else None
        if not isinstance(q, str) or len(norm(q)) < 4:
            rejected.append({"reason": "no quote", "obj": obj})
        elif norm(q) not in ctx:
            rejected.append({"reason": "quote not in context", "obj": obj})
        else:
            kept.append(obj)
    return kept, rejected


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("mode", choices=["extract", "ask", "funcs", "who"])
    ap.add_argument("task", help="a task file, or the task text itself (for funcs: the file)")
    ap.add_argument("--ctx", action="append", default=[], help="a context file (repeatable)")
    ap.add_argument("--func", action="append", default=[], help="only this function of the context (name or hex address)")
    ap.add_argument("--out", help="output path (default ghidra_projects/helper/<task>-<time>)")
    ap.add_argument("--max-tokens", type=int, default=16000)
    ap.add_argument("--each", action="store_true",
                    help="one request per function of the (single) --ctx file, the chosen --func or all; "
                         "--out is then a directory")
    ap.add_argument("--chunk", type=int, default=0,
                    help="extract: send a function in pieces of this many lines (small, simple tasks)")
    ap.add_argument("--no-think", action="store_true", help="turn the model's own reasoning off")
    a = ap.parse_args()

    if a.mode == "funcs":
        for name, addr, body in split_functions(Path(a.task).read_text(errors="replace")):
            print(f"{addr}  {body.count(chr(10)):6d}  {name}")
        return

    if a.mode == "who":
        # A directory of fields.md inventories → per field, the functions
        # that write it and read it (rule 7: who sets it and when).
        table = {}
        for f in sorted(Path(a.task).glob("*.jsonl")):
            if f.name.endswith(".rejected.jsonl"):
                continue
            for line in f.read_text().splitlines():
                o = json.loads(line)
                if o.get("kind") in ("read", "write") and isinstance(o.get("what"), str):
                    key = re.sub(r"\(([^()]*)\)", r"\1", o["what"]).replace(" ", "")
                    table.setdefault(key, {"write": set(), "read": set()})[o["kind"]].add(o.get("func", f.stem))
        for key in sorted(table):
            w, r = table[key]["write"], table[key]["read"]
            if w:
                print(f"{key}\n  written: {', '.join(sorted(w))}\n  read:    {', '.join(sorted(r)) or '-'}")
        return

    if a.each:
        if len(a.ctx) != 1 or not a.out:
            sys.exit("helper: --each takes one --ctx file and an --out directory")
        funcs = split_functions(Path(a.ctx[0]).read_text(errors="replace"))
        if a.func:
            funcs = [f for f in funcs if any(n == f[0] or n == f[1] for n in a.func)]
        for name, addr, _ in funcs:
            if "dtor$" in name or "scalar_deleting" in name:
                continue
            out = Path(a.out) / f"{addr}"
            if out.with_suffix(".jsonl").exists() or out.with_suffix(".md").exists():
                continue  # resumable
            run_one(a, a.ctx, [addr], out)
        return

    out = Path(a.out) if a.out else None
    run_one(a, a.ctx, a.func, out)


def chunks_of(context, n):
    """A one-function context cut into pieces of n lines, each starting with
    the function's ===== and // ==== header lines (so every piece is named)."""
    lines = context.splitlines(keepends=True)
    head = [l for l in lines[:2] if l.startswith("=====") or l.startswith("// ====")]
    body = lines[len(head):]
    return ["".join(head + body[i:i + n]) for i in range(0, len(body), n)] or [context]


def run_one(a, ctx_files, funcs, out):
    task = Path(a.task).read_text() if Path(a.task).is_file() else a.task
    context = gather_context(ctx_files, funcs)
    cfg = load_env()
    pieces = chunks_of(context, a.chunk) if a.chunk and a.mode == "extract" else [context]

    stem = Path(a.task).stem if Path(a.task).is_file() else "ask"
    if out is None:
        out = DEFAULT_OUT / f"{stem}-{time.strftime('%Y%m%d-%H%M%S')}"
    out.parent.mkdir(parents=True, exist_ok=True)
    tag = f"{funcs[0]} " if funcs else ""

    kept, rejected, raws, reasons = [], [], [], []
    tin = tout = 0
    complete = True
    t0 = time.time()
    for piece in pieces:
        user = f"{task.strip()}\n{EXTRACT_RULES if a.mode == 'extract' else ''}\n\nTHE TEXT:\n{piece}"
        content, reasoning, usage, finish = chat(cfg, [{"role": "system", "content": SYSTEM},
                                                       {"role": "user", "content": user}], a.max_tokens,
                                                 think=not a.no_think)
        tin += usage.get("prompt_tokens", 0) or 0
        tout += usage.get("completion_tokens", 0) or 0
        complete = complete and finish == "stop"
        raws.append(content)
        reasons.append(reasoning)
        if a.mode == "extract":
            k, r = verify(content, piece)
            kept += k
            rejected += r
    dt = time.time() - t0
    out.with_suffix(".reasoning.txt").write_text("\n".join(reasons))
    status = f"{tin} in, {tout} out, {dt:.0f} s, {len(pieces)} piece(s), {'complete' if complete else 'CUT SHORT'}"
    if a.mode == "ask":
        out.with_suffix(".md").write_text("\n".join(raws))
        print(f"helper ask: {tag}{status} → {out.with_suffix('.md')}", flush=True)
        return
    out.with_suffix(".raw.txt").write_text("\n".join(raws))
    # A piece cut short by max_tokens leaves the inventory incomplete: it is
    # written as .partial.jsonl so that a resumed --each run asks again.
    final = out.with_suffix(".jsonl" if complete else ".partial.jsonl")
    final.write_text("".join(json.dumps(o, ensure_ascii=False) + "\n" for o in kept))
    out.with_suffix(".rejected.jsonl").write_text(
        "".join(json.dumps(o, ensure_ascii=False) + "\n" for o in rejected))
    print(f"helper extract: {tag}{status}; {len(kept)} kept, {len(rejected)} rejected → {final}", flush=True)


if __name__ == "__main__":
    main()
