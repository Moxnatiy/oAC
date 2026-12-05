# `ksPhysicsAC` — the car's physics

Addresses: acs.exe 1.16.4 (docs/research/00-install.md). Every class's layout
is in docs/reference/acs-classes.md. Decompilation:
`ghidra_projects/decomp/physics_step.c` (`pe_step.c` is `PhysicsEngine::step`).

## `PhysicsEngine::step(float dt, double physicsTime, double gameTime)` (0x140264760)

Called by `PhysicsDriveThread::run` (acs.md) once per 3 ms step with
`dt = 0.003f`, the step's own time and the wall time being caught up to.

1. `gameTime = gameTime arg; physicsTime = physicsTime arg; stepCounter += 1`.
2. Every `evOnPreStep` handler (`Event<double>`) is called — who subscribes:
   not established yet.
3. `Track::step(dt)`.
4. `stepWind(dt)` (0x140265380).
5. `t0 = ksGetQPTTime()`; **`Car::stepPreCacheValues(dt)` for every car**, in
   `cars` order, on this thread.
6. **`Car::step(dt)` for every car**:
   * no thread pool (`pool == nullptr`): in `cars` order, on this thread;
   * with the pool: `k = n / threads + 1` (threads = the pool's thread vector
     size); cars `k .. n-1` become pool tasks (`ThreadPool::addTask`), cars
     `0 .. k-1` run here, then it spins until every task's done flag is set.
     The pool is created with 4 threads in the measured run (`INITIALISING
     PHYSICS THREAD POOL WITH 4 THREADS`, log.txt). Whether cars read each
     other's state during `Car::step` (and so whether this order matters) is
     not established. **With one car** (2026-10-28): `k = 1 / 4 + 1 = 1`, so
     car 0 runs on this thread and no task reaches the pool — the pool does
     nothing in a one-car session. ODE itself is not stepped threaded:
     `PhysicsCore::initMultithreading` (IPhysicsCore +0x8, 0x1402ccc60) only
     calls `dAllocateODEDataForThread(~0)` and is referenced from the vtable
     only; `dWorldSetStepThreadingImplementation` and
     `dThreadingAllocateMultiThreadedImplementation` are not in the binary
     (`RefsTo`: not found). So threading cannot make two one-car starts
     differ.
7. `physicsCPUTimes.carStep = ksGetQPTTime() - t0`.
8. **`core->step(dt)`** (IPhysicsCore vtable +0x10 = `PhysicsCore::step`: the
   collision half for this parity, then `dWorldStep` — ksPhysicsCoreODE.md).
   The rigid bodies integrate **after** every car has applied its forces.
9. `physicsCPUTimes.coreCPUTimes = core->getCoreCPUTimes()` (+0x90).
10. Every `evOnStepCompleted` handler with `&physicsTime`.
11. `physicsCPUTimes.currentCPU = 0`; then test-mode bookkeeping (`isTestMode`:
    AI / CarRange / BestLap result writing) — not taken down.

So within one step: inputs were polled before it (acs.md), track and wind
first, then every car's cached values, then every car's own step (forces into
ODE), then collision + integration, then the listeners.

## `Car` — the step

Decompilation: `ghidra_projects/decomp/car_core.c`; the order of calls from
`car_step.asm` (DisassembleByName names every call target).

### `Car::step(float dt)` (0x140275da0), in order

1. **Suspension joint stiffness by speed** (only when `physicsGUID == 0`, i.e.
   a locally simulated car): `v = body->getVelocity()` (+0x78);
   `speed² = vx² + vy² + vz²`.
   * `speed² >= 1.0f` (threshold at 0x1414196f0): every suspension's
     `setERPCFM(0.3f, suspension->baseCFM)` (ISuspension +0xb8; `baseCFM` at
     ISuspension+0x30); ERP for the fuel tank 0.3;
   * otherwise: every suspension's `setERPCFM(0.9f, 1e-7f)`; ERP 0.9.
   * then `fuelTankJoint->setERPCFM(erp, -1.0f)` (IJoint +0x8).
   (Constants: 0.9 at 0x1404ae7e8, 0.3 at 0x1404ada54, 1e-7 at 0x1404f7860,
   -1.0 at 0x1404abb9c. The decompiler shows the two branches swapped; the
   disassembly's `COMISS; JNC` decides.)
2. `pollControls`; the lights button (controls provider +0x10, button 4)
   toggles `lightsOn` on its press.
3. Black flag handling: `isInPits`, `forceRotation`/`forcePosition`.
4. `updateAirPressure`.
5. Fuel: consumption from `Drivetrain::getEngineRPM`, `gasUsage`,
   `fuelConsumptionK` (formula not taken down yet), clamped at 0.
6. **`updateBodyMass`** (below).
7. Penalties (`CutGas`, `RecoverTime`; `PerformanceMeter::getCurrentSplit`).
7a. `finalSteerAngleSignal = steerLock · controls.steer / steerRatio` (0 when
   not finite).
8. `Autoclutch::step(dt)`; then **sleeping**, from the decompilation:

   ```
   allLoaded = every tyre's status.load > 0
   if getSpeed() >= 0.5f (0x3f000000) or |body angular velocity|² >= 1.0f:
       sleepingFrames = 0
   else:
       if (controls.gas > 0.01f and controls.clutch > 0.01f and gear != 1) or !allLoaded:
           sleepingFrames = 0
       else sleepingFrames += 1
       if framesToSleep < sleepingFrames:
           body.stop(0.99f); fuelTankBody.stop(0.99f)      (vtable +0x70; 0x3f7d70a4, unused)
   ```

   `stop` zeros the linear and angular velocity, the force and the torque
   (ksPhysicsCoreODE.md). `framesToSleep` is 50 (`Car::Car`, `forcePosition`);
   `sleepingFrames` counts physics steps. So a car at rest has its body's
   velocity and accumulated forces cleared every step **before**
   `stepComponents` — the suspensions and tyres push it from rest each step,
   and nothing slow (a creep down a slope, a slow bounce) can build up. The
   hubs are not stopped.
8a. `accG = worldToLocalNormal(((v − lastVelocity) · (1.0f / dt)) ·
   0.101978384f)` (0x1402763a7..0x14027644a; the float at 0x1404c7164, bits
   0x3dd0da0b = 1/9.806 — the literal `0.10197838f` rounds to 0x3dd0da0a and
   misses by 1 ulp), `lastVelocity = v`. Ported; bit-exact on all eight
   respawns of `orig_respawn8x_v2` (2026-10-28).
9. `stepThermalObjects`, **`stepComponents(dt)`**, `updateColliderStatus`,
   `stepJumpStart`.

### `Car::stepComponents(float dt)` (0x1402764d0), in order

`BrakeSystem::step`, `EDL::step`, every suspension's `step` (ISuspension
+0xb0), every `Tyre::step`, every `HeaveSpring::step` whose `k != 0`,
`DRS::step`, `AeroMap::step`, `Kers::step` (if present), `ERS::step` (if
present), `SteeringSystem::step`, `AutoBlip::step`, `AutoShifter::step`,
`GearChanger::step`, `Drivetrain::step`, every `AntirollBar::step`,
`ABS::step`, `TractionControl::step`, `SpeedLimiter::step`,
`CarColliderManager::step`, `SetupManager::step`; only when `physicsGUID == 0`:
`Telemetry::step`, `DriftModeComponent::step`, `PerformanceMeter::step`,
`LapInvalidator::step`, `PenaltyManager::step`; then `SplineLocator::step`,
`StabilityControl::step`, `TimeTransponder::step`, `FuelLapEvaluator::step`.

### `Car::stepPreCacheValues` (0x1402768c0)

Caches the speed (`body->getVelocity`, `Speed`) and `powerClassIndex =
Engine::getMaxPowerW / (sum of the body's and the four suspensions' masses)`.

## `Car` — the body's mass

### `Car::initCarData` (0x140272b30), the mass part

Reads `car.ini` (through `INIReader`, so from data.acd): `[INFO] SCREEN_NAME`,
`[BASIC] TOTALMASS` → `mass`. Then:

* car.ini has a section **`[EXPLICIT_INERTIA]`**: `explicitInertia =
  getFloat3([EXPLICIT_INERTIA] INERTIA)`, `body->setMassExplicitInertia(mass,
  x, y, z)` — the column-written inertia (ksPhysicsCoreODE.md); no car of the
  install has this section (checked with acd_list over all 178);
* otherwise `bodyInertia = getFloat3([BASIC] INERTIA)` and
  **`body->setMassBox(mass, x, y, z)`** — `INERTIA` is the size of a box.

Then `[FUEL_EXT] KG_PER_LITER` → `fuelKG` (if present; `Using fuelKG: %f`),
and `LOCAL INERTIA: %f %f %f` with `body->getLocalInertia()` — **a measurement
of the original in its log**: lotus_elise_sc prints `974.122742 1087.072754
315.423370` (captures/acs-run2-log.txt line 679), i.e.
`dMassSetBoxTotal(1004, 1.6, 1.1, 3.23)`. Further keys read here (not taken
down yet): `[CONTROLS] FFMULT, STEER_LOCK, STEER_RATIO, LINEAR_STEER_ROD_RATIO,
STEER_ASSIST`, `[FUEL] CONSUMPTION, FUEL, MAX_FUEL`, `[RIDE]
PICKUP_FRONT_HEIGHT, PICKUP_REAR_HEIGHT`, `[FUELTANK] POSITION`.

### `Car::updateBodyMass` (0x140276c70)

Only when `ksPhysics->physicsTime - lastBodyMassUpdateTime > 1000.0` (ms):

* `bodyInertia == (0, 0, 0)` → `setMassExplicitInertia(mass, explicitInertia)`
  and prints `explicit`;
* else `setMassBox(calcBodyMass(), bodyInertia)`;
* the fuel tank body: `setMassBox(fuelMass > 0.1 ? fuelMass : 0.1, 0.5, 0.5,
  0.5)` — from the disassembly (0x140276d79..0x140276dd2): the fuel mass as
  `(float)((double)fuelKG * fuel)`, compared with 0.1f (0x1414196e0, `CMOVBE`
  picks the 0.1 stored at `[RSP+0x48]`); **all three box sides are 0.5**
  (0x1414196ec). The decompiler's "0.1" for the first side was the clamp's
  local; ported wrongly as 0.1 until 2026-10-21 (03-car-at-rest.md, eleventh
  pass);
* `lastBodyMassUpdateTime = physicsTime`.

`calcBodyMass` (0x14026fb70) = `(mass - Σ suspension[i]->getMass() for the
four suspensions) + ballastKG`. So the body starts with `TOTALMASS` (from
initCarData) and **after the first second of physics time drops to the sprung
mass plus ballast**. — Corrected (2026-10-21): `Car::Car` sets
`lastBodyMassUpdateTime = −1e8` (the immediate 0xc197d78400000000 at
0x14026c857) and calls `updateBodyMass` itself, after `LapInvalidator::init`;
`PhysicsEngine::PhysicsEngine` (0x140262430) sets `physicsTime = ksGetTime()`.
So the update runs at construction: **the body has the sprung mass from the
start**, never `TOTALMASS` during a step.

## `PhysicsEngine`'s constructor (0x140262430) — read whole 2026-10-22

Built inside `PhysicsAvatar::PhysicsAvatar` (acs.md), first thing after the
GameObject. In order: the car list, the event queue and events
(`evOnFlagEvent`, `evOnStepCompleted`, `evOnPreStep`,
`evOnNewSessionPhysics`); **`allowTyreBlankets = true`**,
`fuelConsumptionRate = 1`, `tyreConsumptionRate = 1`, `penaltyMode =
Nothing`, `penaltyRules {eTeleportToPitMode, basePitPenaltyLaps 3}`, the
slipstreams; `ambientTemperature = 26`, `roadTemperature = 32`,
`mechanicalDamageRate = 1`; the CPU times 0; `flatSpotFFGain = 0.05`,
`mzLowSpeedReduction {3 km/h, 0.5}`, `isEngineStallEnabled = false`,
`gyroWheelGain = 0.05`, `spinTorqueGain = 0.01`, `damperMinValue = 0`,
`damperGain = 1`; `wind` zero; `sessionInfo` {laps 0, index 0, Undefined,
startTimeMS 0, timeSecs 0}; `stepCounter = 0`; the providers and the legal
tyre list empty; `pool = null`; `dynamicTemp` (curve, start 0, road 26, air
26); `isEngineStallEnabled = true`, `lockGearboxAtStartTimeMS = 0`,
`allowedTyresOut = −1`.

Then **`system/cfg/assetto_corsa.ini`**: `gyroWheelGain = spinTorqueGain =
0`; with `[FF_EXPERIMENTAL]`: `ENABLE_GYRO` ≠ 0 → `gyroWheelGain = 0.004`,
`DAMPER_MIN_LEVEL` → `damperMinValue`, `DAMPER_GAIN` → `damperGain`; with
`[PHYSICS_THREADING]`: `THREADS` (else −1 = "automatic").

Then **`ambientTemperature = 26`, `roadTemperature = 30`** (again),
`validated = false`, `printf("******** Kunos Simulazioni Physics Engine
********")`, `core = ksPhysicsCoreODEFactory::create()`, `track = null`,
**`physicsTime = ksGetTime()`**, `core->` vtable +0x48 `(this)` (not read),
`initLowSpeedFF` (0x140263c90, not read). The thread pool:
`ksGetNumberOfProcessors()` printed (`LOGICAL CPU DETECTED: %d`); < 4 →
`Multithreading disabled because <4 cores detected`; else unless THREADS is
0: THREADS = −1 → CPUs / 2; `[THREADING] SET_THREAD_AFFINITY_MASK` (default
1; on with > 4 CPUs); `INITIALISING PHYSICS THREAD POOL WITH %d THREADS`,
`pool = new ThreadPool`. **The measured bottle: 8 CPUs, 4 threads**
(captures/orig_race1.log.txt). What the pool runs in a step — whether it can
change results — is not read yet (`PhysicsEngine::step`).

Who later overwrites: `allowTyreBlankets`, `fuelConsumptionRate`,
`tyreConsumptionRate` — `DrivingAssistManager`'s ctor from cfg/assists.ini
(`TYRE_BLANKETS`, `FUEL_RATE`, `TYRE_WEAR`; online the server's values);
`allowedTyresOut` — `RaceManager::initOffline`. Ported: `physics/engine.h`
(the FF and penalty fields not used yet).

## The car's collision shapes — ported 2026-10-23

**`CarColliderManager`** (ctor 0x14026d7b0: not live, no boxes, a
`FileChangeObserver`, no body). **`init(car)`** (0x1402a3750), in `Car::Car`
after `updateBodyMass`: `car`, `isLive = false`, `carBody = car->body`,
`carModel = unixName`, `loadINI`. **`loadINI`** (0x1402a37a0):
`content/cars/<model>/data/colliders.ini` through `Car::getConfigPath`; when
it reads, the boxes are cleared, then for `[COLLIDER_0]`, `[COLLIDER_1]`, …
while the section exists: `SIZE`, `CENTRE` (`getFloat3`) and
**`carBody->addBoxCollider(CENTRE, SIZE, category 4, collide 1, subspace
physicsGUID + 1)`** (vtable +0xc8; R9D = 4, `[RSP+0x20]` = 1, `[RSP+0x28]` =
physicsGUID + 1 at 0x1402a3b5d…0x1402a3b81), the returned geom kept in a
`CarCollisionBox`. Other keys (lotus_elise_sc's `GROUND_ENABLE=1`) are not
read here. **`step`** (0x1402a3d50): only when `isLive` and the file
changed — remove the body's collision objects (vtable +0x20), clear the ini
cache, reload. lotus_elise_sc: one box, CENTRE (0, −0.215, 0.3), SIZE (1.35,
0.1, 3.0).

**`Car::initColliderMesh(mesh, matrix)`** (0x140273b20), from
`CarAvatar::initPhysics` (acs.md) with collider.kn5's mesh and
`makeBodyMatrix(identity)`: the vertex positions copied (stride 0x2c in the
Mesh, 12 bytes in the copy); min and max start from vertex 0, `min = v` when
`v <= min`, `max = v` when `max <= v`; both moved by the matrix's row 4;
`bounds.max/min`, `length = |max.z − min.z|`, `width = |max.x − min.x|`,
`lengthFront = |max.z|`, `lengthRear = |min.z|`; `printf("Car bounds L: %f
W:%f , front: %f rear: %f\n")`; then **`body->addMeshCollider(verts, n,
indices, nIndices, matrix, category 4, collide 0x1e, subspace physicsGUID +
1)`** (vtable +0x120). Measured: lotus_elise_sc prints `Car bounds L:
3.784694 W:1.747568 , front: 2.140485 rear: 1.644209` in the original's
log.txt and in ours (`rest_probe`).

**`Car::physicsGUID`** (+0x3238) = the engine's car count when `Car::Car`
runs (0x14026c87b) — 0 for the first car. With the track's meshes
(category 1 or 2, collide 0x14) the car's box and mesh (category 4) pass
the `(cat1 & col2) && (cat2 & col1)` test against road and wall; the box's
collide 1 takes the road only. At rest neither touches: the respawn diff is
unchanged with them.

## Collisions: the callback, the damage, the event queue — ported 2026-12-05

The chain: `PhysicsCore::onCollision` calls its `collisionCallback` per
contact joint (ksPhysicsCoreODE.md) → `PhysicsEngine::onCollisionCallBack`
→ every car's `Car::onCollisionCallBack` → an `ACPhysicsEvent` on
`PhysicsEngine::eventQueue`, drained on the main thread by
`Sim::stepPhysicsEvent` (acs.md). It runs inside `PhysicsCore::step`'s
collision half, i.e. before `dWorldStep`, on the physics thread.

### `PhysicsEngine::onCollisionCallBack(b1, gd1, b2, gd2, normal, pos, depth)` (0x140264020)

The ICollisionCallback (+8) the core calls. Over `cars` (std::vector<Car*>):
`found1` = some car's `body` (+0x118) is `b1`, `found2` = some car's body
is `b2`. **`!found1 && found2` → the pairs are swapped** (b1 ↔ b2, gd1 ↔
gd2), so the car's side comes first when only one side is a car. Then
**every** car's `Car::onCollisionCallBack(b1, gd1, b2, gd2, normal, pos,
depth)` (the call at 0x14026416f; normal and pos copied each time).

### `Car::onCollisionCallBack(b1, gd1, b2, gd2, normal, pos, depth)` (0x140274650)

From the disassembly (registers: R14 = b1, RBX = gd1, R15 = b2, RSI = gd2
(stack +0x60), normal at RBP+0x68, pos at RBP+0x70, depth at RBP+0x78):

1. **Nothing unless `b1` or `b2` is this car's `body`** (+0x118).
   `other = b1 == body ? b2 : b1` (CMOVZ).
2. `otherStatic` (R13B) = `gd2 != null && gd2->getGroup()` (ICollisionObject
   +0x18) **∈ {1, 0x10}**; `ownStatic` (R12B) the same for `gd1`.
   getGroup is called twice when the first test fails.
3. `lastCollisionTime` (+0x3508, double) = `ksPhysics->physicsTime` (+0x20).
4. `local = body->worldToLocal(pos)` (IRigidBody +0x58).
5. `o = other ? other->getPointVelocity(pos)` (IRigidBody +0x108) `: (0, 0,
   0)`; `v = body->getPointVelocity(pos)`.
6. **`relativeSpeed = −((((v.y − o.y) · n.y) + (v.x − o.x) · n.x) + (v.z −
   o.z) · n.z) · 3.5999999f)`** — 3.6 at 0x1404acd78 (0x40666666), the
   sign by XORPS (0x1414197a0); the order of the sum from the
   instructions: y first, then x, then z.
7. `b1 && b2 && !otherStatic && !ownStatic` → `lastCollisionWithCarTime`
   (+0x3c30) = physicsTime (the write at 0x140274823).
8. **`relativeSpeed > 0 && !ownStatic && !otherStatic`** (0x14027482d):
   * `relativeSpeed · ksPhysics->mechanicalDamageRate` (+0x108) **> 150.0f**
     (0x1404abb80) → `Engine::blowUp(&drivetrain.acEngine)` (Car +0x3f0;
     0x140285a30: `lifeLeft` (+0x320, double) = **−100.0**
     (0xc059000000000000)).
   * The zone: `h = (local.x, 0, local.z)`; `len = sqrt(z·z + x·x)` (XMM1 =
     z², += x²); `len ≠ 0` (UCOMISS, JZ — NaN takes the jump too) → `inv =
     1.0f / len`, `h = (inv · x, 0 · inv, z · inv)`; `d = (h.x · 0 + h.y · 0) +
     h.z`; **`|d| > 0.707f`** (0x1404f7874, 0x3f34fdf4):
     `local.z > 0` → zone 0 (front), else zone 1 (rear); otherwise
     `local.x ≥ 0` (JNC — NaN goes to 3) → zone 2, else zone 3.
   * `damageZoneLevel[zone] = (v > level) ? v : level` with `v =
     relativeSpeed · mechanicalDamageRate` (COMISS / JA); **zone 4 the
     same, always**.
9. **The suspensions' damage, on every call** (0x1402749dd; XMM8 = 0.5f
   0x1414196ec), each through ISuspension +0x78 `setDamage(float)`:
   * zone0 > 0 && zone2 > 0 → `suspensions[0]->setDamage((zone2 + zone0) ·
     0.5f)`;
   * zone0 > 0 && zone3 > 0 → `suspensions[1]`, `(zone3 + zone0) · 0.5f`;
   * zone1 > 0 && zone2 > 0 → `suspensions[2]`, `(zone2 + zone1) · 0.5f`;
   * zone1 > 0 && zone3 > 0 → `suspensions[3]`, `(zone3 + zone1) · 0.5f`
   (the zones re-read after each call).
10. **The event, on every call**: `ACPhysicsEvent` {type 0, `param1 =
    (float)physicsGUID` (+0x3238, CVTSI2SS of the zero-extended 64-bit
    value), `param2 = depth`, `param3 = −1.0f` (0x1404abb9c), `param4 =
    relativeSpeed`, `vParam1 = pos`, `vParam2 = normal`, `voidParam0/1 =
    null`, `ulParam0 = gd2->getGroup()`} — getGroup called **without a null
    test** — `_Internal_push`ed onto `ksPhysics->eventQueue` (+0x30).
11. `relativeSpeed > 0 && !ownStatic && !otherStatic` → `evOnCollisionEvent`
    (Car +0xa0, `Event<OnCollisionEvent>`, a vector of 0x28-byte handlers,
    the std::function's impl at +0x20, null → `_Xbad_function_call`) with
    `OnCollisionEvent` {`body` 0x0 = other, `relativeSpeed` 0x8, `worldPos`
    0xc = pos, `relPos` 0x18 = local, `colliderGroup` 0x24 =
    `gd2->getGroup()` (a third call)}.

So the curbs and the road (category 1) neither damage nor set the times
but for `lastCollisionTime`, and still push an event per contact; a wall
(2) or another car's mesh (4) damages. The box collider (collide 1) only
meets the road; damage comes from the mesh collider (collide 0x1e).

### `ACPhysicsEvent` (acs.pdb, 0x48)

| offset | type | name |
|---|---|---|
| 0x0 | `eACEventType` (int; 0 = the collision — the only type pushed by the code read) | `type` |
| 0x4 | float | `param1` |
| 0x8 | float | `param2` |
| 0xc | float | `param3` |
| 0x10 | float | `param4` |
| 0x14 | vec3f | `vParam1` |
| 0x20 | vec3f | `vParam2` |
| 0x30 | void* | `voidParam0` |
| 0x38 | void* | `voidParam1` |
| 0x40 | unsigned long | `ulParam0` |

`PhysicsEngine::eventQueue` (+0x30) is a `Concurrency::concurrent_queue
<ACPhysicsEvent>` (MSVCP120): pushed on the physics thread, popped on the
main thread.

### The damage's other functions

| function | address | what |
|---|---|---|
| `Car::setDamageLevel(float)` | 0x140275b20 | all five `damageZoneLevel` = the value |
| `Car::setDamageLevel(float, int zone)` | 0x140275b50 | `damageZoneLevel[zone]` = the value |
| `Car::resetSuspensionDamageLevel` | 0x140275970 | every suspension's ISuspension +0x80 `resetDamage` |
| `Suspension::setDamage(v)` | 0x1402c31e0 | `v > minVelocity` (COMISS, JBE) → `d = (v − minVelocity) · damageGain`, `damageAmount = (maxDamage < d) ? maxDamage : d` (an assignment: a smaller hit lowers it); then `isDebug && v != lastAmount` (UCOMISS) → `lastAmount = v` |
| `Suspension::resetDamage` | 0x1402c31d0 | `damageAmount = 0` |
| `Suspension::getDamage` | 0x1402c1500 | `maxDamage != 0 ? damageAmount / maxDamage : 0` (CarPhysicsState `susDamage`, ISuspension +0x88) |
| `SuspensionStrut::setDamage` | 0x1402c6160 | the same on `SusStrutDamageDef` at +0x1c4 |
| `SuspensionML::setDamage` | 0x1402ca980 | the same on `SusDamageDef` at +0x9c |
| `SuspensionAxle::setDamage` | 0x140017870 | an empty function (shared with resetDamage) |

`SusDamageDef` (0x1c): `damageAmount` 0x0, `damageDirection` 0x4,
`minVelocity` 0x8 (the ctor: 15), `damageGain` 0xc, `maxDamage` 0x10,
`isDebug` 0x14, `lastAmount` 0x18. `damageAmount` is read by
`setSteerLengthOffset` (the toe link, below) and `getDamage`. The respawn
(`CarAvatar::forcePosition`'s lambda, acs.md) calls `setDamageLevel(0)` and
`resetSuspensionDamageLevel`.

## `Car::Car` (0x14026bf00) — construction order

From the disassembly's call targets (`car_ctor.asm`): component constructors
(CarColliderManager, Drivetrain, BrakeSystem, Autoclutch, Telemetry, ERS, …),
`initCarDataPath`, `initCarData` (body + mass, above), `BrakeSystem::init`,
`suspensions.ini` → **per wheel a suspension by `[FRONT]/[REAR] TYPE`**: `DWB`
→ `Suspension`, `STRUT` → `SuspensionStrut`, `AXLE` → `SuspensionAxle`, `ML` →
`SuspensionML`; `Tyre::init`; `initHeaveSprings`, `initAeroMap`, `ERS::init`,
`Kers::init`, `SteeringSystem::init`, `Drivetrain::init`, `Autoclutch::init`,
`AutoBlip::init`, `AutoShifter::init`, `GearChanger::init`, `EDL::init`,
`buildARBS`, `ABS::init`, `TractionControl::init`, `LapInvalidator::init`,
`updateBodyMass`, `CarColliderManager::init`, `SetupManager::init`, … then
fuel evaluation (`[FUEL_EVAL]`, `RaceEngineer`).

## `Suspension` — the double wishbone (`TYPE=DWB`)

Layout (acs.pdb, 0x210): `ISuspension` base 0x0–0x37 (`k` 0x8, `progressiveK`
0xc, `bumpStopRate` 0x10, `bumpStopProgressive` 0x14, `staticCamber` 0x18,
`bumpStopUp` 0x1c, `bumpStopDn` 0x20, `rodLength` 0x24, `toeOUT_Linear` 0x28,
`packerRange` 0x2c, `baseCFM` 0x30); `carBody` 0x38, `hub` 0x40,
`basePosition` 0x48, `car` 0x58, `useActiveActuator` 0x60, `joints[5]` 0x68,
`bumpStopJoint` 0x90, `dataRelToWheel` 0x98 and `dataRelToBody` 0x114
(`SDWSuspensionData`: carTopWB_F, carTopWB_R, carBottomWB_F, carBottomWB_R,
tyreTopWB, tyreBottomWB, carSteer, tyreSteer, refPoint vec3f; hubMass float;
hubInertiaBox vec3f), `damper` 0x190, `activeActuator` 0x1a8, `status` 0x1c0
(travel, damperSpeedMS), `index` 0x1c8, …, `steerTorque` 0x1dc, `damageData`
0x1f0. Methods: ctor 0x1402c0720, `loadINI` 0x1402c1d90, `attach` 0x1402c0fb0,
`step` 0x1402c3390, `addForceAtPos` 0x1402c0bf0, `setERPCFM` 0x1402c3230,
`getMass` 0x1402c4d30 (= hub mass), `stop` 0x1402c6b20.

### Constructor (0x1402c0720), in order

`baseCFM = 1e-7f` (0x33d6bf95), vtable, fields zeroed, `k = 90000` (0x47afc800)
before the ini; `carBody = car->body`; `damageData.minVelocity = 15`;
`damageDirection` from **`rand()`** (`rand() * 3.0518044e-05f * 100 >= 50 → 1,
else -1` — a CRT `rand` call, seeded by `PhysicsDriveThread::run`'s
`srand(timeGetTime())` only later; its effect is damage only); `loadINI(index)`;
**if `refPoint.x > 0` (the left wheels, index 0 and 2), every x of the eight
geometry points is negated**; `hub = core->createRigidBody()`;
`hub->setMassBox(hubMass > 0 ? hubMass : 20.0f, box)` with box =
`hubInertiaBox` or, when it is zero (it is never read from the ini), **(0.2,
0.6, 0.6)**; `basePosition = refPoint`; `joints[0] = null`; **`attach()`**;
`baseCarSteerPosition = dataRelToBody.carSteer`; `setSteerLengthOffset(0)`;
every joint `setERPCFM(0.3f, baseCFM)`.

### `loadINI(index)` (0x1402c1d90)

`suspensions.ini` (through the car's config path): `[HEADER] VERSION`,
`[BASIC] WHEELBASE`, `CG_LOCATION`, `[FRONT]/[REAR] BASEY`, `TRACK`.
`refPoint` per wheel (index 0 FL, 1 FR, 2 RL, 3 RR):

| index | refPoint |
|---|---|
| 0 | (TRACK_F·0.5, BASEY_F, (1 − CG_LOCATION)·WHEELBASE) |
| 1 | (−TRACK_F·0.5, BASEY_F, (1 − CG_LOCATION)·WHEELBASE) |
| 2 | (TRACK_R·0.5, BASEY_R, −(CG_LOCATION·WHEELBASE)) |
| 3 | (−TRACK_R·0.5, BASEY_R, −(CG_LOCATION·WHEELBASE)) |

Then from the wheel's section (FRONT for 0/1, REAR for 2/3) — destinations from
the disassembly (each `getFloat` followed by its store):

| key | field | transform |
|---|---|---|
| `WBCAR_TOP_FRONT`, `WBCAR_TOP_REAR`, `WBCAR_BOTTOM_FRONT`, `WBCAR_BOTTOM_REAR`, `WBTYRE_TOP`, `WBTYRE_BOTTOM`, `WBTYRE_STEER`, `WBCAR_STEER` | `dataRelToWheel.*` | getFloat3 |
| `RIM_OFFSET` (VERSION > 1) | added to the x of all eight points | negated first; skipped when 0 |
| `HUB_MASS` | `hubMass` (0x104) | |
| `BUMPSTOP_UP` | `bumpStopUp` 0x1c | |
| `BUMPSTOP_DN` | `bumpStopDn` 0x20 | **negated** |
| `ROD_LENGTH` | `rodLength` 0x24 | |
| `TOE_OUT` | `toeOUT_Linear` 0x28 | |
| `SPRING_RATE` | `k` 0x8 | |
| `PROGRESSIVE_SPRING_RATE` | `progressiveK` 0xc | |
| `DAMP_BUMP`, `DAMP_REBOUND`, `DAMP_FAST_BUMP`, `DAMP_FAST_REBOUND`, `DAMP_FAST_BUMPTHRESHOLD`, `DAMP_FAST_REBOUNDTHRESHOLD` | `damper.bumpSlow` 0x198, `reboundSlow` 0x190, `bumpFast` 0x19c, `reboundFast` 0x194, `fastThresholdBump` 0x1a0, `fastThresholdRebound` 0x1a4 | thresholds 0 → **0.2**; fast rates 0 → the slow ones |
| `BUMP_STOP_RATE` | `bumpStopRate` 0x10 | 0 → **500000** (0x48f42400) |
| `BUMP_STOP_PROGRESSIVE` (only if the key exists) | `bumpStopProgressive` 0x14 | prints `Using progressive bump rate %f for %S` |
| `STATIC_CAMBER` | `staticCamber` 0x18 | `−(deg · 0.017453f)` (`MULSS` by 0x1414196dc = 0x3c8ef998, then `XORPS` sign flip, 0x1402c2e54); negated again for odd index (right wheels). The setup screen then rewrites it at session start — see "The setup at session start" |
| `PACKER_RANGE` | `packerRange` 0x2c | |
| `[DAMAGE] MIN_VELOCITY, GAIN, MAX_DAMAGE, DEBUG_LOG` | `damageData` | if the section exists |

`[RIGIDITY]` is checked with `hasSection` and nothing is done with it.

### `attach()` (0x1402c0fb0)

`M = carBody->getWorldMatrix()`; `hub->setRotation(M)`;
`hub->setPosition(carBody->localToWorld(basePosition))`. The first time
(`joints[0] == null`): each of the eight points `p = refPoint +
dataRelToWheel.p` is taken to **world** space (`carBody->localToWorld`, +0x50)
and stored in `dataRelToBody.p` (the name notwithstanding, these are world
positions at the moment of attaching). Then five distance joints
(`core->createDistanceJoint(carBody, hub, a, b)`, both anchors in world
space):

| joint | car point | hub point |
|---|---|---|
| 0 | carTopWB_R | tyreTopWB |
| 1 | carTopWB_F | tyreTopWB |
| 2 | carBottomWB_R | tyreBottomWB |
| 3 | carBottomWB_F | tyreBottomWB |
| 4 | carSteer | tyreSteer |

`steerLinkBaseLength = |carSteer − tyreSteer|` (sqrt only when the square is
non-zero). `bumpStopJoint = core->createBumpJoint(…)` — IPhysicsCore +0x30,
which in acs.exe is **`xor eax,eax; ret`** (folded with `_wsetargv`): always
null, there is no bump-stop joint.

### `PhysicsCore::createDistanceJoint` (0x1402cc190) — an ODE DBall

`dJointCreateDBall(world, 0)`, `dJointAttach(j, body1, body2)`,
`dJointSetDBallAnchor1(a)`, `dJointSetDBallAnchor2(b)`, and the joint's
`distance` member = `dJointGetDBallDistance(j)` (the initial distance).
`DistanceJointODE` (0x18: vfptr, `id`, `distance`); its `setERPCFM` (0x1402cd5a0,
folded with Ball/Fixed's): `if erp > 0: dJointSetBallParam(j, dParamERP (13),
erp)`; `if cfm > 0: dJointSetBallParam(j, dParamCFM (8), cfm)` — on a DBall
joint; in ODE 0.13.1 `dxJointBall` and `dxJointDBall` start with the same
`anchor1, anchor2, erp, cfm`, and `dNODEBUG` has no type check, so the values
land in the DBall's own erp/cfm. `reseatDistanceJointLocal` (0x1402cd480):
anchors from body-local points (`dBodyGetRelPointPos`), distance reset to the
stored one. IPhysicsCore +0x58 `reseatDistanceJointLength` and +0x60
`setRigidBodyIterations` are empty (`ret`).

### `Suspension::step(float dt)` (0x1402c3390) — from the disassembly

```
steerTorque = 0
hubPos  = hub->getPosition()                     (+0xa0)
local   = carBody->worldToLocal(hubPos)          (+0x58)
up      = carBody->getWorldMatrix() row 2 (M21, M22, M23)
d       = local.y - refPoint.y
travel  = d + rodLength                          → status.travel
if !useActiveActuator:
    F = (travel * progressiveK + k) * travel
    if packerRange != 0 && travel > packerRange && k != 0:
        x = travel - packerRange
        F = F + (x * bumpStopProgressive + bumpStopRate) * x
    if F > 0:
        this->addForceAtPos(-F * up, hubPos, false, false)        (vtable +0x18)
        carBody->addLocalForceAtLocalPos((0, F, 0), refPoint)     (+0xf0)
    v = (hub->getVelocity() - carBody->getLocalPointVelocity(refPoint))
    s = v.y * up.y + v.x * up.x + v.z * up.z     (this order)
    f = Damper::getForce(s); status.damperSpeedMS = s
    this->addForceAtPos(f * up, hubPos, false, false)
    carBody->addForceAtLocalPos(-(f * up), refPoint)              (+0xf8)
