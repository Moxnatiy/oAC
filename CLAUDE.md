# OpenAsetto

Licence: **MIT** (see `LICENSE`), as in OpenBattlefield2. Nothing from a source
with an incompatible licence enters `src/` (rule 4).

Goal: a clean-room reimplementation of the engine of **Assetto Corsa** (Kunos
Simulazioni, 2014) — an open engine that reads the user's own original install.
The reference build is the last one, **1.16.4** (Steam app 244210, depot 244211).

This is a **one-to-one port**, not a game "inspired by" the original. In a driving
simulator the difference is sharper than anywhere else: a car is a chain of
formulas fed by its data files, and a guessed formula or constant does not look
wrong — it drives a little differently, and nobody notices for months. So when we
do not know how something is done in the original, we write it down as debt
instead of filling it in with a guess.

The yardstick is the original itself: **the same inputs into the same car on the
same track give the same numbers, step by step.** Not "it feels right".

## What we already know (measured 2026-10-20)

The game came down through Steam's console (`download_depot 244210 244211`) into
`~/Library/Application Support/Steam/Steam.AppBundle/Steam/Contents/MacOS/steamapps/content/app_244210/depot_244211`.
At the first look it was **still downloading** (26 GB, a
`state_244210_244211.patch` beside the depot), so every count below is
provisional until "Day one" is run on the finished download.

`Game Files/` in the repository root is a symlink to the install (not in git).
**Since 2026-10-21 the install lives in the CrossOver bottle `assettocorsa`**
(Steam for Windows, `drive_c/Program Files (x86)/Steam/steamapps/common/assettocorsa`,
the same depot manifest), and the original runs there: docs/research/00-install.md
(hashes, counts), docs/research/01-running-the-original.md (how to start it).

Every row says how it was measured, so it can be measured again.

