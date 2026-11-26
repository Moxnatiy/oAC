# The port of `acs` — the game's own code, 1:1

Decided by the maintainer 2026-11-25: **`acs` (the 166 object files linked
straight into acs.exe, 5724 functions, 1478 KB) is read whole, written down
and ported one to one, with the same split into files and classes as the
original.**

Where it stands is generated, not written by hand:

* `docs/reference/acs-objects.md` — one row per `.obj`: functions, size, read,
  ported, its classes, our files (`tools/acs_inventory.py`);
* `docs/reference/acs-functions.md` — every function of every `.obj` with its
  VA and size, read / ported, and the file of ours that cites it — the
  checklist. A function is done when a comment in `src/` cites its address
  (rule 6a) and its behaviour is measured (below).

Regenerate both after each batch:

```bash
python3 tools/acs_inventory.py "Game Files/acs.pdb" --functions docs/reference/acs-functions.md
python3 tools/acs_inventory.py "Game Files/acs.pdb" > docs/reference/acs-objects.md   # then put the header back
```

On 2026-11-25: 25.5 % read and 22.3 % ported by size; 109 of 166 objects have
nothing ported (741 KB); 30 are past half.

## The layout: one `.obj`, one module of ours

acs.pdb names the original's source files (its module list) and their
classes. Ours follow them:

* **`<Name>.obj` → `src/app/<snake_name>.h` + `.cpp`**, holding the classes
  that object defines, **under their acs.pdb names** (`CarAvatar`,
  `RaceManager`, `ACCameraManager`…), in `namespace oac::app`. The `app`
  module is the `acs` row of CLAUDE.md's module table; renaming it is not
  needed.
* A class's fields are acs.pdb's (rule 16), in its order, the unused ones
  marked "not used yet" (rule 3); methods keep their names.
* What the original runs on another object stays on that object: no logic of
  `CarAvatar::update` in `main.cpp`, no `Sim` code spread over helpers.
  `main.cpp` is `acs.obj` (wWinMain and its helpers) and nothing more.
* Code that is ours, not the original's (instruments: `--key-script`,
  `--controls-log`; the debug view; platform glue such as `virtual_keys`),
  lives in files whose names are not an object's, and says so at the top.
