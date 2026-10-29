# `acs` (objects linked directly into acs.exe)

Addresses: acs.exe 1.16.4, sha256 `0df569c8…`, ImageBase 0x140000000
(docs/research/00-install.md). Decompilation lives in `ghidra_projects/decomp/`
(not in git); these notes are what was read from it.

## The session's entry: from the splash screen to the first physics step (map, 2026-10-22)

The call order, read from the disassembly (`DisassembleByName`, calls only;
`ghidra_projects/decomp/start_calls.txt`). Each step's body is still to be
read unless a note elsewhere says so.

`SplashScreen::postRender` (0x1401a0e50) → **`Sim::Sim`** (0x140192070):

1. `GameObject`, `CommandManager`, `OptionsManager`, the command queue,
   `INIReader::clearCache`, `DebugTimer`;
2. **`srand(ksGetSystemTime())`** — the C runtime's generator seeded from
   the clock: every later `rand`/`ksRand` differs from session to session;
3. `Sim::createCamera`, `Console`, `ACErrorHandler`, `SharedFileOut`,
   **`PhysicsAvatar::PhysicsAvatar`** (0x140120930), **`SharedMemoryWriter`**,
   the GUI, `SkyBox`, `Sim::initSceneGraph`, …, `WeatherManager`,
   `MicroSectors`, **`RaceManager::RaceManager`**, then
   **`RaceManager::loadSessions`** (0x14013ecb0): reads `cfg/race.ini` and
   takes one of `initReplay` (benchmark / replay), `initOnline`,
   **`initOffline`** (0x14013a6c0);
   **`PhysicsAvatar::PhysicsAvatar`** (0x140120930), read whole: the
   GameObject `PHYSICS_AVATAR`; **`PhysicsEngine::PhysicsEngine`**
   (ksPhysicsAC.md, "PhysicsEngine's constructor"); `occupancy 0`,
   `cpuTimeMS 1`, `physicsLateLoops 0`, `windData` zero, the command queue
   (a concurrent queue of `std::function`), **`PhysicsDriveThread`** over the
   engine, `timeMult 1`, `isPaused` true then false, `temperatureInfo` and
   `temperatureInfoPT` {26, 32}, a critical section, `dynamicTrackStatus` and
   `…PT` {off, grip 1}; handlers: `engine.evOnPreStep` (lambda `ac4834ed` —
   `stepCommandQueue`, docs/research/03-car-at-rest.md),
   `driveThread.evPhysicsStepCompleted` (`0315ffb6`), `engine.evOnFlagEvent`
   (`f40c66b6`), `sim.evOnNewSession` (`5253f544`) — their bodies not read;
   `useMatrixSmoothing` true then false.
4. `PushToPassManager`, `ReplayManager`, the pause menu, the apps (forms),
   `PythonInterface`, the game modes (`DragMode`, `DriftMode`, `TimeAttack`,
   `HotlapMode`, `RaceEvent`), `PluginManager`, `RemoteTelemetryUDP`,
   `ACCameraManager`, `StartingLights`, `UDPCommandListener`, …;
5. **`PhysicsAvatar::startPhysics`** (0x1401223a0, the call at 0x140195213):
   prints `STARTING PHYSICS ENGINE` and starts the drive thread
   (`PhysicsDriveThread::run`, below, prints `RESET PHYSICS TIMER`).

