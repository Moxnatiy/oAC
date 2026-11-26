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
* `getInt` (read whole 2026-10-31): `getString`, then **an empty value
  (missing key included) returns 0** with no exception; otherwise `wcstol(…,
  10)` (no digits → `invalid stoi argument` exception, overflow → `stoi
  argument out of range`). With `verbose` (`setVerboseMode` 0x140238270
  sets/clears `verbose` 0x41) a non-empty value is also printed as
  `[%S] %S: %d\n` — section, key, value (log.txt's `[ASSETTO_CORSA]
  SLEEP_TIME: -1`).
* `getFloat4` (0x140235860, read 2026-10-31): a zero vec4f, then
  `getVector4` (0x140236ad0): `getString`, `wcscpy_s` into 256 wchar_t (a
  longer value is the CRT's invalid-parameter path), the four outputs
  zeroed, then up to four `wcstok_s(…, L",")` tokens each through `stof`
  (no digits → `invalid stof argument`, ERANGE → `stof argument out of
  range`); a missing token leaves its 0. Returns whether the fourth token
  was there (SETNZ at 0x140236ebb); getFloat4 ignores it.
* `printCode` (0x140238250): `printf("%S\n", code)` — the file's text as
  read, comments included (`loadVideoSettings` prints video.ini with it).
* `getFloat`: `std::stof` — `wcstod`, then narrowed to float (out of float range
  → exception). Whether MSVC 2013's `wcstod` rounds every decimal correctly is
  not checked (the 2013 CRT was not fully correct-rounding; rule 14).
* `getVector3`: the value (at most 1256 chars, else `STRING_LONGER_THAN_1256`)
  split with `wcstok_s(…, L",")`; not exactly 3 parts → `NOT_3_ELEMENTS`; each
  part `stof`.

### `INIReader::INIReader(const wstring& path)` (0x1402340a0) — data.acd wins

1. With `useCache` on, a cached parse of the same path is reused.
2. `acd = Path::getPath(path) + L".acd"` — for `content/cars/X/data/engine.ini`
   that is `content/cars/X/data.acd` (the folder's path with `.acd` appended).
3. **If that file exists** (`Path::fileExists`): `loadEncrypt(acd,
   Path::getFileName(path))` and `m_isEncrypted = true`. **Otherwise**
   `load(path)`. So when a car has both, `data.acd` wins; `data/` is read only
   when there is no archive.

`Car::initCarDataPath` (0x1402739c0) sets `carDataPath = L"content/cars/" +
unixName + L"/data/"` and prints `Data path: %S`; the car's readers build their
paths from it.

### `INIReader::loadEncrypt` (0x140237570)

`FolderEncrypter::decryptFile(acd, name)`, the bytes through `ksDecodeUtf8` into
`code`, then `parse`. A missing entry comes back as the text `NOT FOUND`, which
parses to no sections at all.

## `FolderEncrypter` (FolderEncrypter.obj) — `data.acd`

Static `keys` (`std::vector<unsigned int>`, 0x14155a5c8). Methods: `check`
0x14023ba90, `decryptFile` 0x14023bdd0, `fileExists` 0x14023c390.

### `decryptFile(acdPath, name)` (0x14023bdd0)

1. **Key**: `ksSecurity::keyFromString(Path::getFileName(Path::getPath(acdPath)))`
   — the name of the folder that holds the archive (the car's folder name), see
   ksSecurity.md.
2. Opens the file (`std::ifstream`, binary). Reads an int. **If it is -1111**
   (`-0x457`), a second int follows: a key id that must be in
   `FolderEncrypter::keys`, else an **empty** vector is returned. Any other first
   int: seek back to 0 — the archive has no header.
3. Entries until the stream fails, each:
   * int `nameLength`, then `nameLength` bytes into a 1024-byte buffer (no
     length check), UTF-8 decoded;
   * int `count`, then `count` × int32.
   * The entry whose name equals `name` exactly (case-sensitive wchar compare)
     is decoded: **byte i = (int32[i] & 0xff) − (key[i % key.length] & 0xff)**,
     8-bit wrap-around (the key is a wstring; its code units' low bytes are
     used). Other entries are skipped with `seekg(count × 4, cur)`.
4. No matching entry: the UTF-8 bytes of `NOT FOUND`.

The entry names are file names (`engine.ini`, `power.lut`…) — what the
install's archives hold is counted by `acd_list`.


## `Trigger` (acs.pdb 0xc) — read 2026-11-26 (`ghidra_projects/decomp/trigger.asm`)

`state` 0x0 (bool), `lastState` 0x1 (bool), `accumulator` 0x4 (float),
`accumulatorLimit` 0x8 (float).

* ctor (0x14023b390): all four zero (a qword at +4, a word at +0).
* `ignoreSubsequentTrue(v)` (0x14023b3a0): `v` and not `lastState` →
  `state = true`, `lastState = v`; else `state = false`; then a false `v`
  stores into `lastState`. Returns `state`: true on the frame the key
  goes down only.
* `keepSteady(dt, v)` (0x14023b3c0): `v` and `accumulator` == 0 (UCOMISS)
  → `accumulator = dt`, true; else `accumulator` == 0 → false; else
  `accumulator += dt`, set back to 0 unless below `accumulatorLimit`
  (COMISS, JC), true.

Ported: `core/trigger.h`.

## `INIReader::getFloat`'s verbose line (read 2026-11-26, `inigetfloat.asm`)

With `verbose` (+0x41), a non-empty value is printed as `[%S] %S: %f\n`
(0x1404ef600) — log.txt's `[MIRRORS] FOV: 10.000000`. An empty value
(missing key included, or a single blank) takes the branch to 0x140235a42
without printing.
