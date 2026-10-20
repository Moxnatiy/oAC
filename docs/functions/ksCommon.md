# `ksCommon`

Addresses: acs.exe 1.16.4 (docs/research/00-install.md). The object file is
presumably `ksTimer.obj` (in ksCommon.lib per docs/reference/acs-source-tree.txt)
— which object holds these functions is not checked.

## Time

| function | address | returns |
|---|---|---|
| `ksGetQPTTime` | 0x1402389d0 | `(double)(QPC - startTime) * 1000.0 / (double)frequency` — milliseconds since `startTime`, always from `QueryPerformanceCounter` |
| `ksGetSystemTime` | 0x140238a10 | `(double)timeGetTime()` — milliseconds, absolute |
| `ksGetTime` | 0x140238a30 | if the global `isUsingQPT`: the same as `ksGetQPTTime`; else `(double)(timeGetTime() - startTGT)` |

`1000.0` is the double 0x408f400000000000. The order of operations is: subtract,
convert to double, multiply by 1000, divide by the frequency.

Not established: where `startTime`, `startTGT`, `frequency` and `isUsingQPT` are
set (an init function in the same object), and what decides `isUsingQPT`.

## `INIReader` (INIReader.obj)

Layout (size 0x68): vfptr; `ready` 0x8; `suppressErrorReporting` 0x9; `filename`
0x10; `sections` 0x30 (`std::map<wstring, INISection>` — case-sensitive,
`std::less<wstring>`); `m_isEncrypted` 0x40; `verbose` 0x41; `code` 0x48 (the
file's text). Statics: `errorHandler`, `crashAtError`, `openedFiles`, `useCache`,
`cache`.

Methods (Ghidra, from acs.pdb's private symbols): ctors 0x140234010 / 0x1402340a0
/ 0x140234310, `load` 0x140237140, `loadEncrypt` 0x140237570, `parse` 0x140237680,
`getString` 0x1402360f0, `getInt` 0x140235c70, `getFloat` 0x1402358c0,
`getFloat2/3/4` 0x140235760 / 0x1402357a0 / 0x140235860, `getHex` 0x140235a70,
`getVector2/3/4` 0x140236300 / 0x140236540 / 0x140236ad0, `getCurve` 0x140235040,
`hasKey` 0x140236f00, `hasSection` 0x1402370b0, `getKeyes` 0x140235e10,
`getSections` 0x140235fc0, `errorReport` 0x140234e70, `clearCache` 0x140234910.

### `load` (0x140237140)

Opens the file as a `std::wifstream` with a UTF-8 codecvt (the decoded text goes
to `code`), then `parse`. `loadEncrypt` (the `data.acd` path) — not read yet.

### `parse` (0x140237680) — the line rules

The text is split with `getline(…, L'\n')`. For each line (the characters
searched are wchar constants read with tools/pe_read.py: `[` 0x1404ef5fc,
`]` 0x1404a94c0, `=` 0x1404d4a6c, `;` 0x1404a9ac4):

1. Find the first `[` and the first `]`. **If both exist anywhere in the line**,
   it is a section header: the name is the text strictly between them (no trim).
   The current section becomes that name and **its key map is replaced by an
   empty one** — a section that appears twice loses the keys of the first.
2. Otherwise find the first `=` and the first `;`. The line is a key when `=`
   exists, a current section is set (non-empty name), and there is no `;` or the
   `=` comes before it. Key = everything before `=` (**not trimmed**); value =
   from after `=` to before `;` (or to the end), then `trim2`.
3. Anything else is ignored (comments, blank lines, keys before the first
   section, keys whose `=` is after a `;`).
4. A key already present: if its stored value is empty, the new value replaces
   it; otherwise `ERROR: MULTIPLE KEY FOUND IN FILE <file> [<section>] <key>
   STILL USING OLD VALUE: …` is reported and the **first value stays**.

`trim2` (0x140238290) removes **trailing** `" \t\r"` only (`find_last_not_of`);
leading spaces stay. An all-blank value becomes empty.

### Getters

* `getString`: the stored value; a missing section/key reports
  `KEY_NOT_FOUND: [<section>] <key>` through `errorReport` and returns `""`.
* `getInt`: `std::stoi` (`wcstol(…, 10)`; no digits → `invalid stoi argument`
  exception, overflow → `stoi argument out of range`).
* `getFloat`: `std::stof` — `wcstod`, then narrowed to float (out of float range
  → exception). Whether MSVC 2013's `wcstod` rounds every decimal correctly is
  not checked (the 2013 CRT was not fully correct-rounding; rule 14).
* `getVector3`: the value (at most 1256 chars, else `STRING_LONGER_THAN_1256`)
  split with `wcstok_s(…, L",")`; not exactly 3 parts → `NOT_3_ELEMENTS`; each
  part `stof`.