else: ActiveActuator::eval(dt, d), antirollBars[0].k = antirollBars[1].k = 0, … (not taken down)
bump stops, with d = local.y - refPoint.y (no rodLength):
    if bumpStopUp != 0 && d > bumpStopUp && k != 0:
        x = d - bumpStopUp; F = (x * bumpStopProgressive + bumpStopRate) * x
        hub: addForceAtPos(-F * up, hubPos); body: addLocalForceAtLocalPos((0, F, 0), local)
    if bumpStopDn != 0 && !(d >= bumpStopDn) && k != 0:
        x = d - bumpStopDn; F = (x * bumpStopProgressive + bumpStopRate) * x
        hub: addForceAtPos(-F * up, hubPos); body: addLocalForceAtLocalPos((0, F, 0), local)
```

`Suspension::addForceAtPos(f, p, …, steer)` (0x1402c0bf0): `hub->addForceAtPos(f,
p)` (+0x110); with the 4th argument, also accumulates `steerTorque` from the
steer basis (+0xa8). `setERPCFM(erp, cfm)` applies to all five joints.

### `Damper::getForce(v)` (0x1402b3280)

```
v <= 0 (rebound): |v| > fastThresholdRebound ? th * reboundSlow - (th + v) * reboundFast
                                             : -(v * reboundSlow)
v > 0 (bump):     v > fastThresholdBump ? -((v - th) * bumpFast + th * bumpSlow)
                                        : -(v * bumpSlow)
```
(th = the threshold of that side.)

## `Tyre::step(float dt)` (0x140283800)

Clears `feedbackTorque, Fx, Mz, slipFactor, rollingResistence`, the sliding
velocities, `surfaceDef`. `worldRotation = hub->getHubWorldMatrix()` (+0x8 of
ISuspension) with its translation moved into `worldPosition` (and zeroed in the
matrix). NaN angular velocity → printed and reset. With `torqueModeEx ==
reactionTorques` and not locked: the hub gets `addTorque(M1x · (electric +
brake + handBrake torque))`.

**Ground contact**: from `worldPosition + (0, 2.0, 0)` straight down `(0,
-1, 0)`, through the `rayCaster` (IRayCaster +8) or, without one, the
`rayCollisionProvider` (+8). A hit — and only when the hub's up row
`worldRotation.M22 > 0.35` (0x3eb33333) — gives the surface and the hit
point/normal:

* `cosA = normal · (M21, M22, M23)`; if `cosA > 0.96` (0x3f75c28f): the contact
  point is the wheel centre projected onto the hit plane:
  `t = n · (hit − worldPosition)`, `contact = worldPosition + n·t`;
* else the normal is rotated about `(M2 × n)` (normalised) by
  `acosf(cosA) − acosf(0.96)` (`acosf(cosA)` only when −1 < cosA < 1, else 0),
  `mat44f::createFromAxisAngle`, and the contact point is the hit point;
* surface waviness: `sinHeight != 0` → `contact.y -= (sinf(sinLength · x) ·
  cosf(sinLength · z) + 1) · sinHeight`;
* granularity: `granularity != 0` → `contact.y += Σ (sinf(f·x)·cosf(f·z) + 1) ·
  a · (−0.6)` over (f, a) = (1, 0.005), (5.8, 0.005), (11.4, 0.01)
  (0x40b9999a, 0x41366666, 0x3c23d70a; −0.6 = 0xbf19999a);
* `contactNormal = n`; **`addGroundContact(contact, n)`**; then
  `addTyreForces` (`modelData.version < 10`) or `addTyreForcesV10`; then, if the
  surface has `damping > 0`, the car body gets `addForceAtLocalPos(−damping ·
  bodyVelocity · bodyMass, 0)`.

No hit, or the hub upside down: `ndSlip = 0, Fy = 0`.

Then the wheel torque balance (`feedbackTorque`), `updateAngularSpeed` +
`stepRotationMatrix` (not driven) or `updateLockedState` (driven), the
slip-factor fade below 10 m/s, `stepThermalModel`, `pressureDynamic =
(coreTemp − 26) · pressureTemperatureGain + pressureStatic`,
`stepGrainBlister`, `stepFlatSpot`, `onStepCompleted`. `sinf`, `cosf`,
`acosf` are linked into acs.exe (the CRT's x64 implementations) — rule 14.

### `Tyre::addGroundContact(contact, n)` (0x14027d980) — the vertical load

```
distToGround = |worldPosition − contact|   (sqrt only when non-zero)
v = hub->getPointVelocity(contact)          (ISuspension vtable +0x10)
r = radiusRaiseK == 0 ? radius : |angularVelocity| · radiusRaiseK + radius
if inflation < 1: r = (r − rimRadius) · inflation + rimRadius
liveRadius = effectiveRadius = r
if r < distToGround:                          no contact
    loadedRadius = r; depth = load = Fx = Mz = Fy = 0; rSlidingVelocityX/Y = 0; ndSlip = 0
else:
    depth = r − distToGround; loadedRadius = r − depth
    K = 200000.0f (0x48435000) when loadedRadius <= rimRadius (on the rim),
        else getDynamicK() = max(0, (pressureDynamic − pressureRef) · pressureSpringGain + k)
    load = −((v.x·n.x + v.y·n.y + v.z·n.z) · d) + depth · K
    hub->addForceAtPos(load · n, contact, driven, false)    (ISuspension +0x18)
    if load < 0: load = 0          (after the force was applied, negative or not)
externalInputs.isActive → load = externalInputs.load
```

`k`, `d`, `radius`, `rimRadius`, `radiusRaiseK` are `TyreData`; `pressureRef`,
`pressureSpringGain` `TyreModelData`. lotus_elise_sc's tyres.ini is `VERSION=10`,
so its horizontal forces come from `addTyreForcesV10` (not read yet).

### `Tyre::initCompounds` (0x140280800) — tyres.ini keys

Read off the disassembly with `tools/ini_keymap.py` (the destinations are
offsets inside the `TyreCompoundDef` being filled; names to attach from its
layout): `[HEADER] VERSION`; `[EXPLOSION] TEMPERATURE` → Tyre+0x848;
`[ADDITIONAL1] BLANKETS_TEMP` +0x84c, `PRESSURE_TEMPERATURE_GAIN` +0x850,
`CAMBER_TEMP_SPREAD_K`; per compound section: `WIDTH` (default 0.15),
`RADIUS`, `RIM_RADIUS` (default 0.13), `FLEX`, `CX_MULT`, `RADIUS_ANGULAR_K`,
`BRAKE_DX_MOD` (if present, default 1.0), `COMBINED_FACTOR` (if present),
`LS_EXPX`, `LS_EXPY`, `DX_REF`, `DY_REF`, `FLEX_GAIN`, `DY_CURVE`/`DX_CURVE`
(luts, if present), `DY0`, `DY1`, `DX0`, `DX1`, `SPEED_SENSITIVITY`,
`RELAXATION_LENGTH`, `ROLLING_RESISTANCE_0/1/SA/SR/SLIP`, `CAMBER_GAIN`,
`DCAMBER_0` (default 0.1), `DCAMBER_1` (default −0.8), `DCAMBER_LUT`,
`ANGULAR_INERTIA` (default 1.2), `DAMP` (default 400), `RATE` (default
220000), `PRESSURE_STATIC`, `PRESSURE_SPRING_GAIN` (default 1000),
`PRESSURE_FLEX_GAIN` (default 0), `PRESSURE_RR_GAIN`, `PRESSURE_D_GAIN`,
`PRESSURE_IDEAL` (default 26); the thermal section: `SURFACE_TRANSFER`,
`PATCH_TRANSFER`, `CORE_TRANSFER`, `FRICTION_K`, `ROLLING_K`,
`INTERNAL_CORE_TRANSFER`, `COOL_FACTOR` (if present), `SURFACE_ROLLING_K`,
`WEAR_CURVE`, `BLISTER_GAMMA/GAIN`, `GRAIN_GAMMA/GAIN`. Which value wins when a
key is missing and a default is stored, and the order of the default against
the read, is to be confirmed per key in the decompilation.

### `Tyre::init` (0x140280650), `Tyre::reset` (0x140283380)

`init(hub, collisionProvider, name, index, …, car)`: `tyreModel = &scTM`;
`TyreThermalModel::init(12, 3, car)`; **`rayCaster =
collisionProvider->createRayCaster(3.0f)`** (+0x18; 3.0 at 0x1414196f8 → a
dGeomRay of length 3, first contact, backface cull); `localWheelRotation =
identity`; counters zeroed, `absOverride = 1`; `initCompounds`; `setCompound(0)`.
`reset`: **`isLocked = true`**, `inflation = 1`, `angularVelocity`, slips,
forces, grain/blister 0; `worldRotation` from the hub.

`setCompound(i)` (0x1402834e0) copies the compound's `TyreModelData` and
`TyreData`, the thermal patch data, the brush provider; `pressureStatic =
pressureDynamic = PRESSURE_STATIC`; then the SCTM: `falloffSpeed`, `asy` (also
into modelData), `Fz0`, `lsExpX/Y`, `lsMultX/Y`, `maxSlip0/1`,
`speedSensitivity`, `camberGain`, `dcamber0/1`, `dy/dxLoadCurve`,
`pressureCfGain = modelData.pressureFlexGain`, `cfXmult`, `brakeDXMod`,
`dCamberCurve`, `useSmoothDCamberCurve`, `combinedFactor`. SCTM's constructor
defaults: `cfXmult 1`, `pressureCfGain 0.1`, `brakeDXMod 1`, `dCamberBlend 1`,
`combinedFactor 2`, the rest 0.

`initCompounds`, the grip part (VERSION ≥ 5): `Fz0 = FZ0`; `lsMultX =
calcLoadSensMult(DX_REF, FZ0, LS_EXPX)`, `lsMultY = calcLoadSensMult(DY_REF,
FZ0, LS_EXPY)` with `calcLoadSensMult(d, fz, e) = (d · fz) / powf(fz, e)`;
`FRICTION_LIMIT_ANGLE` (0 → 7.5) → `maxSlip0 = tan(angle · 0.017453f)`,
`maxSlip1 = tan((FLEX_GAIN + 1) · angle · 0.017453f)` — **`tan` in double**,
and **0.017453f** (0x3c8ef998), not π/180; `asy` 0.92 (VERSION < 5: 0.85), then
`FALLOFF_LEVEL` → `asy` and `FALLOFF_SPEED` → `falloffSpeed` (VERSION > 6);
`RADIUS_ANGULAR_K · 0.001` (VERSION > 9); `BRAKE_DX_MOD`: 0 → 1, else
`+ 1`. Four `TEST MAX, LOAD:…` lines are printed per compound
(BrushSlipProvider::calcMaximum — the brush model, not used by V10 forces).

### `Tyre::addTyreForcesV10(contact, n, surface, dt)` (0x14027ed60)

```
fwd   = −row3(worldRotation);  right = row1(worldRotation)
roadHeading = normalize(fwd − (fwd·n) n);  roadRight = normalize(right − (right·n) n)
hubAngVel = hub->getHubAngularVelocity()     (+0x38)
v = hub->getPointVelocity(contact)           (+0x10)
slidingVelocityY = v·roadRight;  roadVelocityX = −(v·roadHeading)
slipAngle = ksCalcSlipAngleRAD(slidingVelocityY, roadVelocityX)
          = vx != 0 ? atanf(−(vy / |vx|)) : 0
slidingVelocityX = (hubAngVel·row1(worldRotation) + angularVelocity) · effectiveRadius − roadVelocityX
slipRatio = |roadVelocityX| == 0 ? 0 : slidingVelocityX / |roadVelocityX|
(external inputs override both)
camberRAD = ksCalcCamberRAD(contactNormal, worldRotation)
          = s = M1·n; −1 < s < 1 ? −asinf(s) : −1.5707964
totalHubVelocity = sqrt(roadVelocityX² + slidingVelocityY²)
relaxation: R = relaxationLength; nd = clamp(ndSlip, ≤1, ≥0)
   L = ((load / Fz0) · R − R) · 0.3 + R) · 2;  L = (R − L) · nd + L
below 1 m/s: slipRatio = clamp(slidingVelocityX · 0.5, −1, 1);
             slipAngle = clamp(slidingVelocityY · −5.5, −1, 1)
smoothing (each of slipRatio, slipAngle against the previous value p):
   if L != 0 and t = totalHubVelocity · dt / L <= 1:
       t < 0.04 → x = 0.04 · (x − p) + p;  t < 1 → x = t · (x − p) + p
load <= 0 → slipAngle = slipRatio = 0
grip = getCorrectedD(1, &wearMult) · surface.gripMod · track.dynamicGripLevel
input = {load, slipAngle, slipRatio, camber, speed = totalHubVelocity, u = grip,
         tyreIndex, cpLength = ksCalcContactPatchLength(liveRadius, depth),
         grain, blister, pressureRatio = pressureDynamic / idealPressure − 1,
         useSimpleModel = aiMult > 1}
out = scTM.solve(input)
Dy, Dx = out; Fy = out.Fy · aiMult; Fx = −out.Fx
stepDirtyLevel(dt, |effectiveRadius · angularVelocity|); stepPuncture(dt, totalHubVelocity)
Mz = out.Mz
F = Fy · roadRight + Fx · roadHeading      (NaN → "TYRE GENERATED NAN FORCE")
torqueModeEx == original (or no car): hub->addForceAtPos(F, contact, driven);
    localMX = −(loadedRadius · Fx)
else addTyreForceToHub(contact, F)
hub->addTorque(Mz · n)                      (+0x20)
rolling resistance (|angularVelocity| > 1): v = effectiveRadius · ω;
    p = pressureDynamic > 0 ? (idealPressure / pressureDynamic − 1) · pressureRRGain + 1 : 0
    rr = (v² · rr1 + rr0) · sign(v) · p; above 20 rad/s · (1 + 0.001 · (slip term))
    rollingResistence = −(load · 0.001 · rr · effectiveRadius)
virtualKM += sqrt(slidingVelocityX² + slidingVelocityY²)·dt·tyreConsumptionRate·(load/Fz0 or 1)·0.001
D = scTM.getStaticDY(load); ndSlip = out.ndSlip
```

Checked against the instructions (2026-10-22, 0x14027ee15..0x14027f3ec), the
grouping of every sum and product included: as written above. The grip's
parts: `Tyre::getCorrectedD(d, &wearMult)` (0x140280190) =
`TyreThermalModel::getCorrectedD(d)` (· `thermalMultD` when active) `/
(|pressureDynamic − idealPressure| · pressureGainD + 1)`, then — when
`modelData.wearCurve` (Tyre +0xb0; `WEAR_CURVE`, values · 0.01f
0x3c23d70a at load, Tyre::initCompounds) has points — `· wearCurve(
(float)status.virtualKM)`, that value also written to `*wearMult`.
`track.dynamicGripLevel` is `[[[car]+0x138 ksPhysics]+0x198 track]+0x128`
(1.0 without a car): see `Track::step` below. The ray's contact point and
normal, and the ray itself, are bit-exact against acs.exe's ODE (oracle op 8).

`Track::step` (0x140278d20), the grip part: dynamic track off and not
external → `dynamicGripLevel = 1`; on → `Σ cars' laps (+0x204) · gripPerLap +
baseGrip`, clamped to [0.85 (0x3f59999a), 1] — the clamp's branches as
the decompiler tangles them; not checked against the instructions. `Track::initDynamicTrack` (0x140278300) from race.ini
`[DYNAMIC_TRACK]`: `gripPerLap = 0.01 / LAP_GAIN` (0 when LAP_GAIN ≤ 0),
`sessionStartGrip = SESSION_START · 0.01` (≤ 0.85 → 0.85), `randomGrip =
RANDOMNESS · 0.01`, `sessionTransfer = SESSION_TRANSFER · 0.01`, `baseGrip =
(rand · 2⁻¹⁵ (0x38000100) · 2 − 1) · randomGrip + sessionStartGrip`; the
first session's lambda (0x140277740) recomputes baseGrip the same way and
prints `First session, resetting dynamic track grip: %f`; a later session
uses `(dynamicGripLevel − sessionStartGrip) · sessionTransfer +
sessionStartGrip` as the base. `setGripLevelExternal` (0x140278d00) sets it
and turns the dynamic track off.

(The input struct is the stack block starting at `local_110`; its fields in
`TyreModelInput` order are local_110 load, _10c slipAngleRAD, _108 slipRatio,
_104 camberRAD, _100 speed (= totalHubVelocity), _fc u (= grip), _f8
tyreIndex, _f4 cpLength, _f0 grain, _ec blister, _e8 pressureRatio, _e4
useSimpleModel.)

### `SCTM::solve(in)` (0x14044bc20)

Zero output when `load <= 0` or (slipAngle, slipRatio, camber all 0).
Otherwise (constants: 0.01, 0.2, 0.75, 78.125, 0.0064, −0.99999, 0.8, 1.1, 0.1,
0.12, −0.9, 57.29578, 3, 2):

```
asySaved = asy; useSimpleModel → asy = 1
a  = sinf(camber) · camberGain + slipAngle;  tanA = tanf(a);  sinSA = sinf(slipAngle)
bl = clamp(blister · 0.01, 0, 1) · 0.2 + 1
Dy = getStaticDY(load) / bl;  Dx = getStaticDX(load) / bl
dy = u · Dy;  dx = u · Dx;  slipRatio < 0 → dx · brakeDXMod
cam = −(|camber| with the sign flipped when camber and a disagree)
no dCamberCurve: c = cam·dcamber0 − cam²·dcamber1; c <= −1 → −0.9;
                 dy = dy + (dy / (c + 1) − dy) · dCamberBlend
