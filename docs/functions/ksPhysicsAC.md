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

## Not read yet (block B continues)

`Track::step`, `stepWind`, `Car::Car` beyond initCarData (the suspensions'
construction, the fuel tank body and joint), the components (block D).
