# OpenAsetto

A clean-room, one-to-one reimplementation of the engine of **Assetto Corsa**
(Kunos Simulazioni, 2014; the last build, **1.16.4**), running natively on
**Apple Silicon macOS** and reading the content of **your own copy** of the
game.

<p align="center">
  <img src="docs/images/cockpit.jpg" width="49%" alt="OpenAsetto: the cockpit camera of the Lotus Elise SC at Magione, after the start">
  <img src="docs/images/chase.jpg" width="49%" alt="OpenAsetto: the chase camera on Magione's grid, the starting lights on">
</p>

The goal is not a game "inspired by" Assetto Corsa. In a driving simulator a
car is a chain of formulas fed by its data files, and a guessed formula does
not look wrong: it drives a little differently, and nobody notices for months.
So the yardstick is the original itself:

> **The same inputs into the same car on the same track give the same
> numbers, step by step.**

The physics is compared with the running original through its shared-memory
telemetry, physics step by physics step (3 ms), with a tolerance of **zero**.
What is not known is written down as debt, never filled in with a guess.

> [!IMPORTANT]
> OpenAsetto contains **no game files** and plays nothing on its own. It needs
> an installed copy of Assetto Corsa 1.16.4 (Steam app 244210), and reads it
> in place. It is not affiliated with, endorsed by, or connected to Kunos
> Simulazioni. "Assetto Corsa" is their trademark.

## Where it stands

**Playable today:** a session from `race.ini` loads and is drawn by the
ported renderer of the original: Magione with the Lotus Elise SC is the reference
pair. You drive it with the keyboard from the cockpit, chase, bonnet,
bumper, dash or car cameras. The car is driven by the ported physics. The lap
is timed and validated as the original does it. The engine, tyre and surface
sounds play through FMOD.

### Matched against the original

| what | the measure | result |
|---|---|---|
| A driven lap: lotus_elise_sc, Magione, pit exit, a full lap, curbs, grass, sand | every channel the shared-memory physics page publishes, each 3 ms step, ours against the original | **bit-exact for 44 975 steps (135 s)**, up to the measurement's end ([06-driven-case](docs/research/06-driven-case.md)) |
| The car at rest after a respawn | the same, eight respawns of the original | **bit-exact for 13 300 steps**, tolerance 0 ([03-car-at-rest](docs/research/03-car-at-rest.md)) |
| Lap timing: sectors, finish line, spline position | live readout of the original's `TimeTransponder` and `SplineLocator` | crossings on **the same step and the same millisecond**; the locator equal on 14 193 samples |
| The C runtime the physics calls (`sinf`, `powf`, …) | 2 700 000 inputs against Microsoft's `msvcr120.dll` | **identical on all 27 functions** |
| Physics functions one by one (tyre, suspension, LCP solver, ODE's `dWorldStep`, …) | acs.exe's own machine code run as an oracle on our state | **5 610 cases, all bit-identical** |
| Data formats: `data.acd`, kn5, `.ksanim`, AI splines, replays | every file of the install read to its last byte | 178/178 archives, 1089/1089 kn5, 1426/1426 animations, 129/129 splines |
| All 2 793 shaders (DXBC → Metal) | parsed, translated, compiled | 2793/2793 |
| A frame: the original's own F8 shot against ours from the same scene camera | per-pixel difference, post-processing off | the frames overlay; the car's pose equal to 0.016 mm |

<p align="center">
  <img src="docs/images/original-vs-ours.jpg" width="100%" alt="The original's own screenshot (left) and OpenAsetto's frame (right) from the same scene camera at the same physics step">
  <br><sub><b>Left:</b> the original's own F8 screenshot. <b>Right:</b> OpenAsetto, drawn from the same scene camera at the same physics step (3401), post-processing off. The original hides its GUI in F8 shots; ours shows the race control screen.</sub>
</p>

### Code coverage

How much of Kunos's code in `acs.exe` is **read** (cited by an address in
`docs/`) and **ported** (cited in `src/`), by code size. Counted by
[`tools/coverage.py`](tools/coverage.py) from the shipped `acs.pdb`.
This is a lower bound, measured on 2026-12-05. Library code (ODE, FMOD,
YEBIS, the C runtime) is used or matched, not reversed, and is not counted
here.