curve: dy · curve(cam · 57.29578) (linear or cubic per useSmoothDCamberCurve)
sp = sqrtf((speed·sinSA)² + (cosf(slipAngle)·(speed·slipRatio))²) · speedSensitivity + 1
dy /= sp;  dx /= sp
sr = slipRatio > −0.99999 ? slipRatio : −0.99999
cf = (1 / (((load − Fz0)/Fz0 · (maxSlip1 − maxSlip0) + maxSlip0) · ((u − 1)·0.75 + 1))) · 3 · 78.125
     / (grain · 0.01 + 1) · (pressureCfGain · pressureRatio + 1)
x = slipRatio / (sr + 1);  y = tanA / (sr + 1)
s = combinedFactor <= 0 or == 2 ? sqrtf(y² + x²) : powf(powf(|y|, k) + powf(|x|, k), 1/k)
fx = getPureFY(dx, cf · cfXmult, load, s);  fy = getPureFY(dy, cf, load, s)
Fy = ((fy · dy) · (y / s)) · load;  Fx = ((x / s) · (fx · dx)) · load
ndSlip = s / (1 / ((cf · 2 · 0.0064) / 3))
q = clamp(1 − ndSlip · 0.8, 0, 1)
trail = ((3 − q·2) · (q · q) · 1.1 − 0.1) · cpLength · 0.12 · clamp(speed, ≤1, ≥0)
Dy = dy; Dx = dx; Mz = −(trail · Fy); asy = asySaved
```

**The parentheses above are the instructions'** (0x14044be88/be98,
0x14044c04a/c079, 0x14044c0fa/c10f). The decompilation prints these
products left to right — `cos·speed·sr`, `(x/s)·fx·dx`, `(3−2q)·q·q` — which
is not what runs; ported that way, solve differed by 1 ulp (op 7 of the
oracle, 03-car-at-rest.md eighteenth pass). Now bit-exact against acs.exe's
own solve.

`getPureFY(d, cf, load, s)` (0x14044ba70): `k = cf · 2 · 0.0064`, `m = 1 / (k / 3)`;
`s <= m`: `r = s/m`, `((1 − r)·(1 − r)) · (k · s) + (3 − 2r) · (r · r)` (grouped
so by 0x14044babc..bae7); else `1 / ((s − m) ·
falloffSpeed + 1) · (1 − asy) + asy`. `getStaticDY/DX(load)`: the load curve
(cubic spline) if it has points, else `load != 0 ? powf(load, lsExp) · lsMult /
load : 0`.

### The torque balance and the end of `Tyre::step`

From the disassembly (0x1402840a1–0x140284133): `brake = max(absOverride ·
brakeTorque, handBrakeTorque)`; VERSION ≥ 10: `feedbackTorque =
rollingResistence − (sign(ω) · brake + localMX) + electricTorque`; older:
`(Fx_something(+0x338) · loadedRadius(+0x304) − sign(ω) · brake) +
rollingResistence + electricTorque` (not read further). Not driven:
`updateAngularSpeed`, `stepRotationMatrix`. Driven: `updateLockedState`;
`sign(oldAngularVelocity) != sign(ω)` and `totalHubVelocity < 1` →
`isLocked = true`; `oldAngularVelocity = ω`. Then the slip-factor fade below
10 m/s, **`stepThermalModel`**, **`pressureDynamic = (thermalModel.coreTemp −
26.0f) · pressureTemperatureGain + pressureStatic`** (0x41d00000),
`stepGrainBlister`, `stepFlatSpot`, `onStepCompleted`.

### The tyre's temperature and grip (`TyreThermalModel`, 0xe0)

`elements`, `stripes`, `patches` (0x28 each, `T` at +0x18), `phase`
(double), `patchData` (`internalCoreTransfer 0.004`, `coolFactorGain 0`,
`surfaceTransfer 0.3`, `patchTransfer 0.2`, `patchCoreTransfer 0.2` in the
ctor), `coreTemp`, `performanceCurve`, `isActive` (true), `thermalMultD`
(1.0), `practicalTemp`, `camberSpreadK` (1.4), `car`, `coreTInput`
(constructor 0x14026df80).

* `init(elements, stripes, car)` (0x1402ae170): `Tyre::init` passes 12, 3;
  `coreTemp = car.physics.ambientTemperature` (26 without a car), active,
  `buildTyre`.
* `reset` (0x1402ae1c0): `coreTemp` = ambient, every patch's `T = coreTemp`,
  `phase 0`. Called by `Tyre::setCompound` (after installing the compound's
  thermal patch data and **`performanceCurve`** — `[THERMAL_FRONT(_n)]
  PERFORMANCE_CURVE`, a lut) and by `Tyre::reset`.
* `getCorrectedD(d, camber)` (0x1402adbc0): `isActive ? d · thermalMultD : d`.
  `Tyre::getCorrectedD(d, &wear)` (0x140280190) then divides by
  `|pressureDynamic − idealPressure| · pressureGainD + 1` and multiplies by
  `wearCurve(virtualKM)` when there is one.
* `TyreThermalPatch` (0x28): `connections` (vector of patch pointers) +0x0,
  `T` +0x18, `inputT` +0x1c, `elementIndex` +0x20, `stripeIndex` +0x24.
  `getPatchAt(stripe, element)` (0x1402adfb0): `patches[elements · stripe +
  element]`; out of range prints `ERROR, CANNOT FIND PATCH AT:` and calls
  `ksGenerateCrash`.
* `buildTyre` (0x1402ad300): `patches.resize(elements · stripes)`; for each
  stripe s, each element e: indices, `T = ambient` (26 without a car), then
  two-way links (each `push_back` on both patches): to (s−1, e) when s > 0,
  to (s, e−1) when e > 0, and when e is the last element to (s, 0) — the
  ring. So an outer stripe's patch has 3 connections, the middle stripe's 4;
  patch (0,0)'s order is (0,11), (0,1), (1,0).
* `setTemperature(t)` (0x1402ae310): `coreTemp` and every `T`.
* The contact element (addThermalInput, getCurrentCPTemp): `phase ·
  0.15915494309644432` (0x1404fd7b8, a double — not exactly 1/2π) `·
  (double)elements`, converted to unsigned 64 bits MSVC's way (≥ 2⁶³,
  0x1404fd7c8, is taken down by 2⁶³ and the top bit added back), unsigned
  remainder by `elements`.
* The camber clamp (both): `x = camber · camberSpreadK`; `x > 1 → 1`, else
  `!(x ≥ −1) → −1` (NaN too, 0x1404abb9c), else `x`.
* `addThermalInput(camber, pressureRatio, input)` (0x1402ad090): `h = input +
  ksPhysics->roadTemperature` (+0x104; 26 without a car), `w = pr · −0.5f +
  1`, `r = pr · 0.1f`, `q = r · 0.5f`; at the contact element: stripe 0
  `inputT += ((c + 1) − q) · w · h`, stripe 1 `+= (r + 1) · w · h`, stripe 2
  `+= ((1 − c) − q) · w · h` (products left to right). **The road
  temperature is added whether or not the tyre touches the ground** — this is
  what heats the tyres in the air after a respawn.
* `addThermalCoreInput(x)` (0x1402ad070): `coreTInput = x + coreTInput`.
* `step(dt, ω, camber)` (0x1402ae340), groupings from the disassembly: a NaN
  ω is only printed; `phase = (double)(dt · ω) + phase`, `> 100000`
  (0x1404fd7c0) → `− 100000`, `!(≥ 0)` → `+ 100000`. `coreTInput =
  max(ambient, coreTInput)` (ambient > in ? ambient : in; 26 without a car),
  `coreTemp = (in − core) · (dt · internalCoreTransfer) + core`, `coreTInput
  = 0`. With a car: `coolK = ((speed · speed · coolFactorGain + 1) ·
  surfaceTransfer) · dt` (`Car::getSpeed`), and for every patch in vector
  order: `inputT > ambient` (re-read per patch) → `T = (inputT − T) · (dt ·
  surfaceTransfer) + T`, else `T = (ambient − T) · coolK + T`; `inputT = 0`;
  for each connection in order `T = T + (Tc − T) · (dt · patchTransfer)`;
  `T = (core − T) · (dt · patchCoreTransfer) + T`; `core = (T − core) · (dt ·
  patchCoreTransfer) + core`. Without a car: 26 for the ambient, and
  `(coolFactorGain · 300 + 1) · surfaceTransfer · dt` (0x1404afee0) for
  coolK. Last, when active and the curve has points, `practicalTemp =
  (getCurrentCPTemp(camber) − coreTemp) · 0.25f + coreTemp`, `thermalMultD =
  performanceCurve(practicalTemp)`.
* `getCurrentCPTemp` (0x1402adbe0): at the contact element, `(((c + 1) · T0 +
  T1) + (1 − c) · T2) · 0.33333334f` (0x1404afeb4). `getPracticalTemp`
  (0x1402ae140): the same as step's practicalTemp.
* `getIMO(out[3])` (0x1402addb0): per stripe 0..2 (immediate 3) the sum of
  elements 0..11 (immediate 12, not `elements`) as `T + sum`, then `·
  0.083333336f` (0x3daaaaab). The page's `tyreTempI/M/O`.
* Thermal keys (`Tyre::initCompounds`, 0x140282934..0x140282ba0), section
  `THERMAL_FRONT` / `THERMAL_REAR` (+`_n` like the compound): when the section
  exists `SURFACE_TRANSFER`, `PATCH_TRANSFER`, `CORE_TRANSFER`
  (patchCoreTransfer), `FRICTION_K`, `ROLLING_K`; VERSION > 4
  `INTERNAL_CORE_TRANSFER` and, when the key exists, `coolFactorGain =
  (COOL_FACTOR − 1.0f) · 0.000324f` (0x1404f8d78; prints `COOL FACTOR
  FINAL:%f`); VERSION > 5 `SURFACE_ROLLING_K`; `PERFORMANCE_CURVE`.
  Defaults — `TyreCompoundDef`'s ctor (0x14027d060): patch data as the
  model's ctor; `thermalFrictionK 0.03`, `thermalRollingK 0.5`,
  `thermalRollingSurfaceK 0` (`TyreData` +0x14..+0x1c).
* `Tyre::stepThermalModel` (0x140284ca0), groupings from the disassembly:
  `thermalInput = (sqrt(svX² + svY²) · ((D · load) · thermalFrictionK)) ·
  dynamicGripLevel`, · the surface's `gripMod` when `surfaceDef` is set
  (cleared at `Tyre::step`'s start, the hit's surface on contact).
  `_fdtest(thermalInput) > 0` (NaN, ∞) skips the rest. `pk = (ideal / pDyn −
  1) · pressureRRGain + 1`; `rolling = thermalRollingK`, `· pk` when `pDyn ≥
  0`. VERSION < 5: `thermalInput += rolling · ω · load · 0.001f`
  (0x1404abae0); VERSION > 5: `thermalInput += pk · surfaceRollingK · ω ·
  load · 0.001f` (pk whatever pDyn's sign). `addThermalInput(camber, pDyn /
  ideal − 1, thermalInput)`; VERSION > 4: `addThermalCoreInput(rolling · ω ·
  load · 0.001f)`; `TyreThermalModel::step(dt, ω, camber)`; then, when `PhysicsEngine::allowTyreBlankets`,
  `stepTyreBlankets` (0x140284f10: while `tyreBlanketsOn` (true after
  `Tyre::reset`) and under 10 km/h, `setTemperature(min(optimumTemp,
  blanketTemperature))`; above, blankets off).
* `[ADDITIONAL1]` (`initCompounds`): `BLANKETS_TEMP` (Tyre ctor 80),
  `PRESSURE_TEMPERATURE_GAIN` (Tyre ctor 0.16), `CAMBER_TEMP_SPREAD_K`.

Measured: the original's `pressureDynamic` at rest is 26.0014 (front) /
26.005 (rear) with gain 0.16 — the core 0.009 / 0.031 °C above the ambient
26; `assists.ini TYRE_BLANKETS=0`. **Ported whole** (`physics/tyre_thermal`,
2026-10-22) except the blankets: after a respawn the page's `tyreTempI/M/O`
and `tyreCoreTemperature` match the original bit for bit for 51 steps on all
four tyres (03-car-at-rest.md, nineteenth pass).

### Dirt: `Tyre::stepDirtyLevel(dt, speed)` (0x1402843d0)

Called by `addTyreForcesV10` right after `Fy`/`Fx` are written and before
`Mz = out.Mz`, with `speed = |effectiveRadius · angularVelocity|` (so its
scaling of `Mz` hits the value `Tyre::step` cleared, and is overwritten).
`surfaceDef` is read without a null check.

* `dirtyLevel < 5.0f` (0x141419708): `dirtyLevel = speed · DIRT_ADDITIVE ·
  0.03f (0x1404f8d80) · dt + dirtyLevel`.
* `DIRT_ADDITIVE == 0`: `dirtyLevel > 0` → `− speed · 0.015f (0x1404f8d7c)
  · dt`; below 0 → 0.
* `x = dirtyLevel · 0.05f` (0x1404abaec), `c = x > 1 ? 1 : (x ≥ 0 ? x : 0)`,
  `m = max over 0.8f (0x1404abaf8): 1 − c > 0.8 ? 1 − c : 0.8`; when `aiMult
  == 1`: `Mz, Fx, Fy *= m` (`m · field`).

Ported 2026-10-22; the page's `tyreDirtyLevel` matches after a respawn.

### Wheel spin: `updateAngularSpeed` (0x140284fa0), `updateLockedState` (0x140285070)

`updateLockedState`: when locked, it stays locked only if `|loadedRadius · Fx|
<= max(absOverride · brakeTorque, handBrakeTorque)` and `|ω| < 1` and not
driven; otherwise unlocked. `updateAngularSpeed`: `updateLockedState`; `ω +=
feedbackTorque / angularInertia · dt`; a sign change of ω against the previous
step sets `isLocked`; locked → ω = 0; `|ω| < 1` → `ω · 0.9`.
`stepRotationMatrix` only turns the visual wheel matrix (|ω| > 0.1, car not
sleeping). Driven wheels skip `updateAngularSpeed` here: the drivetrain sets ω.

**`stepRotationMatrix(dt)`** 0x140284b80 (read 2026-11-23, `ghidra_projects/
decomp/steprot.asm`): `car` (+0x640) not null, `|ω|` (+0x2fc, ANDPS) > 0.1
(0x1414196e0, COMISS/JBE) and not `Car::isSleeping` (0x1402745e0:
`framesToSleep < sleepingFrames`) → `localWheelRotation` (+0x5b8) =
`XMMatrixMultiply(createFromAxisAngle((1, 0, 0), dt · ω), localWheelRotation)`
(the axis-angle matrix in XMM0–3), then M41..M43 zeroed (0x140284c7e).
**`getFinalTyreRotation()`** 0x140280590: `XMMatrixMultiply(
localWheelRotation, worldRotation)`. Read by `Car::getPhysicsState`
(0x140270d70) per tyre: `tyreMatrix[i]` = that rotation (rows 1–3, M44)
with the hub matrix's translation (`ISuspension::getHubWorldMatrix`, vtable
+8), `suspensionMatrix[i]` = the hub matrix. Callers of stepRotationMatrix:
`Tyre::step` after `updateAngularSpeed` (not driven), `Drivetrain::step2WD`
on both driven tyres after their ω. Ported (`Tyre::stepRotationMatrix`,
`getFinalTyreRotation`, `Car::physicsStateTyreMatrix/SuspensionMatrix`);
nothing in the physics reads localWheelRotation.

## The track's physics surfaces

`TrackAvatar::initPhysics` → `processPhysicsNode(model)` (recursive over the
track kn5's node tree): every **Mesh** whose name parses with `std::stoi` to a
non-zero integer — the **sector id**, the name's leading digits (`NKUtils::
getSectorID`, a `wcstol`) — becomes a physics mesh (`addPhysicsMesh`); every
node whose name starts with `AC_` is set inactive. `addPhysicsMesh(mesh,
sector)`: the vertex positions **as stored in the mesh** (no node transform),
its u16 indices; the surface is `SurfacesManager::getSurface(upper-cased name)`;
a surface with `collisionCategory == 2` uses subspace `sector + 10000`;
`Track::addSurface` → `PhysicsCore::createCollisionMesh(verts, indices,
category = surface.collisionCategory, collide = 0x14, subspace)` →
`CollisionMeshODE`: copies, `dGeomTriMeshDataBuildSingle(data, verts, 12,
nverts, indices, nindices, 6)`, `dCreateTriMesh(getStaticSubSpace(subspace))`
— subspace 0 is the static space itself, any other a `dSimpleSpace` created
inside it on first use (`CREATING STATIC SUBSPACE AT INDEX:%d`).

`SurfacesManager::getSurface(name)`: every surface whose `KEY` occurs in the
name (`wstring::find`, anywhere) is collected; **exactly one** → it; none →
`ERROR: SURFACE NOT FOUND FOR OBJECT:%S`, several → `… CAN BE:` list (and a
deliberate crash when `enableCrash`). It returns the `SurfaceDef` **by value**
(0x1401af340). `loadSurfaceDefinitions` (0x1401afad0): `[SURFACE_n]` sections
from 0 with `KEY`, `FRICTION` → gripMod, `DAMPING`,
`DIRT_ADDITIVE`, `WAV`, `WAV_PITCH`, `BLACK_FLAG_TIME`, `IS_VALID_TRACK`,
`SIN_HEIGHT`, `SIN_LENGTH`, `IS_PITLANE`, `VIBRATION_GAIN`, `VIBRATION_LENGTH`;
`collisionCategory = 1`, `granularity = 0` set by the loader; each definition
replaces the whole map entry of its KEY (`surfaces[key] = def`, every field).

`SurfacesManager::SurfacesManager(TrackAvatar*)` (0x1401ae9b0), in order:
`surfaces` is a `std::map<std::wstring, SurfaceDef>` (so `getSurface` walks
the keys in `std::less<wstring>` order); `enableCrash = false`;
1. a built-in **`WALL`** entry, built on the stack: no wav, `wavPitchSpeed 0`,
   `gripMod 1.0f` (0x3f800000), `sectorID 0`, `dirtAdditiveK 0`,
   **`collisionCategory 2`**, `isValidTrack true`, `blackFlagTime`,
   `sinHeight`, `sinLength 0`, `isPitlane false`, `damping`, `granularity`,
   `vibrationGain 0`, `vibrationLength 1.5f` (0x3fc00000);
2. `loadSurfaceDefinitions("system/data/surfaces.ini")` — 1.16.4 has ROAD,
   GRASS, KERB, SAND there;
3. `loadSurfaceDefinitions(<track folder> + "/data/surfaces.ini")`, the track
   folder being `content/tracks/<track>` or, when the avatar's config (layout)
   string is not empty, `content/tracks/<track>/<config>`.
So a track's file overrides the system's KEY by KEY, and a WALL mesh name
(`category 2`, subspace `sector + 10000`) needs no file at all. Measured:
magione defines neither GRASS nor SAND, and the original's log.txt has no
`SURFACE NOT FOUND` for it.

Ray casts: `RayCaster::rayCast(from, dir)` → `PhysicsCore::rayCast` (0x1402cd070):
`dGeomRaySet(ray, from, dir)`, `dSpaceCollide2(ray, spaceStatic, best,
rayNearCallback)`; `rayNearCallback` (0x1402cd210) recurses into spaces, and
for two body-less geoms `dCollide(…, 1 contact)` keeping the hit with the
smallest depth (the first found when best < 0). Hit → `hasContact`, position,
normal, the geom's user data (the `CollisionMeshODE`, whose surface the tyre
gets through vtable +0x10).

## `BrakeSystem` (0x3f0)

Layout (acs.pdb): `frontBias` 0x0, `brakePowerMultiplier` 0x4,
`electronicOverride` 0x8, `handBrakeTorque` 0xc, `ebbInstant` 0x10, `discs`
0x18 (`BrakeDisc[4]`, 0x90 each: `t`, `coolTransfer`, `torqueK`,
`coolSpeedFactor`, `perfCurve`), `limitDown` 0x258, `limitUp` 0x25c,
`rearCorrectionTorque` 0x260, `car` 0x268, `brakePower` 0x270, `biasOverride`
0x274, `hasCockpitBias` 0x278, `biasStep` 0x27c, `ebbMode` 0x280,
`ebbFrontMultiplier` 0x284, `steerBrake` 0x288 (`isActive`, a
`DynamicController`), `hasBrakeTempsData` 0x2b8, `tempRunFile` 0x2c0,
`ebbController` 0x3c8.

**Constructor** (0x14026be20): `frontBias 0.7`, `brakePowerMultiplier 1.0`,
`electronicOverride 1.0`, `handBrakeTorque 0`, `ebbInstant 0.5`, `limitDown 0`,
`limitUp 1.0`, `rearCorrectionTorque 0`, `biasOverride −1.0`, `hasCockpitBias
true`, `biasStep 0.005`, `ebbMode Disabled`, `ebbFrontMultiplier 1.1`,
`steerBrake.isActive false`, `hasBrakeTempsData false`.

**`init(car)`** (0x14028d690): `brakePower = 2000`, `frontBias = 0.7`,
`brakePowerMultiplier = 1.0`, **`electronicOverride = 0`**, `loadINI(
"content/cars/<car>/data/")`; if `ctrl_ebb.ini` exists, `ebbController` from it
and `ebbMode = DynamicController`.

**`loadINI(dir)`** (0x14028d870), `brakes.ini` (through the car's config path):

| key | field |
|---|---|
| `[DATA] MAX_TORQUE` | `brakePower` |
| `[DATA] FRONT_SHARE` | `frontBias` |
| `[DATA] HANDBRAKE_TORQUE` | `handBrakeTorque` |
| `[DATA] COCKPIT_ADJUSTABLE` | `hasCockpitBias = (int != 0)` |
| `[DATA] ADJUST_STEP` | `biasStep = v · 0.01` (0x3c23d70a) |
| `[EBB]` present | `ebbMode = Internal`; `FRONT_SHARE_MULTIPLIER` → `ebbFrontMultiplier` when ≥ 1.1 (0x3f8ccccd), else 1.1 |
| `steer_brake_controller.ini` exists | prints `INITIALIZING STEER BRAKE`, `steerBrake.isActive`, its controller |
| `[TEMPS_FRONT]` → discs 0, 1; `[TEMPS_REAR]` → discs 2, 3: `TORQUE_K`, `PERF_CURVE` (curve), `COOL_TRANSFER`, `COOL_SPEED_FACTOR` | `hasBrakeTempsData` = whether the section exists (the rear's result is the one left) |
| `setup.ini [FRONT_BIAS] MIN`, `MAX` (if the section exists) | `limitDown = MIN · 0.01`, `limitUp = MAX · 0.01`; prints `Brake bias limits set to (%f , %f)` |

**`reset`** (0x14028e490): `biasOverride = −1`, every disc's `t = ambientTemperature`.

**`step(dt)`** (0x14028e640), first in `Car::stepComponents`:

```
bias = biasOverride != -1 ? biasOverride : frontBias
ebbMode Internal: front = load0 + load1, all = front + load2 + load3;
    if all != 0 and speed · 3.6 (0x1404acd78) > 10 (0x41200000):
        ebbInstant = clamp(front / all · ebbFrontMultiplier, 0, 1)
    else ebbInstant = frontBias
    bias = ebbInstant
