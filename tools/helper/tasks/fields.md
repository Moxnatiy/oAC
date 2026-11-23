For each function in the text, list every access to a member field and every call.
One JSON object per item, with these keys:
- "func": the function name from its ===== header
- "kind": "read" | "write" | "call" | "const"
- "what": for read/write the field path as printed (e.g. "this->overTimeMult", "param_1->gameTime.now"); for call the callee's full name; for const the literal as printed
- "quote": the exact line (or part of it) where it occurs
List them in the order they appear. Do not merge repeated accesses on different lines.