**`RaceManager::initOffline`** (0x14013a6c0), in order: `initLighting`; the
race.ini reader (an encrypted race.ini is decrypted with
`SimpleFileEncrypter`); the sessions (`Session::Session` each);
**`Sim::loadTrack`**; `TrackAvatar::initRespawnPositionSet`; `ksRand` and
**`generateWind`**; the slot count (`getMaxSlotsAvailable`, a critical error
when too few); then per car: `ksRand` (skin choice — `isSkinAvailable`,
`getModelSkins`), **`Sim::addCar`** (docs/functions/ksPhysicsAC.md, "Who calls
it"), `armFirstLap`, `setBallastKG`, `setRestrictor`, `setDriverInfo`, for an
AI car `AIDriver` / `AIDriverDrag` and `setControlsProvider`, a lambda on
the physics thread (`executeOnPhysicsThread`), `setSpawnPositionIndex`;
then `initGhostcar`, `setAllowedTyresOut`, the pit and jump-start penalties,
`RaceTimingServices`, `Sim::applyCustomWeather`, **`setCurrentSession`**,
and **`DynamicTempData`** built with two `ksRand`·`Curve::addValue` pairs,
handed to **`PhysicsEngine::setDynamicTempData`**; `resetCurrentLaps`,
`resetMandatoryPit`.

**`RaceManager::loadSessions`** (0x14013ecb0), read 2026-10-22: `cfg/race.ini`
through `INIReaderDocuments` (verbose; missing → `race.ini not found`,
critical error); `[BENCHMARK] ACTIVE` → `Sim::benchmarkMode` (prints
`BENCHMARK MODE`); `[REPLAY] ACTIVE` or benchmark → `initReplay`; else
`[REMOTE] ACTIVE` or `Sim::forceOnline` → `initOnline`; else **`initOffline`**.
Then per car a `RaceStatusCarDesc` and a `RealTimeCarDesc`, and
`leaderboardHistory` sized to the session count (offline: `sessions`;
online: `ACClient::getSessionCount`).

**`initOffline`'s keys, in order** (read 2026-10-22): `[RACE] AI_LEVEL`;
`[HEADER] VERSION`, `[SPECIAL_EVENT] GUID` (an official special event's
encrypted race.ini — `ARUMBA_<guid>`); the whole race.ini printed between
`-----------PRINTING RACE INI-----------` and `END RACE INI`; per
`[SESSION_n]`: `NAME`, `TYPE`, `DURATION_MINUTES`, `LAPS`,
`ADDITITIONAL_LAP` (sic), `STARTING_POSITION`, `SPAWN_SET` (with `[RACE]
CARS`, `STARTING_POSITION`); `[RACE] TRACK`, `CONFIG_TRACK` →
`Sim::loadTrack`; **`[RACE] FIXED_SETUP`** → `fixedSetup = > 0`;
**`[TEMPERATURE] AMBIENT`, `ROAD`** (when the section exists) **written
straight into `sim->physicsAvatar->engine.ambientTemperature` /
`roadTemperature`**; `[WIND] SPEED_KMH_MIN`, `SPEED_KMH_MAX` (each clamped to
[0, 40]), `ksRand(min, max)` → `Speed::fromKMH`, `DIRECTION_DEG` (< 0 →
`ksRand(0, 360)`), stored in `windSettings` {baseDirection, baseSpeed},
`generateWind`; `[RACE] CARS` = max(1, ·), min with the track's `PIT` slots
(0 → `CANNOT HAVE 0 CARS IN RACE.INI`); `[RACE] MODEL`, `MODEL_CONFIG`; per
car `[CAR_n] MODEL` (`-` = the race's), `MODEL_CONFIG`, `SKIN` (missing →
`Skin %S not available, selecting random skin`, `ksRand`), `AI_LEVEL`,
`AI_AGGRESSION`, `Sim::addCar`, `armFirstLap`, `BALLAST` (`Setting ballast for
car %d to %f`), `RESTRICTOR`, `DRIVER_NAME`, `NATION_CODE`; an AI car gets,
queued on the physics thread, lambda `88e36c2d` (0x140133e00): `level =
(AI_LEVEL ≠ 0 ? AI_LEVEL · 0.01 · global : global) · 0.01`, `new AIDriver`,
`basePush = clamp(level, 0, 1)`, `aggression`, `AI AGGRESSION: %f`,
`setControlsProvider`; `setSpawnPositionIndex("START", …)`;
**`[RACE] PENALTIES`** < 1 → `setAllowedTyresOut(−1)`, `penaltiesEnabled =
false`, else `2`, true; `JUMP_START_PENALTY` (drive-through with too few
pit laps → teleport); `RaceTimingServices`; `[WEATHER] NAME` →
`applyCustomWeather`; `setCurrentSession(0)`; **`DynamicTempData`**:
`baseAir/baseRoad` = the engine's temperatures, `n = (int)ksRand(4, 10)`,
the curve's points (0, 0) and, for i = 1..n, `(i · 7.2e8 / n, ksRand(−20,
20))` (7.2e8 = 0x4e2ba950), then `setDynamicTempData`; `POWER CLASS INDEX`
printed per car; `resetCurrentLaps`, `resetMandatoryPit`.

**`Sim::loadTrack`** (0x14019a4c0): `new TrackAvatar(sim, track, layout)`,
then the surfaces' sounds cached (`event:/surfaces/<wav>`).
**`TrackAvatar::TrackAvatar`** (0x1401c5250), the call order: GameObject;
**`Track::Track`** (0x140277100: `ksPhysics`, empty surfaces and time
lines, `worldMatrix` zero, no AI recorder, no DRS manager, `dynamicTrack`
{external false, enabled false, sessionStartGrip 1, baseGrip 1, randomGrip
0.01, gripPerLap 0.1, sessionTransfer 0}, then `Track::initDynamicTrack`
(ksPhysicsAC.md) and `DRSManager`); **`SurfacesManager`** (ksPhysicsAC.md,
"The track's physics surfaces"); the splash messages; `init3D`;
**`initPhysics`** (0x1401ca440, the call at 0x1401c5686 — the physics
meshes, ksPhysicsAC.md); `initDynamicObjects`; **`initRespawnPositionSet`**
for `PIT`, `START`, `TIME_ATTACK`; `initTimeLines`; the ideal line
(`data/ideal_line.ai` or the AI line); `data/lighting.ini` (SUN_PITCH_ANGLE,
SUN_HEADING_ANGLE); `DynamicTrackManager`; `TrackAudio`; `data/data.ini`
`[POSITION]` (LATITUDE, LONGITUDE, GMT, NORD_OFFSET — else `WARNING: TRACK
:: NO POSITION DATA FOUND`); `data/sections.ini`; the `AC_POBJECT` track
objects; `TRACK LENGTH: %f` from the best-lap spline.

**`Sim::addCar`** (0x1401978a0): `new CarAvatar(sim, model, config, skin)`
(0x12a8 bytes), appended to `cars`, spawn indices `PIT` and `START` = its
index, `goToSpawnPosition("PIT")`, the game object added, `evNewCarLoaded`.
**`CarAvatar::CarAvatar`**: GameObject, `CarPhysicsState`, `CarPhysicsInfo`,
two command queues, `CarRaceInfo`, `checkACD`, `initCommon`, `init3D`,
`BackfireParams`, **`initPhysics`**, `PhysicsCarStateProvider`,
`TrackAvatar::getSpawnPosition`, `initCommonPostPhysics`, the console
variables. **`CarAvatar::initPhysics`**: **`Car::Car`** (ksPhysicsAC.md),
the console lines, `RaceEngineer` (front caster, max power/torque, KPI),
`initControls`, the max turbo boost; then, when `content/cars/<car>/
collider.kn5` exists, `LOADING COLLIDER MESH FILE: %S`, `KN5IO::load`, the
mesh = **root->nodes[0]->nodes[0]** (RTTI-cast to Mesh), `makeBodyMatrix(
identity)` and **`Car::initColliderMesh(mesh, matrix)`** (ksPhysicsAC.md),
the mesh compiled with `MESH_COLLIDER_MATERIAL` (a debug view).

**The new session** (read 2026-10-23). `RaceManager::setCurrentSession(0)`
(in initOffline) fires `Sim::evOnNewSession`; two handlers act on the
physics, each by queueing onto the physics thread:

* `PhysicsAvatar`'s (lambda `5253f544`, 0x140121220 — registered in
  PhysicsAvatar's ctor, so first) queues lambda `910a5785` (0x1401213f0):
  `PhysicsAvatar:: SESSION INFO RECEIVED`; `SessionInfo {index, startTimeMS =
  session.startTime, type, timeSecs = durationMinutes · 60 (0x42700000),
  laps}` → **`PhysicsEngine::setSessionInfo`** (0x140264560: the copy, then
  `core->resetCollisions()` — IPhysicsCore +0x0, 0x1402cd570:
  `dJointGroupEmpty(contactGroupDynamic)`, `dJointGroupEmpty(contactGroup)`);
  the `evOnNewSessionPhysics` handlers (`Car::onNewSession` 0x140274c30:
  `isRetired = false`, a black flag cleared with an `evOnFlagEvent`,
  `PerformanceMeter::reset` — none touches the step's state); then
  **`core->setNoCollisionSteps(250)`** (IPhysicsCore +0x98, 0xfa):
  `PhysicsCore::step` skips the collision pass for the next 250 steps.
* `CarAvatar::onNewSession` (0x1400d91c0): `goToSpawnPosition(the current
  session's spawnSet)` — `START` for a race — and, with a physics car,
  lambda `0d49ab5f` (the transponder reset).

`PhysicsEngine::hasSessionStarted(t)` (0x140263c70) = `t + startTimeMS <
physicsTime`; `setCurrentSessionStartTime` (0x140264590) writes
`startTimeMS`.

**`PhysicsAvatar::startPhysics`** (0x1401223a0): `STARTING PHYSICS ENGINE`;
`PhysicsDriveThread::start` unless already started. The first step's
`evOnPreStep` drains the queue in its order: the PIT spawn of `addCar`, the
session lambda, the session's spawn, the transponder reset. Ported:
`PhysicsEngine::onNewSession`, `PhysicsCore::resetCollisions`; `rest_probe`
runs that order (the session from `--race-ini`'s `[SESSION_0]`).

Ported: `physics/session_setup` (`applyRaceIni`: FIXED_SETUP, TEMPERATURE,
the WIND settings without their random draw, PENALTIES).

The open question of 02-measuring-the-original.md (two session starts of the
original differ, a respawn does not) had a candidate here: the clock-seeded
`rand`. Read (2026-10-22):

* **`RaceManager::generateWind`** (0x140137ba0) queues a lambda on the
  physics thread (0x140133ac0): only when `windSettings.baseSpeed`
  (RaceManager +0xb8, from race.ini `[WIND]`) > 0 — `rand()` for the speed
  (`Speed::fromKMH`), `rand() · 2⁻¹⁵ (0x38000100) · 40 − 20` degrees added to
  `baseDirection`, `printf("Generating wind, base …")`, then
  **`PhysicsEngine::setWind(speed, deg)`** (0x1402645a0): `createFromAxisAngle
  ((0,1,0), −deg · 0.017453292)`, `wind.vector` = its row 3 · speed,
  `wind.directionDeg`, `wind.speed`; prints `Setting wind %f kmh direction: %f
  deg`. Without `[WIND]` there is no wind, and no rand drawn.
* **`DynamicTempData`** (ctor 0x140132cd0): `temperatureCurve`,
  `temperatureStartTime` 0, `baseRoad` 26, `baseAir` 26.
  **`PhysicsEngine::setDynamicTempData`** (0x140141210): when `baseAir` is 0,
  `baseAir = max(baseAir, 1)`, `baseRoad = max(baseRoad, 1)`; then copies it
  into `PhysicsEngine::dynamicTemp`. The curve's two random points
  (initOffline) and who reads `dynamicTemp` during the session: not read.
* `rand` callers on the physics side (`RefsTo ksRand / rand`):
  `Suspension::Suspension` (0x1402c08d6: `damageData` +0x4 = ±1 —
  `rand · 3.0518509e-5 · 100 < 50` → −1, else +1; the damage's side),
  `SuspensionStrut::SuspensionStrut`, `SuspensionML::SuspensionML`,
  `Track::initDynamicTrack`, `Car::getPitstopTime`, the AI.

## `SteamInit` (0x1401a7950) — DLC keys

After `SteamAPI_Init` (failure: `ERROR: Steam init failed`) it prints the Steam
name, IDs, sets up the crash guard, then for each DLC asks
`SteamApps()->BIsDlcInstalled(appId)` (ISteamApps vtable slot +0x38) and, when
true, registers the DLC's key twice: `KN5IO::addDLCKey(key)` (kn5 gate,
KunosSim.md) and `FolderEncrypter::keys.push_back(key)` (data.acd header gate,
ksCommon.md). The pairs, as immediates in the code:

| DLC app id | key | | DLC app id | key |
|---|---|---|---|---|
| 347990 (0x54f56) | 673425 (0xa4691) | | 509350 (0x7c5a6) | 313233 (0x4c791) |
| 404430 (0x62bce) | 912125 (0xdeafd) | | 526060 | 919969 |
| 423630 (0x676ce) | 781233 (0xbebb1) | | 540710 | 835647 |
| 467980 (0x7240c) | 243591 (0x3b787) | | 540711 | 591346 |
| 493190 (0x78686) | 743221 (0xb5735) | | 619680 | 517311 |
| | | | 675590 | 912346 |

(Extracted with `grep` over `ghidra_projects/decomp/steaminit.c`: the
`(plVar3,0x…)` argument and the following `addDLCKey(0x…)`.) These are exactly
the eleven non-zero keys found in kn5 headers. Our engine has no Steamworks: it
takes "installed" from the Steam client's own record — a `dlcappid` under
`InstalledDepots` in `steamapps/appmanifest_244210.acf` (all eleven are there in
this install).

## `SharedMemoryWriter` — the acpmf pages

Layouts: docs/reference/shared-memory.md (acs.pdb). Decompilation:
`ghidra_projects/decomp/shm.c`. Methods: ctor 0x140185430,
`initSharedMemory` 0x140185f70, `update(float)` 0x140186230 (a GameObject:
once per graphics frame), `updatePhysics(const double&)` 0x140186ef0,
`writeStatic` 0x1401877c0.

### Setup (ctor, `initSharedMemory`)

Three mappings, in this order: `Local\acpmf_static` (index 0),
`Local\acpmf_graphics` (1), `Local\acpmf_physics` (2) —
`CreateFileMappingW(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, 0x250,
name)` and `MapViewOfFile(h, FILE_MAP_ALL_ACCESS, 0, 0, 0x250)` for **all
three, 0x250 bytes each** (the size of the physics page). Failure: a message
box `CreateFileMapping failed` / `MapViewOfFile failed`, and the log line
`ERROR: SharedMemoryWriter :: ERROR initializing shared memory`. Then the ctor
subscribes `updatePhysics` to `Event<OnPhysicsStepCompleted>` and a handler to
`Event<OnNewCarLoadedEvent>`, and reads `cfg/race.ini` `[SESSION_0]
SPAWN_SET` (== `HOTLAP_START` → `hotlapMode`).

### `updatePhysics` (0x140186ef0) — once per physics step

Called through a lambda on `OnPhysicsStepCompleted` (0x140185f20), i.e. on the
physics thread, once per 3 ms step. Nothing happens without a car. **The first
300 calls only count** (`sharedMemories[2].nullCounts < 300`). After that,
every call:

1. builds the page in a local `SPageFilePhysics` (`memset` 0x250);
2. `packetId = sharedMemories[2].packetId++` (the value before the increment —
   +1 per step);
3. fills the fields (table below);
4. copies the 0x250 bytes into the mapping with plain 8-byte moves,
   front to back. **Not atomic**: a reader can see a page half of one step and
   half of the next. `packetId` is the first 8 bytes written.

| field (offset) | source |
|---|---|
| `packetId` 0x0 | the counter above |
| `gas` 0x4, `brake` 0x8 | `car->controls.gas`, `.brake` |
| `fuel` 0xc | `(float)car->fuel` (a double) |
| `gear` 0x10 | `drivetrain.currentGear` (raw) |
| `rpms` 0x14 | `(int)Drivetrain::getEngineRPM()` (truncated) |
| `steerAngle` 0x18 | `car->controls.steer` |
| `speedKmh` 0x1c | `Car::getSpeed() * 3.6f` (`__real@40666666`) |
| `velocity` 0x20 | `Car::getVelocity()` |
| `accG` 0x2c | `car->accG` |
| per wheel i (4×): `wheelSlip` 0x38, `wheelLoad` 0x48, `wheelsPressure` 0x58, `wheelAngularSpeed` 0x68, `tyreDirtyLevel` 0x88, `camberRAD` 0xa8 | `tyres[i].status` fields at −0x44, −0x6c, −0x10, −0x5c, −0x30, −0x68 from `status.lastTempIMO` (0x70 in `TyreStatus`): `ndSlip` 0x2c, `load` 0x4, `pressureDynamic` 0x60, `angularVelocity` 0x14, `dirtyLevel` 0x40, `camberRAD` 0x8 |
| `tyreWear` 0x78 | `tyres[i].modelData.wearCurve.getValue((float)status.<double at −8>) * 100.0f` |
| `tyreCoreTemperature` 0x98 | `tyres[i].thermalModel.coreTemp` |
| `suspensionTravel` 0xb8 | `suspensions[i]->getStatus().travel` (vtable +0x48, `SuspensionStatus` +0) minus `physicsInfo.bumpStopsDn[i]` (writer +0x140+4i = `physicsInfo` (+0xc8) +0x78); `physicsInfo` is a copy of `CarAvatar::physicsInfo` taken on `OnNewCarLoadedEvent` (lambda 0x140185d70). That `bumpStopsDn` is the suspension's own (negated `BUMPSTOP_DN`): measured, the static page's `suspensionMaxTravel = bumpStopsUp − bumpStopsDn` is 0.08 / 0.12 for lotus_elise_sc's 0.02/0.06, 0.05/0.07 |
| `carDamage` 0xe0 [0..3] | the car's float array at +0x3de0; [4] = `damageZoneLevel[4]` |
| `brakeTemp` 0x15c | `brakeSystem.discs[i].t` |
| `tyreTempI/M/O` 0x170/0x180/0x190 | `TyreThermalModel::getIMO` |
| `tyreContactPoint` 0x1a4, `tyreContactNormal` 0x1d4, `tyreContactHeading` 0x204 | `tyres[i].contactPoint`, `.contactNormal`, `.roadHeading` |
| `heading` 0xd0, `pitch` 0xd4, `roll` 0xd8 | from `body->getWorldMatrix()`: `pitch = asinf(clamp(M32, -1, 1))`; if `M12 == 0 && M22 == 0`: `heading = 0`, `roll = atan2f(M21, M11)`; else `heading = atan2f(-M31, M33)`, `roll = atan2f(-M12, M22)` |
| `drs` 0xc8 | `1.0f` if DRS present and active, else 0 |
| `tc` 0xcc | `tractionControl.slipRatioLimit` if TC active, else 0 |
| `abs` 0xfc | `abs.slipRatioLimit` if present and active, else 0 |
| `cgHeight` 0xdc | `Car::getCGHeight()` |
| `numberOfTyresOut` 0xf4 | `lapInvalidator->currentTyresOut` |
| `pitLimiterOn` 0xf8 | `speedLimiter.isLimiting` |
| `kersCharge` 0x100, `kersInput` 0x104, `kersCurrentKJ` 0x150 | ERS present: `ers.charge` (as float), `ers.input`, `ers.currentJ * 0.001f`; else KERS present: `kers.charge`, `kers.input`, `kers.currentJ * 0.001f`; else 0 |
| `autoShifterOn` 0x108 | `autoShift.isActive` |
| `rideHeight` 0x10c | `avatar->physicsState.rideHeight[0..1]` — **a per-frame value**: `PhysicsAvatar::onPhysicsStepCompleted` (0x1401221a0) fills `currentStates` with `Car::getPhysicsState` every step, but `CarAvatar::physicsState` takes it in `setNewPhysicsState` from `CarAvatar::update`, once per graphics frame. `getPhysicsState`: speed ≥ 2.0f or `setupManager.minimumHeight_m` ≤ 0 → `computeRideHeight(i, groundPlane)` (0x14026fc90) for i = 0, 1; else `RaceEngineer::evalFrontRideHeight` / `evalRearRideHeight`. Not ported |
| `turboBoost` 0x114 | `drivetrain.acEngine.status.turboBoost` |
| `ballast` 0x118, `airDensity` 0x11c | `car->ballastKG`, `aeroMap.airDensity` |
| `airTemp` 0x120, `roadTemp` 0x124 | `ksPhysics->ambientTemperature`, `->roadTemperature` |
| `localAngularVel` 0x128 | `Car::getLocalAngularVelocity()` |
| `finalFF` 0x134 | `Car::getFinalFF()` |
| `performanceMeter` 0x138 | `(float)performanceMeter.getCurrentSplit().t` |
| **`engineBrake` 0x13c** | **`avatar->currentERSPowerIndex`** (the field's name and its source disagree — that is the code) |
| `ersRecoveryLevel` 0x140, `ersPowerLevel` 0x144, `ersHeatCharging` 0x148, `ersIsCharging` 0x14c | only with ERS: `avatar->currentERSNormalizedRecharge`, `getERSPower().first`, `currentERSRecovery != 0`, `physicsState.kersIsCharging`; else 0 |
| `drsAvailable` 0x154, `drsEnabled` 0x158 | DRS present: `drs.isAvailable`, `drs.isActive`; else 0 |
| `clutch` 0x16c | `car->controls.clutch` |
| `isAIControlled` 0x1a0 | the controls provider is an `AIDriver` (`dynamic_cast`) |
| `brakeBias` 0x234 | `BrakeSystem::getFrontBias()` |
| `localVelocity` 0x238 | `Car::getLocalVelocity()` |
| `P2PActivations` 0x244, `P2PStatus` 0x248 | only when `p2p.enabled`: `avatar->physicsState.p2pActivations`, `.p2pStatus`; else 0 |
| `currentMaxRpm` 0x24c | `avatar->physicsState.limiterRPM` — per frame like `rideHeight`; `getPhysicsState` takes ACEngine vfunc +0x8, `getLimiterRPM` |

What this means for measuring: the physics page is a **per-step** record (one
`packetId` per 3 ms step), so a reader that polls fast enough sees every step;
a reader must re-check `packetId` after copying to reject torn pages — and
two identical copies in a row are not enough: under Wine the physics thread
can be pre-empted inside the copy, leaving a half-written page for a while
(hundreds of torn packets in `captures/orig_respawn8x`). `ac_shm_log` keeps,
for packet N, the latest copy after which `packetId` still reads N, and
writes it when N+1 appears (03-car-at-rest.md, twentieth pass); the
first 0.9 s of a session are not published.

### `update(float)` (0x140186230) — graphics, once per frame

Calls `writeStatic` first. Then the first 30 frames (`nullCounts < 0x1e`) only
record the car's position; after that the graphics page is built in a local
(`memset` 0x130) and copied in. **`packetId` is incremented twice per frame**
(once at the start, once when it is stored), so the graphics page's
`packetId` goes up by 2 per frame. Fields: not taken down yet.

### `writeStatic` (0x1401877c0) — once

When there is an avatar and a car and `staticWrote` is false: builds the
static page (`memset` 0x2ac), `smVersion = L"1.7"`, …, sets `staticWrote` and
copies **0x2ac bytes into the 0x250-byte mapping** — it does not fault only
because the view is backed by a whole 4 KiB page. A reader has to map the
section with size 0 (all of it) and may then read 0x2ac bytes.

## `PhysicsDriveThread` — the physics loop

Layout (`tools/pdb_type.py "Game Files/acs.pdb" PhysicsDriveThread`, size 0xb8):

| offset | type | name |
|---|---|---|
| 0x0 | `bool` | `hasStarted` |
| 0x4 | `std::atomic<unsigned int>` | `physicsLateLoops` |
| 0x8 | `std::atomic<int>` | `occupancy` |
| 0xc | `std::atomic<float>` | `cpuTimeAtomic` |
| 0x10 | `Event<double>` | `evPhysicsStepCompleted` |
| 0x28 | `double` | `timeScale` |
| 0x30 | `bool` | `useDirectInput` |
| 0x34 | `float` | `cpuTimeLocal` |
| 0x38 | `bool` | `shuttingDown` |
| 0x40 | `double` | `currentTime` |
| 0x48 | `double` | `startTime` |
| 0x50 | `PhysicsEngine &` | `engine` |
| 0x58 | `bool` | `isPaused` |
| 0x60 | `TimerProcess *` | `tProcess` |
| 0x68 | `std::thread` | `thread` |
| 0x78 | `bool` | `useTimerProcess` |
| 0x79 | `bool` | `setAffinityMask` |
| 0x7a | `bool` | `isPhysicsInitialized` |
| 0x80 | `double` | `lastStepTimestamp` |
| 0x88 | `DirectInput *` | `directInput` |
| 0x90 | `DICommandManager` | `diCommandManager` |

Methods: ctor 0x140122a60, dtor 0x140122fb0, `pause` 0x140123140,
`run` 0x140123150, `start` 0x140123480, `step` 0x140123560, `stop` 0x140123820.

### `PhysicsDriveThread::run` (0x140123150)

The thread body. Until `shuttingDown`:

1. **Once**, when `!isPhysicsInitialized`: `srand((uint)ksGetSystemTime())`; if
   `setAffinityMask`, `ksSetCurrentThreadAffinityMask(4)`; call vtable slot +8 of
   `engine.getCore()` (an `IPhysicsCore` method — which one: not established);
   set `isPhysicsInitialized`.
2. If `directInput` is null and `useDirectInput`, take `DirectInput::singleton()`.
3. **Not paused**:
   * if `PhysicsEngine::isTestMode` (static bool), `timeScale = 20.0`;
   * `now = ksGetTime() * timeScale` — **milliseconds** (double; see `ksGetTime`
     in ksCommon.md);
   * if `now - currentTime > 1000.0` (double immediate 0x408f400000000000): print
     `RESET PHYSICS TIMER`, `currentTime = now` — after more than a second behind,
     the backlog is dropped, not run;
   * while `currentTime < now` (written as `currentTime <= now && now != currentTime`):
     * poll DirectInput and step `diCommandManager` (when it is in use) — **input
       is read once per physics step**, before the step;
     * `t0 = ksGetQPTTime()`;
     * `currentTime += 3.0` (double 0x4008000000000000) — **the step is 3 ms**;
     * `engine.step(0.003f, currentTime, now)` — `dt` is the float 0.003f
       (0x3b449ba6 = 0.003000000026077032), the second argument is the step's own
       time, the third the wall time it is catching up to;
     * `cpuTimeLocal = (float)(ksGetQPTTime() - t0)`;
     * `occupancy = min(int(cpuTimeLocal * 0.33333334f * 100.0f), 300)` — the step's
       CPU time as a percentage of the 3 ms budget, clamped at 300 (the float
       constants 0x3eaaaaab and 0x42c80000; the clamp is `299 < x → 300`);
     * call every handler of `evPhysicsStepCompleted` with `engine.physicsTime`;
   * after the loop: if at least one step ran, `lastStepTimestamp = now` (Ghidra
     also shows a call into a folded allocator stub here — what it is: not
     established); if more than one ran, print `WAS LATE, HAD TO LOOP %d times`, and
     when `now > 30000.0` ms (0x40dd4c0000000000) also increment `physicsLateLoops`
     — late loops in the first 30 s are printed but not counted.
4. **Paused**: poll input as above, `occupancy = 0`, `cpuTimeLocal = 0`,
   `engine.stepPaused()`, `ksSleep(10)`.
5. `cpuTimeAtomic = cpuTimeLocal`; `ksSleep(0)`; repeat.

What follows from it:

* The physics rate is **333.33 Hz** — one step per 3 ms of `ksGetTime()` —
  established here, at the source (the CLAUDE.md "hearsay" row).
* The step count is driven by the wall clock, in milliseconds, as a double. The
  float `dt` handed to the step is a constant; it does not vary with timing.
* `timeScale` multiplies the clock (20× in test mode).
* The step's order within a step — what `PhysicsEngine::step` (0x140264760) does —
  is the next function to read.

Matches the running original: `log.txt` prints `WAS LATE, HAD TO LOOP n times`
(41 times in captures/acs-run2-log.txt, under CrossOver).

## `UDPCommandListener` — remote control, not telemetry

Built unconditionally by `Sim::Sim` (the call at 0x1401946f4, between
`StartingTrackSemaphore` and the next object). This is **not** the UDP remote
telemetry: it is a remote control for the session and the cameras.

**Constructor** (0x1401d0f30): a `GameObject` named `UDPCOMMAND_LISTENER`;
`socket(AF_INET, SOCK_DGRAM, 0)` (ws2_32 ordinal 23), bound to
`INADDR_ANY` (`htonl(0)`, ordinal 8) port **9666** (`htons(0x25c2)`, ordinal 9);
a failed bind prints `ERROR: BINDING LISTENER SOCKET UdpCommandListener`.

**`update(float)`** (0x1401d1570), once per frame: `select` on the socket
with the frame's argument in the timeout (ordinal 10), at most one datagram per
call (`recv`, up to 0xfbc bytes, ordinal 17). Byte 0 is the command, byte 1
an argument where one is used:

| byte 0 | what it does |
|---|---|
| 0x42 | the `Sim`'s virtual slot +0x8 — **which method is not established** |
| 0x43 | fade, then camera mode `eCockpit` (lambda `b43090e5`, 0x1401d13e0) |
| 0x44 | `RaceManager::restartCurrentSession` |
| 0x45 | `Sim::startGame` |
| 0x46 | fade, then focus the previous car (`0ef6d36d`, 0x1401d1250) |
| 0x47 | fade, then focus car 0 (`580681a2`, 0x1401d1310) |
| 0x48 | fade, then focus the next car (`4d92bba0`, 0x1401d12b0) |
| 0x49 | in car-camera mode `CameraCarManager::nextCamera`; otherwise fade, then mode `eCar` (`bdd0c6e4`, 0x1401d1400) |
| 0x4a | fade, then mode `eTrack` (`0304b909`, 0x1401d11f0) |
| 0x4b | car 0 → `goToSpawnPosition("PIT")` (a condition guards it — not read) |
| 0x4c | the same, then `Sim::activateEscMenu` and `ESCMenu::setRaceControlScreen` |
| 0x4d | fade, then focus car `byte 1` (`c9308712`, 0x1401d1420) |
| 0x4e | fade, then focus the car whose session id is `byte 1` (`ACClient::getNetCarFromSessionID`; `6fe0215b`, 0x1401d1360) |
| 0x4f | car `byte 1` → `goToSpawnPosition("PIT")` |
| 0x50 | car 0 → `CarAvatar::setGentleStop(true)` |
| 0x51 | `RaceManager::skipCurrentSession` |
| other | nothing |

For the measurements this is an instrument the original carries itself: from
inside the bottle a datagram `0x44` restarts the session, `0x4b` puts the car
back on its pit spot through the very path a session start uses — many
placements of the original without relaunching it (02-measuring-the-original.md).

The UDP remote telemetry is `RemoteTelemetryUDP` (log.txt: `RemoteTelemetryUDP
:: creating socket on port 9996`; acs.pdb: ctor 0x1401468e0, `listen`
0x140146cc0, `onLapUpdateEvent` 0x1401473a0, `update` 0x140147660,
`updateListeners` 0x140147680, `updateRTCarInfo` 0x1401477c0) — not read yet.