| library | what it is | code | read | ported |
|---|---|---:|---:|---:|
| `ksCommon` | strings, INI reader, paths, MD5, clocks | 48 KB | 91.3 % | 91.3 % |
| `ksTyreModel` | the SCTM tyre solver | 2 KB | 88.0 % | 88.0 % |
| `ksAudioFMOD` | the sound engine over FMOD | 23 KB | 69.2 % | 66.0 % |
| `ksGame` | the game shell and the object tree | 15 KB | 67.0 % | 66.8 % |
| `ksPhysicsCoreODE` | rigid bodies and collision over ODE | 11 KB | 64.6 % | 60.8 % |
| `KunosSim` | scene graph, materials, renderer | 184 KB | 55.7 % | 53.1 % |
| `ksPhysicsAC` | the car: tyres, suspension, drivetrain, aero, electronics | 390 KB | 54.1 % | 48.2 % |
| `ksCameraYebis` | the YEBIS post-processing camera | 50 KB | 49.7 % | 2.3 % |
| `kml` | maths, splines | 26 KB | 42.4 % | 38.4 % |
| `kgl` | the Direct3D 11 layer | 44 KB | 39.3 % | 27.0 % |
| `ksSecurity` | `data.acd` keys | 2 KB | 99.2 % | 38.6 % |
| `acs` | the program: session, cameras, HUD, replays, network client | 1478 KB | 31.8 % | 26.7 % |
| `ksGUI` | the UI toolkit | 84 KB | 13.3 % | 9.5 % |
| `SystemApps` | the built-in in-game apps | 383 KB | 5.0 % | 0.0 % |
| `ksDI`, `ksThreads`, `ksParticleSystem`, `ksNetwork`, `ksPython`, `ksACCamera` | input devices, threads, particles, network, Python apps | 30 KB | 0.7 % | 0.0 % |
| **all Kunos code** | 11 304 functions | **2780 KB** | **34.2 %** | **28.5 %** |

Per class, and what each number counts: [docs/coverage.md](docs/coverage.md).

### Done, partly done, not started

