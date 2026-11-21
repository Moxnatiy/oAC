# Coverage: how much of the original is read, ported and matched

Two measures, kept apart:

* **Code** — how much of `acs.exe` is read (docs/ cites it) and ported
  (src/ cites it), counted by `tools/coverage.py` from acs.pdb's public
  functions. A lower bound: a function counts only when a note or a code
  comment names it or one of its addresses (rule 6a), and a line that says
  "not ported / not read / not yet" does not count.
* **Behaviour** — what is confirmed against the running original (the
  telemetry diff, log.txt). Code that is ported but not measured is not
  "done" (rule 9).

Regenerate the tables:

```bash
python3 tools/coverage.py "Game Files/acs.pdb" --top 40 --markdown
```

## Where it stands (2026-11-21)

| block (docs/roadmap.md) | code | matched on the original |
|---|---|---|
| A — car and track data | `data.acd`, ini/lut readers, kn5, replays (`.acr`), the track's surfaces and AI spline (in part) | 178/178 archives, 1089/1089 kn5 read to the end; `LOCAL INERTIA` bit for bit for lotus_elise_sc |
| B — the physics core | `PhysicsEngine::step` order, `PhysicsCore`, `RigidBodyODE`, ODE 0.13.1 vendored with acs.exe's `/fp:fast` rewrites, `Car::Car`, the CRT as msvcr120 computes it | **bit-exact**: the car at rest after a respawn, eight respawns, 13 300 steps, every published channel, tolerance 0 (03-car-at-rest.md) |
| C — the instrument | the shared-memory pages (ours publishes the physics page), `ac_shm_log`, `telemetry_diff`, `rest_probe`, `ode_oracle` (any acs.exe function on our state), `ac_car_dump`, `ac_world_dump` | every physics step of the original logged without torn reads; per-function oracle in batch |
| D — the car's components | DWB suspension, anti-roll bars, V10 tyre + SCTM + thermal model, 2WD drivetrain, engine, brakes, setup, ABS, TC, SC, EDL, auto-shifter/clutch/blip, aero map, wings, DRS controller, tyre wear, colliders | **bit-exact over a driven lap**: lotus_elise_sc on magione, 44 975 steps (135 s), curbs, grass, sand (06-driven-case.md). Not ported: AWD, turbo, heave springs, ERS/KERS, strut/axle/ML suspensions, brake temperatures, `finalFF`, `rideHeight` |
| E — input, session, AI, timing | race.ini session setup, `RaceManager` offline, the starting lights, `LapInvalidator`, `SpeedLimiter`; the original driven by `ac_input`/`ac_drive` | the session's temperatures; the lights' timing in log.txt. Not ported: `DICarControl` (our input), `AIDriver`/`AISpline` beyond the reads, timing (`TimeTransponder`), multiplayer |
| F — the renderer | `kgl` over SDL_GPU (DXBC → MSL for all 2793 shaders), KunosSim's `GraphicsManager`, `CBuffer`, `Shader`, `ShaderManager`, `GLRenderer` | splash 0.264 % of pixels (glyph edges); ESC menu buttons ≤ 0.033/255. Not ported: the 3D scene (materials, `Model`/`Node` drawing, cameras, shadows, sky, HDR), YEBIS, render targets, cube maps, fonts (FW1) |
| G — sound, UI, Python, multiplayer | ksGUI core (`GUI`, `Control`, `ActiveButton`, `Spinner` in part), the ESC menu, the race control screen; `UDPCommandListener` read | the menu frame against a capture. Not ported: `SystemApps` (0 of 383 KB), FMOD, Python, `ksNetwork`, `ACClient` |

**By code size, 19 % of Kunos's code is read and 15.5 % ported** (2026-10-21:
9 % and 6 %). The physics is the bulk of it: **ksPhysicsAC is half read and
43 % ported**, `ksPhysicsCoreODE` 64/60 %, `ksTyreModel` 88/88 %. The
renderer has started: `KunosSim` 21/20 %, `kgl` 31/23 %. The game shell
`acs` is 16/12 %, almost all of it the race entry chain (`RaceManager`,
`Sim`, `CarAvatar`, `ReplayRecorder`).