ebbMode DynamicController: bias = ebbController.eval()
bias = clamp(bias, limitDown, limitUp)
t = (brakePower · brakePowerMultiplier) · max(controls.brake, electronicOverride)
tyres[0,1].inputs.brakeTorque = t · bias
tyres[2,3].inputs.brakeTorque = max(0, (1 − bias) · t − rearCorrectionTorque)
tyres[2,3].inputs.handBrakeTorque = controls.handBrake · handBrakeTorque
steerBrake.isActive: v = controller.eval(); v ≥ 0 → tyres[3].brakeTorque += v, else tyres[2].brakeTorque −= v
hasBrakeTempsData and tyres[0].aiMult <= 1 → stepTemps(dt)
tempRunFile open → saveTempsRunFame
electronicOverride = 0
```

`stepTemps(dt)` (0x14028e920), per disc: `brakeTorque *= perfCurve(t)`; `t +=
(ambient − t) · (speed · 3.6 · coolSpeedFactor + 1) · coolTransfer · dt`; `t +=
|angularVelocity| · brakeTorque · torqueK · 0.001 · dt`.

Measured input at rest: the original's page has `brake = 1`, `gas = 0`,
`clutch = 0`, `gear = 1` (neutral), `steerAngle = 0` on every step of both rest
runs — who sets `controls.brake` in the pits is not read yet.

## Placing the car: the spawn, `forceRotation`, `forcePosition`

**The spawn set** — `TrackAvatar::initRespawnPositionSet(set)` (0x1401cb8c0),
for set names such as `PIT` (log: `goToSpawnPosition PIT`): for n = 0, 1, …
the node `AC_<set>_<n>` (a stringstream: `"AC_"`, the set, `"_"`, n) is
looked up in the track model (Model vtable +0x28) until one is missing; for
each, a ray from its translation **+10 m** up (0x41200000), direction `(0,
−1, 0)`, length **100** (0x42c80000), through `Track::rayCast` (0x140278bb0 →
`PhysicsCore::rayCast(from, dir, length)` 0x1402cd1a0: the core's own ray —
`dCreateRay(0, 100)`, first contact, backface cull — with its length set,
then the shared `rayCast` 0x1402cd070); on a hit, **the node's local
`matrix` translation (M41..M43, Node +0x38..+0x40) becomes the hit point**.
The node is appended to `spawnPositions[set]`; Node +0xd8 = false.

`TrackAvatar::getSpawnPosition(set, index)` (0x1401c8200): the node's
**local `matrix`** (Node +0x8, not `matrixWS`); an index past the end prints
`ERROR: REQUESTING SPAWN SET %S POSITION:%u  BUT ONLY %d` and gives identity.

`CarAvatar::goToSpawnPosition(set)` (0x1400d3ae0): prints `goToSpawnPosition
%S`; the index from `CarRaceInfo::getSpawnPositionIndex`; `getSpawnPosition`;
`fuelLapEvaluator.setIgnoreLap(true)`; `CarAvatar::forcePosition(matrix)`
(0x1400d2f30): the local car (`guid == 0`) resets the pit stop state; then
queues onto the physics thread (lambda 0x1400d0440) with `dir = −(M31, M32,
M33)` and `pos = (M41, M42, M43)`:
`Car::forceRotation(dir)`, `Car::forcePosition(pos, true)`,
`setDamageLevel(0)`, `resetSuspensionDamageLevel`. In the measured runs
log.txt prints `goToSpawnPosition PIT` twice.

**`Car::forceRotation(dir)`** (0x140270040): the matrix, rows (row-vector
convention): `right = normalize(dir × (0, 1, 0)) = normalize((−dir.z, 0,
dir.x))` (written as `(y·0 − z, z·0 − x·0, x − y·0)`, the sqrt skipped when
0), `up = (0, 1, 0)`, `back = −dir`, translation 0 — not re-orthogonalised
when `dir` has a y component; `body->setRotation`, `fuelTankBody->setRotation`;
every suspension's `attach()` (vtable +0x40); `body->stop`,
`fuelTankBody->stop`.

**`Car::forcePosition(pos, invalidateLap)`** (0x14026fe10):
`pos.y += RaceEngineer::getBaseCarHeight() + 0.01f` (0x3c23d70a);
`Car::reset` (0x1402758e0: `hasGridPosition false`, water 60, `framesToSleep
50`, penalties 0, `fuel = requestedFuel`, KERS/ERS reset, collisions on);
`body->stop`; `body->setPosition(pos)`; `fuelTankBody->setPosition(
body->localToWorld(fuelTankPos))`; every suspension's `stop()` (+0x98) and
`attach()` (+0x40) — the hub back to `body->localToWorld(basePosition)` with
the body's rotation, the joints kept; `Drivetrain::reset`;
`BrakeSystem::reset`; every `Tyre::reset`; **`Drivetrain::setCurrentGear(1,
true)`** — neutral; `TimeTransponder::invalidate` when asked; the
`evOnForcedPositionCompleted` handlers; `body->stop`, `fuelTankBody->stop`;
`framesToSleep = 50`; `SplineLocator::reset`.

**`RaceEngineer::getBaseCarHeight()`** (0x14027ba00): `max(−(suspension[0]
.getBasePosition().y − tyres[0].data.radius), −(suspension[2]
.getBasePosition().y − tyres[2].data.radius))` — the higher of the front
and rear axle's wheel radius below the body's origin.

**Who calls it, and why twice.** `goToSpawnPosition` has 22 callers
(`ghidra_projects/decomp/spawn/refs.txt`); in an offline practice the two in
the log are:

1. `Sim::addCar` (0x1401978a0): the `CarAvatar` is built, its `PIT` and `START`
   spawn indices set to its place in `Sim::cars`, then
   `goToSpawnPosition("PIT")`, then the object is added and **`evNewCarLoaded`**
   fires — the event that hands the car to `SharedMemoryWriter` (whose first
   page comes 300 calls later, acs.md).
2. `CarAvatar::onNewSession` (0x1400d91c0), run by the `OnNewSessionEvent`
   handler (lambda `a91698bf`, 0x1400d09a0): `goToSpawnPosition(session's
   spawnSet)` — `PIT` for the practice measured — then, queued on the physics
   thread (lambda `0d49ab5f`, 0x1400d04c0), `TimeTransponder::reset` on the
   car's transponder (`Car` +0x1168 → +0x1f8).

Both requests are queued onto the physics thread before the engine runs:
log.txt prints both `goToSpawnPosition PIT` (lines 910, 937 in
`captures/orig_start5.log.txt`) before `STARTING PHYSICS ENGINE` (1234), and
`RESET PHYSICS TIMER` follows at 1236 (the drive thread's clock jumps to
`ksGetTime()`). So no step runs between the two spawns. The measured start
looked like that of a car resting before its landing only because our body
kept `TOTALMASS` for its first second (`updateBodyMass` above); with the body
mass as `Car::Car` sets it, steps between the spawns change nothing
(docs/research/03-car-at-rest.md, ninth pass).

So the original's car starts at the ground under the pit node, its body
origin `max(radius − baseY) + 0.01` m above it, level (`up = (0, 1, 0)`),
every velocity zero, in neutral — not dropped.

## Joints and the core: folded code

* `PhysicsCore::createBumpJoint` (IPhysicsCore +0x30, 0x14039a0b0) is
  `33 c0 c3` — `xor eax, eax; ret`, identical-code-folded with the CRT's
  `_wsetargv`. `Suspension::attach` stores its null in `bumpStopJoint`
  (0x90): no bump-stop joint exists. The bump stops are the forces of
  `Suspension::step`.
* `PhysicsCore::createDistanceJoint` (0x1402cc190): `dJointCreateDBall`,
  `dJointAttach(body1, body2)`, anchors 1 and 2, `dJointGetDBallDistance`
  kept in a `DistanceJointODE` (0x18: vtable, dJointID +0x8, distance +0x10).
* `PhysicsCore::createFixedJoint` (0x1402cc2a0): `dJointCreateFixed`,
  `dJointAttach(a, b)`, `dJointSetFixed`; a `FixedJointODE` (0x10). The fuel
  tank's: `createFixedJoint(fuelTankBody, body)` (`initCarData`,
  0x140273962).
* `setERPCFM` of `DistanceJointODE`, `FixedJointODE` and `BallJointODE` is
  one function (0x1402cd5a0): `dJointSetBallParam(j, 13 (ERP), erp)` when
  erp > 0, `dJointSetBallParam(j, 8 (CFM), cfm)` when cfm > 0 — the Ball
  setter on every joint type (the erp/cfm fields sit at the same offsets in
  dxJointBall, DBall and Fixed).
* `Suspension::stop` is `SuspensionStrut::stop` (0x1402c6b20, folded):
  `hub->stop(…)` by a tail jump.

## `SteeringSystem` (0x40)

Layout (acs.pdb): `linearRatio` 0x0 (float), `car` 0x8, `has4ws` 0x10,
`ctrl4ws` 0x18 (`DynamicController`).

**`init(car)`** (0x1402b80d0): `linearRatio = 0.003f` (immediate 0x3b449ba6
at 0x1402b80ff — a constant; car.ini's `[CONTROLS] LINEAR_STEER_ROD_RATIO`
goes to `Car::steerLinearRatio` 0x17c, not here); `car = car`; when the car's
data has `ctrl_4ws.ini`: prints `Initializing 4ws`, builds `ctrl4ws` from it,
`has4ws = true`.

**`step(dt)`** (0x1402b81b0), in `stepComponents` after `ERS::step`, before
`AutoBlip::step`:

1. suspension 0 and 1 (front): `setSteerLengthOffset(−(car.finalSteerAngleSignal
   · linearRatio))` (ISuspension +0x28; MULSS then XORPS with the sign mask) —
   **every step**, so the steer links are reseated at the current pose each
   step even with the wheel centred;
2. `has4ws`: `v = DynamicController::eval(ctrl4ws)`; suspension 2 and 3:
   `setSteerLengthOffset(v)`.

`Car::step` 7a (0x140276250): `finalSteerAngleSignal (Car+0x8) = (steerLock
(0x174) · controls.steer (0x16c)) / steerRatio (0x178)` — MULSS then DIVSS;
`_fdtest > 0` (infinite or NaN) → 0. `steerLock`, `steerRatio` from
`[CONTROLS] STEER_LOCK`, `STEER_RATIO` (`Car::initCarData`).

Ported in `physics/steering.cpp` and `Car::step`; the 4WS controller is not.

## `AntirollBar` (0x48)

Layout (acs.pdb): `carBody` 0x0 (`IRigidBody*`), `hubs[2]` 0x8
(`ISuspension*`), `ctrl` 0x18 (`DynamicController`, 0x28), `k` 0x40 (float).
`Car::antirollBars[2]`: [0] front, [1] rear.

| function | address | what it does |
|---|---|---|
| ctor | 0x14026bd30 | `carBody = 0`, the controller's ctor, `k = 0` |
| dtor | 0x1402bb600 | the controller's dtor |
| `init(body, hubs)` | 0x1402bb610 | `carBody = body`, `hubs = hubs[0], hubs[1]`, `k = 0` |
| `step(dt)` | 0x1402bb640 | below |

**`Car::buildARBS`** (0x14026f750; in `Car::Car` after `EDL::init`, before
`ABS::init`): reads `suspensions.ini` through `getConfigPath`; `init` the
front bar with suspensions 0, 1 and the rear with 2, 3; `k = [ARB] FRONT` and
`[ARB] REAR` (`INIReader::getFloat`); then, when `ctrl_arb_front.ini` /
`ctrl_arb_rear.ini` exists in the car's data, prints `Loading front ARB
controller from: %S` and builds a `DynamicController` from it into `ctrl`
(the rear the same; its print not taken down). Setup items `ARB_FRONT`,
`ARB_REAR` and the `_NMM` ones write `k` (the `initItems` table below).

**`step(dt)`** (0x1402bb640, from the disassembly):

1. `if ctrl.ready: k = DynamicController::eval(ctrl)`.
2. Only when `0 < k`:
3. `p0`, `p1` = the translation (+0x30..+0x38) of each hub's
   `getHubWorldMatrix()` (ISuspension +0x8);
4. `l0`, `l1` = `carBody->worldToLocal(p0 / p1)` (+0x58);
   `d = l1.y − l0.y`;
5. `up` = `carBody->getWorldMatrix()` (+0x48) row 2 (+0x10..+0x18),
   normalised: `len = sqrt((y·y + x·x) + z·z)`, `1.0f / len` times each,
   skipped when `len == 0`;
6. `hubs[0]->addForceAtPos((up.x · d) · k, …, p0, false, false)` (ISuspension
   +0x18);
7. `carBody->addLocalForceAtLocalPos((0, −(d · k), 0), l0)` (+0xf0);
8. `hubs[1]->addForceAtPos((up.x · −d) · k, …, p1, false, false)`;
9. `carBody->addLocalForceAtLocalPos((0, d · k, 0), l1)`.

Stepped in `stepComponents` right after `Drivetrain::step`, every bar.
Ported in `physics/antiroll_bar.cpp`; the controller is not.

## `Drivetrain` (0x648) — in **double**

Layout (acs.pdb), the fields the step uses: `finalRatio` 0x4 (float); six
`GearElement` (0x18: `velocity`, `inertia`, `oldVelocity`, all double):
`engine` 0x8, `drive` 0x20, `outShaftL` 0x38, `outShaftR` 0x50, `outShaftLF`
0x68, `outShaftRF` 0x80; `gears` 0x98 (`SGearRatio`: double `ratio`, name);
`rootVelocity` 0xb0; `clutchOpenState` 0xb8; `ratio` 0xc0 (double);
`diffPowerRamp`, `diffCoastRamp`, `diffPreLoad` 0xc8–0xd0; `diffType` 0xd4
(`LSD` 0, `Spool` 1); `cutOff` 0xd8; `acEngine` 0xe0 (`Engine`);
`clutchMaxTorque` 0x4d0 (double); `totalTorque` 0x4d8; `awdFrontShare` 0x4dc;
the AWD `DifferentialSetting`s 0x4e0–0x500; `currentClutchTorque` 0x538; `car`
0x578; `tractionType` 0x580 (`RWD` 0, `FWD` 1, `AWD` 2, `AWD_NEW` 3);
`currentGear` 0x584; `lastRatio` 0x588; `tyreLeft`, `tyreRight` 0x590, 0x598;
`gearRequest` 0x5a0; `gearUpTime`, `gearDnTime`, `autoCutOffTime`,
`validShiftRPMWindow`, `controlsWindowGain` 0x5c0–0x5e0;
`wheelTorqueGenerators` 0x5e8; `controllers` 0x620; `clutchInertia` 0x640;
`locClutch` 0x644.

**Constructor** (0x14026d870): every element 0, `finalRatio 1`, `diffType LSD`,
`awdFrontShare 0.1`, `gearRequest.timeout 200`, `requestedGear −1`,
`downshiftProtection.lockN true`, `clutchInertia 1.0`, `locClutch 1.0`.

**`init(car)`** (0x140266dc0): `Engine::init`; `lockCounter[]`, `totalTorque`,
`rootVelocity` 0, `clutchOpenState false`, `ratio 12`, `diffPowerRamp 0.7`,
`diffCoastRamp 0.2`, `diffPreLoad 0`, `gearUpTime 0.1f`, `gearDnTime 0.15f`,
`awdFrontShare 0.3`, `engine.inertia = drive.inertia = 0.01f`, `tractionType
RWD`, `currentGear 0`, `finalRatio 4`, tyreLeft/Right = tyres 2, 3, **their
`outShaft` inertias = the tyres' `data.angularInertia` now** (the compound of
`Tyre::init`, 0 — a later compound change does not reach them), `cutOff 0`,
`lastRatio −1`; `loadINI(data dir)`; KERS / ERS torque generators;
`initControllers`.

**`loadINI`** (0x140267440), drivetrain.ini: `[HEADER] VERSION`; `[DAMAGE]
RPM_WINDOW_K` → `damageRpmWindow` (VERSION > 1); gears `addGear("R",
GEAR_R)`, `addGear("N", 0)`, then `GEAR_1 … GEAR_<COUNT>` (so index 0 is R, 1
is N); `[GEARS] FINAL`; `[DIFFERENTIAL] POWER`, `COAST`, and when both ≥ 1:
`diffType = Spool` (`Activating differential spool code`); `PRELOAD`;
`[TRACTION] TYPE` FWD (tyres 0, 1 driven, their inertias) / RWD (tyres 2, 3
driven) / AWD (`[AWD] FRONT_SHARE · 0.01`, the three differentials,
`CENTRE_…`, all four shafts) / `[AWD2]` → AWD_NEW (…); none → `ERROR:
TRACTION TYPE NOT FOUND`; `[GEARBOX] CHANGE_UP_TIME`, `CHANGE_DN_TIME` (·
0.001f; 0 → 0.1, 0.15), `AUTO_CUTOFF_TIME` (· 0.001 double),
`SUPPORTS_SHIFTER`, `[DOWNSHIFT_PROTECTION]` (when no shifter), `[CLUTCH]
MAX_TORQUE` (0 → 450), `VALID_SHIFT_RPM_WINDOW` (0 → 500),
`CONTROLS_WINDOW_GAIN`, **`[GEARBOX] INERTIA` → `clutchInertia` and
`drive.inertia`** (only when non-zero).

**`step(dt)`** (0x14026b130): the four output shafts' `oldVelocity =
velocity`; `locClutch = powf(controls.clutch, 1.5f)`; `currentClutchTorque =
0`; `stepControllers`; RWD/FWD → `step2WD`, AWD → `step4WD`, AWD_NEW →
`step4WD_new`.

**`step2WD(dt)`** (0x1402694e0), from the disassembly (`dt` widened to double
where it meets a double):

```
gear request: a pending up/down past its timeout → currentGear = requestedGear; else timeAccumulator += dt
ratio = (double)finalRatio · gears[currentGear].ratio
engine.inertia = (double)acEngine.inertia
each wheel torque generator: t = gen() · 0.5f, added to both tyres' feedbackTorque
lastRatio != ratio → reallignSpeeds(dt); lastRatio = ratio
gas = cutOff > 0 ? (cutOff -= dt, 0) : controls.gas
Engine::step({gas, 0, 0, rpm = (float)engine.velocity · 0.15915507f · 60}, dt)
clutchOpenState = locClutch < 1 ? true
                : engine.velocity == 0 ? rootVelocity != 0
                : |rootVelocity / engine.velocity − 1| >= 0.1
I = ratio == 0 ? engine.inertia
  : (outL.inertia + drive.inertia + outR.inertia [+ LF + RF for AWD]) / |ratio²| + clutchInertia + engine.inertia
Iw = getInertiaFromWheels()        (ratio 0: outL + drive + outR; else |ratio²|·(clutchInertia [+ engine.inertia when closed]) + drive + outL + outR)
fb = (double)(tyreRight.feedbackTorque + tyreLeft.feedbackTorque)      (float sum)
clutch open:
    c = (engine.v − root) / (|engine.v − root| + 4.0) · (double)locClutch · clutchMaxTorque
    currentClutchTorque = (float)(−c)
    ratio 0:  engine.v += outTorque / engine.inertia · dt; root = engine.v
              d = fb / Iw · dt; drive.v += d; outR.v += d; outL.v += d
    else:     engine.v += (−c + outTorque) / engine.inertia · dt
              r = dt · (c / (I − engine.inertia)); root += r; accelerateDrivetrainBlock(r / ratio, true)
              d = dt · (fb / Iw); root += d · ratio; drive.v += d; outR.v += d; outL.v += d
clutch closed:
    ratio 0:  root += outTorque / I · dt; d = fb / Iw · dt; drive.v += d; outR.v, outL.v += d
    else:     r = dt · (outTorque / I); root += r; accelerateDrivetrainBlock(r / ratio, true)
              d = dt · (fb / Iw); root += d · ratio; drive.v += d; outR.v, outL.v += d
(AWD: d · 0.5 · 2 into the front shafts as well)
LSD: T = (double)locClutch · outTorque, or −(−c) = c when the clutch torque is non-zero
     T = T > 0 ? |ratio| · (powerRamp · T) : |(|ratio| · (coastRamp · T))|;  T += preload
     s = −((L − R) / (|L − R| + 0.01f) · T)
     if |L − drive.v| >= 0.1f or |(double)(fbR − fbL)| > T:
         L += dt · (s / outL.inertia · 0.5);  R −= the same
         k = dt · ((double)(fbR − fbL) / outR.inertia · 0.5);  L −= k;  R += k
     else L = R = drive.v
Spool: L = R = drive.v
both driven tyres isLocked:
     if |(|ratio| · outTorque)| > (double)(Σ absOverride·brakeTorque + handBrakeTorque, float) or speed > 1.0f:
         both tyres isLocked = false
     else if clutchOpenState: root = drive.v = outL.v = outR.v = 0
tyres present and not AWD_NEW: clutch closed → engine.v = root;
     |drive.v − root / ratio| > 0.5 → "NOT GOOD, WE ARE STUFFED %f expected %f";
     tyreLeft.angularVelocity = (float)outL.v; tyreRight = (float)outR.v; stepRotationMatrix both
totalTorque = ratio == 0 ? |(float)outTorque · locClutch|
            : |(|(float)ratio| · ((float)outTorque · locClutch)) − (fbL + fbR)|
T = (float)((double)locClutch · outTorque · gears[currentGear].ratio)
rear suspension AXLE (suspensionTypeR == 2): body.addLocalTorque((0, 0, T · axleTorqueReaction));
     rigidAxle.addLocalTorque((0, 0, −(T · k))); torqueModeEx == reactionTorques: (−T, 0, 0) into the
     body (axleTorqueReaction == 0) or the axle
else torqueModeEx == reactionTorques and neither driven tyre locked: for the two driven
     wheels, body.addTorque(hub matrix row 1 · −T · 0.5)
```

Constants: 0.15915507f (0x1404f67d0), 60 (0x1404b4d30), 4.0 (0x1404c8108),
0.1 (0x1404abb10), 0.01f and 0.1f as doubles (0x1404c7e98, 0x1404f67e0), 0.5
(0x1404abb18), 2.0 (0x1404bb938). `torqueModeEx` is set to `original` in
`Car::Car`; no other writer has been found.

`accelerateDrivetrainBlock(a, useShare)` (0x1402664c0): `drive.v += a`; AWD:
the share split (`awdFrontShare` or 0.5) · 2 into the front and rear shafts;
else `outR.v += a`, `outL.v += a`. `reallignSpeeds` (0x140269100): ratio ≠ 0 →
root = drive.v · ratio (locClutch ≤ 0.9f) or the inertia-weighted blend;
`accelerateDrivetrainBlock((float)(root / ratio − drive.v), false)`; clutch
closed → engine.v = root. `reset` (0x140269280): `clutchOpenState true`, every
velocity 0, no gear request, `Engine::reset`. `getEngineRPM` = `(float)
engine.velocity · 0.15915507f · 60`.

**Measured at rest** (both rest runs): the rear, driven wheels' `angularVelocity`
is exactly 0 on two thirds of the steps (4430 of 6643, 4443 of 6666), the two
wheels on the same steps — the "both locked" branch zeroing them; otherwise
up to ±0.016 rad/s.

## `Engine` (0x3e8)

Layout (acs.pdb): `data` 0x8 (`acEngineData`: `powerCurve`, `coastCurve`,
`coast2` +0x100, `coast1` +0x104, `coast0` +0x108, `useCoastCurve`, `minimum`
+0x110, `limiter`, `limiterCycles`, `overlapFreq`, `overlapGain`,
`overlapIdealRPM`), `status` 0x130 (`outTorque`, `externalCoastTorque` double,
`turboBoost`, `isLimiterOn`), `coastTorqueMultiplier` 0x148, `limiterMultiplier`
0x14c, `fuelPressure` 0x150, `bov`, `turbos`, `isEngineStallEnabled` 0x170,
`starterTorque`, `rpmDamageThreshold`, `restrictor` 0x17c, `p2p`, the
generators, `lastInput` 0x1dc (`SACEngineInput`: gasInput, carSpeed,
altitude, rpm), `defaultEngineLimiter`, `inertia` 0x1f0, `limiterOn`,
`electronicOverride` 0x1f8, the power/torque maxima, `throttleResponseCurve`,
`…Max`, `…MaxRef`, `gasUsage`, `lifeLeft` 0x320, the damage fields,
`bovThreshold`, `car`, `turboControllers`, `gasCoastOffset`,
`gasCoastOffsetCurve`, `coastSettingsDefaultIndex`, `coastEntryRpm`.

**Constructor** (0x1402852b0): `fuelPressure 1.0`, `isEngineStallEnabled
false`, `starterTorque 20`, `inertia 1.0`, `electronicOverride 0`,
`maxPowerW_Dynamic −1`, `throttleResponseCurveMaxRef 6000`, `bovThreshold 0.2`,
the rest 0. **`init`** (0x140285e10): stall off, `limiterMultiplier =
coastTorqueMultiplier = electronicOverride = 1`, `limiterOn 0`, `loadINI`,
`reset` (`lifeLeft = 1000`, the turbos reset), `precalculatePowerAndTorque`,
`restrictor = 0`.

**`loadINI`** (0x140286100), engine.ini (prints `Loading engine file %S`,
`VERSION=%d`): `[HEADER] POWER_CURVE` (a lut) → `powerCurve`; `[ENGINE_DATA]
MINIMUM` (0 → 1000); `[HEADER] COAST_CURVE`: `FROM_COAST_REF` →
`loadCoastSettings([COAST_REF])` (0x140285ea0: `RPM`, `TORQUE`,
`NON_LINEARITY` = n; `coast1 = −(TORQUE / ((1 − n) · RPM − minimum))` (0 when
the divisor is 0), `coast2 = TORQUE / (n · RPM)²` (0 when n · RPM is 0); prints
`GENERATING COAST CURVE PARAMETERS…`, `COAST CURVE EXAMPLE`); other values: the
`[COAST_DATA]` / `[COAST_CURVE]` paths (not read yet); `INERTIA`; `LIMITER` →
`defaultEngineLimiter` and `data.limiter`; `LIMITER_HZ` → `limiterCycles =
(1000 / hz) / 3` (integer; 0 → 50); `[COAST_SETTINGS]`; `[TURBO_n]`
(`LAG_DN`, `LAG_UP`, `MAX_BOOST`, `REFERENCE_RPM`, `GAMMA`, `WASTEGATE`,
`COCKPIT_ADJUSTABLE`); `[OVERLAP] FREQUENCY`, `GAIN`, `IDEAL_RPM`; the
`throttle.lut` file → `throttleResponseCurve`; `rpmDamageThreshold =
defaultEngineLimiter · 1.05f`, `rpmDamageK 10` when there is a limiter; `[DAMAGE]
TURBO_BOOST_THRESHOLD`, `TURBO_DAMAGE_K`, `RPM_THRESHOLD`, `RPM_DAMAGE_K`; `[BOV]
PRESSURE_THRESHOLD`; `ctrl_turbo<n>.ini`, `ctrl_wastegate<n>.ini`;
`[PUSH_TO_PASS]`; `[THROTTLE_RESPONSE] RPM_REFERENCE`, `LUT`.

**`step(input, dt)`** (0x1402880e0):

```
lastInput = input; lastInput.gasInput = getThrottleResponseGas(gas, rpm)
p2p.enabled → stepP2P
gasCoastOffset > 0: o = gasCoastOffset · clamp((rpm − minimum) / coastEntryRpm, 0, 1);
                    gas = clamp((1 − o) · gas + o, 0, 1)
limiter != 0 and limiter · limiterMultiplier < rpm → limiterOn = limiterCycles
limiterOn > 0 → gas = 0, limiterOn −= 1
lifeLeft <= 0 → fuelPressure = 0
gas = electronicOverride · gas; gasUsage = gas
P = powerCurve(rpm)
C = coast1 != 0 ? (rpm − minimum) · coast1 : 0
stepTurbos; turboBoost != 0 → P = P · (turboBoost + 1)
coast2 != 0 → C −= (rpm − minimum)² · coast2 · sign(rpm)
coast generators → C += Σ
rpm <= minimum → C = 0, externalCoastTorque = 0
bov, the turbo and rpm damage (· 0.003f · mechanicalDamageRate)
air = PhysicsEngine::getAirDensity() · 0.82630974f   (getAirDensity = 1.2922f − 0.0041f · ambientTemperature)
restrictor > 0 → air = max(0, air − restrictor · rpm · 1e-4f · gas)
outTorque = (double)(((P − C) · gas + C) · air)
fuelPressure > 0:
    rpm >= minimum: overlapGain != 0 → outTorque += (double)((float)(sin(physicsTime · 0.001 ·
                    overlapFreq · rpm · k) · 0.5 − 0.5) · |rpm − overlapIdealRPM| · overlapGain)
    rpm < minimum:  stall disabled → outTorque = max(outTorque, 15.0)
                    stall enabled → rpm · −0.01f, or starterTorque while GetAsyncKeyState(8)