| what | measured | how |
|---|---|---|
| version | 1.16.4 | first line of `changelog.txt` |
| `acs.exe` | PE32+ x86-64, MSVC 2013 (`Microsoft Visual Studio 12.0` CRT in the PDB's modules), PE timestamp 1515579304 | `file`, `tools/pe_info.py` |
| `acs.exe` is wrapped by **SteamStub** | the entry point (rva 0x15ae310) lies in a `.bind` section of entropy 7.96; `.text` has entropy 6.41 — the code itself is **not** encrypted on disk | `tools/pe_info.py` |
| **`acs.pdb` ships beside it and matches** | RSDS GUID `9bee7421-88fe-47c4-b56c-15496409a8de`, age 47, in both; MSF 7.00; **249 274 type records**, 805 modules; built as `D:\dev\dev_pc_master_race\bin\AssettoCorsa\acs.pdb` | `tools/pdb_info.py` |
| other binaries with PDBs | `acs_x86.exe` + `.pdb` (the 32-bit build; match not checked), `acShowroom.exe` + `.pdb` (native, no `.bind`), `SteamStatisticsReader`, `server/acServerManager` (.NET), the SDK tools | `ls`, `file` |
| the launcher | `AssettoCorsa.exe`: a .NET assembly hosting an HTML UI through CEF3 (`launcher/support`: `CEF3.dll`, `AC.CEF3.dll`, `HttpServer.dll`, `SlimDX.dll`, `Steamworks.NET.dll`), themes in `launcher/themes` | `file`, `ls` |
| the dedicated server | `server/acServer`: ELF 32-bit i386, **Go (go1.8 in its strings), statically linked, with debug_info, not stripped**; `acServer.exe` the Windows build — Go too, but **go1.9** in its strings: the two builds are not the same compile | `file`, `strings` |
| a track on disk | `<track>.kn5`, `models.ini`, `ai/`, `data/`, `map.png`, `skins/`, `ui/` (layouts in subfolders, e.g. `drift`) | `ls content/tracks/drift` |
| shaders | `system/shaders/win`: `<name>_vs.fxo`, `<name>_ps.fxo` (compiled) and `<name>_meta.ini` (`[METADATA] ALPHATEST, SKINNED, PARTICLE, 2D`) — 216 files | `ls` |
| Python | 3.3: `system/x64/python33.dll`, `python33.zip`; the API's enums in `apps/python/system/acsys.py` (`CS.*` — 73 car-state channels, `WHEELS`, `AERO`, `CM`) | `ls`, the file |
| strings in `acs.exe` (UTF-16) | `acpmf_static`, `cfg/race.ini`, `/data.acd`, `\Assetto Corsa\setups`, `/Assetto Corsa/logs/py_log.txt` | a UTF-16 string scan |
| a car on disk | `<car>.kn5`, LOD kn5s (`_B`, `_C`, `_D`), `collider.kn5`, **`data.acd`**, `animations/`, `sfx/`, `skins/`, `driver_base_pos.knh`, `ui/` | `ls content/cars/abarth500` |
| content so far | 180 cars, 21 tracks (download unfinished) | `ls | wc -l` |

### The engine's own source tree (from `acs.pdb`'s module list)

These names are the engine's. Our modules are named after them, the way
OpenBattlefield2 names its modules after `BF2_r.exe`'s source tree.

| library | what its object files say it is |
|---|---|
| `ksPhysicsAC` | the car: `Car`, `Tyre`, `BrushTyreModel`, `BrushSlipProvider`, `TyreThermalModel`, `Suspension`, `SuspensionStrut`, `SuspensionAxle`, `SuspensionML`, `Damper`, `HeaveSpring`, `AntirollBar`, `Drivetrain`, `Engine`, `Turbo`, `Kers`, `ERS`, `BrakeSystem`, `ABS`, `TractionControl`, `StabilityControl`, `EDL`, `Wing`, `DynamicWingController`, `AeroMap`, `DRS`, `SlipStream`, `SteeringSystem`, `FFPostProcessor`, `PhysicsEngine`, `PhysicsObject`, `ThermalObject`, `Track`, `AISpline`, `AIDriver`, `TyreTester`, `Telemetry`, `SetupManager`… |
| `ksTyreModel` | `SCTM` |
| `ksPhysicsCoreODE` | `PhysicsCore`, `RigidBodyODE`, `CollisionMeshODE`, `RayCaster` — the wrapper over ODE |
| `KunosSim` | the engine core and renderer: `KN5IO`, `Model`, `Node`, `Mesh`, `SkinnedMesh`, `Material`, `Shader`, `ShaderManager`, `Animation`, `AnimationBlender`, `Camera*`, `HDR`, `PostProcess*`, `CubeMapRenderer`, `PvsProcessor`, `GraphicsManager`… |
| `kgl` | the D3D11 layer: `KGLShader`, `KGLTexture`, `KGLRenderTarget`, `KGLCBuffer`… |
| `ksCameraYebis`, `ksACCamera` | the game cameras, YEBIS post-processing (`CameraForwardYebis`, `YebisPP`) |
| `ksNetwork` | `TCPSocket`, `UDPSocket`, `UDPPacket` |
| `ksGame`, `SystemApps`, `ksGUI`, `ksPython` | the game shell, the built-in apps, the UI, the Python apps |
| `ksAudioFMOD`, `ksDI`, `ksThreads`, `ksParticleSystem`, `kml`, `ksCommon`, `ksSecurity` | sound, DirectInput, threads, particles, maths (`Spline`, `InterpolatingSpline`), common, the data protection (`data.acd`) |
| `acs` itself | `sim`, `SharedMemoryWriter`, `UDPCommandListener`, `ReplayRecorder`, `PluginManager`, `NKUtils`… |

### Third-party code inside

| library | evidence | what it means for us |
|---|---|---|
| **ODE** (Open Dynamics Engine) | `ode_single.lib` (90 objects); `dGetConfiguration`'s string `ODE ODE_EXT_no_debug ODE_EXT_trimesh ODE_EXT_opcode ODE_OPC_16bit_indices ODE_OPC_new_collider ODE_EXT_mt_collisions ODE_EXT_threading ODE_single_precision` | rigid bodies and collision are ODE, single precision, OPCODE trimeshes, threading (0.13 or later). Pin the exact version and build it the same way — rule 15 |
| YEBIS 2 (Silicon Studio) | `ext/yebis2/lib/2013/ppfx_dx11_x64.lib` (2173 functions, 643 KB) | the post-processing. **Its CPU side is ported** (the maintainer, 2026-11-21): resources, passes, constants; its shaders are not rewritten — all it creates are DXBC embedded in acs.exe, run through our translator. Measured by `tools/yebis_oracle` (docs/functions/yebis.md) |
| FMOD Studio + low level | `fmodstudio64_vc.lib`, `fmod64_vc.lib`, `fmod*.dll`; `sdk/audio/ac_fmod_sdk_1_9` | the sound is FMOD banks: **FMOD's own runtime** (1.08.12), a user-supplied dependency (rule 15a, `--fmod <dir>`); Kunos's layer is `src/audio` (docs/functions/ksAudioFMOD.md) |
| Python 3.3 | `python33.dll` | the in-game apps' API is ours to reproduce; the interpreter is CPython (open source, rule 15a), the version to settle when the apps start |
| Steamworks, LibOVR, OpenVR, Fanatec SDK, `acSDK` (Evotek), FW1FontWrapper, DirectX SDK (d3dx11, d3dcompiler, dinput8, XInput, DirectWrite) | the PDB's module list | identified, not reversed |

## Not established yet

None of these is used in `src/` until it has a source. Each row is a first task.

| what | where the answer is |
|---|---|
| the order inside a physics step (the rate is established: 3 ms, `dt = 0.003f`, driven by `ksGetTime()` in ms — `PhysicsDriveThread::run` 0x140123150, docs/functions/acs.md) | `PhysicsEngine::step` 0x140264760 |
| ~~the integration scheme~~ — **established**: `dWorldStep` (not QuickStep) after every car's step, collisions alternating dynamic/dynamic and dynamic/static per step (docs/functions/ksPhysicsAC.md, ksPhysicsCoreODE.md) | — |
| ~~ODE's exact version~~ — **established: 0.13.1** (a source path in the binary), configuration from `dGetConfiguration`; vendored in `third_party/ode` | — |
| which ODE functions acs.exe computes differently from upstream (`/fp:fast` rewrites) — one found (`dMassSetBoxTotal`) | each ODE function on the physics path against the binary; `third_party/ode/OPENASETTO_CHANGES.md` |
| the coordinate system, handedness, units | the renderer's is established: row-vector matrices (`p' = p · M`), right-handed, depth 0..1; `Camera::matrix` +0xc is right / up / −forward / position, `getPerspectiveMatrix` 0x14020ef00 (docs/functions/KunosSim.md) — and ours draws the original's own scene camera matrix from a shot (docs/research/01, "The scene camera of a shot"). Still open: a written statement of the kn5's and `Car`'s units (metres, from the data, not from the binary) |
| ~~`data.acd`'s layout and its protection~~ — **established**: FolderEncrypter + ksSecurity::keyFromString, all 178 archives decode (docs/functions/ksCommon.md, ksSecurity.md) | — |
| ~~which wins when a car has both `data/` and `data.acd`~~ — **established**: `data.acd` (INIReader ctor, Curve::load) | — |
| ~~the shared-memory pages and their layouts~~ — **established**: `Local\acpmf_*`, layouts generated from acs.pdb, physics page once per 3 ms step (measured 333.3/s on the original), every physics field's source (docs/functions/acs.md, docs/research/02-measuring-the-original.md) | — |
| what makes two session starts of the original differ at rest (not bit-reproducible from packet 1; 02-measuring-the-original.md) — a **respawn** (`tools/ac_command.py pit`) is bit-reproducible, within a session and across sessions (03-car-at-rest.md, tenth pass). Compared at the same physics step (ac_camera_probe's `# step`, `openasetto --shot-at-step`) the app's car matches the original's pose to 0.016 mm (01-running-the-original.md, "The pose", fourth pass) | what runs from `STARTING PHYSICS ENGINE` to the start's landing that a respawn does not repeat |
| ~~the car at rest after a respawn~~ — **established**: with `ac_shm_log` fixed (no torn reads), all eight respawns of `captures/orig_respawn8x_v2` match ours bit for bit on every channel ours publishes for 13 300 steps (40 s), tolerance 0 (03-car-at-rest.md, twentieth pass). Since 2026-10-29 also `tyreWear, tc, cgHeight, abs, autoShifterOn, airDensity, brakeTemp, brakeBias, currentMaxRpm, ballast` (with cfg/assists.ini applied, `physics/driving_assists`). Not published by ours yet: `rideHeight` (per graphics frame, `RaceEngineer`), `finalFF` (`Car::getSteerFF`, read in ksPhysicsAC.md) | those two; a session start (not only a respawn); input-driven cases |
| ~~a driven lap~~ — **established to the measurement's end**: lap3 (lotus_elise_sc, magione, a bot driving the pit lane and the lap) is bit-exact on every published channel, `numberOfTyresOut` included, for 44 975 steps (135 s) — curbs with the car's box colliders, contacts in the LCP, grass and sand (surface damping) — up to two packets both loggers lost (06-driven-case.md, fourth pass) | a lossless logger; a car with turbo / AWD / heave springs / brake temperatures (not ported) |
| ~~`PhysicsEngine::roadTemperature`~~ — **established**: the ctor leaves 26 / 30; `RaceManager::initOffline` writes race.ini `[TEMPERATURE] AMBIENT`, `ROAD` straight into the engine (docs/functions/acs.md); ported as `physics/session_setup` (`rest_probe --race-ini`) | — |
| ~~the C runtime~~ — **established**: Wine's builtin msvcr120 equals Microsoft's own bit for bit on all 2 700 000 recorded inputs (12.0.21005 x64 from the game's `vcredist_x64.exe`, `WINEDLLOVERRIDES=msvcr120=n` for `crt_probe` only), and `core/crt.h` equals both on all 27 functions: musl (FMA branch off) plus `src/core/src/msvcrt_math.cpp` for `sinf`, `cosf`, `asinf`, `acosf` (03-car-at-rest.md, nineteenth pass) | — |
| the graphics and static pages' field sources | `SharedMemoryWriter::update`, `writeStatic` |
| the UDP remote telemetry (port 9996: log.txt prints `RemoteTelemetryUDP :: creating socket on port 9996`) | `RemoteTelemetryUDP` (ctor 0x1401468e0, `listen` 0x140146cc0, `updateRTCarInfo` 0x1401477c0); not `UDPCommandListener`, the remote control on 9666 |
| ~~what `.fxo` is~~ — **established**: bare DXBC, Shader Model 4.1 vertex/pixel (144 files); acs.exe embeds 2649 more (SM 4.0, YEBIS); all 2793 read, translate to MSL and compile (`tools/dxbc_msl`, docs/functions/kgl.md) | — |
| what `_RDATA` (entropy 7.25) holds | not established |

## How the work goes

One pass is not "try something and see". It is four steps, and skipping any of
them is expensive:

1. **A measure.** First write down how we will know the task is done: a command,
   a number, a screenshot, a telemetry diff. "The car drives" is not a measure.
   "The abarth500 at rest on a flat surface settles to the same four wheel loads
   as the original's shared memory reports, within 0.1 N" is.
2. **A source.** The answer comes from the binary or from the game's data, not
   from memory, a forum or a physics textbook.
3. **Notes and code.** What was reversed goes into `docs/` and `src/` right away
   — **whole**, not just the side needed today (rule 3).
4. **Verification.** Run the measure. If it does not match, go back to the source
   rather than tweaking numbers.

A sign the pass went wrong: a third "let's try it this way" without a single new
look at the binary.

## Rules

### 1. Knowledge lives in files, not in the conversation

Never pull whole decompilations into the conversation. The order is: search (a
symbol, a string, an xref) → take apart **one** function → write the notes into
`docs/functions/<module>.md` — and do not go back to the binary for the same
question.

Write the notes **immediately**, while the binary is open. Every note carries the
address it came from (and, here, the PDB name); without it the note cannot be
checked.

### 2. Look whether the tool already exists

See "Tools". If it is missing — **make it first**, then work. One-off manual work
leaves nothing behind; a script is visible in git, can be re-run, and shows where
the answer came from.

### 3. Take a structure apart whole, not one field at a time

When a function, a format, a structure or an `.ini` section is open — write down
**all** the fields, **all** the keys, **all** the branches, including the version
branches (`[HEADER] VERSION=` exists in many of the car's files, and each version
is a branch in the reader). Even the ones not needed today:

* in the notes — a table of every field with its type, size, offset and the
  address it is read at;
* in the code — a structure with every field, the unused ones marked "not used
  yet", not silently dropped;
* fields whose purpose is unclear are written down too, with an honest "purpose
  not established".

The PDB makes this cheap: a class's layout is one query (rule 16).

### 4. Do not reinvent what is already done

The game's own data, the official documents in `sdk/` and Kunos's published
interface documents (shared memory, Python API, UDP telemetry, server plugins)
come first. Reverse engineering is for what is not available openly.

`reference/` (not in git) holds third-party work for comparison. Its licences
differ and most are **unknown or incompatible** with MIT: it is a source of
**hints**, not of code, and everything taken from there is verified against the
binary or the data. Before reading any of it, write its licence into
`docs/research/00-prior-art.md`.

### 5. Nothing is unpacked to disk

The install is read in place. `data.acd` is decoded **in memory**, kn5 textures
are taken out of the kn5 in memory; nothing extracted goes to disk or into git.
Test data in git is synthetic or tiny and made by us — never the game's files.

### 6. No fudged numbers

Every constant in `src/` comes from one of three sources, named next to it:

* the game's data (a `.ini`, a `.lut`, a kn5, a shader's meta);
* the binary (an address in `acs.exe`, with its PDB name);
* a direct measurement of the running original (telemetry, a RenderDoc capture).

Picking a number so that it "drives about right" is forbidden, even when the
result matches. With no source, leave it, write **"not measured"**, and say so.

An indirect conclusion is fudging too: a value that fits the telemetry is not
thereby the value the original uses.

### 6a. Every comment names the address it came from

The format (the angle brackets are placeholders, not a claim):

```cpp
// <what the value or the rule is> (`acs.exe`, <Class::method as acs.pdb names it>,
// 0x<address>). <Where the number itself comes from: an immediate, a field, a key>.
```

Addresses are the image's virtual addresses (`acs.exe`'s ImageBase is
0x140000000). If the source is the data, name the file and the key:
`data/tyres.ini`, `[FRONT] DY_REF` (`[HEADER] VERSION=7` in the SDK's abarth500
sample — say which version the rule was read for). If there is no address,
there is no source: write "not measured".

