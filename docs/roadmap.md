# Roadmap: big blocks, in order

Each block is finished whole — reversed, written down, implemented, tested
against every file of the install or a measurement of the original — before
the next starts. A block does not leave "the other half for later" behind.

| # | block | done when | status |
|---|---|---|---|
| 0 | **Tooling and first run** — PE/PDB tools, Ghidra project, kn5 + ini readers, debug view | the app shows track and car from race.ini | done (c759eae) |
| A | **Car and track data** — `data.acd` (FolderEncrypter), `INIReader::loadEncrypt`, `.lut`/`.rto` (`Curve`), which wins between `data/` and `data.acd`, the full set of a car's data files | `acd_list` decodes all 178 `data.acd` in memory and every ini/lut inside reads with the engine's readers; tests on synthetic archives | **done**: 178/178 archives, 10077 entries; DLC keys from SteamInit; Curve + CubicSpline |
| B | **The physics core** — `PhysicsEngine::step` order, `PhysicsCore`/`RigidBodyODE`, ODE pinned and vendored, the car's construction (`Car::Car`) and its step | a car at rest settles; its loads/travel diff against the original's shared memory | **core done**: 3 ms loop, step order, ODE 0.13.1 configured as the original (config string matches), PhysicsCore/RigidBody, Car::step/stepComponents order, body mass — `LOCAL INERTIA` matches the original's log bit for bit after the `/fp:fast` finding. The "car at rest settles" measure needs the suspension and tyres → it moves to D, with C (the instrument) first |
| C | **The instrument** — `SharedMemoryWriter` pages (our engine publishes the same), a per-step logger, `telemetry_diff` | the same reader logs the original under CrossOver and ours | **original side done**: every physics step of the original logged (0 missed), 3 ms step and per-step publication confirmed on the running game; the original is not bit-reproducible at rest from run to run (02-measuring-the-original.md). Ours publishes when there is a car to publish (D) |
| D | **The car's components** — suspension, tyres (`BrushTyreModel`, `SCTM`, thermal), drivetrain, engine, brakes, aero, electronics | each component's channels match the original's in a recorded case | **car at rest done for the loads**: DWB suspension, V10 tyre + SCTM, wheel spin, the track's physics surfaces (system + track files, built-in WALL), the ray; lotus_elise_sc on magione's pit settles to the original's wheel loads within 1.4 N (inside the original's own run-to-run spread), contact height within 1e-5 m, bit-reproducible run to run (research/03-car-at-rest.md). Second pass: the steer link's toe and the setup at session start (the setup screen's integer spinners, `[COMPOUND_DEFAULT]`) — camber, toe and suspension travel at rest now match too, and our log prints the original's `Setup change` lines. Third pass: `BrakeSystem` (brakes.ini, bias and its setup limits, EBB, the torques) and the brake setup items; the whole `initItems` table and the fuel/electronics tabs read — with the measured `brake = 1` the front wheels lock as in the original. Fourth pass: `Drivetrain` (init, loadINI, `step2WD` whole from the disassembly, in double) and `Engine` (loadINI, `step`, idle) — the rear wheels' signature at rest (ω exactly 0 on 2/3 of the steps) and the idle rpm (850.14 against 850.10) match. Fifth pass: the car asleep (`Car::step` stops the body every step at rest), the tyre's thermal grip factor and `pressureDynamic` — over 90–120 s the loads (mean and jitter), the rear wheels' spread and zeros, the body's velocity noise, the rpm and the rear slip match the original. Sixth pass: the car is placed as the original places it (the `PIT` spawn set, `forceRotation`, `forcePosition`, `getBaseCarHeight`, `Tyre::reset`) — the 40-s settle from the session's start follows the original's within a few N. Seventh pass: `AntirollBar` (the lotus's front bar was missing) — the travel and camber jitter now in the original's range over eight of its runs. Eighth and ninth passes: a landing of the original recorded (its UDP remote control, `tools/ac_command.py`); the body's sprung mass from `Car::Car` on (`lastBodyMassUpdateTime = −1e8`) — a fresh car's start now matches the original's without any steps between the spawns, as the code says. Tenth pass: the original's respawn is bit-reproducible (eight respawns, two sessions) — a deterministic reference; it leans the same way as ours (+3.46 N against +2.05), and against `rest_probe --respawn` the first difference is in the body's velocity after the first `dWorldStep`, from inputs equal to a few ulps. Eleventh pass: the ODE step's path scanned against the binary — `_dSafeNormalize3` and `_dSolveL1`'s vectorised sum ported, `_dLDLTRemove`'s RCPPS division written down; the fuel tank's box fixed (0.5 on every side). The step-0 body velocity after a respawn still differs by ~1e-5 relative; the lean's sign follows the last bits and is not a measure until the step is bit-exact. Twelfth pass: acs.exe's own code as an oracle (`tools/ode_oracle`, in the bottle) — its `dSolveLCP` and its whole `dWorldStep` on our world are bit-identical to ours; `SteeringSystem::step` ported. Thirteenth pass: the oracle one level up — acs.exe's `Suspension::step`, `AntirollBar::step`, `Suspension::attach` and `Car::updateBodyMass` on our objects are bit-identical to ours. The step-0 difference remains (~1e-5 relative). Open: AWD, gear changes, turbos, the thermal heat flows, the respawn placement (`forceRotation`/`forcePosition`) through the oracle, the ARB controllers and setup items, front slip +7 %, the setup items of components not ported, who sets `brake = 1` in the pits |
| E | **Input and the session** — controls (`DICarControl`), race.ini session, timing, AI spline | a lap can be driven and timed | **started 2026-11-23**: a lap is driven (lap3, bit-exact 135 s); the lap timer (`TimeTransponder`, the track's time lines) ported and **equal to the original's step for step**, read live (`ac_transponder_probe`): the sector and finish crossed on the same steps, the same splits, the same ms with the original's race start (06-driven-case.md, "Lap timing"). The spline locator (`worldToSpline`, the grid, `SplineLocator`, the sector positions) ported and equal step for step on 14193 live samples. Open: the race start in our session (RaceManager::startRace's rand), SplineLocatorData compared, RaceTimingServices/LapDB and RaceManager's lap getters (the page's iLastTime, completedLaps), the cameras. **2026-11-24**: the session as the user drives it — the keyboard provider and the controls lock (Drive unlocks), CarLodManager (all LODs, cockpit HR/LR), the turning steering wheel, the drivers (DriverModel: `.knh`, the hands on the wheel, the head's g-force movement), the cockpit camera (CameraOnBoard with its g-force offset and shake) after Drive and on F1, the car cameras on F6. Open: the chase cameras (eDrivable), the driver's skin textures, the shift animations, the measures against the original's frames and its keyboard capture |
| F | **The renderer** — `.fxo` shaders, materials, textures, cameras, YEBIS look | screenshot next to a RenderDoc capture | **set aside 2026-11-23, open** (the debt below). Done: every shader parsed, translated, compiled; kgl over SDL_GPU; KunosSim's scene graph, materials, PVS order, lighting and colour curves, the sky with its clouds, shadow maps, cube maps (static and per frame), the Sim's scene graph, the car's skin, wheels, brake lights, fake shadow quads, the splash and the ESC menu. Measured against the original's own F8 shot at the same physics step, PP off (`captures/camshot7`): grass 0.35–0.39/255, road 0.87, paint 0.33, rear deck 1.18, wheel 1.4 |
| G | **Sound, UI, Python apps, multiplayer** | per subsystem | |

### The renderer's debt (F, as left on 2026-11-23)

Not finished — each item has its reading in docs/functions; none is
guessed in `src/`.

* **The body is ~2/255 brighter and less blue** than the original's at the
  same step (camshot7: lower side +1.92/+1.83/+0.95, roof +1.28/+1.18/
  +0.64), even across the surface. Cause not found; the inputs to compare
  next: the static cube map's content and its lighting at onPostLoad, the
  lighting fields, `lightColor` (×0.598974 against ours, unexplained, reaches
  no shader as far as read).
* **Clouds**: the original's rand is seeded from the clock, so its clouds
  are matched only by injecting them (`--clouds`, ac_camera_probe). When the
  texture rand is 32767 the original indexes one past its array; ours takes
  the last texture (KunosSim.md "Clouds").
* **YEBIS is not in the frame**: its CPU side is ported and checked against
  the oracle (yebis.md), but the app draws with PP off; CameraForwardYebis
  and the passes' GPU run are not wired.
* **Not ported**: `generateFakeShadow` (cars without body_shadow.png),
  `SuspensionAnimator`, the headlights (`[CAR_LIGHTS]`, `setHeadlights`),
  `DriverModel` (and the shift animations that follow it), the car's LODs
  (`_B`, `_C`, `_D` and LOD switching), `VirtualMirrorRenderer`, smoke,
  skid marks, flames, particles, the camera shake (KunosSim.md
  "CameraModeStart"/shake).
* **The GUI** over the scene: the shot hides it, so it is compared only by
  region (frame_diff `--region`); the session's own apps are not ported.
* **Not measured**: renderer frames through RenderDoc (not in the bottle);
  every comparison so far is the original's own F8 shot (BMP, no GUI).

Order rationale (CLAUDE.md): data first, then the step, then the instrument,
because the tyre model on top of an unverified step cannot be verified.
