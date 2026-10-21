# The car at rest against the original (block D)

The first physics comparison: `lotus_elise_sc` at rest in magione's first pit
box (`AC_PIT_0`), our engine against the original's shared memory.

## How it is measured

* **The original**: `captures/orig_rest1.oacshm`, `orig_rest2.oacshm` — two
  separate runs of acs.exe under CrossOver, 30 s each, every physics step
  logged by `tools/ac_shm_log` (0 missed; 02-measuring-the-original.md). The
  car is already settled when the log starts, gear neutral, brake on.
* **Ours**: `tools/rest_probe` — the track's physics meshes from its kn5
  files (both surface files, see below), the car from its data, placed at
  the pit's matrix raised 0.40 m (a probe initial condition: `Car::forcePosition`
  is not reversed), 10 000 steps of `PhysicsEngine::step(0.003f)`, written as
  the same log format → `captures/ours_rest.oacshm`.
* **The comparison**: `shm_log_info <log> --stats <field> --from 10` — mean,
  standard deviation, min and max over the records from 10 s on. A step-by-step
  `telemetry_diff` is meaningless here: the two runs start in different
  states, and the original is not bit-reproducible from run to run anyway.

The measure's limits (rule 13): a settled mean says the equilibrium matches,
not that the dynamics do; the original's spread between its own runs (column
"orig 1 − orig 2") is the tolerance; channels the probe does not fill are not
compared.

## Results (2026-10-21, second pass)

After the steer link's toe and the setup at session start (below):

| channel | orig 1 | orig 2 | ours | ours − orig 2 | orig 1 − orig 2 |
|---|---|---|---|---|---|
| `wheelLoad` FL, N | 2111.26 (sd 3.2) | 2110.36 (sd 3.6) | 2109.94 (sd 1.9) | −0.42 | +0.90 |
| `wheelLoad` FR | 2109.76 (sd 3.0) | 2111.35 (sd 2.9) | 2109.97 (sd 1.9) | −1.38 | −1.59 |
| `wheelLoad` RL | 2921.23 (sd 4.1) | 2920.24 (sd 4.3) | 2921.50 (sd 2.5) | +1.26 | +0.99 |
| `wheelLoad` RR | 2920.10 (sd 3.8) | 2920.99 (sd 3.9) | 2921.50 (sd 2.5) | +0.51 | −0.89 |
| `camberRAD` FL / FR | −0.000143 / +0.000177 | −0.000161 / +0.000139 | −0.000136 / +0.000137 | +2.4e-5 / −2e-6 | +1.8e-5 / +3.8e-5 |
| `camberRAD` RL / RR | −0.032619 / +0.032650 | −0.032653 / +0.032638 | −0.032646 / +0.032645 | +7e-6 / +7e-6 | +3.4e-5 / +1.2e-5 |
| `suspensionTravel` F, m | 0.136163 / 0.136140 | 0.136110 / 0.136124 | 0.136072 / 0.136073 | −0.04 mm | +0.05 mm |
| `suspensionTravel` R | 0.141639 / 0.141613 | 0.141633 / 0.141648 | 0.141639 / 0.141640 | +0.01 mm | |
| `tyreContactHeading` x, RL − FL | | −0.002208 | −0.002221 | the rear toe | |
| `tyreContactPoint` y, m | | 5.06027 / 5.06026 / 5.05833 / 5.05833 | 5.06026 / 5.06025 / 5.05833 / 5.05832 | ≤ 1e-5 | |
| `tyreContactPoint` x, z | | | | +0.003 / +0.006 on every wheel | |
| `wheelSlip` front | | 0.00388 / 0.00371 | 0.00397 / 0.00399 | | |
| `wheelSlip` rear | | 0.0343 / 0.0346 | 0.0325 / 0.0325 | | |
| `wheelAngularSpeed` front | | 0 (locked, sd 0) | **0 (locked, sd 0)** — with the brakes; before them sd 0.009 | | |
| `wheelAngularSpeed` rear | sd 0.0022 / 0.0023, **0 on 4430 of 6643 steps** | sd 0.0022 / 0.0024, **0 on 4443 of 6666** | sd 0.0026 / 0.0028, **0 on 4444 of 6666** — with the drivetrain | | |
| `rpms` | 849–852 | mean 850.10, sd 0.34, 850–852 | mean 850.14, sd 0.43, 849–852 | | |
| `brake`, `gas`, `clutch`, `gear` (inputs) | 1, 0, 0, 1 on every step | 1, 0, 0, 1 | 1, 0, 0, 1 (set by the probe as measured) | | |
| `wheelsPressure` | | 26.0014 / 26.0014 / 26.005 / 26.005 | 25 / 25 / 26 / 26 | the thermal model | |

`suspensionTravel` is the page's: the suspension's `travel` minus
`physicsInfo.bumpStopsDn[i]` (`SharedMemoryWriter::updatePhysics`, the base at
writer +0x140 = `physicsInfo` +0x78). That `bumpStopsDn` is the suspension's own
value shows on the static page: `suspensionMaxTravel = bumpStopsUp −
bumpStopsDn` = 0.08 / 0.12 for `BUMPSTOP_UP/DN` 0.02/0.06 and 0.05/0.07.

The first pass (before the toe and the setup) had camber 0.0017 rad off at the
front and 0.0033 at the rear, and the rear toe ±0.00006 rad against the
original's ±0.0022.

Our own engine is bit-reproducible: two runs of `rest_probe` give identical
logs (sha256 `df00769d01c3845a…`, with the brakes, the drivetrain and the
engine; the loads, camber, travel rows did not move outside the spread with
them).