fuelPressure < 1 → outTorque = (outTorque − rpm · −0.01) · fuelPressure + rpm · −0.01
torque generators → outTorque += Σ
isLimiterOn = limiterOn != 0; non-finite → "!_finite(output->outTorque) : %f"
electronicOverride = 1; maxPowerW_Dynamic = max(…, rpm · outTorque · 0.10472)
```

`getThrottleResponseGas(gas, rpm)` (0x140285b90): no throttle curves → gas;
only `throttleResponseCurve` → `clamp(curve(gas · 100) · 0.01, 0, 1)`; both →
the two clamped, blended by `clamp(rpm / throttleResponseCurveMaxRef, 0, 1)`.

**At idle** (gas 0, neutral, clutch open): below `minimum` the torque is at
least 15 N·m; above it, only the coast term (`(rpm − minimum) · coast1 ·
air`, negative) — the rpm saws just above `minimum`. Measured: the original's
`rpms` 849–852, mean 850.09 (lotus_elise_sc, `MINIMUM=850`).

## The steer link's toe: `Suspension::setSteerLengthOffset(offset)` (0x1402c3290)

Called by the constructor after `attach()` (with `baseCarSteerPosition =
dataRelToBody.carSteer` just before, and `offset = 0`) and by the steering.
From the disassembly:

```
side = refPoint.x > 0 ? 1.0f : (refPoint.x < 0 ? -1.0f (0x1404abb9c) : 0)   (dataRelToWheel.refPoint, +0xf8)
dataRelToBody.carSteer.x = ((damageDirection(+0x1f4) · damageAmount(+0x1f0) + offset)
                            + side · toeOUT_Linear(+0x28)) + baseCarSteerPosition.x
dataRelToBody.carSteer.y, .z = baseCarSteerPosition.y, .z
core->reseatDistanceJointLocal(joints[4], dataRelToBody.carSteer, dataRelToWheel.tyreSteer)   (IPhysicsCore +0x50)
```

`PhysicsCore::reseatDistanceJointLocal(j, a, b)` (0x1402cd480): `anchor1 =
dBodyGetRelPointPos(body0, a)`, `anchor2 = dBodyGetRelPointPos(body1, b)`,
`dJointSetDBallAnchor1/2`, then **`dJointSetDBallDistance(j, j->distance)`**
(the length stored at creation; a function upstream ODE 0.13.1 does not have —
third_party/ode/OPENASETTO_CHANGES.md). The car-side end moves by the toe, the
link keeps its length: the wheel turns. Measured: lotus_elise_sc's rear
`TOE_OUT=0.0003` turns the rear wheels ±0.0022 rad — the original's
`tyreContactHeading` and ours agree to 1e-4 with it (docs/research/03-car-at-rest.md).

## The setup at session start

The player's car does not start with the values the car's data gives: the
setup screen, built when the session loads, passes every item of the car's
`data/setup.ini` through an integer spinner and writes the result back. That
is where the original's camber at rest comes from. Measured: log.txt of the
rest runs prints `Setup change for Car: lotus_elise_sc [0] Changing: CAMBER_LF
from 0.012217 to 0.010472`, `CAMBER_LR from 0.034906 to 0.031416`,
`PRESSURE_LF from 25.000000 to 26.000000`.

### `SetupItem` (0x88; ctor 0x1402cb170)

`name`, `connectedFloat` (a `float&` into the car), `units`, `multiplier`,
`newValue`, `attached`, `onValueChanged`, `labelMultiplier`. The ctor:
`newValue = *connectedFloat / multiplier` (`DIVSS`, 0x1402cb23e).

### `SetupManager::init(car)` (0x140289290), `initItems(attached)` (0x140289570)

`init` calls **`initItems(false)`** (`XOR EDX,EDX`, 0x1402892c9), then `car.ini
[RULES] MIN_HEIGHT` → `checkRules`, `minimumHeight_m`. `initItems` creates the
items in this order — target, multiplier, labelMultiplier, units (constants
decoded from their bit patterns):

| item | target | multiplier | labelMult |
|---|---|---|---|
| `ARB_FRONT`, `ARB_REAR` (`N/m`) | `antirollBars[0/1].k` | 1.0 | 1.0 |
| `ARB_FRONT_NMM`, `ARB_REAR_NMM` (`N/mm`) | `antirollBars[0/1].k` | 1000.0 (0x447a0000) | 1.0 |
| `WING_n` (`deg`), one per `aeroMap.wings[n]` (`Wing`, 0x310) | `status.angle` (+0x25c), or `status.inputAngle` (+0x260) when `data.hasController` (+0x240) | 1.0 | 1.0 |
| `DIFF_POWER`, `DIFF_COAST` (`%`), `DIFF_PRELOAD` (`Nm`) — only when `!Drivetrain::hasDynamicControllers` | `drivetrain.diffPowerRamp`, `diffCoastRamp`, `diffPreLoad` | 0.01 (0x3c23d70a), 0.01, 1.0 | 1.0 |
| `FRONT_/REAR_/CENTER_DIFF_POWER`, `_COAST` (`%`), `_PRELOAD` (`Nm`) | `drivetrain.awd{Front,Rear,Center}Diff.{power,coast,preload}` | 0.01, 0.01, 1.0 | 1.0 |
| `AWD_FRONT_TORQUE_DISTRIBUTION` (`%`) | `drivetrain.awdFrontShare` | 0.01 | 1.0 |
| `PRESSURE_LF/RF/LR/RR` (`psi`) | `tyres[i].status.pressureStatic` | 1.0 | 1.0 |
| `BRAKE_POWER_MULT`, `FRONT_BIAS` (`%`) | `brakeSystem.brakePowerMultiplier`, `frontBias` | 0.01, 0.01 | 1.0 |
| per wheel, LF RF LR RR: `DAMP_FAST_BUMP_x`, `DAMP_BUMP_x`, `DAMP_FAST_REBOUND_x`, `DAMP_REBOUND_x` | the suspension's `getDamper()` (+0x60) +0xc, +0x8, +0x4, +0x0 | 1.0 | 1.0 |
| `BUMP_STOP_RATE_x`, `SPRING_RATE_x` (`N/mm`), `PROGRESSIVE_SPRING_RATE_x` | ISuspension `bumpStopRate` 0x10, `k` 0x8, `progressiveK` 0xc | 1000.0 | 1.0 |
| `ROD_LENGTH_x` | `rodLength` 0x24 | 1e-4 (0x38d1b717) | 1.0 |
| **`CAMBER_x`** (`deg`) | `staticCamber` 0x18 | **−0.0017453292 (0xbae4c388) for LF, LR; +0.0017453292 (0x3ae4c388) for RF, RR** | **0.1 (0x3dcccccd)** |
| `TOE_OUT_x` | `toeOUT_Linear` 0x28 | 1e-5 (0x3727c5ac) | 1.0 |
| `PACKER_RANGE_x` (`mm`) | `packerRange` 0x2c | 0.001 (0x3a83126f) | 1.0 |
| `*_HF` / `*_HR`: the damper, spring, rod and packer set — only when `heaveSprings[0/1].isPresent` | `heaveSprings[0/1].*` | as the wheels' | 1.0 |
| `INTERNAL_GEAR_n` per gear (only when the drivetrain has gears; `gearSettings` resized to the count, each set to the gear's ratio as float; an `onValueChanged` lambda; **attached = true**) | `gearSettings[n]` | 1.0 | 1.0 |
| `FINAL_RATIO` (**attached = true**) | `drivetrain.finalRatio` | 1.0 | 1.0 |
| `ENGINE_LIMITER`, `COAST_TORQUE_MULT` | `Engine::limiterMultiplier` (+0x14c), `coastTorqueMultiplier` (+0x148) | 0.01 | 1.0 |
| `FF_GAIN` (`%`), `STEER_ASSIST` | `car.userFFGain`, `car.steerAssist` | 1.0, 0.01 | 1.0 |

### `SetupManager::step(dt)` (0x14028d090) — every physics step

Called from `Car::stepComponents` after `CarColliderManager::step`. For every
item (`std::_For_each`, lambda at 0x140288b20): `v = newValue · multiplier`;
**if `attached` and `v != *connectedFloat`**: `waitTime = maxWaitTime`,
`printf("Setup change for Car: %S [%d] Changing: %S from %f to %f\n")`,
`*connectedFloat = v`, `onValueChanged(item)` if set (the `std::function` at
item +0x60, called through its callable's vtable +0x10 with `&item`). Then the rules check
(`checkRules`, `waitTime`, `isSetupRespectingRules` → `RaceEngineer::evalRideHeight`
against `minimumHeight_m`).

**The items with an `onValueChanged`** (every `operator=` onto
`onValueChanged` in `initItems`, 0x140289570) — three lambdas:

| item | lambda | its `_Do_call` | what it does |
|---|---|---|---|
| `TOE_OUT_LR` | `9e268089de1929c8defee489cd2e1760` | 0x140288f00 | `car->suspensions[2]` (vector at Car+0x2c88, element +0x10) → ISuspension vtable +0x28 `setSteerLengthOffset(0.0f)` |
| `TOE_OUT_RR` | `643ff623e989af34b15064dd5501c8a2` | 0x140288ee0 | the same on `suspensions[3]` (+0x18) |
| `INTERNAL_GEAR_n` | `c6e5c16161e19af8f01f2216d281b893` | not read | captures the Sim and the gear index; gearbox, not ported |

The front toe items have none: `SteeringSystem::step` reseats the front
links every step. The rear links are reseated **only** here — at session
start, when the setup screen's value is written (it differs from the
data's in the last bits even when the log prints the same number). Without
it the rear anchors keep their construction values and step 0 after a
respawn differs (03-car-at-rest.md, sixteenth pass).

### The setup screen (`SetupScreen`, ksGame) — who attaches and what it writes

`SetupScreen::SetupScreen` (0x14017c010) → `loadINI` (0x14017d950): reads
`content/cars/<car>/data/setup.ini`; for **every SetupManager item that has a
section there**: **`attached = 1`** (item +0x58), and a `SetupItemDef`
(0x70): `connection = item`, `minValue = (double)(MIN / |labelMultiplier|)`,
`maxValue = (double)(MAX / |labelMultiplier|)` (the divisions in float, 0x14017e25b),
**`step = (double)getInt(STEP)`** (an integer read), `POS_X`, `POS_Y`, `HELP`;
`showClicksMode = getInt(<item section>, SHOW_CLICKS)` only when the file has a
`[DISPLAY_METHOD]` section, else 0 (the section is only tested; the value is
read from the item's own section — `RDX = RSI`, 0x14017e47b).
`eShowClicksType`: 0 `eShowClicksNone`, 1 `eShowClicks`, 2 `eShowClicksAbs`.

`SetupTab::addItem(def)` (0x140183850) builds a `ksgui::Spinner`:

| mode | spinner min, max, step | initial value |
|---|---|---|
| 0 | `(int)minValue`, `(int)maxValue`, `step < 1 ? 1 : (int)step` | **`(int)newValue`** — truncation |
| 1 | `(int)(minValue / step)`, `(int)(maxValue / step)`, 1 | `(int)((double)newValue / step + 0.5)` |
| 2 | 0, `(int)((maxValue − minValue) / step)`, 1 | `(int)((newValue − (float)minValue) / (float)step + 0.5f)` |

`Spinner::setValue(int v)` (0x14024de60): `value = v > max ? max : (v < min ?
min : v)`, then every `evOnValueChanged` handler. `addItem` sets the initial
value **before** adding its handler, then `def.defaultValue = getValue()`.
The handler (lambda 0x140183500) queues onto the physics thread
(`PhysicsAvatar::executeOnPhysicsThread`) a write (0x140183620):

```
mode 0: newValue = (float)value
mode 1: newValue = (float)step · (float)value
mode 2: newValue = (float)step · (float)value + (float)minValue
```

At the end of its constructor `SetupScreen` calls `resetTabsValueToDefault`
(0x14017f950, call at 0x14017c9cb) → every tab's `resetToDefaultValues`
(0x140184420): each non-read-only spinner `setValue(def.defaultValue)` — now
with the handler in place, so every attached item's `newValue` becomes its
spinner's. `SetupTyresManager::resetToDefaultValues` (0x14016fa20) first sets
the compound spinner to `defaultCompoundIndex` = `tyres.ini [COMPOUND_DEFAULT]
INDEX` (read in its ctor, 0x140184650; < 0 or ≥ the compound count is a
critical error); its handler (0x140184bb0) calls
`CarAvatar::setTyreCompound(i, name)` for the four wheels (0x1400dabd0: the
compound found by name, `Tyre::setCompound` queued onto the physics thread).
`SetupTab::onVisibleChanged(true)` (0x140184280) does the same round trip
(`setValue(getValue())`) whenever a tab is shown.

The next `SetupManager::step` applies them. Worked through for lotus_elise_sc
(float32, the binary's constants):

| | data | `newValue` | spinner | written back | log.txt |
|---|---|---|---|---|---|
| CAMBER_LF | −0.7° → `staticCamber` 0.0122171 | −6.9998827 | `(int)` → −6 | −6 · −0.0017453292 = **0.010471975** | 0.010472 |
| CAMBER_LR | −2.0° → 0.034906 | −19.999664 | −19, clamped to `(int)(−1.8/0.1)` = −18 | **0.031415924** | 0.031416 |
| PRESSURE_LF | 26 (compound 0 at `initItems`) | 26 | 26 | 26 — after the compound 1 (`FRONT_1 PRESSURE_STATIC=25`) was set | 25 → 26 |

**The fuel tab** (`SetupFuelManager::SetupFuelManager`, 0x14016d880): its
own spinner, not a SetupManager item (the `[FUEL]` section of setup.ini names
the tab's control): `min 0`, `max (int)physicsInfo.maxFuel`, `step 1`; when the
car has a race engineer, `defaultValue = (int)car.requestedFuel` (Car
+0x3dd0) and `setValue` with it — before its handler is added. The handler
(0x14016e510 → physics thread 0x14016e450): if the spinner's value differs
from `requestedFuel`, a field at engineer-car +0x6c3·8 is copied from +0x6c2·8+4
(purpose not established); then `Car::setRequestedFuel((float)value, true)` and
`fuelLapEvaluator.setIgnoreLap(true)`. Whether anything fires the handler at
session start is not established (the tab has no `resetToDefaultValues` of its
own). Measured: lotus_elise_sc's `fuel` on the page is 30 in both rest runs,
the `[FUEL] FUEL=30` of car.ini.

**The electronics tab** (`SetupElectronics`, 0x14016a020): spinners for ABS,
TC, engine brake, ERS power/recovery, heat charging, turbo (`add*`,
0x14016b900…0x14016c890); `resetToDefaultValues` (0x14016d350) sets each
non-read-only spinner to `(int)` of its data's +0x28 float, then the tab's own
items. The components are not ported, so neither is the tab.

Not read yet: the exact physics step at which these land (they are queued
from the UI thread while the session loads), the read-only ("fixed setup")
path, `SetupScreen::loadSetupAbsolutePath`.

## `AeroMap` (0x70) and `Wing` (0x310) — aero.ini

Ported in `src/physics/src/aero.cpp`; decompilations in
`ghidra_projects/decomp/aero/`. Layouts (acs.pdb): `AeroMap` —
`referenceArea` 0x0, `CD` 0x4, `CL` 0x8, `frontShare` 0xc, `CDX` 0x10, `CDY`
0x14, `CDA` 0x18, `carBody` 0x20, `dynamicCD` 0x28, `dynamicCL` 0x2c,
`airDensity` 0x30, `wings` 0x38 (vector<Wing>), `frontApplicationPoint` 0x50,
`rearApplicationPoint` 0x5c, `car` 0x68. `Wing` — `data` (`WingData`, 0x250:
`name` 0x0, `chord` 0x20, `span` 0x24, `position` 0x28, `lutAOA_CL` 0x38,
`lutAOA_CD` 0xb8, `lutGH_CL` 0x138, `lutGH_CD` 0x1b8, `clGain` 0x238, `cdGain`
0x23c, `hasController` 0x240, `yawGain` 0x244, `area` 0x248, `isVertical`
0x24c), `status` (`WingState`, 0x44: `aoa` 0, `cd` 4, `cl` 8, `angle` 0xc,
`inputAngle` 0x10, `groundHeight` 0x14, `frontShare` 0x18, `dragKG` 0x1c,
`liftKG` 0x20, `angleMult` 0x24, `groundEffectLift` 0x28, `groundEffectDrag`
0x2c, `yawAngle` 0x30, `isVertical` 0x34, `liftVector` 0x38) at 0x250,
`dynamicControllers` 0x298, `car` 0x2b0, `engineer` (`RaceEngineer`) 0x2b8,
`damageCL[5]` 0x2d0, `damageCD[5]` 0x2e4, `hasDamage` 0x2f8, `overrideStatus`
(`WingOverrideDef`: `overrideAngle`, `isActive`) 0x2fc, `SPEED_DAMAGE_COEFF`
0x304, `SURFACE_DAMAGE_COEFF` 0x308.

**Construction.** `Car::initAeroMap` (0x140272a80), after `initHeaveSprings`:
`AeroMap::init(car, frontBase, rearBase, carDataPath)` (0x1402b5ca0) — the two
base positions (suspensions 0 and 2, x = y = 0) are **not stored** (no write
to +0x50/+0x5c in the disassembly); the application points stay (0,0,0)
from Car's ctor. Defaults: area 1, CD = CL = CDX = CDY = 0, frontShare 0.5
(0x3f000000), CDA 0.1 (0x3dcccccd), airDensity 1.221 (0x3f9c49ba). Then
`loadINI` (0x1402b5d50) on `aero.ini`:
1. `[SLIPSTREAM]` (if present): `EFFECT_GAIN_MULT`, `SPEED_FACTOR_MULT` →
   `car->slipStream` (not ported).
2. `Wing(car, ini, i, false)` while `[WING_i]` exists (i from 0), then
   `Wing(car, ini, i, true)` while `[FIN_i]`.
3. No wings: `[DATA]` must exist (else `ERROR: aero.ini does not contain
   WINGS nor DATA in …` and `ksGenerateCrash`) — `REFERENCE_AREA`, `CD`, `CL`,
   `FRONT_SHARE`, `CDX`, `CDY`. Wings **and** `[DATA]`: `…contains DATA with
   WINGS, which is redundant.` and a crash.
4. `[DYNAMIC_CONTROLLER_i]` while it exists: `WING` (int) < wing count → a
   `DynamicWingController(car, ini, section)` pushed on that wing and its
   `hasController = true`; else `ERROR: DYNAMIC CONTROLLER %S WING OUT OF
   RANGE %u`. (Not ported.)

`Wing::Wing` (0x1402b1340): section `WING_<n>` or `FIN_<n>` (`isVertical`).
`NAME`, `CHORD`, `SPAN` → `area = chord · span`, `POSITION` (getVector3),
`LUT_AOA_CL`, `LUT_AOA_CD` (`Curve::load` of `content/cars/<car>/data/` +
name through `Car::getConfigPath` — `data_<configName>/` when a config is
set), `LUT_GH_CL`, `LUT_GH_CD` — **loaded only when `Path::fileExists`**
(0x1402305e0: `FolderEncrypter::fileExists` 0x14023c390 on `data.acd` —
walks the entries, exact case-sensitive wide-string compare — else an
`ifstream` open; an empty key names the folder and loads nothing), `CD_GAIN`,
`CL_GAIN`, `ANGLE` → `status.angle` and `inputAngle`, `status.frontShare =
RaceEngineer::getPointFrontShare(position)`. `[HEADER] VERSION > 1`:
`ZONE_<FRONT|REAR|LEFT|RIGHT>_CD` → `damageCD[i]`, `_CL` → `damageCL[i]` (the
loop runs 4 times though a CENTER name is built and the arrays have 5),
`hasDamage = true`. `VERSION > 2`: `YAW_CL_GAIN` → `yawGain`. Ctor defaults:
`status` zero but `angleMult` 1; `SPEED_DAMAGE_COEFF` = `SURFACE_DAMAGE_COEFF`
= 300.

Over the install (178 aero.ini): every one has wings and none `[DATA]`;
VERSION 2 ×108, 3 ×70; 113 name a GH table, 73 `YAW_CL_GAIN`, 67 have
dynamic controllers, 14 fins.

**Every step.** `Car::step` 4 → `Car::updateAirPressure` (0x140276ae0):
`ρ = PhysicsEngine::getAirDensity()` (1.2922 − 0.0041·T); when
`slipStreamEffectGain > 0` every other car's `SlipStream::getSlipEffect` at
this body's position gives `m = min(clamp(1 − effect·gain, 0, 1))`, and
`ρ = (ρ − m·ρ)·(0.75 / gain) + m·ρ`; with no other car m = 1 and ρ is
unchanged bit for bit. Then `aeroMap.airDensity = ρ`.

`stepComponents` → `AeroMap::step(dt)` (0x1402b7150), after `DRS::step`:
without wings `addDrag(v)`, `addLift(v)` with `v = body->getLocalVelocity()`
(IRigidBody +0xb8 = `worldToLocalNormal(getVelocity())`); then every
`Wing::step(dt)`.

`Wing::step` (0x1402b2bc0):
1. `stepDynamicControllers(dt)` unless `overrideStatus.isActive` (0x1402b2dd0:
   for each controller `step`, then `inputAngle` combined `+`/`·` with its
   `outputAngle` per `combinatorMode`, clamped to `[downLimit, upLimit]`;
   `status.angle` = the result — only when there are controllers).
2. `v = body->getLocalPointVelocity(position)` (+0x100, `dBodyGetRelPointVel`:
   the **world** velocity of the local point) `+ Car::getGroundWindVector()`,
   then `body->worldToLocalNormal(v)` (+0x68, `dBodyVectorFromWorld`).
3. `status.groundHeight = RaceEngineer::getPointGroundHeight(
   body->localToWorld(position))` (+0x50, `dBodyGetRelPointPos`).
4. The override's angle replaces `status.angle` for the step (restored at
   the end).
5. `v.z == 0`: aoa, cd, yawAngle, cl = 0, no force. Else `r = 1/v.z`, `aoa =
   atanf(r·v.y)·57.29578` (0x42652ee1), `yawAngle = atanf(r·v.x)·57.29578`,
   `addDrag(v)`, `addLift(v)`.

`Wing::addDrag(v)` (0x1402b2420): `a` = yawAngle for a fin, else aoa; `v² =
x²+y²+z²`; `n = v / |v|` (one reciprocal); `cd = lutAOA_CD(angleMult·angle + a)
· cdGain`; with `hasDamage` and `mechanicalDamageRate > 0`: `m = max_i
300·damageCD[i]·((1/300)·damageZoneLevel[i])²` (the square by the CRT's
integer-power loop, `1·(s·s)`), `cd = (clamp(m, 0, 1) + 1)·cd`; a GH table:
`groundEffectDrag = lutGH_CD(groundHeight)`, `cd ·= it`. `F = v²·cd·ρ·area·0.5`,
`dragKG = F·0.10197838` (0x3dd0da0b); `v² ≠ 0` → `addLocalForceAtLocalPos(n·(−F),
position)` (+0xf0).

`Wing::addLift(v)` (0x1402b2730): `a` as above; `v² = q² + z²` with q = x for
a fin, y for a wing; `cl = lutAOA_CL(angleMult·angle + a)·clGain`, 0 when `z <
0`; `yawGain ≠ 0` on a wing: `cl ·= clamp(sinf(|yaw|·0.017453) ·yawGain + 1,
0, 1)` (0x3c8ef998); GH table: `groundEffectLift`, `cl ·= it`; damage: `m`
over damageCL, a wing with `cl > 0` → `cl = (1 − clamp(m,0,1))·cl` (m > 1 →
`(1−1)·cl`), a fin → `(1 − clamp(m,0,1))·cl` whatever the sign. `L =
v²·cl·ρ·area·0.5`, `liftKG = L·0.10197838`; `v² ≠ 0` → the unit air direction
crossed with the span axis, the products by 0 kept (wing: `(y·0 − z·0, z −
x·0, x·0 − y)`; fin: `(y·0 − z, z·0 − x·0, x − y·0)`), times `−L` →
`status.liftVector`, `addLocalForceAtLocalPos(liftVector, position)`.

`AeroMap::addDrag(v)` (0x1402b5860, no wings): `v² ≠ 0`; `n = v/|v|` (|v| summed
y²+x²+z²); `dynamicCD = |n.x|·CD·CDX + CD + |n.y|·CD·CDY`; `addLocalForce(n ·
−(dynamicCD·v²·ρ·referenceArea·0.5))` (+0xd8); then `w = getAngularVelocity()`
(+0xa8, world), `w² ≠ 0` → `addLocalTorque(ŵ · (−w²) · CDA)` (+0xe0).
`AeroMap::addLift(v)` (0x1402b5a90): `L = z²·CL·ρ·referenceArea·0.5`; `z² ≠ 0`
→ `(0, −L·frontShare, 0)` at `frontApplicationPoint` and `(0,
−(1−frontShare)·L, 0)` at `rearApplicationPoint` (+0xf0) — both (0,0,0).

Helpers: `Car::getGroundWindVector` (0x140270c00) — the plane of tyres 0–2's
`unmodifiedContactPoint` (the ray's hit point, written by `Tyre::step` only
on contact with `M22 > 0.35`), `(wind − (wind·n)·n)·0.44` (0x3ee147ae);
`PhysicsEngine::wind.vector` is (0,0,0) from the ctor (0x140262430) and
written only by `setWind` (0x1402645a0, which prints `Setting wind`) and
`stepWind` (0x140265380, from 0.01 km/h). `RaceEngineer::getPointGroundHeight`
(0x14027c550): planes (tyres 0,1,2) and (0,1,3) of `contactPoint`; each
`h = −((p·n + d) / (n·(0,−1,0)))·(−1) + p.y` (0 when the plane is
vertical); the result `((p.y − h₂) + (p.y − h₁))·0.5`.
`RaceEngineer::getPointFrontShare` (0x14027c4d0): `1 − (p.z − f.z)/(r.z − f.z)`
with suspensions 0 and 2's `getBasePosition` (ISuspension +0x50).
`plane4f::plane4f(p1, p2, p3)` (0x140117ed0): `n = (p3−p1)×(p2−p1)`, `l² =
n.y²+n.x²+n.z²`; `l² ≤ 0` → n = 0, d = 0; else `n ·= 1/√l²`, `d = −(n.y·p1.y +
n.x·p1.x + n.z·p1.z)`. `PhysicsEngine::mechanicalDamageRate` is 1.0 from the
ctor.

## Not read yet (block D continues)

Read since (above): `addTyreForcesV10`, `SCTM`, `updateAngularSpeed`,
`updateLockedState`, `stepRotationMatrix`, the track's physics surfaces, the
ray caster, `SurfacesManager` whole. The car at rest is compared in
docs/research/03-car-at-rest.md.

Still open, in the order the comparison asks for them:
* the setup at session start, the rest of it: the items of components not
  ported (ARB, wings, differentials, heave springs, gears, engine, FF, steer
  assist) — read whole in the table above, created when their components
  are; the electronics tab; whether the fuel tab's handler fires at start;
  the fixed-setup path; on which physics step the queued writes land; who
  calls `setSteerLengthOffset` after construction (the steering — so a
  `TOE_OUT` change from the setup reaches the steer link; ours only at
  construction);
* `BrakeSystem`'s remaining paths: the DynamicController EBB and steer brake,
  `stepTemps` with `PERF_CURVE`; who sets `controls.brake = 1` in the pits;
* the drivetrain's remaining paths: AWD / AWD_NEW (`step4WD`,
  `step4WD_new`), the dynamic controllers, the gear changes and requests, the
  AXLE / `reactionTorques` reaction torques and who sets `torqueModeEx`; who
  selects neutral at session start; the engine's turbos, coast curve paths,
  `[THROTTLE_RESPONSE]`, overlap noise (its `sin` constant), damage, stall
  (`precalculatePowerAndTorque` ported 2026-10-28, below);
* the tyre blankets (the thermal model itself is ported,
  `Tyre::stepThermalModel` above; grain, blister and flat spots since
  2026-10-29, below);
* `Track::step` (the grip part is read, above — not ported; 1.0 in the
  measured sessions), `stepWind`;
* `stepPuncture` (0x1402849b0);
  the virtualKM accumulation (the wear curve stays at its 0-km value);
* in `Car::forcePosition` (ported, "Placing the car" above): `Car::reset`'s
  water temperature, penalties, KERS/ERS and collisions,
  `TimeTransponder::invalidate`, `evOnForcedPositionCompleted`,
  `SplineLocator::reset`; what runs between the two `goToSpawnPosition
  PIT` calls and for how many steps (docs/research/03-car-at-rest.md,
  sixth pass) — `setDamageLevel`, `resetSuspensionDamageLevel` are ported
  since 2026-12-05 ("Collisions");
* `DynamicWingController` (67 cars), `SlipStream`, `DRS`;
* the anti-roll bars' `DynamicController` (`ctrl_arb_*.ini`) and setup
  items; heave springs; the wear curve. (The tyre's normal rotation when
  `cosA <= 0.96` and the surface's damping force on the body are ported
  since 2026-10-31: the force is `((−damping)·v)·mass` through
  `addForceAtLocalPos(f, 0)`, 0x140283fa0..0x140284059 —
  docs/research/06-driven-case.md, fourth pass.)

## Not read yet (block B continues)

`Track::step`, `stepWind`, `Car::Car` beyond initCarData (the suspensions'
construction, the fuel tank body and joint), the components (block D).

## `TractionControl` (0xa8) — ported 2026-10-22

Fields: `isPresent` +0x0, `isActive` +0x1, `slipRatioLimit` +0x4,
`isInAction` +0x8, `frequency` +0xc, `car` +0x10, `minSpeedMS` +0x18,
`timeAccumulator` +0x1c, `currentMode` +0x20, `lastValue` +0x24 (purpose not
established), `valueCurve` +0x28.

**`init(car)`** (0x14028fa40): `timeAccumulator 0`, `currentMode 0`,
`slipRatioLimit 0.2`, present, active, not in action, `frequency 0.05`; then,
when the car's `data/electronics.ini` is there, `[TRACTION_CONTROL]`
`SLIP_RATIO_LIMIT`, `MIN_SPEED_KMH` (→ `Speed::fromKMH`, `· 0.2777778`
0x3e8e38e4), `CURVE` (non-empty: loaded from the car's data; `currentMode` =
the last point index whose value equals the limit), `PRESENT`, `ACTIVE`,
`RATE_HZ` (`frequency = 1 / RATE_HZ` when non-zero). Called in `Car::Car`
after `buildARBS` and `ABS::init`.

**`step(dt)`** (0x140290200), from the disassembly; in `stepComponents`
after `Drivetrain::step`, the antiroll bars and `ABS::step`:

```
if !isPresent: isInAction = isActive = false; return
if !(|Car::getVelocity()| ≥ minSpeedMS): isInAction = false; timeAccumulator = 0; return
timeAccumulator += dt
if timeAccumulator < frequency:
    if isInAction: acEngine.electronicOverride = 0      (car +0x5e8)
    return