Largest unread parts, by size:

* `acs` (1478 KB, 84 % unread) — `ACClient` (multiplayer), `ReplayInterface`,
  `NetCarStateProvider`, `SteamInterface`, `DigitalInstruments`,
  `CarAudioFMOD`, `TimeAttack`, `QuickMenuPitstop`, `PitStop`, `Flames`;
* `SystemApps` (383 KB, untouched) — the built-in apps: camera, leaderboard,
  AI, telemetry, chat, tyres, track map…;
* `ksPhysicsAC` (390 KB, half unread) — `AIDriver`, `AISpline`,
  `AISplineRecorder`, `Telemetry`, `SuspensionStrut`/`Axle`/`ML`, `RaceEngineer`,
  `ERS`, `Kers`, `HeaveSpring`, `TyreTester`, `FFPostProcessor`;
* `KunosSim` (184 KB, four fifths unread) — the cameras (`CameraForward`,
  `CameraShadowMapped`, stereo/VR), `SkyBox`, `Material`, `Node`, `HDR`;
* `ksGUI` (84 KB, 88 % unread) — `ListBox`, `Form`, `Slider`, `ScrollBar`,
  `Taskbar`, `TabBar`;
* `ksCameraYebis` (50 KB) and YEBIS itself (`ppfx_dx11_x64`, 643 KB, rule 15:
  measured, not reversed), `ksAudioFMOD`, `ksParticleSystem`, `kml`,
  `ksNetwork`, `ksPython`.

## Generated tables

## The engine's own code

| library | functions | code | read | read, by size | ported | ported, by size |
|---|---|---|---|---|---|---|
| ksPhysicsAC | 1087 | 390 KB | 245 (22.5 %) | 49.4 % | 194 (17.8 %) | 43.0 % |
| ksTyreModel | 7 | 2 KB | 4 (57.1 %) | 88.0 % | 4 (57.1 %) | 88.0 % |
| ksPhysicsCoreODE | 114 | 11 KB | 45 (39.5 %) | 63.8 % | 38 (33.3 %) | 60.0 % |
| KunosSim | 729 | 184 KB | 118 (16.2 %) | 21.2 % | 101 (13.9 %) | 19.6 % |
| kgl | 431 | 44 KB | 58 (13.5 %) | 31.1 % | 31 (7.2 %) | 23.0 % |
| ksCameraYebis | 962 | 50 KB | 3 (0.3 %) | 1.9 % | 3 (0.3 %) | 1.9 % |
| ksACCamera | 8 | 5 KB | 0 (0.0 %) | 0.0 % | 0 (0.0 %) | 0.0 % |
| ksNetwork | 46 | 5 KB | 0 (0.0 %) | 0.0 % | 0 (0.0 %) | 0.0 % |
| ksGame | 84 | 15 KB | 5 (6.0 %) | 19.3 % | 5 (6.0 %) | 19.3 % |
| SystemApps | 1202 | 383 KB | 0 (0.0 %) | 0.0 % | 0 (0.0 %) | 0.0 % |
| ksGUI | 450 | 84 KB | 29 (6.4 %) | 12.4 % | 26 (5.8 %) | 9.5 % |
| ksPython | 8 | 1 KB | 0 (0.0 %) | 0.0 % | 0 (0.0 %) | 0.0 % |
| ksAudioFMOD | 107 | 23 KB | 3 (2.8 %) | 3.2 % | 0 (0.0 %) | 0.0 % |
| ksDI | 26 | 4 KB | 1 (3.8 %) | 1.9 % | 0 (0.0 %) | 0.0 % |
| ksThreads | 23 | 2 KB | 1 (4.3 %) | 4.5 % | 0 (0.0 %) | 0.0 % |
| ksParticleSystem | 27 | 13 KB | 0 (0.0 %) | 0.0 % | 0 (0.0 %) | 0.0 % |
| kml | 77 | 26 KB | 0 (0.0 %) | 0.0 % | 0 (0.0 %) | 0.0 % |
| ksCommon | 186 | 48 KB | 41 (22.0 %) | 41.3 % | 22 (11.8 %) | 27.2 % |
| ksSecurity | 6 | 2 KB | 5 (83.3 %) | 99.2 % | 1 (16.7 %) | 38.6 % |
| acs | 5724 | 1478 KB | 215 (3.8 %) | 16.3 % | 131 (2.3 %) | 12.3 % |
| **all Kunos code** | 11304 | 2780 KB | 773 (6.8 %) | 19.2 % | 556 (4.9 %) | 15.5 % |