| area | state |
|---|---|
| **Data** (`data.acd`, ini/lut, kn5, ksanim, knh, AI spline, replays) | ✅ done, every file of the install |
| **Physics core** (3 ms step, ODE 0.13.1 configured as acs.exe's, the order of the step) | ✅ done, bit-exact |
| **The car** (double-wishbone suspension, anti-roll bars, tyres + thermal model, RWD drivetrain, engine, brakes, aero, ABS, traction and stability control, auto-shifter, setup, collisions with the track) | ✅ bit-exact over a lap for lotus_elise_sc · ported, not yet measured: damage, car-to-car contact · ⏳ not yet: AWD, turbo, heave springs, KERS/ERS, strut/axle suspensions, brake temperatures, force feedback |
| **Session** (race.ini, race manager, starting lights, lap timing, cut detection, pit spawn, setup screen values) | ✅ an offline race session · ⏳ not yet: AI opponents (`AIDriver`), penalties; the other session types (practice, qualify, hotlap, drift, drag) are not checked against the original |
| **Input** | ✅ keyboard as `controls.ini` maps it · ⏳ not yet: wheels and gamepads (DirectInput), force feedback |
| **Renderer** (KunosSim over SDL_GPU/Metal, all shaders, materials, sky and clouds, shadow maps, cube maps, mirrors, car LODs, driver model) | ✅ the scene with post-processing off · ⏳ not yet: YEBIS post-processing in the frame (its CPU side is ported and checked), HDR, smoke, skid marks, particles |
| **Cameras** | ✅ start, cockpit, chase ×2, bonnet, bumper, dash, car cameras (F6), free (F7) · ⏳ not yet: track cameras, helicopter, replay |
| **Sound** (FMOD banks: engine, gears, wind, tyres, skids, surfaces, collisions) | ✅ through the user's FMOD runtime · ⏳ not yet: the track's ambience, the pit crew, the menus |
| **UI** | ✅ splash screen, ESC menu, race control screen · ⏳ not yet: HUD apps (`SystemApps`), setup screen, replay controls |
| **Python apps, multiplayer, VR, triple screens** | ❌ not started |

Every function met and not ported is listed with its address, its caller and
what runs in its place: [docs/not-ported.md](docs/not-ported.md).

## Building

The main platform is **arm64 macOS**. A Windows preset is kept in
`CMakePresets.json`.

```bash
brew install cmake ninja sdl3 sdl3_ttf
cmake --preset macos-arm64-debug
cmake --build --preset macos-arm64-debug
ctest --test-dir build/macos-arm64-debug --output-on-failure
```

SDL3 is fetched and built (3.4.14) if the system has none. ODE 0.13.1 and
musl's maths are vendored in `third_party/` with the changes that make them
compute what acs.exe computes. The project builds with
`-Wall -Wextra -Wpedantic -Werror` and C++20.

## Running

1. Install Assetto Corsa 1.16.4. On a Mac it runs in CrossOver, and Steam
   for Windows installs it there. Our notes do it this way:
   [docs/research/01-running-the-original.md](docs/research/01-running-the-original.md).
2. Point the repository at the install, or pass `--root <install>`:

   ```bash
   ln -s "<path to>/steamapps/common/assettocorsa" "Game Files"
   ```

3. The session is the original's `Documents/Assetto Corsa/cfg/race.ini`, the
   file the official launcher writes (or `--race-ini <file>`).
4. Run:

   ```bash
   build/macos-arm64-debug/src/app/openasetto
   ```

The keys are the original's (`Documents/Assetto Corsa/cfg/controls.ini`):
the arrows drive, **F1** cycles the cockpit and chase cameras, **F6** the car
cameras, **F7** the free camera, **Esc** the menu (**Drive** releases the car).

### Sound

FMOD's licence does not allow us to ship it. The engine opens **your** FMOD
runtime at start, and without it the game runs silently. On macOS, download
*FMOD Engine* 2.03 for Mac from [fmod.com](https://www.fmod.com/download)
(an account and the EULA). The game was built against FMOD 1.08, which has
no Apple Silicon build. 2.x reads the game's banks, and the few calls that
changed are adapted ([docs/functions/ksAudioFMOD.md](docs/functions/ksAudioFMOD.md)).

```bash
cmake --preset macos-arm64-debug -DOAC_FMOD_SDK="<FMOD Programmers API folder>"
cmake --build --preset macos-arm64-debug
mkdir -p ~/fmod
cp "<FMOD Programmers API folder>"/api/core/lib/libfmod.dylib \
   "<FMOD Programmers API folder>"/api/studio/lib/libfmodstudio.dylib \
   build/macos-arm64-debug/fmod_plugins/*.dylib ~/fmod/
build/macos-arm64-debug/src/app/openasetto --fmod ~/fmod
```

`-DOAC_FMOD_SDK` builds FMOD's two example DSP plugins. acs.exe compiles them
in, and the car banks need them. macOS may quarantine the copied libraries;
`xattr -d com.apple.quarantine ~/fmod/*.dylib` clears that.

## How the work is done

Every number in `src/` names its source: a key in the game's data, an address
in `acs.exe`, or a measurement of the running original. A constant picked
because it "drives about right" is not allowed, even when it matches.

* **The binary.** `acs.exe` ships with its own `acs.pdb`, which gives every
  function its name and every class its layout. Its code is read in Ghidra
  and its behaviour written down in [`docs/functions/`](docs/functions)
  before it is ported. Code in `src/` is written from those notes; decompiler
  output is never copied.
* **Floating point is behaviour.** The original is MSVC 2013 x64 built with
  `/fp:fast`-style rewrites. We follow the compiled grouping of each float
  expression, a division turned into a multiplication, each `RCPPS`. The C
  runtime is the one acs.exe imports.
* **The original as an oracle.** The original runs in CrossOver.
  [`tools/`](tools) logs its shared memory every physics step, reads its
  live objects (`ReadProcessMemory` only), drives it with scripted input,
  and calls functions inside `acs.exe`'s own image on our state to compare
  bit for bit. The DRM wrapper is never touched or bypassed.
* **Knowledge lives in files.** [`docs/functions/`](docs/functions) has the
  notes per engine library, [`docs/research/`](docs/research) has the
  measurements, and [`CLAUDE.md`](CLAUDE.md) has the full working rules.

## Repository

| path | contents |
|---|---|
| `src/` | the engine, one module per library of the original: `core`, `kscommon`, `ksgame`, `vfs`, `config`, `model`, `physics`, `render`, `kgl`, `yebis`, `ui`, `audio`, `telemetry`, `replay`, `app` |
| `tests/` | one test per format and component (56); synthetic data only |
| `tools/` | the measuring instruments: PE/PDB tools, Ghidra scripts, the shared-memory logger, the telemetry diff, the oracles, the input driver |
| `docs/functions/` | what each function of the original does, with its address |
| `docs/research/` | the measurements of the running original |
| `third_party/` | ODE 0.13.1 and musl's maths, pinned, with their changes listed |

## Licence

[MIT](LICENSE). The vendored third-party code keeps its own licence:
ODE (dual BSD / LGPL, used under BSD), musl (MIT); SDL3 (zlib) is fetched
at build time. FMOD is
proprietary and is never included: you supply it. Nothing from the game is
in this repository. The screenshots above are frames of the game's content,
drawn by OpenAsetto and by the original.
