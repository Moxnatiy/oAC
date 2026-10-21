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
| D | **The car's components** — suspension, tyres (`BrushTyreModel`, `SCTM`, thermal), drivetrain, engine, brakes, aero, electronics | each component's channels match the original's in a recorded case | **car at rest done for the loads**: DWB suspension, V10 tyre + SCTM, wheel spin, the track's physics surfaces (system + track files, built-in WALL), the ray; lotus_elise_sc on magione's pit settles to the original's wheel loads within 1.4 N (inside the original's own run-to-run spread), contact height within 1e-5 m, bit-reproducible run to run (research/03-car-at-rest.md). Second pass: the steer link's toe and the setup at session start (the setup screen's integer spinners, `[COMPOUND_DEFAULT]`) — camber, toe and suspension travel at rest now match too, and our log prints the original's `Setup change` lines. Third pass: `BrakeSystem` (brakes.ini, bias and its setup limits, EBB, the torques) and the brake setup items; the whole `initItems` table and the fuel/electronics tabs read — with the measured `brake = 1` the front wheels lock as in the original. Open: drivetrain (the rear wheels' speed), thermal model, `forcePosition`, the setup items of components not ported, who sets `brake = 1` in the pits |
| E | **Input and the session** — controls (`DICarControl`), race.ini session, timing, AI spline | a lap can be driven and timed | |
| F | **The renderer** — `.fxo` shaders, materials, textures, cameras, YEBIS look | screenshot next to a RenderDoc capture | |
| G | **Sound, UI, Python apps, multiplayer** | per subsystem | |

Order rationale (CLAUDE.md): data first, then the step, then the instrument,
because the tyre model on top of an unverified step cannot be verified.