## Library code (identified, not reversed — rule 15)

| library | functions | code | named or audited in the notes | by size |
|---|---|---|---|---|
| ppfx_dx11_x64 | 2173 | 643 KB | 0 (0.0 %) | 0.0 % |
| ode_single | 596 | 330 KB | 113 (19.0 %) | 9.8 % |
| EndorFanatecSdk64_VS2013_MD | 273 | 43 KB | 0 (0.0 %) | 0.0 % |
| FW1FontWrapper | 228 | 37 KB | 0 (0.0 %) | 0.0 % |
| MSVCRT | 98 | 7 KB | 2 (2.0 %) | 0.1 % |
| acSDK | 59 | 4 KB | 0 (0.0 %) | 0.0 % |
| libovr | 23 | 3 KB | 0 (0.0 %) | 0.0 % |
| Delayimp | 2 | 0 KB | 0 (0.0 %) | 0.0 % |
| python33 | 29 | 0 KB | 0 (0.0 %) | 0.0 % |
| fmod64_vc | 33 | 0 KB | 0 (0.0 %) | 0.0 % |
| openvr_api | 7 | 0 KB | 0 (0.0 %) | 0.0 % |
| fmodstudio64_vc | 32 | 0 KB | 0 (0.0 %) | 0.0 % |

## ksPhysicsAC by class (largest 40)

