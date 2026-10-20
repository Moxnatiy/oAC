# `ksSecurity`

Addresses: acs.exe 1.16.4 (docs/research/00-install.md).

`ksSecurity` (ksSecurity.obj): ctor 0x1402cf7a0, `getMacAddress` 0x1402cf820,
`getRequestCode` 0x1402cfd40, `keyFromString` 0x1402cfe00, `validate`
0x1402d01f0. Only `keyFromString` is read so far.

## `keyFromString(wstring s)` (0x1402cfe00)

The `data.acd` key for a folder name. The decompiler loses seven of the eight
sums (it keeps only the empty loops); everything below is from the disassembly
(`ghidra_projects/decomp/keyfromstring.asm`).

`c[i]` is **the low byte of code unit i, sign-extended** (`MOVSX ECX, byte ptr
[RCX + RAX*2]`). `n` is the length (size_t). All arithmetic is 32-bit `int`;
`/` and `%` are signed (`CDQ; IDIV`). Loop bounds compare unsigned 64-bit, with
the entry test shown.

| part | stored at | start | loop | step |
|---|---|---|---|---|
| 1 | `[rsp+0x70]` | 0 | i = 0 .. n-1 | `r += c[i]` |
| 2 | `[rsp+0x74]` | 0 | i = 0, 2, 4 … while i < n-1 (skipped if n-1 == 0) | `r *= c[i]; r -= c[i+1]` |
| 3 | `[rsp+0x78]` | 0 | i = 1, 4, 7 … while i < n-3 (skipped if n-3 <= 1) | `r *= c[i]; r /= (c[i+1] + 27); r += -27 - c[i-1]` |
| 4 | `[rsp+0x7c]` | 0x1683 (5763) | i = 1 .. while i < n (skipped if n <= 1) | `r -= c[i]` |
| 5 | `[rsp+0x80]` | 0x42 (66) | i = 1, 5, 9 … while i < n-4 (skipped if n-4 <= 1) | `r *= (c[i] + 15); r *= (c[i-1] + 15); r += 22` |
| 6 | `[rsp+0x84]` | 0x65 (101) | i = 0, 2, 4 … while i < n-2 (skipped if n-2 == 0) | `r -= c[i]` |
| 7 | `[rsp+0x88]` | 0xab (171) | i = 0, 2, 4 … while i < n-2 (skipped if n-2 == 0) | `r = r % c[i]` (the IDIV remainder) |
| 8 | register | 0xab (171) | i = 0 .. while i < n-1 (skipped if n-1 == 0) | `r = r / c[i]; r += c[i+1]` |

The key is `swprintf_s(L"%d-%d-%d-%d-%d-%d-%d-%d")` (format at 0x140500f30) of
the eight parts, **each reduced to its low byte** (`MOVZX …, byte ptr`) —
eight numbers 0..255.

Loop bounds for very short names (n below 5) follow size_t wrap-around in the
original (e.g. n-2 for n = 1 is huge, and the loop would read past the string);
car folder names are long enough that this never happens in the install.
