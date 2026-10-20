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
     not established.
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
8. `Autoclutch::step(dt)`; sleeping: counters on gas/clutch/gear and angular
   velocity; past `framesToSleep` the body and the fuel tank get `stop()`.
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
* the fuel tank body: `setMassBox(max(fuelKG * fuel, 0.1), 0.1, 0.5, 0.5)`
  (the fuel mass as `(float)((double)fuelKG * fuel)`; 0.1 `__real@3dcccccd`;
  the box sizes 0.1 and 0.5 as the decompiler shows them — the 0.1 comes from
  the same local, to confirm in the disassembly);
* `lastBodyMassUpdateTime = physicsTime`.

`calcBodyMass` (0x14026fb70) = `(mass - Σ suspension[i]->getMass() for the
four suspensions) + ballastKG`. So the body starts with `TOTALMASS` (from
initCarData) and **after the first second of physics time drops to the sprung
mass plus ballast**. (`lastBodyMassUpdateTime`'s initial value: not checked.)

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
| `STATIC_CAMBER` | `staticCamber` 0x18 | `−(deg · 0.017453292f)`; negated again for odd index (right wheels) |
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

## Not read yet (block D continues)

`addTyreForcesV10` and what it uses (`BrushSlipProvider`, `SCTM`),
`updateAngularSpeed`, `stepRotationMatrix`, `updateLockedState`, the thermal
model, `stepRelaxationLength`; `TyreCompoundDef`/`TyreData`/`TyreModelData`
layouts to name the keys; the track's physics surfaces and the ray caster
(`Track`, `SurfacesManager`, `RayCaster`, `PhysicsCore::createCollisionMesh`);
`Track::step`, `stepWind`; `AntirollBar`, `Drivetrain` at idle.

## Not read yet (block B continues)

`Track::step`, `stepWind`, `Car::Car` beyond initCarData (the suspensions'
construction, the fuel tank body and joint), the components (block D).