timeAccumulator = 0
if isActive and 1.0f < Car::getSpeed():
    m = max(0, slipRatio of each driven tyre)
    if m > slipRatioLimit: acEngine.electronicOverride = 0
isInAction = electronicOverride != 1.0f
```

The engine multiplies the gas by `electronicOverride` and resets it to 1
after its step (`ACEngine`), so a cut lands in the next step.

## Tyre blankets — ported 2026-10-22

`Tyre::stepThermalModel` ends, with a car and
`PhysicsEngine::allowTyreBlankets`, in `stepTyreBlankets` (0x140284f10):
while `tyreBlanketsOn` (set by `Tyre::reset`): off once `Car::getSpeed ·
3.6f > 10.0f`; on every such call `TyreThermalModel::setTemperature(min(
data.optimumTemp, blanketTemperature))`. It runs whether or not the heat
flows ran (the finite-input check guards only them). `data.optimumTemp`
(`initCompounds` 0x140282d60): the performance curve scanned from its last
point down to index 1, the x of the first point with y ≥ 1.0f; default 80
(`TyreCompoundDef` ctor, 0x42a00000). `blanketTemperature`: `[ADDITIONAL1]
BLANKETS_TEMP` (ctor 80).

## `AIDriver` — what the AI does to its car's physics (read 2026-10-22)

`AIDriver` is the AI's controls provider (`Car::isAIControlled`,
docs/functions/acs.md). It is not ported; what it changes in the car's
physics is written down here, because an AI car's recording is not a
recording of the plain car (docs/research/05-replay-drive.md, fourth pass).

**`AIDriver::AIDriver`** (0x140298c60), on its car (0x140299f76..0x140299ffc):
`useAbs` (+0x380) = `abs.isPresent && abs.isActive`; then `abs.isActive`
(Car +0x959) = false, `tractionControl.isActive` (+0xa01) = false,
`autoShift.isActive` (+0x33e8) = false, `autoClutch.useAutoOnStart` (+0x309c)
= `useAutoOnChange` (+0x309d) = true, `Drivetrain::forceAutoCutoffTime(0)`,
`autoBlip.isActive` (+0x3340) = true, `brakeSystem.brakePowerMultiplier`
(+0x2ca4) = 1.0f. `ultraGrip` (+0x144) = 1.0f (0x140298dc6). It also
computes `oversteerTCMult` (+0x354) from the tyres' `getDY` and the asy
curve and prints `AI OVERSTEER FACTOR: %f , grip: %f , asy: %f (%f)`
(0x14029a393).

**`AIDriver::acquireControls`** (0x14029baa0), every physics step: the AI's
own step (steer, gears, gas/brake, …) runs every fifth call (`freqCounter`
< 4 → count; else `dt · 5`); every call ends with steer/gas/brake =
`steerRequest`/`gasRequest`/`brakeRequest` clamped, `clutch = 1`, then
`stepSuperhuman(controls, dt)`.

**`AIDriver::stepGasBrake`** (0x1402a08e0), the tyres (0x1402a11fa..
0x1402a1287): with a gas request > 0 (or the rpm ≥ `rpmDamageThreshold ·
0.99f` (0x1404e0fcc), which sets the gas to 0.5f), no brake request and
`!isEngaged` (+0x360) → every tyre's `aiMult` = **1.001f** (0x3f8020c5);
otherwise `ultraGrip`. Through `Tyre::addTyreForcesV10` an aiMult above 1
means `useSimpleModel` (`SCTM::solve`: asy = 1, no falloff past the peak),
Fy · aiMult, no dirt grip loss; and `BrakeSystem::step` skips `stepTemps`.

**`AIDriver::stepGasBrakeStart`** (0x1402a1580): on the grid of a race
(`sessionInfo.type == 3`): revs toward `changeUpRPM` (gas = (changeUpRPM −
rpm) · 0.001), `raceStartFlag = true` (0x1402a1637); gas 1 at the start;
brake 0.85.

**`AIDriver::stepSuperhuman(controls, dt)`** (0x1402a2a60), every step:

```
for each tyre i: absOverride = 1; if (useAbs or humanize.brakeMistakeTime <= 0)
    and ndSlip > 1 and (driven or load / Σload > 0.05f): absOverride = 0
m = max ndSlip of the driven pair (RaceEngineer::getRight/LeftDrivenTyre)
limit = 1; RWD: front max ndSlip < rear max → limit = oversteerTCMult
    (FWD: always; AWD: rear · 1.2f first)
kmh = getSpeed · 3.6f;  factor = 0.2f
raceStartFlag: limit = 4 (kmh < 20: (20 − kmh) · 10 + 4); factor = 0.5f;
    kmh > 50 → raceStartFlag = false
limit < m and (kmh > 5 or on the pit spline) and humanize.tractionMistake <= 0:
    gas = clamp(factor · gasRequest, 0, 1)
