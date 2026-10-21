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
python3 tools/coverage.py "Game Files/acs.pdb" --top 40
```

## Where it stands (2026-10-21)

| block (docs/roadmap.md) | code | matched on the original |
|---|---|---|
| A — car and track data | `data.acd`, ini/lut readers, kn5 | 178/178 archives, 1089/1089 kn5 read to the end; `LOCAL INERTIA` bit for bit for lotus_elise_sc |
| B — the physics core | `PhysicsEngine::step` order, `PhysicsCore`, `RigidBodyODE`, ODE 0.13.1 vendored, `Car::Car` | 3 ms step, 333.3 pages/s; **not yet bit-exact**: the first step after a respawn differs by ~1e-5 relative in the body's horizontal velocity (03-car-at-rest.md, eleventh pass) |
| C — the instrument | the shared-memory pages, `ac_shm_log`, `telemetry_diff`, `rest_probe`, `ac_command.py` | every physics step of the original logged; a deterministic case of the original (its respawn) |
| D — the car's components | DWB suspension, anti-roll bars, V10 tyre + SCTM, the thermal grip factor, 2WD drivetrain, engine at idle, brakes, setup, sleeping, placing the car | the car at rest within the original's run-to-run spread (loads, travel, camber, slip, wheel spin, idle rpm); the landing after a respawn within 1–3 % |
| E — input, session, AI, timing | — | — |
| F — the renderer | kn5 reader only | — |
| G — sound, UI, Python, multiplayer | `UDPCommandListener` read | — |

The physics library is what the work has gone into: **ksPhysicsAC is
about a third read and a quarter ported by code size**; the whole of
Kunos's code about 9 % read and 6 % ported. The largest unread parts of
ksPhysicsAC are the AI (`AIDriver`, `AISpline`, `AISplineRecorder`),
`Telemetry`, the other suspension types (`SuspensionStrut`, `SuspensionAxle`,
`SuspensionML`), `RaceEngineer`, aero (`Wing`, `AeroMap`) and the
electronics (`ERS`, `Kers`, `ABS`, `TractionControl` — read in part, not
ported). Outside the physics, `acs` itself (the game shell), `SystemApps`,
`KunosSim` (the renderer) and `ksGUI` are almost untouched.

What "bit-exact" still needs, in order (each one blocks what follows it):
the first step after a respawn (the ODE step's remaining functions, the
joints' inputs), then the landing, then the rest state's lean — which follows
the last bits (eleventh pass).

## Generated tables

## The engine's own code

| library | functions | code | read | read, by size | ported | ported, by size |
|---|---|---|---|---|---|---|
| ksPhysicsAC | 1087 | 390 KB | 153 (14.1 %) | 33.0 % | 94 (8.6 %) | 25.2 % |
| ksTyreModel | 7 | 2 KB | 4 (57.1 %) | 88.0 % | 4 (57.1 %) | 88.0 % |
| ksPhysicsCoreODE | 114 | 11 KB | 34 (29.8 %) | 52.6 % | 29 (25.4 %) | 45.0 % |
| KunosSim | 729 | 184 KB | 34 (4.7 %) | 9.9 % | 20 (2.7 %) | 8.6 % |
| kgl | 431 | 44 KB | 3 (0.7 %) | 2.2 % | 0 (0.0 %) | 0.0 % |
| ksCameraYebis | 962 | 50 KB | 1 (0.1 %) | 0.3 % | 1 (0.1 %) | 0.3 % |
| ksACCamera | 8 | 5 KB | 0 (0.0 %) | 0.0 % | 0 (0.0 %) | 0.0 % |
| ksNetwork | 46 | 5 KB | 0 (0.0 %) | 0.0 % | 0 (0.0 %) | 0.0 % |
| ksGame | 84 | 15 KB | 1 (1.2 %) | 9.7 % | 0 (0.0 %) | 0.0 % |
| SystemApps | 1202 | 383 KB | 0 (0.0 %) | 0.0 % | 0 (0.0 %) | 0.0 % |
| ksGUI | 450 | 84 KB | 4 (0.9 %) | 5.3 % | 2 (0.4 %) | 0.5 % |
| ksPython | 8 | 1 KB | 0 (0.0 %) | 0.0 % | 0 (0.0 %) | 0.0 % |
| ksAudioFMOD | 107 | 23 KB | 0 (0.0 %) | 0.0 % | 0 (0.0 %) | 0.0 % |
| ksDI | 26 | 4 KB | 1 (3.8 %) | 1.9 % | 0 (0.0 %) | 0.0 % |
| ksThreads | 23 | 2 KB | 1 (4.3 %) | 4.5 % | 0 (0.0 %) | 0.0 % |
| ksParticleSystem | 27 | 13 KB | 0 (0.0 %) | 0.0 % | 0 (0.0 %) | 0.0 % |
| kml | 77 | 26 KB | 0 (0.0 %) | 0.0 % | 0 (0.0 %) | 0.0 % |
| ksCommon | 186 | 48 KB | 34 (18.3 %) | 36.8 % | 12 (6.5 %) | 17.8 % |
| ksSecurity | 6 | 2 KB | 5 (83.3 %) | 99.2 % | 1 (16.7 %) | 38.6 % |
| acs | 5724 | 1478 KB | 82 (1.4 %) | 4.8 % | 23 (0.4 %) | 1.8 % |
| **all Kunos code** | 11304 | 2780 KB | 357 (3.2 %) | 9.1 % | 186 (1.6 %) | 5.7 % |

## Library code (identified, not reversed — rule 15)

| library | functions | code | named or audited in the notes | by size |
|---|---|---|---|---|
| ppfx_dx11_x64 | 2173 | 643 KB | 0 (0.0 %) | 0.0 % |
| ode_single | 596 | 330 KB | 100 (16.8 %) | 7.1 % |
| EndorFanatecSdk64_VS2013_MD | 273 | 43 KB | 0 (0.0 %) | 0.0 % |
| FW1FontWrapper | 228 | 37 KB | 0 (0.0 %) | 0.0 % |
| MSVCRT | 98 | 7 KB | 0 (0.0 %) | 0.0 % |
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
| Car | 72 | 37 KB | 19 (26.4 %) | 47.5 % | 14 (19.4 %) | 46.0 % |
| AIDriver | 43 | 33 KB | 0 (0.0 %) | 0.0 % | 0 (0.0 %) | 0.0 % |
| Tyre | 31 | 30 KB | 14 (45.2 %) | 66.3 % | 13 (41.9 %) | 65.9 % |
| Drivetrain | 30 | 19 KB | 14 (46.7 %) | 65.5 % | 13 (43.3 %) | 65.3 % |
| AISpline | 34 | 18 KB | 0 (0.0 %) | 0.0 % | 0 (0.0 %) | 0.0 % |
| SetupManager | 7 | 15 KB | 3 (42.9 %) | 92.4 % | 3 (42.9 %) | 92.4 % |
| Telemetry | 5 | 13 KB | 1 (20.0 %) | 7.0 % | 0 (0.0 %) | 0.0 % |
| SuspensionStrut | 27 | 12 KB | 4 (14.8 %) | 2.1 % | 3 (11.1 %) | 2.0 % |
| Engine | 26 | 12 KB | 9 (34.6 %) | 86.8 % | 8 (30.8 %) | 86.2 % |
| Suspension | 26 | 11 KB | 10 (38.5 %) | 78.4 % | 9 (34.6 %) | 78.4 % |
| RaceEngineer | 39 | 11 KB | 2 (5.1 %) | 1.3 % | 1 (2.6 %) | 1.2 % |
| AISplineRecorder | 19 | 9 KB | 0 (0.0 %) | 0.0 % | 0 (0.0 %) | 0.0 % |
| PhysicsEngine | 21 | 8 KB | 4 (19.0 %) | 60.0 % | 2 (9.5 %) | 32.9 % |
| SuspensionAxle | 24 | 7 KB | 0 (0.0 %) | 0.0 % | 0 (0.0 %) | 0.0 % |
| ERS | 8 | 7 KB | 2 (25.0 %) | 85.2 % | 0 (0.0 %) | 0.0 % |
| SuspensionML | 27 | 6 KB | 0 (0.0 %) | 0.0 % | 0 (0.0 %) | 0.0 % |
| Wing | 10 | 6 KB | 0 (0.0 %) | 0.0 % | 0 (0.0 %) | 0.0 % |
| DynamicController | 8 | 6 KB | 1 (12.5 %) | 5.3 % | 0 (0.0 %) | 0.0 % |
| AeroMap | 9 | 5 KB | 1 (11.1 %) | 2.2 % | 0 (0.0 %) | 0.0 % |
| BrakeSystem | 13 | 5 KB | 8 (61.5 %) | 83.7 % | 7 (53.8 %) | 76.7 % |
| TyreThermalModel | 15 | 5 KB | 7 (46.7 %) | 40.6 % | 6 (40.0 %) | 31.6 % |
| Track | 14 | 5 KB | 3 (21.4 %) | 19.0 % | 2 (14.3 %) | 15.2 % |
| Autoclutch | 9 | 4 KB | 2 (22.2 %) | 16.4 % | 0 (0.0 %) | 0.0 % |
| TyreTester | 18 | 3 KB | 0 (0.0 %) | 0.0 % | 0 (0.0 %) | 0.0 % |
| AIDriverDrag | 10 | 3 KB | 0 (0.0 %) | 0.0 % | 0 (0.0 %) | 0.0 % |
| HeaveSpring | 5 | 3 KB | 1 (20.0 %) | 55.1 % | 0 (0.0 %) | 0.0 % |
| Kers | 6 | 3 KB | 2 (33.3 %) | 92.6 % | 0 (0.0 %) | 0.0 % |
| ABS | 6 | 3 KB | 2 (33.3 %) | 88.4 % | 0 (0.0 %) | 0.0 % |
| DynamicWingController | 6 | 3 KB | 0 (0.0 %) | 0.0 % | 0 (0.0 %) | 0.0 % |
| (free functions) | 10 | 2 KB | 4 (40.0 %) | 7.4 % | 4 (40.0 %) | 7.4 % |
| DRS | 2 | 2 KB | 1 (50.0 %) | 10.5 % | 0 (0.0 %) | 0.0 % |
| TimeTransponder | 15 | 2 KB | 3 (20.0 %) | 27.2 % | 0 (0.0 %) | 0.0 % |
| AutoShifter | 3 | 2 KB | 2 (66.7 %) | 31.3 % | 0 (0.0 %) | 0.0 % |
| TractionControl | 5 | 2 KB | 2 (40.0 %) | 88.0 % | 0 (0.0 %) | 0.0 % |
| EDL | 2 | 2 KB | 2 (100.0 %) | 100.0 % | 1 (50.0 %) | 83.8 % |
| CarColliderManager | 6 | 1 KB | 2 (33.3 %) | 6.4 % | 1 (16.7 %) | 3.4 % |
| DriftModeComponent | 4 | 1 KB | 1 (25.0 %) | 44.7 % | 0 (0.0 %) | 0.0 % |
| AutoBlip | 4 | 1 KB | 2 (50.0 %) | 25.3 % | 0 (0.0 %) | 0.0 % |
| FFPostProcessor | 3 | 1 KB | 0 (0.0 %) | 0.0 % | 0 (0.0 %) | 0.0 % |
| SplineLocator | 7 | 1 KB | 2 (28.6 %) | 25.9 % | 0 (0.0 %) | 0.0 % |