## What it says

* **The settled loads match**: each wheel within 1.4 N of the original, inside
  the original's own run-to-run difference. The sum is 10 062 N for us and for
  the original. The whole chain — body and fuel-tank mass, suspension springs
  and joints, the tyre's vertical model, the ray on the track mesh — is right
  at equilibrium.
* **The contact height matches** to 1e-5 m; x and z are offset by the same
  amount on every wheel: the car is placed differently (our stand-in for
  `forcePosition`), not shaped differently.
* **The jitter is half the original's** (sd 1.9–2.6 N against 2.9–4.3 N), and
  neither the brakes nor the drivetrain changed that. What ours still lacks
  at rest: the thermal model, the engine's reaction on the body (none for
  this car: `torqueModeEx` original), anything else not ported. Not
  established which is the source.
* **The brakes**: with `BrakeSystem` ported and the measured input `brake = 1`,
  the front wheels lock exactly as in the original (ω = 0 on every step):
  `brakePower · 1 · 1 · 0.72` = 1728 N·m on each front wheel (each gets the
  whole front share) holds them through `updateLockedState`.
* **The rear wheels and the drivetrain**: a driven tyre is unlocked at the
  start of every `Tyre::step` and locked again when its ω changes sign at
  low speed; when both driven tyres end up locked, `Drivetrain::step2WD`
  compares the brake torques with the engine's torque through the gearbox
  (0 in neutral) and, with the clutch open, sets the shafts to 0. Otherwise
  the shafts take the tyres' feedback torques over the drivetrain's inertia
  (both output shafts plus the gearbox's `drive` element). The signature in
  the original — ω exactly 0 on two thirds of the steps, on both wheels at
  once — is reproduced to one step in 6666 (4444 against 4443). The spread
  of the non-zero steps is 15 % wider in ours; the rear `wheelSlip` is 5 %
  low. Not established which input differs (the tyre's feedback torque at
  rest is the candidate: rolling resistance, `localMX`).
* **The engine at idle**: neutral, clutch open, gas 0. Below `MINIMUM` (850)
  the engine gives at least 15 N·m; above it only the coast term `(rpm −
  850) · coast1 · air` drags it back (`coast1 = −60 / 7650` from `[COAST_REF]`,
  `air = (1.2922 − 0.0041 · 26) · 0.8263`), so the rpm saws just above 850:
  mean 850.14 against the original's 850.10, the same 849–852 range. The
  engine starts from 0 rpm in ours (Drivetrain::init) and reaches idle within
  the first second; the original's start is not measured (its log starts
  settled), and who selects neutral at session start is not read (the probe
  sets gear 1, as measured).
* **Pressure**: the setup writes the front `pressureStatic` back to 26 over
  the compound's 25 (as the original logs), but the page shows
  `pressureDynamic = (coreTemp − 26) · pressureTemperatureGain +
  pressureStatic`, recomputed in `Tyre::step` with the thermal model's core
  temperature — not ported, so ours stays at the compound's value. The
  original's 26.0014 / 26.005 is that formula with a core slightly above 26.
* **Camber, toe, travel now match** within the original's own run-to-run
  spread. How it was found:
  1. `getHubWorldMatrix` (0x1402c4c50: `XMMatrixMultiply(createFromAxisAngle((0,
     0, 1.0f), staticCamber), hub world)`) and `mat44f::createFromAxisAngle`
     (0x1400571a0) match ours element by element — not the matrix.
  2. `suspensionTravel` matched to 0.1 mm while camber did not: with five
     distance links the hub has one degree of freedom, so the hub geometry or
     the static camber had to differ.
  3. `tyreContactHeading` showed the rear toe missing:
     `Suspension::setSteerLengthOffset` (0x1402c3290), called by the
     constructor, moves the steer link's car-side end by `TOE_OUT` and keeps
     its length (`dJointSetDBallDistance`, an addition in the binary's ODE).
  4. The original's log.txt printed `Setup change … CAMBER_LF from 0.012217
     to 0.010472`: the setup screen, built as the session loads, passes every
     item of `setup.ini` through an integer spinner. `STATIC_CAMBER=-0.7` gives
     −6.9998827 tenths of a degree (the binary's deg→rad is 0.017453f, not
     π/180), the spinner truncates to −6, and the camber becomes −0.6°; the
     rear's −2.0° → −19 is clamped to setup.ini's MIN −1.8°. The same pass
     selects the tyre compound `[COMPOUND_DEFAULT] INDEX=1` (Semislicks, not
     the Street compound 0 we had) and rewrites the front pressure.
     docs/functions/ksPhysicsAC.md, "The setup at session start".
  Our log now prints the same `Setup change` lines in the same order.
* **What the original's state at rest depends on**: the car's data *and* its
  `setup.ini` and `[COMPOUND_DEFAULT]`, through the UI at session start. A
  comparison that skips the setup pass compares a different car.

## The surfaces found on the way

The first run printed `SURFACE NOT FOUND` for 118 of magione's 292 physics
meshes (GRASS, SAND); the original's `log.txt` for the same track has none.
`SurfacesManager::SurfacesManager` (0x1401ae9b0) builds a WALL surface itself
and reads `system/data/surfaces.ini` (ROAD, GRASS, KERB, SAND) before the
track's file; docs/functions/ksPhysicsAC.md has it whole. With it: 0 unmatched.

## The crash found on the way

ODE's OPCODE sources do not see the generated `config.h`, so with 16-bit
trimesh indices they compiled `dTriIndex` as 32-bit: the first track mesh
read a vertex 32 MB past its end. third_party/ode/OPENASETTO_CHANGES.md.