* Where a library of ours already holds a class that the original keeps in
  `acs` (the physics' `KeyboardCarControl`, `RaceTimingServices` …), the
  file names the object it ports; moving it is part of that object's batch.

### What has to move (today's files against the objects)

| object (acs.pdb) | today | target |
|---|---|---|
| `sim.obj` (`Sim`, 51.7 KB, 63 % ported) | **moved 2026-11-25** into `sim.h/.cpp`: the Sim's state (main() keeps a few references while the rest moves), `Sim::load` (Sim::Sim with initOffline's share, through a `SimContext` of the Game's window, GUI, splash and wWinMain's settings), the frame (`updateGameObjects`, `updateAfterInput` with onKeyDown's F6/F1 and ACCameraManager::update, `updateRace`), `renderScene`. Still elsewhere: `session_view.cpp` (initSceneGraph), `sim_cubemaps.*`, `start_game.*`; in main.cpp the HUD part (the start lights and the fade in `drawSplash`), the key script, the mouse and the shots (ours). Command-line options moved to `app_options.*` (ours) | `sim.h/.cpp` (`Sim`), keeping `sim_cubemaps` only if it is the original's split |
| `acs.obj` (wWinMain, 13.2 KB) | `main.cpp`, `race_ini_check.*`, `video_settings.*` | `main.cpp` = acs.obj |
| `CarAvatar.obj` (63.9 KB, 43 %) | **started 2026-11-25**: `car_avatar.*` holds `update`'s wheel and driver part, `getGraphicSteerDeg`, initPhysics' graphicSteerLockDegrees, initCommonPostPhysics' video.ini keys (moved out of `main.cpp`, no behaviour change: the driver shot and orig_case3 identical). Still elsewhere: `physics_session.*` (initPhysics, controls, queues), `session_view.cpp` (init3D, initDriver), `camera_car_manager.cpp` (initCameraCar), `model_boundaries.*` (computeAAModelBoundaries belongs to KunosSim's `ModelBoundaries`) | `car_avatar.h/.cpp` (`CarAvatar`) |
| `PhysicsAvatar.obj`, `PhysicsDriveThread.obj` | **moved 2026-11-25**: `physics_avatar.*`, `physics_drive_thread.*` — the physics on its own thread, the main thread on `CarAvatar::physicsState`. Not yet: the new-session and flag lambdas (`PhysicsSession::create` applies the first session), the matrix smoothing (unreachable) | `physics_avatar.*`, `physics_drive_thread.*` |
| `TrackAvatar.obj` (29.3 KB, 47 %) | **moved 2026-11-25**: `track_avatar.*` (layouts, the models' POSITION/ROTATION, dynamic objects, sections, position, track length); the physics side stays in physics' `session` / `track_surfaces`, init3D's loading loop in `session_view.cpp` through `TrackAvatar::modelDefs`. Not yet: `initPitCrew` (phase 2), TrackObject, DynamicTrackManager | `track_avatar.*` |
| `MirrorTextureRenderer.obj`, `CarMirrorManager.obj`, `VirtualMirrorRenderer.obj` | **ported 2026-11-26** (phase 2's mirrors): `mirror_texture_renderer.*`, `car_mirror_manager.*`, `virtual_mirror_renderer.*`; the Sim's share in `sim.cpp`, CarAvatar's mirror position in `car_avatar.*`. Not yet: the gameplay.ini write at shutdown, the F11 system message, the 3D GUI node switch | — |
| `ACCameraManager.obj` (12.4 KB, 48 %) | `camera_fade.*`, `main.cpp` (modes, keys) | `ac_camera_manager.*` (`ACCameraManager`, its fade inside) |
| `ESCMenu.obj`, `CameraModeStart.obj`, `CameraOnBoard.obj`, `CameraDrivableManager.obj`, `CameraCarManager.obj`, `CarLodManager.obj`, `DriverModel.obj`, `RaceManager.obj`, `PitStop.obj`, `SuspensionAvatar.obj`, `CarBrakeLights.obj`, `CarFakeShadow.obj`, `CarAnimations.obj`, `SunAnimator.obj`, `WeatherManager.obj`, `IdealLine.obj`, `StartingLights.obj`, `SplashScreen.obj`, `RaceControl*.obj`, `SessionResultProcessor.obj`, `RaceTimingServices.obj` | already one file each (`ModelBoundaries` belongs to `KunosSim`, not `acs`) | keep; check each holds exactly its object's classes |

## The order

Each phase ends with its measure. Within a phase, an object is taken whole
(rule 3): every function of it in acs-functions.md, read from the binary,
written into docs/functions/acs.md (or its own page when it is large),
ported, cited.

1. **The skeleton of a session** — `Sim`, `CarAvatar`, `TrackAvatar`,
   `PhysicsAvatar` + `PhysicsDriveThread` (the physics on its own thread, as
   the original — "WAS LATE" then means what it means there), `ACCameraManager`
   and the remaining camera objects (`CameraTrack`, `CameraOnBoardFree`,
   `CameraHelicopter`, `CinematicFreeCamera`, `CameraFacing`), `GameMode`,
   `RaceEvent`, `CommandManager`, `OptionsManager`, `CarRaceInfo`,
   `CarNodeSorter`. First the move of today's code into these files (no
   behaviour change: the regression measures below stay identical), then
   their missing functions. **Measure**: log.txt of a session start line for
   line against the original's (`captures/*/log.txt`); orig_case3 through
   rest_probe byte-identical; ac_camera_probe frames per camera mode.
2. **What the driver sees** — `AnalogInstruments`, `DigitalInstruments`,
   `DigitalItem`, `DigitalLed`, `DigitalPanels`, `FuelLight`, `CarMirrorManager`,
   `VirtualMirrorRenderer`, `MirrorTextureRenderer`, `VisualDamageManager`,
   `DamageDisplayer`, `TyreSmoke`, `SkidMarkBuffer`, `Flames`, `EngineSmoke`,
   `TyreBlur`, `BrakeDiscGraphics`, `DynamicCarEffects`, `RotatingObjects`,
   `AnimatedLights`, `SuspensionAnimator`, `SuspensionGraphics*`,
   `ConstrainedObjectsManager`, `PitCrew`, `LollipopCrew`, `BlurredObjects`,
   `TrackObject`, `DynamicTrackManager`, `StartingTrackSemaphore`.
   **Measure**: F8 shots of the original at the same step, frame_diff.
3. **Session modes and on-screen game UI** — `TimeAttack`, `DragMode`,
   `DriftMode`, `HotlapMode`, `BenchmarkMode`, `FlagManager`,
   `DriverStatusSystemMessage`, `SessionStatusSystemMessage`, `SystemMessage`,
   `SystemNotification`, `WarningReporter`, `WrongWayIndicator`,
   `ProximityIndicator`, `MicroSectors`, `OverlayLeaderboard`,
   `SessionLeaderboard`, `DriverNameDisplayer`, `CarLabel`, `EscMenuTimeTable`,
   `EndSessionDisplayer`, `EndSessionCommonGui`, `PauseMenu`,
   `QuickMenuPitstop`, the `Setup*` objects, `LapInvalidatorAvatar`,
   `DriveThroughPenaltyAvatar`, `LockControlsTimeAvatar`,
   `PushToPassManager`, `GhostCar`. **Measure**: the original's pages and
   log.txt per mode; GUI regions against shots.
4. **Inputs** — `DICarControl`, `DIControlAxis`, `DIControlButton`,
   `DIControlInput`, `DICommandManager`, `X360CarControl`, `ThrustmasterPs4`
   (in `KeyboardCarControl.obj`'s neighbours), `TrackIR`, `NPClientWraps`,
   `MouseHider`, `FanatecUpdater`, `GearShiftShake`. **Measure**: the physics
   page's controls with the same device input (needs a way to feed a wheel to
   the bottle — not found yet).
5. **Replay, telemetry, tools of the game** — `ReplayManager`,
   `ReplayInterface`, `ReplayRecorder`, `GhostCarRecorder`,
   `SharedMemoryWriter` (graphics and static pages), `SharedFileOut`,
   `RemoteTelemetryUDP`, `UDPCommandListener`, `ComparativeTelemetry*`,
   `JsonOutputFile`, `ScreenCapturer`, `Console*`, `DebugVisualizer`,
   `HighLevelGraphicsDebugger`, `QOSOverlay`, `PluginManager`, `ACPlugin`,
   `ImageGeneratorDLLManager`, `PostProcessEffectsUpdater`, `CarHintLoader`,
   `CarColliderRenderer`, `DisplayNode`, `SimScreen`, `TimeLimitedTest`,
   `ACErrorHandler`, `NKUtils`. **Measure**: a replay of the original played in
   ours; the pages byte for byte.
6. **Sound** — `CarAudioFMOD`, `TrackAudio` — after the FMOD decision
   (CLAUDE.md: the runtime or the banks read by us).
7. **Python apps** — `PythonInterface`, `PyPlugin` — after the interpreter
   decision.
8. **Network and platform** — `ACClient`, `ACClientVotingManager`,
   `NetCarStateProvider`, `PhysicsCarStateProvider`, `RaceControlSessionServer`,
   `RaceControlVoting`, `ACChat`, `SteamInterface` (beyond the DLC keys),
   `OculusManager`, `ViveManager`, `TrophyManager`. **Measure**: the Linux
   acServer in Docker against ours (CLAUDE.md's live rig).

## How a batch is done

* One object (or a few small ones that call each other) per batch, its
  functions from acs-functions.md as the list.
* Reading: `DecompileByName.java` into `ghidra_projects/decomp/<object>.c`,
  `DisassembleByName.java` for every float expression (rule 14); the helper
  (`tools/helper`) may make the first inventory of a long function, never the
  source of a claim.
* Notes before code, every field and branch (rule 3), the address on every
  line.
* The batch ends with: the build and the tests, the regression measures
  (orig_case3 byte-identical, the session's log.txt lines), the object's own
  measure, both generated tables regenerated, one commit per object.