### 7. Behaviour is reversed too, not only numbers

Knowing *what* a value is, is not enough — we need **who sets it and when**: in
which step of the physics tick, before or after the integration, from which
input. The order of updates is behaviour.

### 8. Clean room

Code in `src/` is written from the behaviour notes; decompiler output is never
copied verbatim. The PDB's type layouts are facts about the data and may be
written down field by field; the code that uses them is ours.

### 9. Check yourself on the instrument, not in your head

A change to the renderer is done when it is visible in a screenshot next to a
capture of the original. A change to the physics is done when the telemetry diff
says so. A numeric proof of one kind does not stand in for another: "the
function returns 3.2" says nothing about whether the car settles where the
original's does. When something cannot be checked yet, say so plainly.

### 10. Files are edited with the built-in tools

Code changes go through `Read`, `Edit`, `Write` — not through
`python3 -c "s.replace(...)"` or `sed -i`. A blind substitution silently does
nothing when the text differs slightly, and hits the wrong place when the text
occurs twice. Scripts belong to pulling data out of the binary or the game's
files.

### 10a. The repository is in English

Code comments, `docs/`, `README.md`, this file, commit messages, and every string
a program prints. The conversation with the maintainer is the one exception: it
goes in whatever language suits (Ukrainian, so far).

### 11. One thing per file

`main.cpp` is the entry point: arguments, mode selection, the frame loop. Every
format, every physics component, every subsystem lives in its own module with
its own header and its own test. If it can be checked by a test, it does not
belong in `main.cpp` (OpenBattlefield2's `main.cpp` reached 6000 lines before
this was a rule).

### 12. When you do not know, open the binary — do not invent a way around

When behaviour does not match, the answer is looked for **in the binary**. Not
"let's try another coefficient", not "let's add damping so it stops
oscillating", not "let's take the neighbouring field, it looks about right". The
sign that you are working around instead of reversing: the comment you are about
to write wants to say "looks like", "tuned", "so it stops jittering".

### 13. What the original does is measured on the original

The data says what **exists** — a key in `tyres.ini`, a node in a kn5, a channel
in `acsys.py`. It does not say what the engine does with it. A claim about
behaviour comes from the binary or from a measurement of the running original,
not from the `.ini` plus reasoning, however sound the reasoning.

And the measurement's own limits are part of it. Before writing the answer, ask
what the instrument could not see: a channel sampled once per graphics frame
while the physics runs several steps per frame, a value smoothed for display, a
clamp, a default, a log line that rounds.

### 14. Floating point is behaviour

The original is x64 MSVC 2013 code: scalar SSE, single precision where its
fields are `float` and ODE is built single precision. A simulation diverges from
the last bit outward, so:

* every variable's type (`float`/`double`) is taken from the PDB, not chosen;
* the order of operations follows the decompilation;
* **acs.exe itself is built with `/fp:fast`-style rewrites** (established
  2026-10-21): divisions by constants became multiplications by float
  reciprocals — `dMassSetBoxTotal` multiplies by 0.083333336f (0x1404c6510),
  `CubicSpline` by 0.33333334f. Kunos's code is safe, because we follow the
  decompiled operations, which are the compiled ones. **ODE is not**: we compile
  it from source, so every ODE function on the physics path must be checked
  against the binary; changes go into `third_party/ode/OPENASETTO_CHANGES.md`
  with their address;
* the physics is compiled without contraction into FMA and without fast-math
  (`-ffp-contract=off`, no `-ffast-math`; clang contracts by default, and arm64
  has FMA everywhere). The 23 ODE functions of `dWorldStep`'s path contain no
  FMA instruction (checked 2026-10-21, `OPENASETTO_CHANGES.md`); Kunos's
  own code is not checked yet — look for `vfmadd*` before assuming;
* **The decompiler regroups float products** (found 2026-10-22 in
  `SCTM::solve`): Ghidra prints `a * b * c` left to right where the
  instructions compute `a * (b * c)` — `(3 − 2q)·(q·q)`, `(x/s)·(fx·dx)`,
  `cos·(speed·sr)` were all printed ungrouped. Four such slips made
  `SCTM::solve` differ by 1 ulp. **Take the grouping of every float
  expression from the disassembly** (`DisassembleByName`), never from the
  decompilation; code ported from decompilation alone is suspect until an
  oracle has run it;
* **A constant is its bits, not its decimal** (found 2026-10-28): write a
  float with 9 significant digits (a double with 17), taken from
  `pe_read --f32/--f64`, and name the bits beside it — `0.10197838f` is
  0x3dd0da0a while Car::step's constant is 0x3dd0da0b; Kunos's "1/2π" is
  0.15915507152579872, not 1/2π. `tools/literal_check.py` finds the misses;
* MSVC also **vectorised some loops** (`_dSolveL1`'s remainder rows: a
  reassociated sum; `_dLDLTRemove`: division by `RCPPS` + Newton–Raphson).
  Scan each function for packed arithmetic, not only for divisions.
  `RCPPS`/`RSQRTPS` are the CPU's own tables, not IEEE: ours are the
  bottle's, measured over every float (`core/sse_approx.h`, tools/rcp_probe).
  A division can also become a reciprocal times something
  (`−w/δw` → `(−1/δw)·w` in `dSolveLCP`): count DIVSS against the source
  *and* look at what each one divides;
* the CRT's transcendental functions (`sinf`, `cosf`, `powf`, `expf`,
  `atan2f`…) are not bit-identical between MSVC and Apple's libm. acs.exe takes
  the CRT from **`MSVCR120.dll`** (imported, not linked statically —
  `tools/pe_info.py`), so the reference implementation is that DLL's — and
  **in the bottle that DLL is Wine's builtin**, not Microsoft's (measured
  2026-10-22, `tools/crt_probe`: 1 ulp on 0.1–13 % of inputs against Apple's
  libm for every transcendental function; `sqrt`, `fmod`, `floor`, `ceil`
  agree) — and Wine's builtin gives **the same bits as Microsoft's own DLL**
  on every input measured. The bottle is the reference (the maintainer,
  2026-10-22): **the physics — and every tool that publishes a value the
  original computes with the CRT — calls `oac::crt::` (`core/crt.h`: musl
  plus `src/core/src/msvcrt_math.cpp`, equal to msvcr120 on all 27
  functions), never `std::sin` & co.**; check which function acs.exe calls at each site
  (`sinf` or `sin`) in the disassembly. Where the
  telemetry diff shows a divergence starting at one of them, that is a finding to
  write down, not noise to accept.

### 15. Library code is identified, not reversed

ODE is open source (dual BSD/LGPL): we use the **same version, built with the
same configuration** (`ODE_single_precision`, OPCODE trimesh with the new
collider and 16-bit indices, threading), and verify the match against acs.pdb's
ODE types and functions. Reversing ODE's code out of `acs.exe` would be wasted
work. The same goes for the CRT and the STL (Ghidra's Function ID), FMOD, YEBIS,
Python: find where Kunos's code calls them, reverse *that*.

### 15a. An available SDK is a dependency, not a rewrite

When the library acs.exe uses (or its SDK) can be obtained openly — open
source, or a vendor SDK anyone can download — we **take it as a dependency and
call it**, the same version as the original's (or the nearest that is
available, the difference written down), instead of rewriting it from scratch
(the maintainer, 2026-12-05). Our work is Kunos's code on top of it.

