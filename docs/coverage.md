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
python3 tools/coverage.py "Game Files/acs.pdb" --top 60 --markdown
```

## Where it stands (2026-11-23)

| block (docs/roadmap.md) | code | matched on the original |
|---|---|---|
| A — car and track data | `data.acd`, ini/lut readers, kn5, `.ksanim`, replays (`.acr`), the track's surfaces and the AI spline | 178/178 archives, 1089/1089 kn5 and 1426/1426 `.ksanim` read to the end; `LOCAL INERTIA` bit for bit for lotus_elise_sc; magione's `fast_lane.ai` length 2455.793701 = the original's `TRACK LENGTH` |
| B — the physics core | `PhysicsEngine::step` order, `PhysicsCore`, `RigidBodyODE`, ODE 0.13.1 vendored with acs.exe's `/fp:fast` rewrites, `Car::Car`, the CRT as msvcr120 computes it | **bit-exact**: the car at rest after a respawn, eight respawns, 13 300 steps, every published channel, tolerance 0 (03-car-at-rest.md) |
| C — the instrument | the shared-memory pages (ours publishes the physics page), `ac_shm_log`, `telemetry_diff`, `rest_probe`, `ode_oracle` (any acs.exe function on our state), `ac_car_dump`, `ac_world_dump`, `ac_transponder_probe` | every physics step of the original logged without torn reads; per-function oracle in batch — 5610 cases over a step range in ~2 s (06-driven-case.md) |
| D — the car's components | DWB suspension, anti-roll bars, V10 tyre + SCTM + thermal model, 2WD drivetrain, engine, brakes, setup, ABS, TC, SC, EDL, auto-shifter/clutch/blip, aero map, wings, DRS controller, tyre wear, colliders | **bit-exact over a driven lap**: lotus_elise_sc on magione, 44 975 steps (135 s), curbs, grass, sand (06-driven-case.md). Not ported: AWD, turbo, heave springs, ERS/KERS, strut/axle/ML suspensions, brake temperatures, `finalFF`, `rideHeight` |
| E — input, session, AI, timing | race.ini session setup, `RaceManager` offline, the starting lights, `LapInvalidator`, `SpeedLimiter`, the lap timing (`TimeTransponder`, `RaceTimingServices`, `SplineLocator`); the original driven by `ac_input`/`ac_drive` | the session's temperatures; the lights' timing in log.txt; lap and sector crossings on **the same steps and the same ms** as ours, the locator equal on 14 193 samples (06-driven-case.md). Not ported: `DICarControl` (our input), `AIDriver` beyond the reads, the car cameras (`ksACCamera` 0 %, `CameraDrivableManager` 0.1 %), multiplayer; **no input-driven case compared with the original step for step yet** |
| F — the renderer | `kgl` over SDL_GPU (DXBC → MSL for all 2793 shaders), KunosSim's `GraphicsManager`, `CBuffer`, `Shader`, `ShaderManager`, `GLRenderer`, the track's and the car's `Model`/`Node` drawing, `Camera`/`CameraForward`/`CameraShadowMapped`, YEBIS's CPU side (`src/yebis` over the `d3d.h` seam) | splash 0.264 % of pixels (glyph edges); ESC menu buttons ≤ 0.033/255; a frame taken by the original's own F8 against ours drawn from the same scene camera — the frames overlay within a few pixels and the car pose at the same step to 0.016 mm (01-running-the-original.md, "The scene camera of a shot"); `yebis_probe` 2475/2475 device-log lines against the oracle. Not ported: `CameraForwardYebis` (read 100 %), `YebisPP`, HDR, the stereo/VR and triple-screen cameras, `StringBlitter3D`; the post-processing is verified on the CPU side only — a GPU frame of the original needs RenderDoc, which is not part of the bottle |
| G — sound, UI, Python, multiplayer | ksGUI core (`GUI`, `Control`, `ActiveButton`, `Spinner` in part), the ESC menu, the race control screen; `UDPCommandListener` and `RemoteTelemetryUDP` read | the menu frame against a capture. `ksAudioFMOD` ported (66 % of its code: the rest are FMOD's example DSP plugins) over the user's FMOD runtime — its log lines not measured against the original yet. Not ported: `SystemApps` (4.8 % read, 0 % ported of 383 KB), the audio's users (CarAudioFMOD, TrackAudio), Python, `ksNetwork`, `ACClient` (0.1 % of 52 KB) |

**By code size, 28.0 % of Kunos's code is read and 22.6 % ported** (2026-11-21:
19.2 / 15.5; 2026-10-21: 9 / 6). The physics is the bulk of it: **ksPhysicsAC
52.3 % read, 46.6 % ported**, `ksPhysicsCoreODE` 63.8/60.0 %, `ksTyreModel`
88/88 %. The renderer: `KunosSim` 53.5/50.8 %, `kgl` 39.3/27.0 %. The game
shell `acs` is 23.8/19.6 %, the race entry chain (`RaceManager` 70/65 %,
`Sim` 82/74 %, `CarAvatar` 66/57 %, `ReplayRecorder` 85/85 %).

Reading runs ahead of porting, and where it does is the cheapest code left:
`ksCameraYebis` (49.7 % read, 2.3 % ported — all of it
`CameraForwardYebis`: **23 KB read to 100 %, ported 0 %**, while `YebisPP`'s
19 KB is unread; our `src/yebis` ports YEBIS's CPU side, which is another
library), and the classes below whose "read" is high and "ported" is not.

Largest unread parts, by size (classes from `--classes <library>`):

* `SystemApps` (383 KB, 95 % unread) — the built-in apps: camera, leaderboard,
  AI, telemetry, chat, tyres, track map…;
* `acs` (1478 KB, 76 % unread) — `ACClient` 52 KB, `ReplayInterface` 23,
  `NetCarStateProvider` 22, `SteamInterface` 21, `DigitalInstruments` 21,
  `DigitalItem` 19, `CarAudioFMOD` 18, `TimeAttack` 18, `QuickMenuPitstop` 18,
  `EscMenuTimeTable` 14, `Flames` 14, `DragMode` 13, `AnalogInstruments` 13,
  `ComparativeTelemetry` 13, `CameraDrivableManager` 12;
* `ksPhysicsAC` (390 KB, 48 % unread) — `AIDriver` 33 KB,
  `CarSetupSerializer` 12, `BrakeTempProxy` 8, `Track` 8, `SuspensionML` 8,
  `Turbo` 7, `AIDriverController` 6, `SetupWindow` 6, `BrakeSystem` 5,
  plus `AISplineRecorder`, `Telemetry`, `SuspensionStrut`/`Axle`, `TyreTester`,
  `FFPostProcessor` (the 60 classes of the table below are the largest, so
  the small ones are not listed);
* `ksGUI` (84 KB, 87 % unread) — `ListBox`, `Form`, `Slider`, `ScrollBar`,
  `Taskbar`, `TabBar`;
* `kgl` (44 KB, 61 % unread);
* `KunosSim` (184 KB) is now mostly read: what is left is `StereoCameraVive`
  14 KB, `StereoCameraForward` 9, `StringBlitter3D` 4, `CameraTripleScreen` 3,
  `HDR` 3;
* `ksCameraYebis` (50 KB, half read — the game cameras over YEBIS) and YEBIS
  itself (`ppfx_dx11_x64`, 643 KB, rule 15: measured, not reversed),
  `ksParticleSystem`, `ksNetwork`,
  `ksACCamera` (5 KB, unread: `CameraModeStart::draw`, `getAspectRatio`,
  `ACCameraManager::applyMotionFx`, `CameraTrack::onDeactivate`), `ksPython`.

Read but not ported, the largest across the per-library tables:
`CameraForwardYebis` (23 KB, read 100 %), `DriverModel` (16 KB, 74.5 %),
`ERS` (7 KB, 85.6 %), `Kers` (3 KB, 93.0 %), `HeaveSpring` (3 KB, 55.1 %),
`RemoteTelemetryUDP` (3 KB, 67.5 %), `SlipStream` (1 KB, 84.8 %),
`UDPCommandListener` (1 KB, 100 %), `PerformanceMeter` — some 55 KB of notes
that are already written and wait only for code.

## Generated tables


Regenerated 2026-12-05 with the command above (`--top 60`). Per-library class tables come from `--classes <library>`: the summary above quotes `KunosSim`, `acs`, `ksCameraYebis` and `ksACCamera`.

## The engine's own code

| library | functions | code | read | read, by size | ported | ported, by size |
|---|---|---|---|---|---|---|
| ksPhysicsAC | 1087 | 390 KB | 332 (30.5 %) | 54.1 % | 283 (26.0 %) | 48.2 % |
| ksTyreModel | 7 | 2 KB | 4 (57.1 %) | 88.0 % | 4 (57.1 %) | 88.0 % |
| ksPhysicsCoreODE | 114 | 11 KB | 50 (43.9 %) | 64.6 % | 44 (38.6 %) | 60.8 % |
| KunosSim | 729 | 184 KB | 290 (39.8 %) | 55.7 % | 266 (36.5 %) | 53.1 % |
| kgl | 431 | 44 KB | 81 (18.8 %) | 39.3 % | 49 (11.4 %) | 27.0 % |
| ksCameraYebis | 962 | 50 KB | 21 (2.2 %) | 49.7 % | 4 (0.4 %) | 2.3 % |
| ksACCamera | 8 | 5 KB | 0 (0.0 %) | 0.0 % | 0 (0.0 %) | 0.0 % |
| ksNetwork | 46 | 5 KB | 0 (0.0 %) | 0.0 % | 0 (0.0 %) | 0.0 % |
| ksGame | 84 | 15 KB | 46 (54.8 %) | 67.0 % | 44 (52.4 %) | 66.8 % |
| SystemApps | 1202 | 383 KB | 3 (0.2 %) | 5.0 % | 0 (0.0 %) | 0.0 % |
| ksGUI | 450 | 84 KB | 30 (6.7 %) | 13.3 % | 26 (5.8 %) | 9.5 % |
| ksPython | 8 | 1 KB | 0 (0.0 %) | 0.0 % | 0 (0.0 %) | 0.0 % |
| ksAudioFMOD | 107 | 23 KB | 59 (55.1 %) | 66.0 % | 59 (55.1 %) | 66.0 % |
| ksDI | 26 | 4 KB | 2 (7.7 %) | 2.7 % | 0 (0.0 %) | 0.0 % |
| ksThreads | 23 | 2 KB | 1 (4.3 %) | 4.5 % | 0 (0.0 %) | 0.0 % |
| ksParticleSystem | 27 | 13 KB | 0 (0.0 %) | 0.0 % | 0 (0.0 %) | 0.0 % |
| kml | 77 | 26 KB | 27 (35.1 %) | 42.4 % | 25 (32.5 %) | 38.4 % |
| ksCommon | 186 | 48 KB | 139 (74.7 %) | 91.3 % | 139 (74.7 %) | 91.3 % |
| ksSecurity | 6 | 2 KB | 5 (83.3 %) | 99.2 % | 1 (16.7 %) | 38.6 % |
| acs | 5724 | 1478 KB | 558 (9.7 %) | 31.5 % | 458 (8.0 %) | 26.7 % |
| **all Kunos code** | 11304 | 2780 KB | 1648 (14.6 %) | 34.0 % | 1402 (12.4 %) | 28.5 % |

## Library code (identified, not reversed — rule 15)

| library | functions | code | named or audited in the notes | by size |
|---|---|---|---|---|
| ppfx_dx11_x64 | 2173 | 643 KB | 267 (12.3 %) | 22.7 % |
| ode_single | 596 | 330 KB | 114 (19.1 %) | 9.9 % |
| EndorFanatecSdk64_VS2013_MD | 273 | 43 KB | 0 (0.0 %) | 0.0 % |
| FW1FontWrapper | 228 | 37 KB | 0 (0.0 %) | 0.0 % |
| MSVCRT | 98 | 7 KB | 3 (3.1 %) | 0.1 % |
| acSDK | 59 | 4 KB | 0 (0.0 %) | 0.0 % |
| libovr | 23 | 3 KB | 0 (0.0 %) | 0.0 % |
| Delayimp | 2 | 0 KB | 0 (0.0 %) | 0.0 % |
| python33 | 29 | 0 KB | 0 (0.0 %) | 0.0 % |
| fmod64_vc | 33 | 0 KB | 0 (0.0 %) | 0.0 % |
| openvr_api | 7 | 0 KB | 0 (0.0 %) | 0.0 % |
| fmodstudio64_vc | 32 | 0 KB | 0 (0.0 %) | 0.0 % |

## ksPhysicsAC by class (largest 60)

| class | functions | code | read | read, by size | ported | ported, by size |
|---|---|---|---|---|---|---|
| Car | 72 | 37 KB | 54 (75.0 %) | 86.1 % | 47 (65.3 %) | 78.9 % |
| AIDriver | 43 | 33 KB | 6 (14.0 %) | 48.8 % | 5 (11.6 %) | 45.7 % |
| Tyre | 31 | 30 KB | 24 (77.4 %) | 74.6 % | 23 (74.2 %) | 74.1 % |
| Drivetrain | 30 | 19 KB | 19 (63.3 %) | 72.2 % | 17 (56.7 %) | 71.4 % |
| AISpline | 34 | 18 KB | 5 (14.7 %) | 24.4 % | 4 (11.8 %) | 24.2 % |
| SetupManager | 7 | 15 KB | 3 (42.9 %) | 92.4 % | 3 (42.9 %) | 92.4 % |
| Telemetry | 5 | 13 KB | 1 (20.0 %) | 7.0 % | 0 (0.0 %) | 0.0 % |
| SuspensionStrut | 27 | 12 KB | 8 (29.6 %) | 11.3 % | 5 (18.5 %) | 2.3 % |
| Engine | 26 | 12 KB | 13 (50.0 %) | 88.3 % | 12 (46.2 %) | 87.3 % |
| Suspension | 26 | 11 KB | 15 (57.7 %) | 79.4 % | 13 (50.0 %) | 79.3 % |
| RaceEngineer | 39 | 11 KB | 11 (28.2 %) | 17.6 % | 10 (25.6 %) | 17.5 % |
| AISplineRecorder | 19 | 9 KB | 3 (15.8 %) | 13.3 % | 3 (15.8 %) | 13.3 % |
| PhysicsEngine | 21 | 8 KB | 14 (66.7 %) | 75.6 % | 14 (66.7 %) | 75.6 % |
| SuspensionAxle | 24 | 7 KB | 0 (0.0 %) | 0.0 % | 0 (0.0 %) | 0.0 % |
| ERS | 8 | 7 KB | 3 (37.5 %) | 85.6 % | 1 (12.5 %) | 0.4 % |
| SuspensionML | 27 | 6 KB | 2 (7.4 %) | 5.3 % | 0 (0.0 %) | 0.0 % |
| Wing | 10 | 6 KB | 7 (70.0 %) | 98.8 % | 7 (70.0 %) | 98.8 % |
| DynamicController | 8 | 6 KB | 1 (12.5 %) | 5.3 % | 0 (0.0 %) | 0.0 % |
| AeroMap | 9 | 5 KB | 6 (66.7 %) | 98.7 % | 6 (66.7 %) | 98.7 % |
| BrakeSystem | 13 | 5 KB | 9 (69.2 %) | 85.4 % | 8 (61.5 %) | 78.5 % |
| TyreThermalModel | 15 | 5 KB | 13 (86.7 %) | 98.5 % | 13 (86.7 %) | 98.5 % |
| Track | 14 | 5 KB | 10 (71.4 %) | 85.1 % | 9 (64.3 %) | 84.7 % |
| Autoclutch | 9 | 4 KB | 5 (55.6 %) | 91.2 % | 5 (55.6 %) | 91.2 % |
| TyreTester | 18 | 3 KB | 0 (0.0 %) | 0.0 % | 0 (0.0 %) | 0.0 % |
| AIDriverDrag | 10 | 3 KB | 0 (0.0 %) | 0.0 % | 0 (0.0 %) | 0.0 % |
| HeaveSpring | 5 | 3 KB | 1 (20.0 %) | 55.1 % | 0 (0.0 %) | 0.0 % |
| Kers | 6 | 3 KB | 3 (50.0 %) | 93.0 % | 1 (16.7 %) | 0.4 % |
| ABS | 6 | 3 KB | 5 (83.3 %) | 99.7 % | 5 (83.3 %) | 99.7 % |
| DynamicWingController | 6 | 3 KB | 6 (100.0 %) | 100.0 % | 6 (100.0 %) | 100.0 % |
| (free functions) | 10 | 2 KB | 4 (40.0 %) | 7.4 % | 4 (40.0 %) | 7.4 % |
| DRS | 2 | 2 KB | 1 (50.0 %) | 10.5 % | 0 (0.0 %) | 0.0 % |
| TimeTransponder | 15 | 2 KB | 14 (93.3 %) | 93.8 % | 14 (93.3 %) | 93.8 % |
| AutoShifter | 3 | 2 KB | 3 (100.0 %) | 100.0 % | 3 (100.0 %) | 100.0 % |
| TractionControl | 5 | 2 KB | 4 (80.0 %) | 99.7 % | 4 (80.0 %) | 99.7 % |
| EDL | 2 | 2 KB | 2 (100.0 %) | 100.0 % | 1 (50.0 %) | 83.8 % |
| CarColliderManager | 6 | 1 KB | 4 (66.7 %) | 87.1 % | 3 (50.0 %) | 78.0 % |
| DriftModeComponent | 4 | 1 KB | 1 (25.0 %) | 44.7 % | 0 (0.0 %) | 0.0 % |
| AutoBlip | 4 | 1 KB | 3 (75.0 %) | 99.9 % | 3 (75.0 %) | 99.9 % |
| FFPostProcessor | 3 | 1 KB | 0 (0.0 %) | 0.0 % | 0 (0.0 %) | 0.0 % |
| SplineLocator | 7 | 1 KB | 7 (100.0 %) | 100.0 % | 7 (100.0 %) | 100.0 % |
| SlipStream | 4 | 1 KB | 2 (50.0 %) | 84.8 % | 0 (0.0 %) | 0.0 % |
| UDynamicControllerStage::?$vector | 9 | 1 KB | 0 (0.0 %) | 0.0 % | 0 (0.0 %) | 0.0 % |
| DRSManager | 5 | 1 KB | 1 (20.0 %) | 6.4 % | 1 (20.0 %) | 6.4 % |
| UDynamicWingController::?$vector | 8 | 1 KB | 0 (0.0 %) | 0.0 % | 0 (0.0 %) | 0.0 % |
| std::_W::_WU?$char_traits::V?$basic_string::V?$_Tmap_traits::?$_Tree | 12 | 1 KB | 0 (0.0 %) | 0.0 % | 0 (0.0 %) | 0.0 % |
| PenaltyManager | 8 | 0 KB | 3 (37.5 %) | 28.3 % | 2 (25.0 %) | 6.6 % |
| VTimeLine::?$vector | 6 | 0 KB | 0 (0.0 %) | 0.0 % | 0 (0.0 %) | 0.0 % |
| PerformanceMeter | 6 | 0 KB | 3 (50.0 %) | 81.9 % | 0 (0.0 %) | 0.0 % |
| TyreCompoundDef | 3 | 0 KB | 1 (33.3 %) | 34.3 % | 1 (33.3 %) | 34.3 % |
| VTask::?$vector | 4 | 0 KB | 0 (0.0 %) | 0.0 % | 0 (0.0 %) | 0.0 % |
| UAIOpponentData::?$vector | 6 | 0 KB | 0 (0.0 %) | 0.0 % | 0 (0.0 %) | 0.0 % |
| VTelemetryChannel::?$vector | 6 | 0 KB | 0 (0.0 %) | 0.0 % | 0 (0.0 %) | 0.0 % |
| UTyreCompoundDef::?$vector | 8 | 0 KB | 0 (0.0 %) | 0.0 % | 0 (0.0 %) | 0.0 % |
| UCarPhysicsState::?$vector | 5 | 0 KB | 0 (0.0 %) | 0.0 % | 0 (0.0 %) | 0.0 % |
| UAISplinePayload::?$vector | 6 | 0 KB | 0 (0.0 %) | 0.0 % | 0 (0.0 %) | 0.0 % |
| LapInvalidator | 3 | 0 KB | 3 (100.0 %) | 100.0 % | 2 (66.7 %) | 99.9 % |
| UWingState::V?$vector::?$vector | 4 | 0 KB | 0 (0.0 %) | 0.0 % | 0 (0.0 %) | 0.0 % |
| VSetupItem::?$vector | 6 | 0 KB | 0 (0.0 %) | 0.0 % | 0 (0.0 %) | 0.0 % |
| VWing::?$vector | 5 | 0 KB | 0 (0.0 %) | 0.0 % | 0 (0.0 %) | 0.0 % |
| UTurboDynamicController::?$vector | 6 | 0 KB | 0 (0.0 %) | 0.0 % | 0 (0.0 %) | 0.0 % |
