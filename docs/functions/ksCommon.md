# `ksCommon`

Addresses: acs.exe 1.16.4 (docs/research/00-install.md). ksCommon.lib is 18
object files (acs.pdb's module list), 186 functions, 48 KB — the checklist is
`docs/reference/kscommon-functions.md` (`tools/acs_inventory.py --lib
ksCommon`). **Read whole on 2026-11-26** (`ghidra_projects/decomp/
kscommon_all.c` / `.asm`: every function of every object), ported one object
to one file in `src/kscommon` (`oac::ks`), and **measured against acs.exe's
own functions** (below, "Measured").

| object | what | ours |
|---|---|---|
| `INIReader.obj` | INIReader, INISection, trim2 | `kscommon/ini_reader.h` |
| `INIReaderDocuments.obj` | the reader of Documents' cfg/ | `app/documents.h` |
| `Path.obj` | Path, string2wstring, wstring2string | `kscommon/path.h`, `kscommon/string_utility.h` |
| `StringUtility.obj` | ksDecodeUtf8, ksEncodeUtf8, ksEscapeJson…, ksReplaceStringW, ksSplitString, ksTrim | `kscommon/string_utility.h` |
| `FolderEncrypter.obj` | data.acd | `kscommon/folder_encrypter.h` over `vfs/acd.h` |
| `SimpleFileEncrypter.obj` | one encrypted file | `kscommon/simple_file_encrypter.h` |
| `MD5CheckSum.obj` | MD5 | `kscommon/md5_checksum.h` |
| `JSONWriter.obj` | jsonwriter | `kscommon/json_writer.h` |
| `TagDocumentReader.obj` | "[TAG]" blocks | `kscommon/tag_document_reader.h` |
| `ksTimer.obj`, `kssystem.obj` | clocks, the OS | `kscommon/ks_timer.h`, `kscommon/kssystem.h` |
| `FileChangeObserver.obj`, `PIDController.obj`, `Trigger.obj`, `Speed.obj`, `ErrorBlob.obj` | small classes | one header each |
| `PerformanceProfiler.obj`, `stdafx.obj` | no code in acs.exe (the inventory finds no function of theirs; `perf::~perf` 0x140239f40 is a one-byte RET folded with a dozen empty destructors — `perf` itself is a driver-performance record of acs's, not a profiler) | — |

Strings: the original's are `std::wstring` with 16-bit `wchar_t`; ours are
`ks::wstring = std::u16string` — the same code units, so every conversion
is bit for bit. The engine's UTF-8 strings cross in through ksDecodeUtf8 /
ksEncodeUtf8.

**The engine uses it (2026-11-27).** Every ini of the engine is an
`ks::INIReader` — the former `config::Ini` is gone — through a thin UTF-8
layer of ours (`INIReader(const std::string&)`, `getFloat(std::string_view,
…)`, `getSections()`, `INIReader::open(path)` = the reader when `ready`; and
the same for `Path::getPath` / `getFileName` / `fileExists`), each widening
and calling the original's method. A car's data files are
`INIReader(content/cars/<car>/data/<name>)` (`physics::carDataIni`): the
data.acd rule is the reader's own, with `FolderEncrypter::keys` filled from
the installed DLCs where SteamInit fills them (main.cpp). The cache is on as
in the original; `Sim::load` clears it where Sim::Sim does (0x14019233f).
The clock: `ksInitTimer` at Game::Game's place (log.txt's
`QueryPerformanceFrequency` line, before `[DX11]`), `nowMS()` =
`ksGetTime()`; the physics thread uses `ksGetQPTTime`, `ksGetSystemTime`,
`ksGetNumberOfProcessors`, `ksSleep`. Behaviour this brought: a missing key
read with getFloat / getInt is 0 where some callers had kept a default
(controls.ini's KEYBOARD keys, drivetrain's CHANGE_DN_TIME for the driver,
driver3d's HEAD_ANIMATION SPEED, lods.ini's IN / OUT) — as the original;
no file of the install lacks those keys (the measures below unchanged).

## Time (`ksTimer.obj`)

| function | address | does |
|---|---|---|
| `ksInitTimer` | 0x140238aa0 | `timeBeginPeriod(1)`; `QueryPerformanceFrequency(&frequency)`; `printf("QueryPerformanceFrequency: %f\n", (double)frequency · 0.001)` (0x1404abb00 — the counter in kHz: log.txt's `10000.000000` in the bottle); `QueryPerformanceCounter(&startTime)`; `startGTC = GetTickCount()`; `startTGT = timeGetTime()`. Called by Game::Game |
| `ksShutdownTimer` | 0x140238b10 | `timeEndPeriod(1)` |
| `ksGetQPTTime` | 0x1402389d0 | `(double)(QPC − startTime) · 1000.0 / (double)frequency` — ms since ksInitTimer |
| `ksGetSystemTime` | 0x140238a10 | `(double)timeGetTime()` — absolute ms |
| `ksGetTime` | 0x140238a30 | `isUsingQPT` → ksGetQPTTime's expression; else `(double)(uint32)(timeGetTime() − startTGT)` (SUB EAX, CVTSI2SD RAX) |
| `ksSleep(ms)` | 0x140238b20 | `Sleep(ms)` |
| `ksTimeSyncAndCheck` | 0x140238b30 | with `isUsingQPT`: d = (double)(uint32)(timeGetTime() − startTGT) − QPT time (timeGetTime read first); `isUsingQPT = |d| < 500.0` (ANDPS 0x7fff…, COMISD 0x1404ef8c0, SETC — a NaN keeps it); returns `isUsingQPT`. Caller: GameTime::update |
| `ksTimerForceTGT(b)` | 0x140238bc0 | `isUsingQPT = !b`. Caller: wWinMain |

`1000.0` is the double 0x408f400000000000; the order: subtract, convert,
multiply, divide. Globals (acs.pdb): `isUsingQPT` 0x14151d140 (1 in
.data), `startTime` 0x14155a590, `frequency` 0x14155a598, `startGTC`
0x14155a5a4 (read by nothing found), `startTGT` 0x14155a5a8.

## The OS (`kssystem.obj`)

* `ksGenerateCrash(message)` 0x1402399a0: `printf("%S\n")`, `fflush(null)`,
  `RaiseException(0x29a, 0, 0, null)`; `ksGenerateCrash()` 0x140239a10 the
  same without the print.
* `ksGetNumberOfProcessors` 0x140239a40: GetSystemInfo's
  dwNumberOfProcessors. Callers: PhysicsEngine::PhysicsEngine,
  PhysicsDriveThread::PhysicsDriveThread, BenchmarkMode.
* `ksGetOSVersionString` 0x140239a60: an OSVERSIONINFOEXA (size 0x9c)
  through GetVersionExA; failed → L""; else `_snprintf_s(1024, "OS-Version:
  %d.%d.%d (%s) 0x%x-0x%x", major +0x4, minor +0x8, build +0xc,
  szCSDVersion +0x14, wSuiteMask +0x98 (word), wProductType +0x9a (byte))`
  (0x1404efa48) through string2wstring. Caller: BenchmarkMode.
* `ksSetCurrentThreadAffinityMask(mask)` 0x140239bc0: SetThreadAffinityMask
  on the current thread; 0 → `ERROR: SetThreadAffinityMask failed\n`
  (0x1404efa70), else `SetThreadAffinityMask returned: %ull\n`
  (0x1404efa98, the old mask). Callers: PhysicsDriveThread.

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

### The constructors, the cache, the statics (read whole 2026-11-26)

* `INIReader()` 0x140234010: the vtable, every flag false, empty strings and
  map. `INIReader(wstringstream&)` 0x140234310: the same, `code = str()`,
  `parse()` — `ready` stays false.
* `INIReader(filename)` 0x1402340a0: `filename` set. **With `useCache`
  (0x14151d0f9, 1 in .data — on by default) and the filename in `cache`
  (a static `map<wstring, map<wstring, INISection>>`): `sections` = the
  cached copy, `ready = true`, return** (MOV byte [RSI+8],1; JMP
  0x1402342e6) — the file is not read again. Else the data.acd rule below;
  then `ready` and `useCache` → `cache[filename] = sections`. Callers of
  `clearCache` (0x140234910: the map emptied): Sim::Sim, and every
  FileChangeObserver user when `hasChanged` says two seconds have passed
  (CarBrakeLights::update, CarColliderManager::step,
  DigitalInstruments::update, DigitalPanels::update, Flames::update,
  ConsoleRefreshInstruments) — they re-read their files from disk.
* The statics (acs.pdb): `errorHandler` 0x14155a550 (an IErrorHandler*;
  set by Sim::Sim and Drivetrain::loadINI), `crashAtError` 0x14155a558
  (set by wWinMain, acLocaleSetLocale, DigitalInstruments, DynamicController,
  DynamicTrackManager, DynamicWingController, SetupTyresManager),
  `openedFiles` (every path `load` opened; read by CarAvatar::CarAvatar),
  `useCache`, `cache`.
* `errorReport(message)` 0x140234e70 (message by value): `errorHandler` set
  and not `suppressErrorReporting` → `errorHandler->vtable[0](L"INIReader:
  " + filename + L" > " + message)`; `crashAtError` → `INIReader Error: %S >
  %S\n` and ksGenerateCrash.
* `~INIReader` 0x140234400: code, sections, filename freed.

### `load` (0x140237140), `loadEncrypt` (0x140237570)

`load(filename)`: `openedFiles.push_back(filename)`; a `std::wifstream`
(mode in) on Path::getPlatformSpecificPath(filename); opened → `ready =
true`, imbued with codecvt_utf8<wchar_t>, `rdbuf()` into a wstringstream,
`code = str()`, `parse()`; not opened → `ready = false`.
`loadEncrypt(name, acd)`: `code = ksDecodeUtf8(FolderEncrypter::decryptFile(
acd, name))`, `ready = code != L"NOT FOUND"`, `parse()`.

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
  zeroed, then **tokens 1–3 by `wcstok_s(…, L",")` and token 4 by
  `wcstok_s(…, L"\n")` — the rest of the value** (corrected 2026-11-26:
  the fourth call's delimiter is L"\n", 0x140236ad0's fourth wcstok_s;
  measured — "1,2,3,4,5" gives 4, "1,2,3,,4" throws on ",4"), each through
  `stof` (no digits → `invalid stof argument`, ERANGE → `stof argument out
  of range`); a missing token leaves its 0 and stops. Returns whether the
  fourth token was there (SETNZ at 0x140236ebb); getFloat4 ignores it.
* `printCode` (0x140238250): `printf("%S\n", code)` — the file's text as
  read, comments included (`loadVideoSettings` prints video.ini with it).
* `getFloat`: an empty value, or a single code unit that `isspace` → 0; else
  `std::stof` as acs.exe inlines it — `errno = 0`, `wcstod`, no character
  consumed → `invalid stof argument`, ERANGE → `stof argument out of range`,
  then narrowed to float with no range check (a value past FLT_MAX is inf).
  msvcr120's wcstod in the bottle is measured equal to a correctly rounding
  strtod on 9000+ values (below, "Measured"; core/crt_wcstod.h).
* `getVector2` (0x140236300; `getFloat2` 0x140235760 zeroes first):
  `wcscpy_s` into 256, two `wcstok_s(L",")` tokens, each stof — **a missing
  token is dereferenced** (no null test: the original faults).
* `getVector3` (0x140236540; `getFloat3` 0x1402357a0 zeroes first, verbose
  `[%S] %S: (%.3f,%.3f,%.3f)\n`): an empty value → nothing; longer than
  1255 → errorReport(`STRING_LONGER_THAN_1256: [s] k`) and `ERROR:
  STRING_LONGER_THAN_1256 [%S] %S\n`; else `wcscpy_s` into 1256, **tokens 1
  and 2 by L",", token 3 by L"\n\r"** — the rest of the value ("1,2,3,4"
  gives 3); a missing token → x, y, z = 0 and errorReport(`NOT_3_ELEMENTS:
  [s] k`). (The engine's former reader required exactly three comma parts;
  no value of the install is affected.)
* `getHex` (0x140235a70): the value into a wstringstream; empty → −1; else
  `>> std::hex >> int`; verbose `[%S] %S: %d\n`. Callers: the controls
  (KeyboardCarControl, JoypadCarControl, CommandManager, DIControlButton).
* `getCurve(section, key)` (0x140235040): the value; `(` and `)` both found
  → the text between, `ksSplitString(L"|")`, each part `ksSplitString(L"=")`:
  two parts → `addValue(stof(part 0), stof(part 1))` (part 1 converted
  first); else `Kunos Simulazioni: CRITICAL ERROR\n%S\n` with `Error, the
  value in [s] k is not a valid curve, at value:<part>`, ksGenerateCrash.
  No parentheses → `Path::getPath(filename) + L"/" + value`; when
  Path::fileExists: `Loading curve from:%S\n`, Curve::load (KunosSim.md);
  else an empty curve.
* `hasSection` (0x1402370b0): the map lookup. `hasKey(s, k)` (0x140236f00):
  hasSection, then `k` among getKeyes(s). `INISection::hasKey` (0x140237040):
  the key map lookup.
* `getKeyes(section, out)` (0x140235e10) — **the section by value** (the
  callee frees it: four operator deletes) — `sections[section]`, so **a
  missing section is inserted, empty**: hasSection is true afterwards;
  each key pushed in map order. `getSections(out)` (0x140235fc0): every
  section name in map order.

### `INIReader::INIReader(const wstring& path)` (0x1402340a0) — data.acd wins

1. With `useCache` on, a cached parse of the same path is reused (above).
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

### `fileExists(acdPath, name)` (0x14023c390), `check` (0x14023ba90)

`fileExists`: the archive opened (binary); int; −1111 → the key id read and
looked for in `keys` (absent → false); else seek back to 0. While the
stream is good: nameLength, the name (into 1024), ksDecodeUtf8, compared
(code unit by code unit, then length) with `name` — equal → true; else the
count read and `seekg(count · 4, cur)`; a failed or ended stream → false.
`check(acd, name, realFile)`: `Checking encryption on data file: %S
file:%S agains:%S\n` (0x1404efcb0); Path::readAllText(realFile); no entry →
`FILE DOES NOT EXISTS IN DATA\n`; the entry decoded and compared: equal →
`ok\n`; else `CHECK FAILED. Size real: %d  encrypted:%d\n` and a walk with
two counters — k one code unit per pass, i printed as `DIFFERENCE AT:%d\n`
at each difference with the windows `REAL:\n%S\n` / `ENCR:\n%S\n` of
[max(i−10, 0), min(i+10, min sizes)), then i jumps past the window while k
goes on. A developer's tool: no caller in a session.

## `SimpleFileEncrypter::decryptFile(path, key)` (0x14023b650)

Path::fileExists(path) false → `FILE NOT FOUND\n` and the UTF-8 of L"NOT
FOUND". Else an ifstream (binary): int nameLength, that many bytes (into
1024, no check), int count, count × int32; **byte i = (int32[i] & 0xff) −
(key[i % key.size()] & 0xff)** — one entry, its name not compared, the key
given by the caller (RaceManager::initOffline, its result through
ksDecodeUtf8).

## `Path` (Path.obj)

| function | address | does |
|---|---|---|
| `createFolder` | 0x1402304b0 | GetFileAttributesW (result unused), CreateDirectoryW |
| `deleteFile` | 0x140230500 | DeleteFileW |
| `doesFilenameContainsIllegalChar` | 0x140230520 | any code unit in `\/:?"<>|*%$` |
| `fileExists(p, ignoreAcd)` | 0x1402305e0 | q = getPlatformSpecificPath(p); unless ignoreAcd, FolderEncrypter::fileExists(getPath(q) + L".acd", getFileName(q)) → true; else whether an ifstream opens q |
| `folderExists` | 0x140230860 | attributes valid and FILE_ATTRIBUTE_DIRECTORY |
| `getDocumentPath` | 0x140230890 | SHGetFolderPathW(CSIDL_PERSONAL) |
| `getFileName` | 0x140230910 | i = (int)find_last_of(L"/\\"): −1 → p; else substr(i + 1) |
| `getFileNameWithoutExtension` | 0x1402309b0 | getFileName, then up to the last '.' |
| `getFiles` / `getFolders` | 0x140230b00 / 0x140231260 | `_wfindfirst64i32` / `_wfindnext64i32`; entries without / with `_A_SUBDIR` (folders: `.` and `..` skipped), in the find's order |
| `getLastModificationTime` | 0x140231b40 | CreateFileW + GetFileTime's last-write FILETIME (a failed open: the stack's old bytes). Callers: AISplineRecorder::load, CarLodManager::initNoBodyNodes |
| `getPath` | 0x140231bc0 | i = (int)find_last_of(L"/\\"): −1 → p; else substr(0, i) |
| `getPlatformSpecificPath` | 0x140231c50 | p itself |
| `readAllText` | 0x140231c90 | a wifstream with codecvt_utf8<wchar_t>, rdbuf() into a wstringstream; not opened → L"" |
| `string2wstring` | 0x140232090 (and an inlined copy 0x14001eaa0) | wstring(s.begin(), s.end()): each signed char widened (0xe9 → 0xffe9) |
| `wstring2string` | 0x1402321b0 | string(w.begin(), w.end()): each code unit's low byte |

