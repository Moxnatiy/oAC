# Seen, not ported — the register

Every function of acs.exe that a port **met and did not port** is listed here,
with its address, who calls it, what it waits on (the system that is not
ported yet), and where its behaviour is written down, if it was read. CLAUDE.md
rule 18. The generated checklist (`reference/acs-functions.md`) says *which*
functions have no port; this file says *why*, and *what stands in for them*
meanwhile (a default, a skipped branch, a warning), so the stand-in is never
mistaken for the original.

An entry leaves this file in the commit that ports it. A stand-in that changes
behaviour (a skipped branch, a value left at a default) is named in the entry.

Kept since 2026-11-25; earlier gaps are in the notes (`functions/*.md`, "not
ported") and are added here when a port meets them again.

## The car (CarAvatar.obj, ksPhysicsAC)

| function | address | called by | waits on | stand-in now | notes |
|---|---|---|---|---|---|
| `CarAvatar::CarAvatar` (the rest) | 0x1400cd1a0 | `Sim::addCar` | Sim's car list, the network car | pieces in `sim.cpp` (`Sim::load`), `car_avatar.*` | acs.md "CarAvatar" |
| `CarAvatar::~CarAvatar` | 0x1400ceb10 | the Sim | — | members' destructors | — |
| `AbsNotifier::update` / `action`, `TractionControlNotifier`, `EngineBrakeNotifier`, `BrakeBiasNotifier`, `MGUHModeNotifier`, `MGUKDeliveryNotifier`, `MGUKRecoveryNotifier`, `TurboBoostNotifier` (ctors, `update`, `action`) | 0x1400daf90, 0x1400dca70, 0x1400dbde0, 0x1400db510, 0x1400dc170, 0x1400dc480, 0x1400dc770, 0x1400dd070 … | CarAvatar's update | `SystemMessage` (phase 3) | none: no message is shown | not read |
| `SystemMessage::addMessage` | 0x1401b61c0 | `cycleAbsMode`, `cycleTcMode`, `setTurboBoost`, PhysicsAvatar's DRS lambda | phase 3 | a `SYSTEM MESSAGE (not ported)` line on stdout | — |
| `CarAvatar::setDamageLevel` → `Car::setDamageLevel` | 0x1400da020 → 0x140275b20 / 0x140275b50 | RaceManager, the forcePosition lambda | the damage model | nothing (damage stays 0) | acs.md "CarAvatar's queued calls" |
| `Car::resetSuspensionDamageLevel` | 0x140275970 | the forcePosition lambda 08739c0c | the damage model | nothing | same |
| `CarAvatar::setBlackFlag` → `Car::setBlackFlag` | 0x1400d9e70 → 0x1402759f0 | the penalties | PenaltyManager | nothing (`blackFlagged` false) | same |
| `CarAvatar::resetPenalty` | 0x1400d9ae0 | RaceManager (mandatory pit) | PenaltyManager (Car +0x3a38) | nothing | same |
| `CarAvatar::getPitstopTime` → `Car::getPitstopTime` | 0x1400d3570 → 0x140271e60 | `lockControlsUntilTime(…, forceToPits)` | the pit stop | the lock lasts `time` only, with a WARNING | same |
| `FuelLapEvaluator::setIgnoreLap` | 0x14028d350 | `CarAvatar::goToSpawnPosition` | FuelLapEvaluator | skipped | same |
| `FuelLapEvaluator::getFuelLaps` | 0x14028d260 | `Car::getPhysicsState` (fuelLaps) | FuelLapEvaluator | −1 (the ctor's) | ksPhysicsAC.md "The physics state" |
| `CarAvatar::getKmPerLiter` | 0x1400d3510 | apps | FuelLapEvaluator | not provided | — |
| `CarAvatar::cycleEngineBrake` → `Engine::setCoastSettings` | 0x1400d2c90 → 0x140288010 | the keys | the engine-brake coast curve (`gasCoastOffsetCurve`) | not provided | acs.md "CarAvatar's queued calls" |
| `CarAvatar::setTurboBoost` → `Engine::setTurboBoostLevel` | 0x1400da9e0 → 0x140288090 | the keys | turbos | not provided | not read whole |
| `Engine::getTurboBoostLevel` | 0x140285dc0 | `Car::getPhysicsState` | turbos | 0 | ksPhysicsAC.md "The physics state" |
| `CarAvatar::cycleERSPower`, `cycleERSRecovery`, `cycleERSHeatCharging`, `getERSPower`, `updateERSCharge` | 0x1400d2a80, 0x1400d2bc0, 0x1400d29e0, 0x1400d33e0, 0x1400dd330 | the keys, CarAvatar's update | ERS / KERS | not provided | lambdas noted in acs.md |
| `CarAvatar::setP2PActivations`, `setP2PStartingActivations` | 0x1400da590, 0x1400da620 | RaceManager | push-to-pass | not provided | — |
| `CarAvatar::setDriverInfo` | 0x1400da0b0 | the session | `Telemetry` (Car +0x3240) | not provided | — |
| `CarAvatar::getEdlOutLevel`, `isEdlEnabled` | 0x1400d3470, 0x1400d8ba0 | apps | EDL | not provided | — |
| `CarAvatar::updateSkidMarks` | 0x1400dd780 | CarAvatar's update | SkidMarkBuffer (phase 2) | none drawn | — |
| `BackfireParams::BackfireParams`, `checkBackfire`; `CarAvatar::resetFlames` | 0x1400cccb0, 0x1400d26b0, 0x1400d9a30 | CarAvatar | Flames (phase 2) | none | — |
| `CarAvatar::setMultVolume`, `resetMultVolume` | 0x1400da3d0, 0x1400d9ab0 | the replay, the menu | CarAudioFMOD (phase 6) | none | read: tyres/engine mult 1.5 or 1.0 |
| `CarAvatar::initGhostCar`, `onStartReplay`, `onStopReplay`, `onPostLoad` | 0x1400d7510, 0x1400d9400, 0x1400d9520, 0x1400d92b0 | the Sim | ReplayManager, GhostCar (phase 5) | none | — |
| `CarAvatar::initMirrorMaterials` | 0x1400d75f0 | initCommonPostPhysics | the mirrors (phase 2) | none | — |
| `CarAvatar::getColliderManager`, `getSuspensionDebugLines`; `assignColliderMaterials`, `makeTyresDoubleFacedShadows` | 0x1400d3140, 0x1400d37d0, 0x1400d2350, 0x1400d9020 | debug views | CarColliderManager as a class, the debug lines | none | — |

## The physics state (Car::getPhysicsState 0x140270d70) — fields left at a default

| field | source | waits on | stand-in |
|---|---|---|---|
| `statusBytes` bits 1, 2 | DRS isAvailable / isActive | DRS | 0 |
| `p2pStatus`, `p2pActivations` | Engine::p2p | push-to-pass | 0 |
| `water` | `water.t` | the water temperature | 0 |
| `kersCharge`, `kersInput`, `kersCurrentKJ`, `kersIsCharging` | KERS / ERS | KERS / ERS | 0 |
| `turboBoostLevel`, `turboBov` | `Engine::getTurboBoostLevel` 0x140285dc0, `bov` | turbos | 0 |
| `lastFF_Pure`, `lastFF_Final` | `lastFF`, the provider's FF gain | the force feedback | 0 |
| drift fields | DriftMode | phase 3 | 0 / false |
| `performanceMeter*` | `PerformanceMeter::getCurrentSplit` | PerformanceMeter | 0 |
| `isGearGrinding`, `gearRpmWindow` | Drivetrain, `getRpmWindowStatus` 0x140266d70 | gear grinding | false, 1 (the ctor's) |
| `susDamage` | ISuspension +0x88 | the damage model | 0 |
| `rideHeight` below 2 m/s with a MIN_HEIGHT | `RaceEngineer::evalFrontRideHeight` 0x14027a0f0, `evalRearRideHeight` 0x14027a850 | RaceEngineer's ride height | the previous values |
| `antiSquat`, `caster` (car 0) | `RaceEngineer::getAntiSquat` 0x14027b710, `getCasterRAD` 0x14027bb20 | RaceEngineer | 0 |
| `setupState` | SetupManager's rules check | the setup rules (`checkRules`) | Legal (the ctor's) |
| `tyreThermalStates[i].lastSetIMO` | `status.lastTempIMO` | the IMO temperatures | 0 |
| `Car::updateAirPressure`'s other cars' streams | 0x140276ae0 | more than one car | ρ alone (exact with one car) |

## The physics thread and its avatar (PhysicsAvatar.obj, PhysicsDriveThread.obj)

| function | address | waits on | stand-in |
|---|---|---|---|
| `getTimeCorrectedMatrix` | 0x140121fd0 | its time source is not established; unreachable (`useMatrixSmoothing` false) | branch skipped |
| lambdas f40c66b6 → 183286ed (`evOnFlagEvent`) | 0x1401214e0, 0x1401211b0 | the flags | none |
| lambda 8769fcaf ("DRS available for overtake"), `DRSManager::wasRaceSwitchedOn` | 0x140121300, 0x140279510 | DRS, SystemMessage | none |
| lambda 5253f544 → 910a5785 (the session info as a handler) | 0x140121220, 0x1401213f0 | RaceManager's evOnNewSession | `PhysicsSession::create` applies the first session |
| `PhysicsAvatar::setAllowedTyresOut`, `render` | 0x140122350, 0x140122320 | the penalties' tyres-out, DirectInput | none |
| `PhysicsDriveThread::step` (TimerProcess) | 0x140123560 | TimerProcess (dual-core machines) | the std::thread, with a WARNING |
| DirectInput / `DICommandManager` in `run` | — | phase 4 | not polled |
| the dynamic track (`dynamicTrackStatusPT`) | onPhysicsStepCompleted 0x1401221a0 | DynamicTrackManager | {false, 1} |

## The track (TrackAvatar.obj)

| function | address | waits on | stand-in |
|---|---|---|---|
| `TrackAvatar::initPitCrew` | 0x1401ca630 | PitCrew, LollipopCrew (phase 2) | none |
| `TrackObject` (the `AC_POBJECT` nodes) | the ctor | TrackObject (phase 2) | the nodes stay inactive |
| `TrackAvatar::setDynamicGrooveVisibility` | 0x1401cca00 | DynamicTrackManager | none |
| TrackAudio, CameraFacing (the ctor) | — | phases 6, 1 | none |
| `TrackAvatar::~TrackAvatar` | 0x1401c6830 | — | members' destructors |
| the online branches (`update`'s lollipop crews, the dynamic objects' `handshakeServerTimeS`) | 0x1401cca10, 0x1401c9840 | ACClient (phase 8) | skipped |

## The Sim (sim.obj)

| function | address | waits on | stand-in |
|---|---|---|---|
| `Sim::addNetCar` | 0x140197c30 | the network (phase 8) | — |
| `Sim::~Sim`, `Sim::shutdown` | 0x1401956d0, 0x14019e9e0 | — | members' destructors; the physics joined |
| `Sim::nextCar`, `previousCar`, `setFocusedCarIndex` | 0x14019a740, 0x14019e180, 0x14019e6b0 | more than one car | car 0 |
| `Sim::stepPhysicsEvent` | 0x14019ebd0 | not read | — |
| `Sim::unloadMeshResources` | 0x14019edd0 | not read (frees the meshes' CPU copies) | kept |
| `Sim::getTrackData`, `getNationFlag`, `setSplashLoadingCar`, `writeOutputJson`, `addForm`, `activatePauseMenu`, `render`, `renderHUD` | 0x140199640, 0x140199350, 0x14019e7e0, 0x14019f950, 0x140197ae0, 0x140197840, 0x14019e4b0, 0x14019e4f0 | the apps, the pause menu, the output json | `renderHUD`'s start lights are in main.cpp's drawSplash |

## Readers met with a part not read

| function | address | the part | stand-in |
|---|---|---|---|
| `FolderEncrypter::check` | 0x14023ba90 | the second clamp of the REAL/ENCR window | the text's end |
| `Tyre::initCompounds` | 0x140280800 | its `TEST MAX, LOAD:…` and `cback:` lines (the compound, MAX WEAR AT, SOFTNESS INDEX and COOL FACTOR FINAL lines are printed) | not printed |