physicsGUID != 0 (the car's index — Car::Car 0x14026c87b) or useMagicForces:
    on the fast lane, > 1000 ms since a collision, kmh > 20 and
    |lateralOffset − (currentOffset + sinOffset)| < 4 (6 engaged):
        body.addLocalForce({mass · clamp(diff, −2, 2) · (1, 2 engaged), 0, 0})
    on the fast lane with a brake point ahead (targetSpeed > 0) closer than
    50 m: body.addLocalForce({0, 0, mass · clamp(speedDiff · 0.3, 0, 1) · −5})
accidentStopCounter > 0: brake 1, gas 0
```

(`getMass` and `addLocalForce` are `IRigidBody` vtable +0x28, +0xd8.) So
every AI car but car 0 is pushed sideways toward its line and slowed before
corners by forces that are not the car's physics.

## `ABS` (0xa8) — ported 2026-10-28

Built in `Car::Car` (0x14026c168): flags false, `slipRatioLimit` 0,
`frequency` 0, **`channels` 4**, `timeAccumulator` 0, `currentMode` 0,
`currentValue` 1. **`init`** (0x14028ec50): `slipRatioLimit` 0.2, present,
active, `frequency` 0.05; with electronics.ini: `[ABS_V2]` when it exists,
else `[ABS]` — `SLIP_RATIO_LIMIT`, `PRESENT`, `ACTIVE`, `CURVE` (tested in
the chosen section, the file name read from `[ABS] CURVE` in both;
`currentMode` = the first point equal to the limit), `RATE_HZ` (`frequency
= 1 / RATE_HZ` when ≠ 0), and for V2 only `CHANNELS` (not 1, 2 or 4 → a
critical error). **`step`** (0x14028f610): `timeAccumulator += dt`; below
`frequency` return; reset; `isActive &= isPresent`; inactive or `speed ·
3.6 ≤ 20` → every `absOverride = 1`, `currentValue = 1`; else a tyre locks
when `slipRatio < −limit` (strict): 4 channels per wheel, 2 per axle, 1 all
four together (min of the axles). **`isInAction`** (0x14028f5d0): any
override ≠ 1. In `stepComponents` after the antiroll bars, before TC. The
override multiplies the tyre's brake torque. Ported `physics/abs`
(test_abs).

## `DynamicWingController` (0xb0) — ported 2026-10-28

`aero.ini [DYNAMIC_CONTROLLER_n]` with `WING=k` pushes one onto wing k
(which then takes its `WING_k` setup item through `inputAngle`). **ctor**
(0x1402a9df0) → **`initCommon`** (0x1402aa0d0): `INPUT` (BRAKE, GAS, STEER,
LATG, LONG, SPEED_KMH, SUS_TRAVEL_LR, SUS_TRAVEL_RR; else `ERROR: INPUT
UNDEFINED`), `COMBINATOR` (ADD, MULT), `LUT` (`content/cars/<car>/data/`),
`FILTER` → `filter = ((1 − FILTER) · 1.3333334f) · 333.33334f`
(0x1402aa934..0x1402aa948), `UP_LIMIT`, `DOWN_LIMIT`, `outputAngle = 0`.
**`getInput`** (0x1402a9ef0): controls, `accG.x/.z`, `getSpeed · 3.6`,
`suspensions[2|3]->getStatus().travel · 1000`. **`step`** (0x1402aaa70):
`t = lut(input)`; `|t − out| ≥ 0.001f` → `out += (t − out) · clamp(filter
· 0.003f, 0, 1)`, else `out = t`. **`Wing::stepDynamicControllers`**
(0x1402b2dd0), in `Wing::step` unless overridden: from `inputAngle`, each
controller steps, ADD `+ out` / MULT `· out`, clamped to [down, up];
`status.angle` = the result. Ported (`physics/aero`; `accG` not ported —
LATG / LONG read 0).

## The tyre's wear — ported 2026-10-28

`initCompounds`: `[VIRTUALKM] USE_LOAD` → `useLoadForVKM` (+0x5a0,
0x140280d04); per compound `WEAR_CURVE` loaded and `Curve::scale(0.01f)`,
then `MAX WEAR AT: %f vKM , mult %f` (the lowest value from 100) — ours
prints the original's values (27.5 / 0.7, 50 / 0.8 for lotus_elise_sc).
`addTyreForcesV10` (0x14027f67a..0x14027f6ca), with a car: `virtualKM +=
(double)(((sqrt(slidingVelocityX² + slidingVelocityY²) · dt) ·
tyreConsumptionRate) · m) · 0.001`, `m = load / Fz0` when `useLoadForVKM`,
else 1. `getCorrectedD` (0x140280190): `· wearCurve((float)virtualKM)` when
the curve has points. Respawn diff unchanged; the AI launch within 2 %.

## Randomness and the clock — made controllable 2026-10-28

The original's physics-side random draws, all through MSVCR120 `rand`
(per-thread LCG: `seed · 214013 + 2531011`, `(seed >> 16) & 0x7fff`) and
`ksRand` (0x1400337c0: `rand · 3.0518509e-5f`; 0x140033770: that · (max −
min) + min):

| draw | thread | ported in |
|---|---|---|
| `[WIND]` speed `ksRand(min, max)`, direction `ksRand(0, 360)` when < 0 (initOffline) | main | `session_setup::applyRaceIni` |
| `generateWind` lambda (0x140133ac0): `base ± 20 %`, direction `± 20°` | physics | `session_setup::generateWind` → `PhysicsEngine::setWind` |
| `Suspension::Suspension` (0x1402c08d6): `damageDirection = rand·k·100 < 50 ? −1 : 1` | main | `Suspension(…, random)` |
| `DynamicTempData`: `n = (int)ksRand(4, 10)`, points `ksRand(−20, 20)` | main | `session_setup::makeDynamicTempData` |
| skin choice for a missing skin, AI, particles, cameras | main | not ported (not physics) |

`PhysicsEngine::setWind` (0x1402645a0) and `stepWind` (0x140265380) are
ported (`wind.vector` is what `Car::getGroundWindVector` reads). The
absolute clock reaches the physics in `stepWind` (through the session
start) and in `Engine::step`'s overlap noise (0x14028855c, now ported:
`sin((((t · 0.001) · freq) · rpm) · 0.00033333)`, `· 0.5 − 0.5`, `·
|rpm − ideal| · gain`). `rest_probe --seed-main`, `--seed-physics`
(default 1), `--clock-start` (default 0) fix them; two seeded race starts
of ours are identical bit for bit (3300 steps). The original seeds both
threads from `ksGetSystemTime()` and starts `physicsTime` at
`ksGetTime()` — not reproducible, not measured. The CRT `rand` itself is
not yet checked against the bottle's DLL.

## The gear change — ported 2026-10-28

**`GearChanger::step`** (0x1402bab50), in `stepComponents` before
`Drivetrain::step`: `wasGearUp/DnTriggered = false`; with
`controls.requestedGearIndex == −1`: a rising `controls.gearUp` →
`Drivetrain::gearUp`, a rising `gearDn` → `gearDown` (results kept), then
`lastGearUp/Dn` = the controls; else `setCurrentGear(requestedGearIndex,
false)`. **`Drivetrain::gearUp`** (0x1402669f0): not when
`isGearboxLocked`; below the top gear and with no request pending: request
`{timeout gearUpTime, eChangeUp, accumulator 0, requestedGear + 1}`,
`evOnGearRequest` (Autoclutch, AutoBlip — below), `cutOff = autoCutOffTime` when
≠ 0, **`currentGear = 1`** (neutral during the change; `step2WD` engages
the requested gear once the accumulator passes the timeout).
**`gearDown`** (0x140266660): `[DOWNSHIFT_PROTECTION]` (ACTIVE, DEBUG,
OVERREV, LOCK_N — read by `loadINI` only without an H shifter): from 1st up
with both ratios ≠ 0 the predicted rpm `(((ratio[g−1] · (((gearDnTime ·
min(dR,0) + vR) + (gearDnTime · min(dL,0) + vL)) · 0.5)) · finalRatio) ·
0.15915507152579872) · 60` (the double at 0x1404f67e8, bits
0x3fc45f318199117e — not 1/2π; `dX = (vX − oldX) · 333.33333`) above
`Engine::getLimiterRPM` (0x140285a50: `(int)((float)limiter ·
limiterMultiplier)`) `+ overrev` refuses (the HUD callback not ported);
with LOCK_N into a zero ratio above 2 km/h refuses; then a change-down
request like gearUp's. **`isGearboxLocked`** (0x1402673c0): after the
session start `car->isGearboxLocked`, before it locked until `startTimeMS −
lockGearboxAtStartTimeMS` or in `eLockOnGridMode` — taken as unlocked.
Setup items `FINAL_RATIO` (attached), `ENGINE_LIMITER`, `COAST_TORQUE_MULT`
(0.01) now created (`INTERNAL_GEAR_n` not yet).

## `Autoclutch` (0x1a8) — ported 2026-10-28

**`init`** (0x1402b87d0): `clutchSpeed 1`, `rpmMin 1500`, `rpmMax 2500`,
`clutchValueSignal 0`, `useAutoOnStart = useAutoOnChange = true`; `loadINI`
(0x1402b8890): drivetrain.ini `[AUTOCLUTCH]` `UPSHIFT_PROFILE`,
`DOWNSHIFT_PROFILE` (4-point curves), `USE_ON_CHANGES`, `MIN_RPM`,
`MAX_RPM`, and `FORCED_ON` only when `[HEADER] VERSION > 2`; then
subscribes to `Drivetrain::evOnGearRequest`.
**`onGearRequest`** (0x1402b9350): with `useAutoOnChange` and
`clutchValueSignal > 0.01` (double 0x3f847ae147ae147b), starts a
`ClutchSequence` (0x1402b8320: the curve, time 0, not done) on the down- or
up-shift profile when it has 4 points.
**`step(dt)`** (0x1402b9590), `Car::step` 8 (before sleeping): a running
sequence above 5 km/h → `stepSequence` (0x1402b97a0: `v = curve(t)`, `t +=
dt`, done past the last reference, `clutch = clamp(v, 0, 1)`), at or below
5 km/h it ends. Else, with `useAutoOnStart` or `isForced`: `rpm =
(float)(engine.velocity · 0.15915507152579872 · 60)` (0x1404f67e8,
0x1404abb30); reverse and 1st: between `MIN_RPM` and `MAX_RPM` the target
is `(rpm − min) / (max − min)`, above it 1, below `MIN_RPM` 0; neutral:
engaged from 5 km/h or with gas > 0.2f, else 0; other gears 0 below
`MIN_RPM`, else 1. `clutchValueSignal` moves towards the target by `dt ·
clutchSpeed` (onto it when closer) and `controls.clutch = clamp(…, 0, 1)`.
`useAutoOnStart` is the auto-clutch assist (DrivingAssistManager, the AI) —
the assist manager is not ported, so the caller sets it.

## `AutoShifter` (0x28) and `AutoBlip` (0xa8) — ported 2026-10-28

Both run in `stepComponents` before `GearChanger::step`, `AutoBlip::step`
first.

**`AutoShifter::init`** (0x1402ba020): `changeDnRpm 4000`, `slipThreshold
0.8`, `gasCutoffTime 0.5`, `changeUpRpm 0`, inactive, `gasCutoff 0`;
`loadINI` (0x1402ba050): drivetrain.ini `[AUTO_SHIFTER]` when the section
exists, else ai.ini `[GEARS]` — `UP`, `DOWN`, `SLIP_THRESHOLD`,
`GAS_CUTOFF_TIME`.
**`step(dt)`** (0x1402ba7f0): nothing before `hasSessionStarted(300.0)`,
when inactive or in reverse. With `changeUpRpm == 0` (no ini value):
`changeUpRpm = (int)((float)min(limiterRPM, (int)maxPowerRPM) · 0.98f)`,
`changeDnRpm = (int)(maxTorqueRPM · 1.1f)`, printed `CHANGE UP: %d  CHANGE
DN: %d`. With a paddle already pressed it returns; else both paddles are
cleared. Not changing gear, clutch > 0.99f or in neutral, and not slipping
(`RaceEngineer::getDrivingTyresSlip` 0x14027bc20 above `slipThreshold`
faster than 5 m/s): up above `changeUpRpm`, below the top gear, gas > 0.2f,
no cutoff running → `gearUp`, `gasCutoff = gasCutoffTime`; down below
`changeDnRpm` (in 2nd `· 0.65f`), from 2nd up, clutch > 0.85f, no cutoff →
`gearDn`. Slower than 2 m/s with gas < 0.1f, not changing, no cutoff, from
2nd up → `gearDn`. A running cutoff counts down by `dt` and holds `gas = 0`.

**`AutoBlip::init`** (0x1402b9910): `blipStartTime 0`, active; `loadINI`
(0x1402b99b0): drivetrain.ini `[AUTOBLIP]` — the profile `(0, 0)`,
`(POINT_0, LEVEL)`, `(POINT_1, LEVEL)`, `(POINT_2, 0)` in ms,
`blipPerformTime` its last reference, `ELECTRONIC ≠ 0` → `isElectronic`.
The `evOnGearRequest` handler (0x1402b9880): a change down with
`controls.clutch > 0.1f` sets `blipStartTime = physicsTime`.
**`step`** (0x1402b9ef0): not with the controls locked or below 5 km/h;
with `isElectronic` or `isActive`, `0 ≤ t = physicsTime − blipStartTime <
blipPerformTime` and a 4-point profile: `gas = clamp(max(gas,
profile((float)t)), 0, 1)`. `physicsTime` is the absolute clock: with
`blipStartTime` 0 from `init`, a run whose clock starts at 0 blips during
its first `blipPerformTime` ms once above 5 km/h — the original's clock
starts thousands of ms in (see "Randomness and the clock").

## `Engine::precalculatePowerAndTorque` — ported 2026-10-28

(0x140287d10), from `Engine::init` after `reset`: every 50 rpm from 0 while
below the power curve's last reference, `t = powerCurve(rpm)`; strictly
larger `t` (COMISS + JBE: NaN skipped) → `maxTorqueNM` (+0x204),
`maxTorqueRPM` (+0x20c); `p = (rpm · t) · 0.1047f` (the float at
0x1404f958c, bits 0x3dd66cf4 — **not** 2π/60 = 0.10471976) strictly larger →
`maxPowerW` (+0x200), `maxPowerRPM` (+0x208). `getLimiterRPM` (0x140285a50):
`(int)((float)limiter · limiterMultiplier)`.

## Decimal literals against the binary's bits (2026-10-28)

`tools/literal_check.py` compares every floating-point literal in `src/`
and `tools/` with MSVC's `__real@<bits>` constants in acs.pdb (and, with
`--pe`, with immediates in `.text`). Its first run found the accG and
AeroMap `1/9.806` written as `0.10197838f` (0x3dd0da0a; the binary's is
0x3dd0da0b), two uses of the exact 1/2π where the binary has
0.15915507152579872 (Autoclutch, the downshift protection), and three
deg→rad as `0.017453292f` where the binary has `0.017453f` (0x3c8ef998:
`PhysicsEngine::setWind` 0x1402645f7, `CarAvatar::initCommon` 0x1400d5c5e).
Still to check against their functions: the renderer's `0.017453292f`
(`gfx/camera.cpp`, `app/main.cpp` steer, `app/benchmark.cpp` onboard pitch).

## `StabilityControl` (0x18) — ported 2026-10-29

Layout (acs.pdb): `gain` +0x0 float, `useBeta` +0x4 bool, `car` +0x8,
`maxGain` +0x10 float. Car +0x34f0. `Car::Car` zeroes it, then
`init` (0x1402bfa30) sets `car`, `maxGain = 30` (0x41f00000), `gain = 0`,
`useBeta = false`. **`step` (0x1402bfa50) is the last-but-two call of
`stepComponents`** — after `SetupManager` (and car 0's Telemetry, Drift,
PerformanceMeter, LapInvalidator, PenaltyManager) and `SplineLocator`,
before `TimeTransponder` and `FuelLapEvaluator`. `dt` is unused.

* `gain <= 0` (or NaN): nothing.
* `useBeta` (the AI): `lv = body->getLocalVelocity()` (vtable +0xb8);
  `lv.z <= 5.0f` (0x141419708) → nothing; `beta = atanf(lv.x / lv.z)`
  (MSVCR120), above 0.52358997f (0x1404ff62c) → that, below −0.52358997f
  (0x1404ff630) or NaN → −0.52358997f; `addLocalTorque(0, mass · ((beta ·
  gain) · 10.0f (0x14141970c)), 0)` (`getMass` +0x28, `addLocalTorque`
  +0xe0).
* else (the player): `d = (|sa3 + sa2| − |sa1 + sa0|) · 0.5f`
  (0x1414196ec; `tyres[i].status.slipAngleRAD` at Car +0xe1c + i·0x858);
  with `d > 0`, `gain > 0` and `Car::getSpeed · 3.6f > 5.0f`: sign of
  tyre 2's slip angle (`> 0` → 1, `== 0` → 0, `< 0` or NaN → −1
  (0x1404abb9c)); `addLocalTorque(0, −((((mass · d) · gain) · maxGain) ·
  sign), 0)` — a call even when the sign is 0.

Who sets `gain`: `CarAvatar::setStabilityControl` (0x1400da8c0, lambda
0x1400d0b40) `= v > 0 ? v : 0` with assists.ini `STABILITY_CONTROL ·
0.01f`; `AIDriver::acquireControls` (0x14029baa0) every call: `useBeta =
true`, `gain = physicsTime − lastCollisionTime <= 1000.0 ? 0 : 2.0`
(`lastCollisionTime` +0x3508, 0 from the ctor, set by the collision
callback — collisions not ported). Ported: `physics/stability_control`;
`replay_drive --ai` sets the AI's flag and gain.

## Fuel consumption (`Car::step`, 0x14027604c..0x1402760f4) — ported 2026-10-29

After `updateAirPressure`, before `updateBodyMass`: `boost =
acEngine.status.turboBoost >= 0 ? (double)turboBoost : 0` (COMISS/JNC, NaN
→ 0); `fuel −= ((((double)((|getEngineRPM()| · dt) · acEngine.gasUsage)
· (boost + 1.0)) · fuelConsumptionK) · 0.001 (0x1404abb00)) ·
(double)ksPhysics->fuelConsumptionRate`; `fuel > 0` → `fuelPressure = 1`,
else `fuel = 0`, `fuelPressure = 0`. `fuelConsumptionK` (Car +0x3dc0,
double) is car.ini `[FUEL] CONSUMPTION` widened from float
(`initCarData`). The bottle's assists.ini has `FUEL_RATE=0`, which is why
the fuel stayed constant in every rest capture.

## The driving assists (`DrivingAssistManager::DrivingAssistManager`, 0x1400fbd90) — ported 2026-10-29

Reads cfg/assists.ini `[ASSISTS]` in this order and applies it to car 0
through the `CarAvatar` setters (each queues a physics-thread lambda):
`IDEAL_LINE` (track), `AUTO_BLIP` (setAutoBlip, 0x1400d9c50: Car +0x3340;
off with `isShifterSupported` +0x7d8 → `autoCutOffTime` +0x8e0 = 0),
`STABILITY_CONTROL · 0.01f` (above), `AUTO_SHIFTER` (setAutoShifter,
0x1400d9d50: Car +0x33e8 and the controls provider's vfunc +0x38), `ABS`
and `TRACTION_CONTROL` (setAbsEnabled 0x1400d9bc0 / setTcEnabled
0x1400da950 with (on, factory): ABS Car +0x959 `isActive` = on, factory →
+0x958 `isPresent` = on; TC +0xa01 / +0xa00; 0 → (false, true), 1 →
(true, false), 2 → (true, true), other values no call; with an ACClient the
server's value replaces the ini's), cfg/controls.ini `[HEADER]
INPUT_METHOD` (X360 or KEYBOARD force the auto clutch), `AUTO_CLUTCH`
(setAutoClutchEnabled 0x1400d9ce0: `useAutoOnStart = on`, on →
`useAutoOnChange = true`; a provider with `isAutoclutchNeeded` refuses
"off"). Offline only: `DAMAGE · 0.01f` → `mechanicalDamageRate`,
`FUEL_RATE` → `fuelConsumptionRate`, `TYRE_WEAR` → `tyreConsumptionRate`,
`TYRE_BLANKETS ≠ 0` → `allowTyreBlankets`, `SLIPSTREAM` → `max(v, 1)` for
car 0's `setSlipStreamEffects(v, 1)` and `(1, v)` for the others (not
ported). Ported: `physics/driving_assists`; `rest_probe` reads the
bottle's two files (`--assists-ini`, `--controls-ini`).

## Grain, blister, flat spots — ported 2026-10-29

`Tyre::step` (0x140283800) ends: `stepThermalModel`, `pressureDynamic`,
**`stepGrainBlister(dt, totalHubVelocity)`, `stepFlatSpot(dt,
totalHubVelocity)`**, `onStepCompleted`. `addTyreForcesV10` hands
`(float)status.grain`, `(float)status.blister` to the tyre model (they were
0 in ours before). `TyreStatus` +0x80 `grain`, +0x88 `blister`, +0x98
`flatSpot` (doubles), +0xa0 `lastGrain`, +0xa4 `lastBlister`;
`Tyre::reset` (0x140283380) keeps the cleared grain/blister as the `last…`
floats and zeroes all three.

**`stepGrainBlister` (0x140284600)** — no car or `tyreConsumptionRate <= 0`
→ grain = blister = 0; `load <= 0` → nothing; `nd = ndSlip`, ≥ 2.5f
(0x1404ae800) → 2.5 (a NaN stays); `g = powf(nd, grainGamma)`.
Cold grain: `grainGain > 0`, `!(coreTemp >= grainThreshold)`, a surface,
`hv > 2.0f` (0x1404a6864), `gripMod >= 0.95f` (float, 0x1404b5a28):
`d = (double)((gripMod · hv) · grainGain) · ((double)(grainThreshold −
coreTemp) · 0.0001)` (0x1404f5ed0); `_dtest(d) <= 0` (finite) → `grain +=
(((double)g · dt) · d) · rate`. Wearing off, with a surface: `d =
(double)((hv · gripMod) · grainGain) · 0.00005` (0x1404f8d90); finite and
> 0 → `grain −= (((double)g · dt) · d) · rate`. Blister: `blisterGain > 0`,
`coreTemp > blisterThreshold`, a surface, `hv > 2.0f`, `(double)gripMod >=
0.95` (double, 0x1404f8db8): `b = (double)((gripMod · totalHubVelocity) ·
blisterGain) · ((double)(coreTemp − blisterThreshold) · 0.0001)`; finite →
`blister += (((double)powf(nd, blisterGamma) · dt) · b) · rate`. Both
clamped: > 100 (0x1404ad318) → 100, not ≥ 0 → 0.

**`stepFlatSpot` (0x140284500)** — with (`|angularVelocity| <= 0.3f`
(0x1404ada54) or NaN, or `slipRatio < −0.98f` (0x1404f8dd4)), a surface,
`hv > 3.0f` (0x1414196f8), a car, `mechanicalDamageRate ≠ 0` (UCOMISS/JZ),
`(double)gripMod >= 0.95`: `flatSpot += ((((double)(((hv · flatSpotK) ·
load) · gripMod) · 1e-5 (0x1404f8d88)) · dt) · rate) · softnessIndex`, at
most 1.0. `flatSpotK` (Tyre +0x650, const) = 0.15f from the Tyre ctor.
`flatSpot` is read only by `Car::getSteerFF` (the force feedback).

**`TyreData` (initCompounds, 0x140280800)**: `grainThreshold` (+0x20) =
the first `PERFORMANCE_CURVE` point (from index 0) with y ≥ 1.0f;
`blisterThreshold` (+0x24) and `optimumTemp` (+0x3c) = the last such point
(searched from the end down to index 1, the loop running while y < 1.0f);
VERSION > 2: `BLISTER_GAMMA` (+0x2c), `BLISTER_GAIN` (+0x34),
`GRAIN_GAMMA` (+0x28), `GRAIN_GAIN` (+0x30); `softnessIndex` (+0x40) =
`D(3000 N) − 1.0f`, at least 0, printed `SOFTNESS INDEX: %f` — VERSION <
5 `loadSensLinearD` (0x140283280): `(fz · 0.0005f) · DY1 + DY0`; else
`loadSensExpD` (0x140283240): `fz == 0` → 0, else `(powf(fz, LS_EXPY) ·
lsMultY) / fz`. Defaults (TyreCompoundDef ctor, 0x14027d0a9): 0, 9000
(0x460ca000), 1, 1, 0, 0, softness 0. Verified: ours prints the same
`SOFTNESS INDEX` and `MAX WEAR AT` lines as the original's log.txt for all
four tyres of lotus_elise_sc.

## The force feedback (`Car::getSteerFF`, 0x140272180) — read, not ported

The page's `finalFF` = `Car::getFinalFF` (0x140270960) = `controlsProvider
->getFFGlobalGain()` (vfunc +0x28) `· lastFF · userFFGain` (Car, 1.0 from
the ctor). `lastFF` is written by `Car::onTyresStepCompleted`
(0x140274cd0): no controls provider → `mzCurrent = 0`, return; `lastFF =
getSteerFF()`; with `mzLowSpeedReduction.speedKMH ≠ 0`: `lastFF ·=
((1 − minValue) · clamp(speed·3.6 / speedKMH, 0, 1) + minValue)`; unless
the controls are locked or black-flagged, `sendFF(lastFF, ((1 −
damperMinValue) · clamp(1 − speed·3.6·0.1, 0, 1) + damperMinValue) ·
damperGain, userFFGain)` (vfunc +0x18). `getSteerFF`: `mzCurrent` filtered
toward the front suspensions' vfunc +0x30 sum by `controlsProvider->
ffFilter`; the gyro term `(steer-wheel velocity · 333.33334f) / |steerRatio|
· (|ω0| + |ω1|) · angularInertia · gyroWheelGain`; the flat-spot saw-tooth
(`ksSawToothWave`, phase += (|ω0| + |ω1|) · 0.003f, above 7 rad/s) scaled
by max(flatSpot0, flatSpot1, max blister · 0.003) · flatSpotFFGain · mean
front load; `steerAssist ≠ 1` → `powf(|x · ffMult|, steerAssist)` with the
sign; `useFakeUndersteerFF` divides by the understeer factor. Not ported:
it touches no body; the original's finalFF is 0.0097 at most at rest
(orig_respawn8x_v2). The groupings are to be taken from the disassembly
(`ghidra_projects/decomp/steerff.asm`) when it is ported.

## `LapInvalidator` (0x20), `SpeedLimiter` (0x10), `RaceEngineer::getOptimalBrake`, `Tyre::getDX` — ported 2026-10-31

Both components run in `Car::stepComponents`' tail (ghidra car_core:
`TractionControl::step`, **`SpeedLimiter::step`**, `CarColliderManager`,
`SetupManager`, then for car 0 only (`physicsGUID == 0`) `Telemetry`,
`DriftModeComponent`, `PerformanceMeter`, **`LapInvalidator::step`**,
`PenaltyManager`; then `SplineLocator`, `StabilityControl`,
`TimeTransponder`, `FuelLapEvaluator`).

**`LapInvalidator`** — `collisionSafeTime` double 0x0, `car` 0x8,
`currentTyresOut` int 0x10, `isInPenaltyZone` bool 0x14,
`lastBlackFlagTime` float 0x18. Car::Car writes 5000.0
(0x40b3880000000000), null, **−1**, false, 0 (0x14026c4ac..0x14026c4d6);
`init` (0x1402bb900) sets `car`. `step` (0x1402c0580):
1. `physicsTime − Car::lastCollisionWithCarTime` (+0x3c30, 0 from the ctor)
   not ≥ `collisionSafeTime` (COMISD + JNC) → `currentTyresOut = 0`, return;
2. per tyre: `surfaceDef` (Tyre +0x410) non-null with `isValidTrack`
   (SurfaceDef +0xa0) false → count, max `blackFlagTime` (+0xa4) from 0;
3. `PhysicsEngine::penaltyMode` (+0xd4) CutGas: `lastBlackFlagTime = 0`
   when `Car::getPenaltyTime() == 0`; CutDetection: when the max is 0; for
   both, a larger max → `lastBlackFlagTime = max`, `isInPenaltyZone =
   false`; other modes skip this;
4. not in the zone: a controls provider, not `suppressPenalties`
   (provider +0x10), `allowedTyresOut` (+0xd0) < count and ≠ −1 →
   `onEnterPenaltyZone(count, max)`, in the zone; in the zone: count 0 →
   out; else CutGas below 35 km/h (`getSpeed · 3.6f` 0x1404acd78 < 35.0f
   0x1404b3b88) → `Car::clearPenalty`;
5. `currentTyresOut = count` — the physics page's `numberOfTyresOut`.

`onEnterPenaltyZone` (0x1402c03d0): CutGas — max > 0 and above 35 km/h →
`Car::addPenalty(max)`; InvalidateLap — `TimeTransponder::addCut`;
RecoverTime — once, with PerformanceMeter data, `addPenalty(5.0)` and
`penaltyPerfTarget = currentSplit.t + 5.0` ("SETTING PENALTY TARGET");
CutDetection — max > 0 and above 35 km/h → `addCut`. **Not ported**: these
effects (ours reports the request, `physics/lap_invalidator`). Measured:
`numberOfTyresOut` identical on lap3 (44 975 steps) and orig_case3.

**`SpeedLimiter`** — `shoudLimit` 0x0, `isLimiting` 0x1, `car` 0x8.
`step` (0x1402bb910): both false; `shoudLimit` = OR of the four tyres'
`surfaceDef->isPitlane` (+0xb0, null skipped); then km/h = `getSpeed ·
3.6f`; > 80.0f (0x1404b3724) → `acEngine.electronicOverride` (Car +0x5e8) =
0, `isLimiting`; > 81.0f (0x1404fef00) → `brakeSystem.electronicOverride`
(Car +0x2ca8) = `RaceEngineer::getOptimalBrake`. Ported
(`physics/speed_limiter`); not reached on lap3 (below 60 km/h in the pit
lane) — unit test only.

**`RaceEngineer::getOptimalBrake`** (0x14027c320), the instructions'
grouping: `cDᵢ = getCorrectedD(getDX(loadᵢ))`; `front = ((cD₁·load₁ +
cD₀·load₀) · 0.5f) · tyres[0].loadedRadius`, `rear` the same with 2, 3 and
`tyres[2].loadedRadius`; `front / (getBrakePower() · frontBias)`, `rear /
(getBrakePower() · (1 − frontBias))` (the field, +0x2ca0, not
`getFrontBias`); the front unless not below the rear. **Measured**: op 9
on the Car image (`car_case.h optimalBrakeCase`), lap3 steps 21280–21290
under ABS: 11 of 11 identical (≈ 0.46).

**`Tyre::getDX(load)`** (0x140280240): `b = status.blister · 0.01`
(double), > 1 → 1, not ≥ 0 → 0; `div = b · 0.20000000298023224 + 1.0`;
`modelData.dxLoadCurve` with points → its cubic spline value; else
`lsExpX ≠ 0` → `(powf(load, lsExpX) · lsMultX) / load` (0 at load 0); else
`(load · 0.0005f) · Dx1 + Dx0` (Dx0/Dx1: tyres.ini DX0/DX1 for VERSION <
5); the quotient in double, rounded to float.

## `AISpline` — loading and `payloadAtPosition`, read 2026-11-23

From the disassembly (`ghidra_projects/decomp/spline.asm`, `v7.asm`).
**Layouts** (acs.pdb): `AISpline` (0xe0): vtable, `lapTime` 0x8 (uint),
`filename` 0x10, `version` 0x30 (int), `straights` 0x38, `InterpolatingSpline
spline` 0x50 (kml.md), `vector<AISplinePayload> payloads` 0xc0,
`straightFactor` 0xd8. `AISplinePayload` (0x54): `speedMS` 0x0, `radius`
0x4, `sides[2]` 0x8, `camber` 0x10, `direction` 0x14, `normal` 0x18,
`forwardVector` 0x24, `length` 0x30, `gas` 0x34, `brake` 0x38, `grade`
0x3c, `grip` 0x40, `distFromCorner` 0x44, `distFromNextCorner` 0x48,
`isPitlane` 0x4c, `compression` 0x50; a fresh one is all 0 but `grip` 1,
`direction` 1.

**`load`** (0x1402a8390) = `loadFast`, `calculateRadius(1)`,
`initStraights(250)` (the last two not read). **`loadFast`** (0x1402a83c0):
filename kept; the spline cleared (vtable +8) and the payloads; the file
opened binary; when it opened: `u32 version`, `printf("Loading AI Spline:
%S\n")`, `printf("AI SPLINE VERSION %d\n")`, `version < 7` →
`loadVersion6`, else `loadVersion7`; then `spline.computeSplineLength()`.

**`loadVersion6`** (0x1402a85b0): `u32 count` (`printf("LOADING AI POINTS
%u\n")`), `u32 lapTime` (`printf("LAPTIME %u")` — no newline). `step` = 3
when `version ≤ 2`, else 0 (keep all). Per point i, in order: `vec3f p`;
`version < 5` → 4 bytes skipped; `speedMS`; `gas`; `version ≥ 6` →
`brake`; 4 bytes skipped; `version ≥ 3` → `radius`, `sides[0]`,
`sides[1]`, `camber`, `direction`, `normal` (12), `length`. Then, for
`version < 6`: `f = (speedMS − prevSpeed) / (length / speedMS)`
(prevSpeed from 0); `f ≥ 0` → `gas = 1`; else `f = −f` (XORPS sign):
`f > 1` → `brake = 1`, `f ≥ 0` → `brake = f`, else (NaN) `brake = 0`;
`prevSpeed = speedMS`. `forwardVector = normalize(p − prev)` (prev from
(0, 0, 0), the file's previous point, kept or not). Kept when `step == 0`
or `i % step == 0`: `spline.addPoint(p, pointsCount())` (the tag is the
kept index) and the payload pushed. `normalize(d)`: `len =
SQRTSS((dy² + dx²) + dz²)`; `len == 0` or NaN (UCOMISS JZ) → d as it is;
else `inv = 1/len`, (inv·dx, dy·inv, dz·inv). After the loop, with more
than one payload: `payloads[0].forwardVector = normalize(point 0 − last
point)`. (A version-2 file has no `length`: `f` is ±∞ or NaN.)

**`loadVersion7`** (0x1402a8b80): `printf("LOADING VERSION 7\n")`,
`printf("Points count: %d\n", pointsCount())` (before reading: 0); `u32
count`, `u32 lapTime`, 4 bytes (not used); count SplinePoints (`vec3f`,
`pointLength`, `tag`) through `addSplinePoint`; `u32 payloadCount`; per
payload: `speedMS`, `gas`, `brake`, 4 bytes skipped, `radius`, `sides[0]`,
`sides[1]`, `camber`, `direction`, `normal` (12), `length`,
`forwardVector` (12, replaced below), 4 bytes skipped, `grade`;
`forwardVector = normalize(spline point i − prev)`; then
`InterpolatingSpline::loadGrid` (not ported: the rest of the file); the
same `payloads[0]` fix-up.

**`payloadAtPosition(t)`** (0x1402a90a0): a fresh payload; no points →
that. Else `t = spline.wrapPosition(t)` (0x1401f41e0: not closed →
`boundInsideSpline(t)`; closed → `t < 0` → `t + 1`, then `t > 1` → `t +
(−1)` (0x1404abb9c)); `i = getLastIndexFromNorm(t, &frac)` (frac from 0);
`tag = tagAt(i)` (0x1401eea90: 0 out of range); `pos = (double)(((float)(tag
+ 1) − (float)tag) · frac + (float)tag)`; `f = (float)modf(pos, &ip)`
(CVTSD2SS); `a = (int)ip % payloads.size()`, `b = (a + 1) % size` (64-bit
unsigned DIV); every float field `(b − a)·f + a`; `normal` and
`forwardVector` lerped then normalized as above; `isPitlane = a's ||
b's`.

Ported: `physics/ai_spline.h` (loadFast with both readers, payloadAt
Position; the grid of version 7 not read).

## Lap timing — `TimeLine` (0x38), `TimeTransponder` (0x98), `Track`'s time lines — ported 2026-11-23

Decompilation `ghidra_projects/decomp/timetransponder.c`, `timeline.c`,
`oddtime.c`; disassembly `timing.asm` (not in git). The helper model's
step lists of `step`, `onTimeLinePassed`, `lap`, `split`
(`ghidra_projects/helper/timetransponder/`) agreed line for line with this
reading.

**Where the lines come from.** `TrackAvatar::initTimeLines` (0x1401cbc90,
called by `TrackAvatar::TrackAvatar` at 0x1401c5780, before any car) looks
up nodes under `sim->trackNode` with `Node::findChildByName(name, true)`
(vtable +0x28; `MOV R8B,1` at every call): for n = 0, 1, … `AC_TIME_<n>_L`
and `AC_TIME_<n>_R` — both found → `Track::addTimeLine(L, R, Default)` with
each node's **local** translation (`Node::matrix` M41..M43, +0x38..+0x40);
the first missing pair ends the loop. Then `AC_AB_START_L/R` and
`AC_AB_FINISH_L/R`, all four found → `TRACK IS AN OPENTRACK`, `addTimeLine(
START_L, START_R, ABStart)`, `addTimeLine(FINISH_L, FINISH_R, ABFinish)`;
then `AC_OPEN_FINISH_L/R` → `addTimeLine(…, Default)`. Line 0 is the
finish; line k > 0 ends sector k − 1. magione: 2 lines.

**`Track::addTimeLine(p0, p1, type)`** (0x140278040): `TimeLine(p0, p1, id =
timeLines.size(), type)` appended. `type − ABStart < 2` → `isOpen = true`;
otherwise the midpoint `((p1 + p0) · 0.5f)` per axis (0x1414196ec) on the
best-lap spline (`AISplineRecorder::getBestLapSpline` 0x1402951a0 =
`&bestLapSpline`; `InterpolatingSpline::worldToSpline(mid, −1)`, kml.md)
appended to `sectorsNormalizedPositions` (Track +0x130). **`Track::
getSector(pos)`** (0x140278220, only `evaluateTimeFromTrackSpline` calls
it): the first k ≥ 1 with `s[k−1] < pos < s[k]` → k − 1 (`s[k−1] ≤ pos` and
`pos ≠ s[k−1]`), else size − 1.

**`TimeLine::TimeLine(p0, p1, id, type)`** (0x1402cadb0, from the
disassembly): both points copied, then **both y set to 0**; `length` =
`(dy² + dx²) + dz²` of p0 − p1 (squared — no root); the direction (dx, dy,
dz) = p0 − p1, its root `√((dy² + dx²) + dz²)`, normalised by `1.0f / len`
(0x1414196f0) unless it compares equal to 0 (UCOMISS + JZ, an unordered
one too); `planeNormal = (dy·0 − dz, dz·0 − dx·0, dx − dy·0)` — the zero
products are computed.

**`TimeLine::check(p)`** (0x1402caef0): only p.x and p.z read; `d0 =
((−p0.y)² + (p.x − p0.x)²) + (p.z − p0.z)²` > length (COMISS + JA: a NaN
stays in range) → `eOutOfRange` (0); the same for p1; else `((−p0.y)·n.y +
(p.x − p0.x)·n.x) + (p.z − p0.z)·n.z > 0` (SETA) → `ePositiveSide` (2), else
`eNegativeSide` (1). So a line covers the lens where both ends are within
the line's length.

**`TimeTransponder`** (Car +0x1f8): `t` (ms of the current lap), `lastLap`,
`bestLap`, `lapCount`, `finishLinePassed`, `wasLastLapValid`, `status`
(TimeLineStatus {isValid, lastResponse, lastTime}, 0xc each), `lastLapSplits`,
`bestLapSplits` (sized and cleared only — none of the transponder's own
functions writes it), `currentSplits`, `car`, `isFirstLapArmed`, `cuts`,
`extInvalid`, `openTrackState`, `isOpenTrack`. `Car::Car` (0x14026bf00)
zeroes all; **`init(car)`** (0x1402907c0, the call at 0x14026d3a8 after
PenaltyManager::init): counters and cuts 0, finishLinePassed and
wasLastLapValid false, `isOpenTrack = track->isOpen`, status resized to the
line count, the three split vectors to the same count with 0.

**`step(dt)`** (0x1402911f0, Car::stepComponents' call at 0x140276755,
every car, after StabilityControl): `finishLinePassed = false`; for each
line i: r = `check(tyres[0].getWorldPosition())` (0x140280630:
`Tyre::worldPosition`); `st = getStatus(i)` (out of range: "ERROR:
TimeTransponder::getStatus, index out of bound:" and ksGenerateCrash);
r == Positive and `st.lastResponse` == Negative → on a closed track and a
`Default` line: `onTimeLinePassed(i, i == 0)`, then `valid =
wasLastLapValid && isValid()`, i == 0 → `lap(valid)`, else `split(i − 1)`;
on an open track: `ABStart` → openTrackState Started, cuts 0, t 0,
extInvalid false; `ABFinish` → `onTimeLinePassed(i, true)`, `lap(true)`,
NotStarted. Every line: `st.lastResponse = r` (after `lap`, which clears
the statuses). Then, unless a Race (SessionType 3) whose `startTimeMS −
physicsTime > 0`: **`t = (uint)(int64)((double)t + 3.0)`** (3.0 at
0x1404c80e8, the add at 0x140291399) — the clock counts steps, not dt — and
on an open track not started, cuts and t back to 0.

**`onTimeLinePassed(i, isFinish)`** (0x140290c20): `status[i].isValid =
true`; **`time = (uint)(int64)(getOddTimeOffset() + (double)t)`** where
`PhysicsEngine::getOddTimeOffset` (0x140263a90) is `(double)(stepCounter %
3)` (stepCounter unsigned) — 0, 1 or 2 ms on top of the 3-ms clock;
`status[i].lastTime = time`. Not the finish: i == 1 → `currentSplits[0] =
status[1].lastTime`; else `currentSplits[i−1] = status[i].lastTime −
status[i−1].lastTime`. The finish: `Car::getPenaltyTime() > 0` →
`setBlackFlag(true, eCut)`, invalidate; else `PenaltyManager::
checkBlackFlag` → `setBlackFlag(true, eJumpStart)`, invalidate; else
finishLinePassed true and, **when `isValid()`**: wasLastLapValid true;
`t < bestLap || bestLap == 0` (**t**, not time: CMP at 0x140290d00) →
bestLap = time; lapCount + 1; lastLap = time; `lastLapSplits[0] =
status[1].lastTime`, `lastLapSplits[k] = (k == n−1 ? status[0] :
status[k+1]).lastTime − status[k].lastTime` (with one line it reads past
`status` — not measured); **t = 0**. Not valid: wasLastLapValid false;
lapCount 0 and isFirstLapArmed → t 0, cuts 0, Kers::reset / ERS::reset when
present. Either way extInvalid false and `PenaltyManager::
decreasePitPenaltyLaps(lastLap != 0)`.

**`lap(valid)`** (0x140290a50): nothing while `lastLap == 0`; otherwise
prints `LAP VALID: %d CUTS:%d, COUNT: %u`, fires `Car::evOnLapCompleted`
with OnLapCompletedEvent {carIndex = physicsGUID, lapTime = **lastLap** (the
last *valid* lap — an invalid crossing re-sends it), lapCount, splits =
`getLastLapSplits()` (0x1402906b0, a copy), eventTime = physicsTime,
isValid = valid, cuts}, clears every status {false, 0, 0} and cuts.
**`split(i)`** (0x140291150): `evOnSectorSplit` {physicsGUID, i,
currentSplits[i], cuts}. **`isValid`** (0x140290980): open track → true;
any status not valid → false; else `status` non-empty and !extInvalid.
**`invalidate`** (0x1402908f0; Car::forcePosition's call at 0x14026ff94):
statuses {false, 0, 0}, currentSplits 0. **`reset`** (0x140290e60): t,
lastLap, bestLap, lapCount, cuts 0, extInvalid false, statuses {false, 0,
0}, bestLapSplits and lastLapSplits 0, NotStarted (currentSplits,
finishLinePassed, wasLastLapValid, isFirstLapArmed kept). `addCut`
(0x140290680, from LapInvalidator::onEnterPenaltyZone at 0x1402c0475 —
InvalidateLap always, CutDetection with a black-flag surface above
35 km/h), `armFirstLap` (0x140290690, lambda b580276a's call at
0x1400d0a12 — who queues it is not read).

**What the graphics page shows** (`SharedMemoryWriter::update`,
0x140186230): `iCurrentTime` = `RaceManager::getCurrentLap(avatar).time`,
offline `CarAvatar::physicsState.lapTime` — `Car::getPhysicsState`
(0x140270d70) copies `transponder.t`, `lastLap`, `bestLap`, `lapCount` into
the physics state, which the avatar takes once per graphics frame. The
lap and sector fields (iLastTime, lastSectorTime, completedLaps) come from
RaceManager's getters over RaceTimingServices' LapDB, fed by the events —
not read yet.

Ported: `physics/time_line.h` (TimeLine, TrackTiming::addTimeLine without
the sector positions), `physics/time_transponder.h` (whole; the penalty
manager, black flags, KERS/ERS resets not ported), `physics::
initTimeLines` (track_surfaces.h) over the track's kn5 trees, the car's
step, init and forcePosition's invalidate, LapInvalidator's addCut. Test:
`tests/test_time_transponder.cpp`. **Measured equal to the original's**,
read live with `tools/ac_transponder_probe` (lap_case5: the sector and
the finish crossed on the same steps, the same splits; lap_case6: the same
ms with the original's race start): docs/research/06-driven-case.md, "Lap
timing".

## The spline locator — `SplineLocator` (0x30), `SplineLocatorData` (0x28), the best-lap spline — ported 2026-11-23

Decompilation `ghidra_projects/decomp/splinelocator.c`, `spline2.c`,
`airec_load.c`, `raceeng_track.c`; disassembly `locator.asm` (not in git).

**The spline.** `Track::initAISpline` (0x1402782a0, from TrackAvatar::
initPhysics at 0x1401ca5d4) makes the `AISplineRecorder` (0x448; ctor
0x140293bf0: three AISplines, two side InterpolatingSplines, recordingStep
1.5, isActive true, then `load` and `loadHints`), then
`initStartingBounds`. `AISplineRecorder::load` (0x1402952c0): `<data
folder>/ai/fast_lane.ai` ("LOOKING FOR: %S", "LOADING SPLINE: %S"; a version
below 7 is re-saved as 7, "SAVING AND UPDATING TO 7"), the pit lane, the
side splines (`data/side_l.csv`, `side_r.csv` — "recomputing track
boundaries from side splines"), "SPLINE POINTS COUNT : %u | PAYLOADS COUNT :
%u" — only the fast lane is ported. Version 7 ends with
`InterpolatingSpline::loadGrid` (kml.md); all 129 `.ai` of the install now
read to their last byte (`ai_spline_info --all`).

**`Track::initStartingBounds`** (0x140278790): `<data folder>/data/
starting_bounds.ini` — only ks_monza66/full has one — "Loading bounds,
pcount: %d", `[BOUND_k] MIN, MAX` → `{(u32)(int64)(MIN · (float)n),
(u32)(int64)(MAX · (float)n)}`.

**`SplineLocator`** (Car +0x3e38): currentSpline (the best-lap spline),
car, currentIndex, track, normalizedPos, offset, isOutsideLimits.
`init` (0x1402ab2a0, Car::Car at 0x14026d33a, right before
StabilityControl::init): index −1, npos −1, offset 0. **`step`**
(0x1402ab5c0, Car::stepComponents at 0x140276737, before StabilityControl
and the transponder): the body's position (IRigidBody +0xa0); `0 ≤ npos`
or NaN (COMISS 0, npos; JBE) → `locateOnSpline`, else with starting bounds
`locateOnSplineWithBounds`; `normalizedPos` = that; `offset =
getSignedDistanceFromSpline(pos, npos)`; payload at npos; `w =
carHalfWidth · 2.0f`; **isOutsideLimits = `(w − offset) < −sides[0]`
(JC: a NaN counts) or `(−offset − w) > sides[1]`**.
**`locateOnSpline(spline, p, &i)`** (0x1402ab2f0): with i ≠ −1: d0 =
(dy² + dx²) + dz² of p − point i, d1 the same for `wrapIndex(i + 1)`;
`!(d1 ≥ d0)` → i = i + 1 (wrapped); `!(d0 > 2500)` (0x1404bb950: 50 m) →
`worldToSpline(p, i)`; otherwise (and for i = −1) `i =
closestPointIndex(p)` first. **`…WithBounds`** (0x1402ab400): i = −1 →
`closestPointIndexWithBounds`; else as above, the far case without the
bounds. `reset` (0x1402ab520, Car::forcePosition at 0x14027000c): npos −1,
index −1. `resetToClosestPoint` (0x1402ab530, Car::resetSplineLocator
0x140275960): index −1, locate, offset. **`getSides(out, npos)`**
(0x1402ab130): s = splineToWorld(npos), the payload, d = s − body;
`cross = fwd.z·dx − fwd.x·dz`; dist = √((dy² + dx²) + dz²) (0 for 0 or
NaN); sign 1 / 0 / −1 (NaN −1); `out[0] = |sign·dist + sides[0]|`,
`out[1] = |sides[1] − sign·dist|`.

**`Car::postStep(dt)`** (0x140275430): Car::Car registers lambda e472007d
on the engine's `evOnStepCompleted` — at 0x14026ef00 it is `MOV RCX,[RCX+8];
XORPS XMM1,XMM1; JMP postStep`: **dt is 0.0f**. It runs the car's
evOnStepComplete handlers, `SlipStream::setPosition(body position,
velocity)` (not ported), then SplineLocatorData (Car +0x3ad0): isOutside
TrackLimits, **lateralOffset = −offset**, npos, currentIndex, splineLength
= the spline's length; `getSides(sides, npos)`; **sideVelocity = (sides[0]
− previous sides[0]) / dt** — ±∞ or NaN in the original; sides; then
sidesFromIL = the best-lap spline's payload sides at npos.
`Car::getPhysicsState` copies `npos` into `normalizedSplinePosition` (the
graphics page's normalizedCarPosition, per frame).

**`Car::carHalfWidth`**: 1.0 among Car::Car's field writes; at its end
`max(RaceEngineer::getFrontTrack, getRearTrack) · 0.5f + 0.3f`
(0x3e99999a; `front ≤ rear` → rear); `getFrontTrack` (0x14027c010) =
`|suspensions[0]->getBasePosition().x · 2.0f|` (ISuspension +0x50,
0x1404a6864), `getRearTrack` (0x14027c9e0) the same with suspension 2.

**The sectors.** With the spline loaded first, `Track::addTimeLine` records
each Default line's midpoint position: magione 0.00130686595 (the finish)
and 0.525482655.

Ported: `core/spline.h` (closestPointIndex, …WithBounds, the grid search,
worldToSpline, getSignedDistanceFromSpline, wrapPosition),
`physics/ai_spline.h` (loadGrid), `physics/track_ai.h` (the best-lap
spline, initStartingBounds), `physics/spline_locator.h`, the car's init,
step, reset, postStep and carHalfWidth, the sector positions. Not ported:
buildGrid and `Spline::closestPointIndicesFlat` (no fast lane needs them),
the pit lane and side splines, the hints, AISplineRecorder's recording.
Test: `tests/test_spline_locator.cpp`. **Measured equal to the original's
step for step** (index, normalizedPos and offset bits, isOutsideLimits;
14193 live samples on the move, 0 differ): docs/research/
06-driven-case.md, "The spline locator". SplineLocatorData (sides,
sideVelocity, sidesFromIL) is not compared yet.

## The physics state (read 2026-11-25)

`CarPhysicsState` (acs.pdb 0xb70; `physics/car_physics_state.h`, every field
in order) is what the main thread sees of a car. **`Car::getPhysicsState`**
(0x140270d70) fills the caller's persistent element (PhysicsAvatar's
`currentStates`), in this order:

1. `statusBytes` = lightsOn | DRS isAvailable << 1 | isActive << 2 (when DRS
   is present); `p2pStatus` 0, or with p2p enabled 3 active / 1 no
   activations or `timeAccum ≤ coolDownS` / 2; `p2pActivations`;
   `lockControlsTime = (float)(lockControlsTime − physicsTime)`;
   `physicsGUID`; `water = water.t`; `fuel`; `fuelLaps`
   (`FuelLapEvaluator::getFuelLaps`); `airDensity`; `timeStamp =
   physicsTime`; `groundPlane = plane4f(tyres[0..2].unmodifiedContactPoint)`;
   KERS or ERS charge, input, `currentJ · 0.001f` (0x3a83126f), ERS
   isCharging; `turboBoostLevel`; `turboBov`; `engineLifeLeft`;
   `drivetrainSpeed = |getDrivetrainSpeed()|` (ANDPS); `turboBoost`;
   `engineRPM = getEngineRPM()` when ≥ 0, else 0; `lastFF_Pure = lastFF`;
   `lastFF_Final = provider's getFFGlobalGain() (+0x28) · userFFGain ·
   lastFF`; `normalizedSplinePosition`; the drift mode's points, instant
   drift, valid (not invalid and drifting), combo, extreme; the performance
   meter's split; `isGearGrinding`; `getRpmWindowStatus`; `damageZoneLevel[5]`.
2. Per tyre: `getTyreThermalState`; `wear` = −1 when `modelData.maxWearKM`
   is 0, else `min(virtualKM / maxWearKM, 1.0)` (double) **and only then**
   `wearMult = status.wearMult`; `tyreFlatSpot`; `susDamage` (ISuspension
   +0x88); `tyreInflation`; `tyreGrain`, `tyreBlister`; `tyreMatrix` =
   `getFinalTyreRotation` with the hub matrix's translation;
   `suspensionMatrix` = hub world matrix (+8); `wheelAngularSpeed` =
   angularVelocity unless `isLocked` or `sleepingFrames > framesToSleep`
   (then 0); `tyreSlip` = slipFactor, `ndSlip`, `load`, `Dy`; `camberRAD`
   (sign flipped on odd tyres, XORPS); `slipRatio`, `Mz`; `tyreSurfaceDef` =
   a copy of `*surfaceDef` **only when it is not null** (else the previous
   copy stays); `tyreDirtyLevel`; `slipAngle = slipAngleRAD · 57.29578f`
   (0x42652ee1); contact point and normal; `tyreRadius`; `tyreLoadedRadius =
   radius − depth`; `suspensionTravel` (ISuspension +0x48 → status.travel);
   `tyreVirtualKM`; `discTemps = brakeSystem.discs[i].t`.
3. `worldMatrix` (body +0x48). **The ride height** reads `s.speed` —
   **the previous step's**, step 5 writes it: `speed ≥ 2.0f` (COMISS/JNC)
   or `setupManager.minimumHeight_m ≤ 0` → `computeRideHeight(0/1,
   groundPlane)`; else `RaceEngineer::evalFront/RearRideHeight` (not
   ported: the values stay).
4. `accG`; `steer = controls.steer · steerLock`; gas, brake, clutch;
   `gear = currentGear`; `speed`; velocity (+0x78), local velocity (+0xb8),
   angular velocity (+0xa8), local angular velocity (+0xb0:
   `getLocalAngularVelocity` 0x1402ce430 = worldToLocalNormal(angular));
   `cgHeight` = body y − Σ contactPoint.y · 0.25f; `isEngineLimiterOn`
   (`Engine::isLimiterOn` 0x140285e90: `0 < limiterOn`); lap time, last,
   best, count from the transponder; `aero = {dynamicCD, dynamicCL,
   dynamicCL}`; `bodyWorkVolume = Σ |((bv.y − sv.y)·M22 + (bv.x − sv.x)·M21)
   + (bv.z − sv.z)·M23|` over the suspensions (sv: ISuspension +0xa0,
   `Suspension::getVelocity` 0x1402c1d70 = the hub's velocity; bv the body's;
   M row 2 of the body matrix; grouping from 0x1402719b7); `limiterRPM`
   (Engine +8, `getLimiterRPM`); `isRetired`; `setupState`.
5. `actionsState` 0, then — only when `!isControlsLocked && lockControlsTime
   < physicsTime` — the provider's `getAction` (+0x10) for 0, 1, 4, 10, 5,
   6, 9 into bits 0, 1, 4, 10, 5, 6, 9, and the controls' flags: gearUp 7,
   gearDn 8, tcUp 11, tcDn 12, absUp 13, absDn 14, turboUp 15, turboDn 16,
   brakeBalanceUp 17, Dn 18, drs 19, kers 20, engineBrakeUp 21, Dn 22,
   MGUHMode 27, MGUKDeliveryUp 23, Dn 24, MGUKRecoveryUp 25, Dn 26.
6. `physicsGUID == 0`: `RaceEngineer::getAntiSquat`, `getCasterRAD(front
   and rear suspension) · 57.29578f` (not ported).

**`Car::getTyreThermalState(i)`** (0x1402727b0): `temps[k][j] =
getPatchAt(stripe, j).T` with stripe `2 − k` on even tyres, `k` on odd;
`coreTemp`; `thermalInput = (roadTemperature + status.thermalInput) ·
0.0769230798f` (0x3d9d89d9); dynamic and static pressure;
`cpTemperature = getCurrentCPTemp(camberRAD)`; `lastSetIMO =
status.lastTempIMO`; `lastGrain`, `lastBlister`; `mult = thermalMultD`;
`isHot = blisterThreshold ≤ practicalTemp`.

**`Car::computeRideHeight(i, plane)`** (0x14026fc90, from the disassembly):
the pickup point p = `ridePickupPoint[i]` (+0x3df4) through the body
matrix — `wx = ((p.y·M21 + p.x·M11) + p.z·M31) + M41`, `wy = ((p.x·M12 +
p.y·M22) + p.z·M32) + M42`, `wz` like wy with column 3; `den = (n.x·0 +
n.y·−1) + n.z·0` (−1.0f at 0x1404abb9c); 0 or NaN (UCOMISS/JZ) → t = 0, else
`t = −((((n.x·wx + n.y·wy) + n.z·wz) + d) / den) · −1 + wy`; return `wy − t`.
`ridePickupPoint`: 0 from Car::Car, then after `initHeaveSprings` its z =
suspensions[0] / [2]'s `getBasePosition().z` (ISuspension +0x50).

**`SetupManager::init`**'s end (0x140289290): car.ini `hasSection("RULES")`
→ `checkRules = true`, `getFloat("RULES", "MIN_HEIGHT")`, and when that is
> 0 a second read stored in `minimumHeight_m` (−1 from Car::Car).

**`Car::getWingState`** (0x140272a20) → `AeroMap::getWingStatus`
(0x1402b5bc0): each wing's status, `angle = getCurrentModifiedAngle()`
(0x1402b2b80: the override's angle when active, else `angleMult · angle`),
`isVertical = data.isVertical`.

## The controls (read 2026-11-23)

Decompilation and disassembly: `ghidra_projects/decomp/controls.c`,
`controls.asm`, `carlock.c`, `car_core.c` (not in git). Ported:
`physics/car_controls.h`, `Car::pollControls` / `lockControls` /
`lockControlsUntil` / `setControllerProvider`, `physics/keyboard_car_control.h`.

**Layouts** (acs.pdb). `CarControls` (0x34): gearUp 0x0, gearDn 0x1, drs
0x2, kers 0x3, brakeBalanceUp 0x4, brakeBalanceDn 0x5, requestedGearIndex
0x8, isShifterSupported 0xc, handBrake 0x10, absUp/absDn 0x14/0x15,
tcUp/tcDn 0x16/0x17, turboUp/turboDn 0x18/0x19, engineBrakeUp/Dn
0x1a/0x1b, MGUKDeliveryUp/Dn 0x1c/0x1d, MGUKRecoveryUp/Dn 0x1e/0x1f,
MGUHMode 0x20, gas 0x24, brake 0x28, steer 0x2c, clutch 0x30.
`CarControlsInput` (8): steerLock, speed. `ICarControlsProvider` (0x18):
vtable, ffEnabled 0x8, ffFilter 0xc, suppressPenalties 0x10,
isAutoclutchNeeded 0x11, useFakeUndersteerFF 0x12, keyboardEnabled 0x13;
slots dtor +0x0, acquireControls +0x8, getAction +0x10, sendFF +0x18,
getName +0x20, getFFGlobalGain +0x28, isDeviceConnected +0x30,
onAutoShifterChanged +0x38, IsKeyboardControl +0x40, setVibrations +0x48,
setEngineRPM +0x50, shouldDelete +0x58. `DriverActions`: eLookingLeft 0,
eLookingRight 1, eHeadlightsSwitch 4, eChangingCamera 5, eHorn 6,
eShiftingUp 7, eShiftingDown 8, eLookingBack 9, eHeadlightsFlash 10, …
Car fields: controls 0x140, steerLock 0x174, lightsOn 0x3c7c,
lastLigthSwitchState 0x3c7d, isControlsLocked 0x3d14, lockControlsTime
0x3d18, blackFlagged 0x3d20, controlsProvider 0x3d80, vibrationPhase
0x3e18, slipVibrationPhase 0x3e1c.

**`Car::step`'s controls part** (0x140275da0, after the fuel tank joint's
ERP): `locked = isControlsLocked || (physicsTime <= lockControlsTime &&
lockControlsTime != physicsTime)`; `pollControls(dt)`; `getAction(4)` on
the provider (called unguarded — a car always has one), a rising edge
toggles `lightsOn`; a black-flagged car outside the pits back to its pit
position; updateAirPressure, the fuel, updateBodyMass; then **with a
provider and locked: gas 0, brake 1, steer 0, clutch 0**; isGentleStopping
(gas 0, brake 0.2); the penalty time (CutGas: gas ≥ 0.1 holds the
accumulator, the minimum-speed clear under 9.7222… m/s (0x411b8e39);
RecoverTime from PerformanceMeter). `AutoBlip::step` reads
`isControlsLocked` alone (0x1402b9ef0). `lockGearboxAtStartTimeMS` applies
only while `lockControlsTime <= 0`.

**`Car::pollControls(dt)`** (0x140274e70): `CarControlsInput {steerLock,
getSpeed()}`; with a provider: unless `isControlsLocked` or `blackFlagged`
→ `acquireControls(&controls, dt, &in)`, `setEngineRPM(rpm, (float)
limiter · 0.75f)`, `vibrationPhase += speed · dt`, `slipVibrationPhase +=
dt` and a five-float VibrationDef (the surfaces' vibrationGain/Length with
ksSawToothWave, sinf(vibrationPhase · 30) · |accG.y|, sinf(slip phase ·
120) · max ndSlip · 0.75 …, engine velocity / limiter, ABS ksSquareWave at
100) → `setVibrations` — the VibrationDef is not ported; otherwise gas,
brake, steer, clutch 0, gearUp, gearDn, kers false, a zero VibrationDef,
`sendFF(0, 0, 0)`, `setEngineRPM(0, 1000)`.

`lockControls(b)` (0x1402745f0): the field. `lockControlsUntil(time,
start)` (0x140274600): time 0 → 0; a lock still ahead → extended by
time; else time + start. `setControllerProvider(p)` (0x140275a70): the old
one deleted (virtual dtor with 1), the field, an RTTI cast to AIDriver
(unused), `evOnControlsProviderChanged`.

## The keyboard provider (read 2026-11-23)

`KeyboardCarControl` (0x120): minSteering 0x18, steerSpeed 0x1c,
steerOppositeDirectionFactor 0x20, steerGain 0x24, steerResetFactor 0x28,
lookAhead 0x2c, targetSpeed 0x30, steerDecelerator 0x34,
speedDeceleringFactor 0x38, turnDeceleringFactor 0x3c, intGas 0x40,
intSteer 0x44, eng (RaceEngineer) 0x48, gasPedalSpeed 0x60,
understeerSteerCorrection 0x64, currentSplinePos 0x68, oldSteer 0x6c,
validated 0x70, mouseSteering 0x71, mouseAcceleratorBrake 0x72,
oldMouseValue 0x74, mouseSpeed 0x78, activeWindow 0x80, mouseCoordinates
0x88, keys 0x90..0x108 (gas, right, left, brake, gearUp, gearDown,
glanceLeft/Right/Back, turnOnHeadlights, flashHeadlights, horn, handbrake,
brakeBalanceUp/Dn, changeCamera, absUp/Dn, tcUp/Dn, turboUp/Dn, kers, drs,
engineBrakeUp/Dn, MGUKDeliveryUp/Dn, MGUKRecoveryUp/Dn, MGUHMode), aiSpline
0x110, car 0x118.

* **ctor** (0x14010f0e0): the base inlined — 0x11/0x12 0, 0x13
  (keyboardEnabled) 1, 0x8 (ffEnabled) 1, 0xc 0, 0x10 0; RaceEngineer; the
  mouse off, mouseSpeed 1000; `validated` false, then `validate()` =
  `ksSecurity::validate("base", 2)` (0x140111920, not read; it passes on
  the install — the original drives with the keyboard); aiSpline = the
  track's AISplineRecorder; **the car's `autoClutch.useAutoOnStart` and
  `useAutoOnChange` = true**; steerSpeed 1.1, gasPedalSpeed 4, steerDecelerator
  1, steerResetFactor 1.5, lookAhead 8, steerOppositeDirectionFactor 2,
  currentSplinePos −1, steerGain 0.18, speedDeceleringFactor 1, the rest 0;
  keys 0 but headlights 8, horn 9, handbrake 0x78 (changeCamera and
  flashHeadlights not written); `readFromIni`; GetCursorPos.
* **`readFromIni`** (0x14010ff60), Documents' `cfg/controls.ini` when it
  opens: [KEYBOARD] STEERING_SPEED, STEERING_OPPOSITE_DIRECTION_SPEED,
  STEER_GAIN, STEER_RESET_SPEED, LOOKAHEAD_POINTS (getFloat), MOUSE_STEER
  (getInt > 0), MOUSE_SPEED · 10000 (0 → 1000), MOUSE_ACCELERATOR_BRAKE,
  GAS, BRAKE, LEFT, RIGHT (getHex); [GEARUP], [GEARDN] KEY unconditionally,
  [HANDBRAKE] KEY when ≥ 0; KERS, DRS, GLANCELEFT, GLANCERIGHT, GLANCEBACK,
  ACTION_HEADLIGHTS, ACTION_HEADLIGHTS_FLASH, ACTION_HORN, BALANCEUP,
  BALANCEDN, ACTION_CHANGE_CAMERA, ABSUP, ABSDN, TCUP, TCDN, TURBOUP,
  TURBODN, ENGINE_BRAKE_UP/DN, MGUK_DELIVERY_UP/DN, MGUK_RECOVERY_UP/DN,
  MGUH_MODE KEY when ≠ −1. `INIReader::getHex` (0x140235a70): getString
  into a wstringstream, `""` → −1, else `>> hex >> int`.
* **`acquireControls`** (0x14010f2e0), only when validated: oldSteer =
  steer; steer = getKeyboardSteering (or getMouseSteering — not ported)
  clamped to ±1 (NaN → 1); gas: the key with keyboardEnabled →
  computeGasCoefficient clamped [0, 1], else gas 0 and intGas 0; brake: the
  key → `RaceEngineer::getOptimalBrake` clamped [0, 1] (NaN → 0); kers,
  drs, handBrake (0/1), gearUp, gearDn, balance, abs, tc, turbo, engine
  brake, MGUK, MGUH from their keys. Every key: `GetAsyncKeyState(vk) != 0
  && keyboardEnabled`.
* **`computeGasCoefficient`** (0x14010f6f0): k = dt · gasPedalSpeed; s =
  max of the driven tyres' ndSlip (getLeftDrivenTyre 0x14027c1c0 /
  getRightDrivenTyre 0x14027ca30: FWD tyres 0, 1, else 2, 3); within (s ≤
  2.0f above 100 km/h, else (double)s ≤ 0.99) → intGas = clamp(k + intGas,
  0, 1); else intGas = intGas − k, ≤ 1 → max(0.65f, it), else 1; returns
  clamp(intGas, 0, 1).
* **`getKeyboardSteering`** (0x14010faa0): minSteering = (1 / (speed ·
  0.5 + 1)) · π; v = max(|stepSteer|, minSteering) (NaN → minSteering);
  LEFT → −v, else RIGHT → v, else 0; `steeringMovement(v, dt)`.
* **`steeringMovement`** (0x140111360): k = dt · steerSpeed; |target −
  intSteer| < k → intSteer = target; target 0 → intSteer += sign(diff) · k
  · steerResetFactor, crossing 0 stops at 0; same side (or intSteer 0) →
  speedDeceleringFactor = clamp(1 − max(0, 2/(expf(speed · −0.05) + 1) −
  1), 0.1, 1); ≤ 100 km/h: turnDeceleringFactor = clamp(|target| ·
  0.6366198, 0.1, 1), steerDecelerator = (turn + speed factor) · 0.5;
  above: steerDecelerator = speed factor; intSteer += sign(target −
  intSteer) · k · steerDecelerator; across the centre → intSteer +=
  sign(diff) · k · steerOppositeDirectionFactor; clamped ±1. Products left
  to right (0x140111416..).
* **`stepSteer`** (0x140111650): **currentSplinePos is written only when the
  best-lap spline has no points** (`TEST EAX,EAX; JNZ` at 0x1401116cd) —
  with a spline it stays −1, so the look-ahead always starts at the spline's
  point 0; the tyres' directions are computed and dropped;
  getPointAtDistance(lookAhead) into the body frame (worldToLocal, vtable
  +0x58); −(x · steerGain), not finite → 0, clamped ±0.9;
  understeerSteerCorrection > 0 → blend (v − old) · 0.1 + old (nothing
  sets it); clamped ±0.9.
* **`getCarPositionOnSpline`** (0x14010f8e0): the car's position projected
  in xz on the line point(wrap(pos − 1)) → point(wrap(pos)).
  **`getPointAtDistance`** (0x14010fc50): from wrap(pos + 1) forward until
  the xz distance from that projection is ≥ the distance (NaN walks on),
  then on segment (i − 1, i) at (dist − L)/|segment| back from i.
* **`getAction`** (0x14010f820): glance left/right/back, headlights,
  flash, change camera, horn keys; others false.

**`CarAvatar::initControls`** (0x1400d6f30, from initPhysics after
RaceEngineer): Documents' `cfg/controls.ini` [HEADER] INPUT_METHOD: WHEEL →
DICarControl, X360 → JoypadCarControl, KEYBOARD → KeyboardCarControl, AI →
AIDriver, each into `Car::setControllerProvider` directly.

**Measured in ours** (`openasetto --key-script`, the bottle's
controls.ini): locked under the ESC menu (brake 1), Drive unlocks, the gas
ramps to 1 in 0.25 s, the steering ramps to −1 at rest and to −0.82 at 55
km/h, the brake key gives getOptimalBrake (0.44). **Not compared with the
original yet**: the same script through tools/ac_input with ac_shm_log is
the measure (docs/research/06-driven-case.md, "Keyboard controls").