* **Where it lives** by its licence: an MIT-compatible one is vendored or
  fetched by the build (`third_party/`, pinned like ODE); one that may not be
  redistributed (FMOD's EULA) is a **user-supplied** dependency — not in git,
  opened at run time from a path the user gives (`--fmod <dir>`), with the
  engine working (silently, with a log line) without it. Never copy its code
  or headers into `src/`.
* **Write it down**: `docs/research/00-prior-art.md` gets the library, the
  version, where it comes from and its licence; the module's notes say which
  of its functions we call and where the version differs from the
  original's.
* **It is still measured**: a library computing what the original computes
  (the physics' ODE, the CRT) must give the same bits (rules 14, 15); a
  library whose output is not a number we compare (the sound card's output,
  the font rasteriser) is checked by its calls and their arguments.
* A downloadable SDK needing an account or a licence click is fetched by the
  maintainer, not by an agent: say which version and where to put it.

### 16. The PDB is the dictionary

acs.pdb gives every function its name and every class its layout: field names,
offsets, types, vtables. Load it into Ghidra before anything else, and never
invent a name or a layout that the PDB has. What the PDB does **not** give is
behaviour — that comes from the code.

### 17. The DRM stub is not touched

The SteamStub wrapper (`.bind`) is not removed, patched or run around. Static
analysis works on `acs.exe` as it is on disk (its `.text` is in the clear),
together with acs.pdb. Dynamic measurements happen on the game as it normally
runs. If a question ever seems to need more than that, stop and ask the
maintainer.

### 18. Every function met and not ported goes into the register

When a port meets a function it does not port — a call it skips, a branch it
leaves out, a field it leaves at a default, a lambda it does not follow —
that function goes into `docs/not-ported.md` **in the same commit**: its
address and acs.pdb name, who calls it, what it waits on (the system not
ported yet), and the stand-in the port uses meanwhile (nothing, a default, a
warning, a skipped branch). The entry leaves the file in the commit that
ports it. `reference/acs-functions.md` says which functions have no port;
the register says why, and what runs in their place — so no stand-in is
ever taken for the original's behaviour, and no gap is found twice.

## Sources of truth

The truth is in the **client**, `acs.exe`. Order of work: the game's data →
`acs.exe` in Ghidra with acs.pdb → the running original → the side binaries →
the official documents → hints.

| source | what it gives | when to reach for it |
|---|---|---|
| **game data** | `content/cars/*` (kn5, `data.acd`, ini, lut, ksanim, sfx), `content/tracks/*`, `system/cfg/*.ini`, `system/data/*`, `system/shaders/win/*`, `apps/python/system/acsys.py` | always first: most "engine constants" live in the data |
| **`acs.exe` + `acs.pdb`** | the original's behaviour, with every function named and every class laid out | **the main source** |
| **the running original** | shared memory, the Python API, `log.txt`, the dev apps and the telemetry export, replays, RenderDoc captures | to measure what the code does; the only source for what is drawn |
| `acShowroom.exe` + `.pdb` | the same `KunosSim` renderer in a small, unwrapped program | a second view of the renderer's code |
| `acs_x86.exe` + `.pdb` | the 32-bit build of the same game | a cross-check where the x64 code is unclear; **x64 is the reference** |
| .NET binaries (`AssettoCorsa.exe`, `ksEditor`, `knSusEditor`, `ksNet.dll`, `ksMathCore.dll`, `acServerManager`) | decompile to readable C#: what the launcher writes into `race.ini`, the editor's kn5 writer, the suspension editor's geometry | the launcher's protocol with `acs.exe`; the formats from the writing side |
| `server/acServer` (Go, symbols, DWARF) | the multiplayer server whole, named | the network protocol from the server's side |
| official documents | `sdk/dev/car_pipeline_2.0rev/AC_Pipeline_PUB_Rev2.0.pdf`, `sdk/audio/AC Audio Pipeline 1.9.pdf`, `sdk/modding_changelog.txt`, the tyre samples in `sdk/dev/v1.5_tyres_ac`, the server plugin example `ACSProtocol.cs`; Kunos's published documents for shared memory, the Python API and the UDP telemetry | what the data means to its authors — cite with version |
| hints | community tools and documentation (kn5 importers, Content Manager, Custom Shaders Patch's documentation, AssettoServer, forum threads, Kunos developers' blog posts) | an idea where to look; **never** the answer |

## Measuring the original

The instrument for the physics is a **telemetry diff**: the same input into the
original and into ours, both logged per physics step, compared channel by
channel. The first channel to diverge names the function to read: wheel loads
before slip means the suspension; slip before forces means the tyre's kinematics.

What the original offers, in the order to establish them:

* **`log.txt`** (`Documents/Assetto Corsa/logs/`) — what the game prints while
  loading; the strings lead to the code that computes the values.
* **Shared memory** (`acpmf_static` is in the binary's strings; `acpmf_physics`
  and `acpmf_graphics` are the names Kunos's document gives — confirm them in
  `SharedMemoryWriter`): wheel loads, slip, suspension travel, pressures,
  temperatures, the final force feedback… The layouts come from acs.pdb
  (`SharedMemoryWriter`'s types), checked against Kunos's document. **Our engine publishes the same pages** — then one reader logs both.
  Establish how often a page is written (its packet id per step or per frame)
  before trusting a per-step comparison.
* **An in-game Python app** (`tools/ac_probe/`, installed into the original's
  `apps/python`): `ac.getCarState` with the 73 `acsys.CS` channels — slip angle,
  slip ratio, `Mz`, loaded radius, contact points… It runs once per graphics
  frame: log the step counter beside every sample (rule 13).
* **The engine's own instruments**: `system/cfg/assetto_corsa.ini`'s
  `[AC_APPS] ENABLE_DEV_APPS`, `[TELEMETRY] EXPORT_ENTIRE_SESSION` and
  `DEBUG_PHYSICS`, and `TyreTester` in `ksPhysicsAC` — what each produces is not
  established yet.
* **Input** (since 2026-10-29, docs/research/06-driven-case.md): the keyboard
  provider reads `GetAsyncKeyState` on the physics thread, so `tools/ac_input`
  (`SendInput` in the bottle) drives the original; the ESC menu's Drive (a
  click) lifts the controls lock (brake 1). The original's inputs are not
  replayed into it but **recorded**: the physics page's gas, brake and steer
  are the controls each step used, and `rest_probe --inputs` feeds them to
  ours step for step (the page's gas is zeroed during the auto shifter's
  cutoff — held from before it). Each session has its own rear toe-link
  anchors (set at its first step; a respawn keeps them): take them from a
  world dump of that session (`rest_probe --inject-anchors`). With that,
  **`orig_case3` is bit-exact over all 9500 steps** — throttle, shifting,
  pulling away, steering, braking (06-driven-case.md, third pass).
* **Per-function oracle in batch** (06-driven-case.md, third pass): before
  chasing a divergence in a capture, run `rest_probe --batch-cases` over the
  steps and `ode_oracle.exe --batch`, then `batch_cmp.sh` — every ported
  function against acs.exe's own code on every step at once. When all agree
  and the capture still diverges, the state differs: `ac_car_dump` +
  `rest_probe --car-image` + `car_diff.py` name the fields.
* **Frames**: RenderDoc captures of the original (D3D11) are the only source for
  renderer measurements.

**The original runs in the CrossOver bottle `assettocorsa`** (decided by the
maintainer, 2026-10-21): the data, `log.txt`, the shared memory and the Python
probe are all taken there, the shared-memory reader running inside the same
bottle. RenderDoc and a virtual controller are Windows tools and are not part of
that setup; until a way to get frames and scripted input inside the bottle is
found and written down, renderer measurements and input-driven physics cases
are **not measured**, and the measures that need no input come first. Record
what was tried and what worked in docs/research/01-running-the-original.md.

## Tools

Binary work goes through **Ghidra** with acs.pdb loaded (the `ghidra` MCP server,
or REA for one-function dossiers — see below). Scripts are for lists and constants,
never for control flow.

| tool | what it gives | status |
|---|---|---|
| Ghidra project `ghidra_projects/acs` (`acs.exe` with acs.pdb applied) | names, layouts, vtables, decompilation | **works**. Ghidra 12.1.4, `JAVA_HOME=/opt/homebrew/opt/openjdk@21`. Ghidra does not find the PDB by itself: import with `-preScript SetPdb.java <pdb>` (tools/ghidra_scripts); 360 s |
| **`ghidra` MCP server** (`pyghidra-mcp`, the same project over MCP): `decompile_function`, `disassemble`, `list_xrefs`, `search_symbols_by_name`, `read_bytes`, `rename_function`, `set_comment`, `gen_callgraph`… (20 tools) | the named decompilation and the disassembly without a shell round trip; a call graph for "who calls this" | **works** (2026-11-23): configured in `.opencode/opencode.json` (machine paths, not in git — copy `.opencode/opencode.json.example`), `GHIDRA_INSTALL_DIR=/opt/homebrew/opt/ghidra/libexec`, `JAVA_HOME=/opt/homebrew/opt/openjdk@21/libexec/openjdk.jdk/Contents/Home`, `--project-path ghidra_projects/acs.gpr`. It opens the existing project without re-analysis (~40 s to start), `binary_name` is `acs.exe`, and the tools reach the session as `tools.ghidra.*`. Checked against our own tools: `RaceManager::startRace` = 0x140141470, `PhysicsDriveThread::run` = 0x140123150, both decompile with the PDB's names. **The server holds the project's write lock: while it runs, `analyzeHeadless` aborts with `LockException: Unable to lock project` (measured 2026-11-23) — one tool at a time: batch dumps go through `DecompileByName.java` with the MCP server disconnected, single functions through the MCP.** Limits: the program opens with `update=False`, so renames and comments live in memory until the `save` tool (not run end to end); `search_code`/`search_strings` need a chroma index that is **not** built (`code_indexed: false`) — strings go through `StringRefs.java`; `list_xrefs` wants a symbol name (a bare address can come back "Ambiguous match"); **rule 14 still applies**: grouping comes from `disassemble` (or `DisassembleByName.java`), and a whole decompilation goes to a file, not into the conversation |
| `tools/ghidra_scripts/DecompileByName.java` | functions whose name contains a substring (or, for `@0x<address>`, the function containing that address — Ghidra folds some lambdas under another name) → a file under `ghidra_projects/decomp/` | works: `analyzeHeadless ghidra_projects acs -process acs.exe -noanalysis -readOnly -scriptPath tools/ghidra_scripts -postScript DecompileByName.java <out> <substr>...` |
| `tools/pe_info.py <pe>` | sections, entropy, entry point, imports, the RSDS record (PDB GUID, age, path) | works (standard library only) |
| `tools/pdb_info.py <pe> <pdb>` | does the PDB match the exe; type count; the module list (`--modules`, `--libraries`) | works |
| `tools/pdb_type.py <pdb> <Class>` | one class's layout as a notes table: offset, size, type, name; `--methods`; `--list <substr>` | works |
| `tools/pdb_sym.py <pdb> <Class::method>` | public symbols with their VAs; `--address` for the reverse | works |
| `tools/pe_read.py <pe> <va>... --wchar/--wstr/--str/--f32/--f64/--i32/--hex N` | a constant the decompiler shows only as a label (`u__`, `__real@…`) | works |
| `tools/literal_check.py <pdb> src tools --pe <exe> --exclude src/core/src/msvcrt_math.cpp [--absent N]` | every float literal in our code against acs.pdb's `__real@<bits>` constants and `.text` immediates: a literal 1–4 ulp off one of them is a decimal with too few digits (`0.10197838f` is 0x3dd0da0a, the binary's 0x3dd0da0b); `--absent` lists long literals found nowhere | works: run it after writing a constant |
| `tools/ghidra_scripts/DisassembleByName.java` | the instructions of named functions → a file: which field an instruction writes, which immediate a constant is | works (same command line as DecompileByName; a headless run is ~15 s) |
| `kn5_info` (C++, `build/<preset>/tools/kn5_info`) | one kn5 in full, or `--all <dir>`: every kn5 read exactly to its end | works: 1089/1089 files of the install, 71 s |
| `acd_list` (C++) | `<content/cars>`: every data.acd decoded in memory, every ini/lut inside read with the engine's readers; `<car>`: its key and entries; `<car> --show <file>`: one decoded file to stdout | works: 178/178 archives, < 1 s |
| `car_probe` (C++) | builds a car's physics objects with our engine and prints what the original prints in log.txt (today `LOCAL INERTIA`); `--all <content/cars>` | works: lotus_elise_sc matches the original bit for bit; 178/178 cars build |
| `tools/ghidra_scripts/StringRefs.java` | strings containing a substring → every function referencing them | works |
| `tools/ghidra_scripts/RefsTo.java` | addresses or exact symbol names → every reference with its function | works; summarise its output with grep, it can be long |
| `tools/ghidra_scripts/Callees.java` + `tools/callee_status.py <pdb> <callees> [--missing]` | what the given functions call (addresses or `@file`, e.g. the VAs of `acs_inventory.py --functions`): direct targets named, indirect calls as their instruction (a vtable slot to resolve); the status script marks each callee's library, size, read / ported and sums the unported ones per library | works: ksGame's 76 functions → 444 lines; read-only, runs beside the MCP server |
| `tools/tree_adds.py <decompiled.c> [function]` | a reading aid for the GameObject tree: each `addGameObject` line of a DecompileByName file with its parent and the class of the nearest constructor before it (the folded body's template argument says nothing) — candidates, each line then read | works: the 124 call sites of ksGame.md's table |
| `tools/ghidra_scripts/FindOperand.java` | every instruction whose text contains a substring (`"+ 0x178]"`, optionally `"MOVSS:+ 0x12c]"`) with its function — who touches a field the decompiler cannot name | works: found ACCameraManager's fade lambda by `fadeTime`'s offset; a whole-binary scan, ~1 min |
| `llvm-pdbutil` (`brew install llvm`) | dump a type, publics, globals, a module's symbols | not needed so far (the tools above) |
| REA (`reference/rea`) | one function whole as an evidence record; a dossier goes to a file and is read with `tools/rea_dossier.py`, never pasted | check it takes x64 PE and whether it applies the PDB |
| `ilspycmd` | the .NET binaries as C# | install |
| Ghidra's Go support, GoReSym | `acServer`'s functions, types, strings | when the network starts |
| `dxbc_msl <install> [--compile] [--dump <name>|#i]` (C++, `src/kgl`) | every shader of the install (`.fxo` and acs.exe's embedded DXBC) read by `kgl/dxbc.h` and translated by `kgl/msl.h`; `--compile` compiles each with Metal through SDL_GPU; `--dump` prints one translation | **works**: 2793/2793 parse, translate and compile (~8 min with `--compile`) |
| `kgl_probe <install>` (C++) | kgl end to end: the original's `GL`/`GLTextured` programs draw into an offscreen target through `kgl/kgl.h`, read back and checked pixel by pixel | **works**: 16 384/16 384 channels as expected |
| `ksanim_info <file>` / `--all <dir>` (C++) | a `.ksanim` read with `model/ksanim.h`: version, sets, frames; `--all` every file under a folder, each to its last byte | **works**: 1426/1426 of the install (201 version 1, 1225 version 2), 1.3 s |
| `ai_spline_info <file.ai>` / `--all <content/tracks>` (C++) | a track's AI spline read with `physics/ai_spline.h`: version, points, payloads, lap time, the spline's length (computeSplineLength) | **works**: 129/129 of the install; magione's fast_lane 2455.793701 = the original's `TRACK LENGTH` |
| `ini_dump`, `lut_dump` (C++, built with the project) | the formats, each read to its end | to make, one per format, each with a test |
| `tools/ac_probe/` (Python 3.3 app for the original) | per-frame log of the car-state channels with the step counter | to make |
| `tools/yebis_oracle` — `yebis_oracle.exe <acs.exe> <script> <log>` (Windows, `build.sh`) + `resolve.py` | acs.exe's own YEBIS run on a **recording D3D11 device** (stubs generated from mingw's `d3d11.h`, mapped as ode_oracle, `.bind` never runs): a script calls the PPFX API as Kunos does (`cases/*.in`, names → VAs by `resolve.py`), the log holds every resource with its initial data, every shader by hash, every draw with its state and every constant buffer's bytes — the CPU side of the original's post-processing, without a GPU | **works**: one frame at 1512×982 — 77 textures, 1538 buffers, 63 passes, 25 shaders all byte-identical to acs.exe's embedded DXBC; deterministic but for one uninitialised word (docs/functions/yebis.md). `trace <functions>` (int3 on each function's first byte of the private mapping) lists the functions a case reaches: 642 (316 KB) for the default case — the port's scope. `stacks` names who made each device call; `watch <function> <label> [<arg>:<bytes>]` logs every call's arguments (re-armed by single-stepping); `peek <va> <offset> <bytes>` reads a global object's fields (CPostEffect at 0x14155d670) — the checks inside a function |
| `yebis_probe <ours.log> [<original.log>]` (C++) | our `src/yebis` on its recording device; with an oracle log, the first differing line | works: `IGPUDevice::InitializeDevice`, `IGPUTexture` with its level surfaces, `CTextureUtil::InitializeDevice`'s textures (dither, Gaussian noise, spectrum, falloff, solids, ramp), its depth surface and draw-buffer rings, then `CPostEffect::Initialize`'s format selection, render buffer (`CRenderTextureArray`), effect colour/alpha work, `CRenderGlare`'s and `CDepthOfField`'s textures with `CRenderTexturePool`, the luminance queries and the clears — 2475/2475 lines identical, bytes included: the whole of `CPostEffect::Initialize`; the sources (2485/2485). CPostEffect's 3032 bytes against the oracle's `peek` after Initialize (`UpdateParameters` included) and after the case's setters: 0 words differ. The oracle's `stacks` names who made each device call |
| `tools/ac_world_dump` (Windows, `build.sh`) + `tools/ode_oracle/world_diff.py` | the running original's ODE world read from acs.exe's memory (`ReadProcessMemory` only, nothing written, `.bind` untouched — allowed by the maintainer 2026-10-22) as an op-3 case; `world_diff.py` compares it field by field with ours (`rest_probe --world-case <p> --world-step <k>`) | **works**: found the rear steer-link anchors (sixteenth pass) |
| `tools/ac_camera_probe` — `run.sh <dir> [s]` (Windows exe, `build.sh`) + `openasetto --camera <dir>/camera.txt` | the original started; `s` seconds after TIME TO INIT the probe presses F8 itself and writes the scene camera of the very frame the shot saves (ScreenCapturer's frameSkip; fov, matrix, near, far, shadow splits; `ReadProcessMemory` only); the shot and log.txt copied (BMP); the physics step, car 0's pose and the lighting of the shot (`# step`, `# shotWorldMatrix`, `# lightingSettings`); ours draws from that camera, `--shot-at-step <n>` at the same step; `watch.sh <dir> [s]`: the scene camera's matrix history from the game's start | **works**: the two frames overlay within a few pixels (01-running-the-original.md, "The scene camera of a shot") |
| `tools/ac_pit_probe` — `run.sh [s]` (Windows exe, `build.sh`) | the original started with the user's race.ini; `s` seconds after TIME TO INIT its PitStop (found by vtable 0x1404b7950) printed: state, pitPosition, the pit indicator node's isActive, matrix, matrixWS (`ReadProcessMemory` only); the game closed | **works**: the indicator at AC_PIT_0, as ours (acs.md, "PitStop") |
| `tools/ac_setup_probe` (Windows, `build.sh`) | from before the session loads, the running original's `Car` found by its vtable; polls `PhysicsEngine::stepCounter` with the fuel, tyre 0's compound and pressure, suspension 0's camber, printing each change with the step counters around it (`ReadProcessMemory` only) | **works**: the setup screen's changes land on step 1 in both race starts (02-measuring-the-original.md) |
| `tools/ac_transponder_probe` — `ac_transponder_probe.exe <s>` (Windows, `build.sh`) + `lap_case.sh <out dir> [s]` | car 0's `TimeTransponder` (t, lastLap, lapCount, cuts, each line's status) polled with `stepCounter`, the physics page's packetId, `physicsTime` and the race's `startTimeMS` (`ReadProcessMemory` and the page read-only); `lap_case.sh`: the original started, Drive, the probe and `drive_case.sh` (the bot's lap), the world dumped, the game closed. `rest_probe --race-start <startTimeMS> <physicsTime> <step>` puts the measured race start on our clock; `rest_probe` prints `LINE PASSED`, `SECTOR SPLIT`, `LAP COMPLETED` with the step. Also car 0's `SplineLocator` once per step seen (`loc` lines; a 1 ms sleep per loop, or the loggers lose packets); `rest_probe --locator-log` + `loc_cmp.py <probe out> <ours> --from --until` compare them bit for bit (torn reads named) | **works**: crossings on the same steps as ours, the same ms; the locator equal on 14193 samples (06-driven-case.md, "Lap timing", "The spline locator") |
| `ode_oracle` op 9 (generic call) + `--batch`, `rest_probe --batch-cases <dir> <from> <to>`, `batch_cmp.sh` | **any** acs.exe function on our state laid out in acs.pdb's layouts (`tools/ode_oracle/call_case.h`; images `Tyre::acsImage`, `Suspension::acsImage`, `car_case.h`, `tyre_case.h`, `suspension_case.h`); the batch writes every hooked function of every step (Tyre::step's calls, steer links, AeroMap, plus op 3 world and op 4 components) and runs them in one Wine process | **works**: 5610 cases over orig_case3's steps 4950–5136 in ~2 s, all identical (06-driven-case.md, third pass) |
| `tools/ac_car_dump` (Windows, `build.sh`) + `rest_probe --car-image` + `tools/ode_oracle/car_diff.py` | the running original's Car (tyres inline) and four Suspensions as bytes (ReadProcessMemory only), against ours, every differing field named by its acs.pdb path — the state the oracle cannot see | **works**: found modelData.Fz0, the grain/blister keys' section, LINEAR_STEER_ROD_RATIO |
| `ode_oracle` ops 7 and 8, `sctm_search` | op 7: acs.exe's `SCTM::solve` on our SCTM and input (`rest_probe --sctm-case <p> --sctm-step k --sctm-tyre i`); op 8: a tyre's ray against the hit mesh's triangles with acs.exe's ODE (`--ray-case <file>`, same step/tyre options); `sctm_search <case> <ndSlip>`: which single solve input, moved by ≤ 400 ulp, gives the original's page `wheelSlip` | **works**: both bit-exact on step 10; the search named the grip input |
| `ode_oracle.exe --kscommon <cases> <results>` + `kscommon_cmp gen <cases> [seed]` / `cmp <cases> <results>` | ksCommon's functions in acs.exe (string conversions, UTF-8, Path's string functions, INIReader's parse and getters, MD5, PIDController, Speed, Trigger, jsonwriter, msvcr120's wcstod / wcstol) on generated cases against `src/kscommon`, token for token (MSVCP120's imports filled too: the C++ runtime, no game DLL; format `tools/ode_oracle/kscommon_case.h`) | **works**: 2 × 34 838 cases, 0 differ (ksCommon.md "Measured") |
| `tools/crt_probe` — `crt_probe.exe` (Windows, `build.sh`) + `crt_cmp` | the C runtime's math as the bottle resolves acs.exe's `MSVCR120.dll` import, against ours (`core/crt.h`): `crt_cmp gen <cases>`, `crt_probe.exe <cases> <results>` in the bottle, `crt_cmp cmp <cases> <results>` — per function the records that differ and the largest ulp gap; `crt_cmp one <cases> <function> <a> [<b>]` makes a one-record case from a value printed in `%a` (e.g. `rest_probe --sctm-case`'s camber `asinf` argument) | **works**: the bottle's msvcr120 is Wine's builtin; with musl 22 of 27 functions identical |
| `tools/ac_shm_log` (Windows, `build.sh` with mingw-w64) | per-step log of the original's shared-memory pages, run in the bottle; keeps for each packet the latest copy confirmed by re-reading `packetId` (two equal copies were not enough: torn reads under Wine) | **works**: no torn packets since 2026-10-22 (`orig_respawn8x_v2`); captures before that tear |
| `replay_drive` (C++) | a replay car's recorded inputs (gas, brake, steer, gear per 30 ms frame) through our physics from an injected frame-0 state, against the recording: position error, speed, rpm; `--clutch`, `--trace n` | works; with TC and `--blankets` 0.6 m at 1.2 s, 4.7 m at 3 s; the gearing differs (docs/research/05-replay-drive.md) |
| `acr_info` (C++) | a replay (`.acr`) read to its last byte with `src/replay`: header, cars, `--car i --frame k` one car's pose | **works**: `content/benchmark/benchmark.acr` |
| `tools/ac_input` — `ac_input.exe <script>` (Windows, `build.sh`) + `drive_case.sh` | a timed script of `SendInput` key and mouse events into acs.exe in the bottle (`<ms> down|up <vk>`, `<ms> click <x> <y>` in client pixels, `<ms> front`); `drive_case.sh` logs the pages, respawns car 0 and plays a script | **works**: Drive unlocks (`click 49 173`), keys reach `GetAsyncKeyState` (06-driven-case.md) |
| `openasetto` (C++, `src/app`) | the program: wWinMain's order, the splash screen while the session loads (`--splash-screenshot <bmp>`: the last loading frame), then the session drawn by KunosSim's renderer (track Model with track_skins.ini, the car with its skin, `renderPass` from a free camera; the benchmark keeps the debug view); stdout into the terminal and `Documents/Assetto Corsa/logs/openasetto_log.txt` (not `log.txt`: the bottle shares Documents); car 0 on the keyboard (controls.ini), F6 the car cameras; `--key-script <file>` plays a tools/ac_input script from TIME TO INIT instead of the keyboard, `--controls-log` prints the controls every 100 steps | works; the splash equals the original's but for glyph rasterisation (01-running-the-original.md) |
| `tools/ac_input/splash_capture.sh <dir> [s]` | the original started and its screen captured every 0.4 s (`screencapture`), the game raised to the front through System Events, its log.txt kept | works from the app's Terminal panel (Screen Recording granted); raising the game needs the Automation permission for System Events; GDI from inside the bottle gives black frames, SetForegroundWindow does not raise it |
| `tools/ac_input/session_shot.sh <dir> <s>...` | the original's own F8 screenshots (ScreenCapturer) at the given seconds after TIME TO INIT | works; the shot has no GUI (taken before it is drawn) |
| `tools/frame_diff.py <ours> <capture> [--out d.png] [--region NAME X0 Y0 X1 Y1]...` | a frame of ours against a capture of the original: the capture's ICC profile converted to sRGB, a Retina capture halved, the differing regions listed; `--region` compares one rectangle (the GUI over an unported scene) | works: the splash screen, 0.264 % of pixels (glyph edges); the ESC menu's buttons ≤ 0.033/255 |
| `tools/ac_key` — `ac_key.exe <vk>` (Windows, `build.sh`) | one key press posted to acs.exe's window in the bottle; `0x77` (F8) is the game's own screenshot (`Sim::onKeyDown` → `ScreenCapturer::takeScreen`) into `Documents/Assetto Corsa/screens` — the frame capture of the original | **works** (docs/research/04-benchmark.md) |
| `tools/ac_drive` — `ac_drive.exe <fast_lane.ai> <s> [--pit <pit_lane.ai>] [--flip]` (Windows, `build.sh`) | a bot that drives the original along a track's AI line with the keyboard (SendInput), reading the pages; `drive_case.sh` runs it for a `.drive` script | **works**: a lap of magione from the pit box (06-driven-case.md, fourth pass) |
| `shm_log_merge <a> <b> <out>` (C++) | two ac_shm_log captures of one run merged by packetId (drive_case.sh runs two loggers) | works: packets lost by both only during the physics' catch-up |
| `rest_probe --respawn-steps N`, `--collide-case <prefix> <from> <to>` + `ode_oracle` op 10 | the steps before the respawn as the original's count (respawn packet + 300: ABS/TC tick phase); a car box collider against the track through acs.exe's `dCollide` | works: found `_cldClipPolyToPlane`'s reciprocal; 76/76 box–curb cases identical |
| `rest_probe --lcp-case <prefix> --lcp-steps <from> <to>` (op 2); `ode_oracle` op 11 + `ode_oracle_cmp --gen-kernels <dir> <n>` | every LCP of those steps as a case; ODE's matrix kernels (`_dSolveL1`, `_dSolveL1T`, `_dFactorLDLT`, `_dSolveLDLT`, `_dLDLTAddTL`, `_dLDLTRemove`, `_dDot`) against acs.exe's on random positive definite systems | works: found `dSolveLCP`'s `(−1/δw)·w`; 700/700 kernel cases identical |
| `tools/rcp_probe` — `rcp_probe.exe` (Windows, `build.sh`) + `rcp_table.py` | RCPPS and RSQRTPS on every float as the bottle (Rosetta 2) computes them; the script checks the model (sign, exponent, top 12 mantissa bits) on every entry and writes `src/core/src/sse_approx_tables.inc` for `core/sse_approx.h` | works: the model holds on all inputs |
| `tools/ac_input/bench_capture.sh <out> [s]` + `tools/bench_track.py` | one run of the original's benchmark with the pages logged (race.ini switched and put back, acs.exe started and closed); the graphics page's track per record | works: in the benchmark the physics page is never written and `carCoordinates` stays 0 (04-benchmark.md) |
| `tools/ac_command.py` | the original's own remote control (UDP 9666, `UDPCommandListener`): `pit` puts car 0 back on its spot, `restart` restarts the session — repeated starts and landings without relaunching | **works**: a respawn lands inside the page (03-car-at-rest.md, eighth pass) |
| `shm_log_info`, `telemetry_diff` (C++) | a log's rate and gaps; two logs → the first diverging channel and step, `--summary` per channel, `--offset N` (A's packet N against B's step 0: the original's respawn against `rest_probe --respawn`), `--steps M`, `--tolerate-stale` (A's torn reads: an element equal to the previous step in both logs counts as equal, counted), `--drop-a p1,p2`; `shm_log_info --stats f --dump n --packet k`: a field's values from packet k (`--physics-at`: beside each record the last physics packet logged before it — which step a graphics-page value belongs to, up to the frame's own lag) | works |
| `tools/ode_oracle/` — `ode_oracle.exe` (Windows, `build.sh`) + `ode_oracle_cmp` | **acs.exe's own code as a bit-exact oracle**: the exe maps acs.exe with `LoadLibraryExW(DONT_RESOLVE_DLL_REFERENCES)` in the bottle (no entry point, no TLS callback, `.bind` never runs; only MSVCR120/KERNEL32 imports filled, no game DLL loaded — allowed by the maintainer 2026-10-21 under rule 17) and calls functions at their acs.pdb addresses on a case; `ode_oracle_cmp` runs ours on the same case and compares bit for bit. Ops (oracle_case.h): 1 LDLT, 2 `dSolveLCP`, 3 a whole `dWorldStep` of a rebuilt world, 4 component steps (`Suspension::step`, `AntirollBar::step`) on Kunos objects in acs.pdb's layout with acs.exe's vtables, 5 a suspension's construction (`attach`, `setSteerLengthOffset`), 6 `Car::updateBodyMass`. Cases from `rest_probe --lcp-case`, `--world-case`, `--component-case/--component-group`, `--build-case/--build-index`, `--mass-case`; components export their acs.pdb image with `acsImage()` | **works**: all six identical bit for bit on the respawn's first step |
| `tools/coverage.py <acs.pdb> [--classes LIB] [--top N]` | per engine library and per class: functions and code size read (docs/ cites them) and ported (src/ cites them) — a lower bound; generates the tables of docs/coverage.md | works |
| `tools/pdb_struct.py <pdb> <Type>...` | a C++ struct from a PDB type with every offset `static_assert`ed, plus a field table | works (generates `src/telemetry/include/telemetry/pages.h`) |
| live rig: the original Linux `acServer` in Docker (it is i386: a `linux/386` image) + a packet capture | the multiplayer from both ends | when the network starts |
| `tools/helper/helper.py` — `extract`/`ask`/`funcs`/`who` | a second, cheaper model (the maintainer's OpenAI-compatible endpoint; URL, key, model in `~/.config/openasetto/helper.env`, never in git) reads big decompilations and logs so the main session does not: `extract` takes a task (`tools/helper/tasks/*.md`) and one function or many (`--func`, `--each`: one request per function, resumable, in the background), demands a verbatim `quote` per claim and **drops every claim whose quote is not in the text**; `who <dir>` turns `fields.md` inventories into "who writes / reads each field" | works: `RaceManager::startRace` 21/21 claims true; `RaceTimingServices::onLapCompleted` (295 lines) 152 steps, all quotes found, ~4 min |

### The helper is a reader, not a source

The helper's output is a candidate, like a forum post (rule 4): nothing it
says is cited in `docs/` or ported to `src/` until it is checked.

* Give it **reading jobs with a checkable answer**: field inventories, lists
  of calls and constants, which functions touch a field, a first step list
  of a long function. The quote check makes it ground every claim in a real
  line; it does not make the sentence about that line right — open the line
  for every step you use.
* Never take from it: float grouping (rule 14: the disassembly), what a
  value means, what the original does at run time (rule 13), anything with
  no quote.
* Big batches run in the background (`--each`), and their output stays in
  `ghidra_projects/helper/` (not in git). The main session reads the result
  — a few lines per function — instead of the decompilation, then goes to
  the source for exactly the lines it needs.

## Working fast without guessing

What made OpenBattlefield2 slow, and what to do instead:

* **Names before reading.** acs.pdb names everything; Function ID names the CRT
  and STL; ODE is recognised and skipped (rule 15). Never read a function that is
  still `FUN_…`.
* **Types before reading.** Apply the PDB's types and the decompilation of
  `Car::step` reads like source with field names. Spend the first hour on the
  project setup, not on the first function.
* **One trip per structure.** A function, a class, a file format is taken whole
  the first time (rule 3). Every field left for later is a second trip.
* **The data first.** Most numbers are in `content/` and `system/cfg/`; the binary
  says what is done with them.
* **The diff says where to look.** With the telemetry diff in place, the next
  function to reverse is the one behind the first diverging channel — not a guess
  about what "probably" differs.
* **Big answers go to files.** A decompilation, a dossier, a type dump, a packet
  log is saved under `ghidra_projects/` or `captures/` (not in git) and read with
  `grep`. The conversation gets the ten lines that matter.
* **One question, one tool call.** Read a constant with a script over the PE, a
  layout with `pdb_type`, control flow with Ghidra. Do not decompile a function to
  read one float.
* **Rename in the project as you go.** Whatever was understood beyond the PDB is
  written into the Ghidra project and into `docs/`, so it is never searched for
  twice.
* **The physics core first.** The step, the order of the step and the integrator
  decide everything downstream; the tyre model on top of an unverified step cannot
  be verified.
* **Stop after the third try.** A third attempt without a new look at the binary
  means the source is missing, not the parameter.

## Formats

Prior art exists for most of them (kn5 importers, Content Manager, various
`data.acd` tools) — **hints only**, licences checked first (rule 4). Our readers
are written from the binary's reader (`KN5IO`, the `data.acd` loader, the ini/lut
reader) and checked against **every file of the install**: each one read exactly
to its end, the counts printed by the tool.

| format | where | reader in `acs.exe` |
|---|---|---|
| `.kn5` — models, materials, embedded textures, node tree | cars, tracks, `content/objects3D`, `content/driver` | `KN5IO` |
| `data.acd` — the car's `data/` folder, protected | each car | the `/data.acd` loader, `ksSecurity` |
| `.ini`, `.lut`, `.rto` — the car's and the engine's settings and curves | `data/`, `system/cfg/` | `INIReader` (ksCommon.md), `Curve` |
| `.ksanim` — node animations (doors, wipers, steering wheel) | `animations/` | `Animation::load` (0x140207b30; `model/ksanim.h`, docs/functions/KunosSim.md "Animations") |
| `.knh` — the driver's position hierarchy | `driver_base_pos.knh` | not found yet |
| AI spline (`ai/*.ai`) | tracks | `AISpline` |
| `.fxo` + `_meta.ini` — shaders | `system/shaders/win` | `KGLShader`, `ShaderManager` |
| FMOD banks (`.bank`, `GUIDs.txt`) | `sfx/` | `ksAudioFMOD` |
| `.acreplay` | the user's documents folder (path not checked) | `ReplayRecorder` |
| `race.ini` — the session the launcher hands to `acs.exe` | `Documents/Assetto Corsa/cfg/` | the launcher (C#) writes it, `acs.exe` reads it |

## Code

The stack follows OpenBattlefield2, whose modules are the maintainer's own MIT
code and may be brought over (adapted, with their tests): C++20 without
extensions, CMake presets, `-Wall -Wextra -Wpedantic -Werror`, SDL3 with SDL_GPU,
**arm64 macOS** the main platform, the Windows preset kept building. Nothing
platform-specific outside `core/platform.h`; graphics only through `gfx`; paths
only through one normalising function.

Planned modules, named after the engine's libraries:

| module | holds | the engine's |
|---|---|---|
| `core` | platform, paths, maths, threads, the CRT's functions (`core/crt.h`, `core/crt_wcstod.h`) | `kml`, `ksThreads`, MSVCR120 |
| `kscommon` | ksCommon whole, one file per object (INIReader, Path, strings, FolderEncrypter, MD5, jsonwriter, the clocks…), `ks::wstring` = UTF-16 code units (docs/functions/ksCommon.md) | `ksCommon` |
| `ksgame` | the game shell: `GameObject` and Game's walks over the tree, the localization (acLocale*, acTranslate), KeyboardManager, JoypadManager (docs/functions/ksGame.md) | `ksGame` |
| `vfs` | the install, `data.acd` in memory | the `/data.acd` loader, `ksSecurity` |
| `config` | lut, rto (the ini is `kscommon`'s INIReader) | `Curve` |
| `model` | kn5, ksanim, knh | `KN5IO`, `Model`, `Node`, `Animation` |
| `physics` | the step, ODE (vendored, pinned), the car and each component | `PhysicsEngine`, `ksPhysicsCoreODE`, `ksPhysicsAC`, `ksTyreModel` |
| `track` | surfaces, the AI spline, the timing | `Track`, `AISpline`, `SurfacesManager` |
| `render` | KunosSim's renderer over `kgl`: `CBuffer`, `Shader`, `ShaderManager`, `GraphicsManager`, `GLRenderer` (docs/functions/KunosSim.md); the 2D layer draws through it | `KunosSim` |
| `yebis` | YEBIS 2's CPU side reversed from the binary, over a D3D11-shaped seam (`d3d.h`) with a recording backend whose log compares with the oracle's (docs/functions/yebis.md) | `ppfx_dx11_x64` |
| `ui` | controls, forms, the skin (docs/functions/ksGUI.md) | `ksGUI` |
| `kgl` | the D3D11 layer's API over SDL_GPU, the DXBC reader, the SM4 → MSL translator (docs/functions/kgl.md) | `kgl` |
| `audio` | the FMOD banks | `ksAudioFMOD` |
| `telemetry` | the shared-memory pages, the UDP telemetry | `SharedMemoryWriter`, `UDPCommandListener` |
| `net` | the client side of multiplayer | `ksNetwork` |
| `app` | the executable | `acs` |

Building (once the project exists):

```bash
cmake --preset macos-arm64-debug && cmake --build --preset macos-arm64-debug
ctest --test-dir build/macos-arm64-debug --output-on-failure
```

Tests: one file per format and per physics component. **No format stays without
a test**, and no physics component stays without a recorded case from the
original (an input file and the original's log of it, kept outside git if it is
large).

## Day one (when the download finishes)

1. Hash the binaries (`shasum -a 256 acs.exe acs.pdb acs_x86.exe …`) and write the
   hashes into `docs/research/00-install.md` with the Steam build id
   (`steamapps/appmanifest_244210.acf`, or the depot manifest) — every address in
   `docs/` is for that build.
2. Re-run `tools/pe_info.py` and `tools/pdb_info.py` on the finished files; check
   `acs_x86.pdb` against `acs_x86.exe` and `acShowroom.pdb` against its exe.
3. Count the content: cars, tracks, kn5 files, `data.acd` files.
4. Set up the Ghidra project: `acs.exe`, acs.pdb applied, RTTI, Function ID; check
   that `WinMainCRTStartup` and `PhysicsEngine::*` are named.
5. Dump the module list and the classes of `ksPhysicsAC` into
   `docs/reference/acs-source-tree.txt` and `docs/reference/acs-classes.txt`.
6. Find the physics step (rule: the first row of "Not established").
7. Find ODE's version; vendor it into `third_party/ode` at that version.
8. Run the original once in the CrossOver bottle `assettocorsa`, keep its
   `log.txt` and read the shared memory.
9. Write `docs/research/00-prior-art.md` with each third-party source and its
   licence.

## Rakes OpenBattlefield2 already stepped on

* **Reading by address without control flow.** A line-based script over
  disassembly put a field under the wrong mask bit, because blocks are not laid
  out in execution order. Control flow is Ghidra's job.
* **A short measurement finished off with a plausible story.** Three wrong answers
  in one day came from a measurement whose own limit (a cut-off list, a sampler's
  wrap, a misread unit) was not asked about.
* **One reader for everything in a row.** An error in one record killed the whole
  stream. Read by length; let a separate reader take the contents.
* **A physics step as long as a frame.** The engine counts in its own fixed steps;
  without that, behaviour changes with the frame rate.
* **A helper layer that shadows the source of truth.** When it does not know, the
  main condition decides.
* **The same logic in two places.** One copy gets fixed, the other stays wrong.
* **A list searched to keep from visiting twice.** Quadratic; a set or a stamp.
* **A dossier pasted into the conversation.** One analysis answer was 5 MB for a
  2.7 KB function, repeated three times; it goes to a file.
* **Blind text substitution in source files** (rule 10) — it happened even with
  the rule written down; use the editing tools.