## Strings (`StringUtility.obj`)

* `ksDecodeUtf8(bytes, n)` 0x140238df0 (vector overload 0x140238dc0):
  `codecvt_utf8<wchar_t, 0x10ffff, 0>`: `length()` then `in()` into that
  many code units; the result is what `in()` wrote before it stopped — the
  lead byte's class (< 0x80 one byte; 0x80–0xbf stop; 0xc0, 0xe0, 0xf0,
  0xf8, 0xfc forms with 1–5 continuation bytes, each 0x80–0xbf), the code
  point against 0x10ffff, stored as (wchar_t) — over-long forms are
  accepted, a 4-byte code point is truncated to 16 bits, a truncated
  sequence at the end stops. (The rule as ported; the oracle agrees on
  4000 edge-weighted inputs.)
* `ksEncodeUtf8(w, n)` 0x140238f40 (wstring overload 0x140238f10):
  codecvt_utf8's out() — each code unit as a code point (a surrogate as
  three bytes).
* `ksEscapeJsonDoubleQuotesAndBackslash` 0x140239030: `\` before every `"`
  and `\`. Callers: JsonOutputFile.
* `ksReplaceStringW(s, from, to)` 0x1402392c0 (s by value): find/replace
  from 0, moving past each insertion.
* `ksSplitString(s, delims)` 0x1402393b0: wcscpy_s into a new buffer,
  wcstok_s — empty tokens dropped. Callers: Curve::load / loadEncrypted,
  INIReader::getCurve, Console, ACClient::handshakeTCP, gear ratios.
* `ksTrim` 0x1402396f0: first/last not of L" \t\n\v\f\r"; none → L"".

## `MD5CheckSum` (MD5CheckSum.obj; acs.pdb 0x6c)

`finalized` 0x0, `buffer[64]` 0x1, `count[2]` 0x44, `state[4]` 0x4c,
`digest[16]` 0x5c — RFC 1321's MD5: `update` 0x14023b2c0, `transform`
0x14023aa10, `finalize` 0x140239f70 (the bit count, the static `padding`
to 56 mod 64, the count; buffer and count cleared), `hexdigest`
0x14023a090 (`swprintf(L"%02x")` ×16; not finalized → L""). `md5(vector<
char>)` 0x14023a180 → MD5Result {hexRepresentation 0x0, result[16]
0x20}; `md5(path)` 0x14023a290: the file read whole (binary), its 16
bytes; `md5Folder(folder)` 0x14023a450: Path::getFiles(folder + L"*.*"),
every file's bytes appended, one MD5. Callers: ACClient (the multiplayer's
car checks).

## `jsonwriter` (JSONWriter.obj)

`Node` (vtable: dtor +0, GetType +8, GetCopy +0x10); `Value` (0x30:
valueStr 0x8, type 0x28 — VT_NULL 0, VT_wstring 1, VT_NUMBER 2, VT_BOOL
3; IsNull +0x18, Iswstring +0x20, Towstring +0x28: VT_NULL → L"null");
`Array` (0x20: children vector<Node*>; GetCount +0x18); `Object` (0x20:
vector<pair<wstring, Node*>>). Linked members only: Value(Value&)
0x14023ca90, Value(wstring) 0x14023cb00, Value(int) 0x14023cb60,
Value(float) 0x14023cbb0, Value(wchar_t*) 0x14023cc00, Set(int)
0x14023d550, Set(float) 0x14023d6e0 (a wstringstream `<<` — num_put's
`%g`, precision 6, through msvcr120: see "Measured"), the Array/Object
ctors, copies (each child's GetCopy), dtors, Add (Array::Add(Node&)
0x14023d050 and Object::Add(name, Node&) 0x14023d210 push GetCopy;
Add(Value) 0x14023d100 / Add(name, Value) 0x14023d280 a new Value), Clear
0x14023d3b0. `Writer` (result, root): writeNode 0x14023e160 (GetType 0 →
object, 1 → array, 2 → value), writeObject 0x14023e1f0 (`\n` + depth tabs +
`{\n`; entries joined by `,\n`, each depth + 1 tabs + `"name": ` then the
node at depth + 1; `\n` + depth tabs + `}`), writeArray 0x14023e080 (`[`,
children joined by `, `, `]`), writeValue 0x14023e640 (Iswstring → quoted,
nothing escaped). `FileWriter::Write` 0x14023d900: a wfstream (out|trunc)
with codecvt_utf8, the text — no `binary`, so the CRT's text mode writes
every `\n` as `\r\n` (the original's race_out.json begins `0d 0a 7b 0d
0a`, 2026-12-08); `WriteFile` 0x14023dba0 (static). Callers:
JsonOutputFile::writeOutputFile, WarningReporter::shutdown.

## `TagDocumentReader` (TagDocumentReader.obj)

`document` (map<wstring, TagDocumentText {text, linesCount}>). `load(file)`
0x14044e030: Path::fileExists false → `TagDocumentReader:: couldn't load
%S\n`; else a wifstream (UTF-8), the map cleared, tag = getline; while not
eof: the next line appended (+ endl) without a test, count 0; while not
eof: a line starting `[` ends the block; else the next getline, appended
and counted unless it starts with `[`; `document[tag.substr(1, size − 2)]
= {text, count}`; a line starting `[` becomes the next tag. `getText(name)`
0x14044df90 (by value): `document[name]` (inserting). Callers: ACHelp, the
setup help, the tutorial.

## Small classes

* `Speed` (0x4: `value` m/s; static `useMPH`): ctor 0x140239960 (0),
  Speed(float) 0x140239990, `fromKMH` 0x140239970 (· 0.277777791f,
  0x3e8e38e4 at 0x1404efa18), `fromMPH` 0x140239980 (· 0.44703999f,
  0x3ee4e26d at 0x1404efa1c), `kmh` 0x140058f50 (· 3.5999999f, 0x40666666
  at 0x1404acd78), `operator*` 0x140262e50 (Speed(f · value)).
* `PIDController` (0x14: P, I, D, currentError 0xc, integral 0x10):
  `eval(target, current, dt)` 0x14044e720 — e = target − current;
  integral' = e · dt + integral; out = (e − currentError) / dt · D +
  (integral' · I + e · P) (the instructions' grouping); currentError = e;
  `_fdtest` of e, out, integral' — any infinite/NaN → both state fields 0
  (one 8-byte store), 0; `reset` 0x14044e7e0, `setPID` 0x14044e7f0.
  Callers: AIDriver::stepSteer, ActiveActuator::eval.
* `FileChangeObserver` (0x30: lastFileTime FILETIME, filename, lastChanged
  GetTickCount): ctor 0x14023b400 → `observe` 0x14023b470 (CreateFileW,
  tested against 0 — a failed open is INVALID_HANDLE_VALUE, so no retry —
  GetFileTime, lastChanged = now), `hasChanged` 0x14023b440 (**now −
  lastChanged > 2000 → lastChanged = now, true: two seconds passed, the file
  is not compared**), `reset` 0x14023b530 (the file's time again).
* `ErrorBlob` (0x20: vtable, vector<wstring> blob): ctor 0x14023ba10, dtor
  0x14023ba30; filled and read by CarAvatar::initPhysics.

## Measured (2026-11-26) — acs.exe's own functions, case by case

`ode_oracle.exe <acs.exe> --kscommon <cases> <results>` (in the bottle;
acs.exe mapped as for every op, MSVCR120 / MSVCP120 / KERNEL32 imports
filled — the runtimes, no game DLL) runs ksCommon's functions on
`tools/kscommon_cmp gen`'s cases; `kscommon_cmp cmp` runs ours on the same
and compares token for token (format: tools/ode_oracle/kscommon_case.h).
Two seeds, 34 838 cases each: **0 differ** — string2wstring,
wstring2string, ksDecodeUtf8 (4000, edge-weighted bytes), ksEncodeUtf8,
ksEscapeJson…, ksReplaceStringW, ksSplitString, ksTrim, Path's getFileName
/ getPath / getFileNameWithoutExtension / doesFilenameContainsIllegalChar,
md5, PIDController::eval (3000, non-finite inputs included), Speed,
Trigger, jsonwriter Value(float) (4009) / Value(int) / Writer::writeObject
trees, INIReader::parse + getSections / getKeyes / getString (400 generated
files), getFloat (6000 numbers), getInt, getHex, getFloat3, getFloat4,
msvcr120's wcstod (3020) and wcstol. What the measurement found:

* **printf's `%g` in msvcr120 rounds ties away from zero** (0.001953125 →
  `0.00195313`, 816510.5 → `816511`, −58714.25 → `-58714.3`); exponents
  have three digits (`1e+006`); `1.#INF`, `-1.#INF`, `1.#QNAN` (sign
  clear), `-1.#IND` (sign set) — jsonwriter's numbers. Whether the
  original's own `%f` log lines (log.txt) round the same way is not
  measured: our printf still prints them.
* **getVector4's fourth token is L"\n"-delimited** (the notes said L",").
* **wcstod**: no `inf` / `nan` / hex; ERANGE on overflow and underflow to
  0, not on a subnormal; the digits round as a correct strtod
  (core/crt_wcstod.h).
* **getKeyes takes the section by value** (found when the oracle's first
  run passed a vector's element and saw it emptied).

Not covered by the oracle (file-system functions, whose results depend on
the bottle's files): Path::fileExists / readAllText / getFiles / getFolders
/ getLastModificationTime, INIReader(path) and its cache, TagDocumentReader,
md5(path) / md5Folder, FileWriter, SimpleFileEncrypter, FolderEncrypter
(its archive rules are vfs::AcdArchive's, checked on all 178 archives),
the clocks and kssystem (the platform's).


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

Ported: `kscommon/trigger.h`.

## `INIReader::getFloat`'s verbose line (read 2026-11-26, `inigetfloat.asm`)

With `verbose` (+0x41), a non-empty value is printed as `[%S] %S: %f\n`
(0x1404ef600) — log.txt's `[MIRRORS] FOV: 10.000000`. An empty value
(missing key included, or a single blank) takes the branch to 0x140235a42
without printing.