| class | functions | code | read | read, by size | ported | ported, by size |
|---|---|---|---|---|---|---|
| Car | 72 | 37 KB | 36 (50.0 %) | 76.4 % | 27 (37.5 %) | 64.6 % |
| AIDriver | 43 | 33 KB | 5 (11.6 %) | 45.7 % | 5 (11.6 %) | 45.7 % |
| Tyre | 31 | 30 KB | 21 (67.7 %) | 73.1 % | 20 (64.5 %) | 72.7 % |
| Drivetrain | 30 | 19 KB | 18 (60.0 %) | 72.2 % | 16 (53.3 %) | 71.3 % |
| AISpline | 34 | 18 KB | 2 (5.9 %) | 9.5 % | 2 (5.9 %) | 9.5 % |
| SetupManager | 7 | 15 KB | 3 (42.9 %) | 92.4 % | 3 (42.9 %) | 92.4 % |
| Telemetry | 5 | 13 KB | 1 (20.0 %) | 7.0 % | 0 (0.0 %) | 0.0 % |
| SuspensionStrut | 27 | 12 KB | 5 (18.5 %) | 10.4 % | 3 (11.1 %) | 2.0 % |
| Engine | 26 | 12 KB | 10 (38.5 %) | 87.0 % | 10 (38.5 %) | 87.0 % |
| Suspension | 26 | 11 KB | 10 (38.5 %) | 78.4 % | 9 (34.6 %) | 78.4 % |
| RaceEngineer | 39 | 11 KB | 6 (15.4 %) | 9.6 % | 5 (12.8 %) | 9.5 % |
| AISplineRecorder | 19 | 9 KB | 0 (0.0 %) | 0.0 % | 0 (0.0 %) | 0.0 % |
| PhysicsEngine | 21 | 8 KB | 9 (42.9 %) | 65.4 % | 8 (38.1 %) | 65.3 % |
| SuspensionAxle | 24 | 7 KB | 0 (0.0 %) | 0.0 % | 0 (0.0 %) | 0.0 % |
| ERS | 8 | 7 KB | 2 (25.0 %) | 85.2 % | 0 (0.0 %) | 0.0 % |
| SuspensionML | 27 | 6 KB | 1 (3.7 %) | 4.2 % | 0 (0.0 %) | 0.0 % |
| Wing | 10 | 6 KB | 6 (60.0 %) | 98.3 % | 6 (60.0 %) | 98.3 % |
| DynamicController | 8 | 6 KB | 1 (12.5 %) | 5.3 % | 0 (0.0 %) | 0.0 % |
| AeroMap | 9 | 5 KB | 5 (55.6 %) | 95.1 % | 5 (55.6 %) | 95.1 % |
| BrakeSystem | 13 | 5 KB | 8 (61.5 %) | 83.7 % | 7 (53.8 %) | 76.7 % |
| TyreThermalModel | 15 | 5 KB | 13 (86.7 %) | 98.5 % | 13 (86.7 %) | 98.5 % |
| Track | 14 | 5 KB | 6 (42.9 %) | 58.8 % | 3 (21.4 %) | 37.2 % |
| Autoclutch | 9 | 4 KB | 5 (55.6 %) | 91.2 % | 5 (55.6 %) | 91.2 % |
| TyreTester | 18 | 3 KB | 0 (0.0 %) | 0.0 % | 0 (0.0 %) | 0.0 % |
| AIDriverDrag | 10 | 3 KB | 0 (0.0 %) | 0.0 % | 0 (0.0 %) | 0.0 % |
| HeaveSpring | 5 | 3 KB | 1 (20.0 %) | 55.1 % | 0 (0.0 %) | 0.0 % |
| Kers | 6 | 3 KB | 2 (33.3 %) | 92.6 % | 0 (0.0 %) | 0.0 % |
| ABS | 6 | 3 KB | 3 (50.0 %) | 89.9 % | 3 (50.0 %) | 89.9 % |
| DynamicWingController | 6 | 3 KB | 6 (100.0 %) | 100.0 % | 6 (100.0 %) | 100.0 % |
| (free functions) | 10 | 2 KB | 4 (40.0 %) | 7.4 % | 4 (40.0 %) | 7.4 % |
| DRS | 2 | 2 KB | 1 (50.0 %) | 10.5 % | 0 (0.0 %) | 0.0 % |
| TimeTransponder | 15 | 2 KB | 4 (26.7 %) | 27.4 % | 1 (6.7 %) | 0.2 % |
| AutoShifter | 3 | 2 KB | 3 (100.0 %) | 100.0 % | 3 (100.0 %) | 100.0 % |
| TractionControl | 5 | 2 KB | 2 (40.0 %) | 88.0 % | 2 (40.0 %) | 88.0 % |
| EDL | 2 | 2 KB | 2 (100.0 %) | 100.0 % | 1 (50.0 %) | 83.8 % |
| CarColliderManager | 6 | 1 KB | 4 (66.7 %) | 87.1 % | 3 (50.0 %) | 78.0 % |
| DriftModeComponent | 4 | 1 KB | 1 (25.0 %) | 44.7 % | 0 (0.0 %) | 0.0 % |
| AutoBlip | 4 | 1 KB | 3 (75.0 %) | 99.9 % | 3 (75.0 %) | 99.9 % |
| FFPostProcessor | 3 | 1 KB | 0 (0.0 %) | 0.0 % | 0 (0.0 %) | 0.0 % |
| SplineLocator | 7 | 1 KB | 2 (28.6 %) | 25.9 % | 0 (0.0 %) | 0.0 % |
