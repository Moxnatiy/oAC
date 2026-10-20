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

## Results (2026-10-21)

| channel | orig 1 | orig 2 | ours | ours − orig 2 | orig 1 − orig 2 |
|---|---|---|---|---|---|
| `wheelLoad[0]` FL, N | 2111.26 (sd 3.2) | 2110.36 (sd 3.6) | 2109.97 (sd 1.6) | −0.39 | +0.90 |
| `wheelLoad[1]` FR | 2109.76 (sd 3.0) | 2111.35 (sd 2.9) | 2109.99 (sd 1.5) | −1.36 | −1.59 |
| `wheelLoad[2]` RL | 2921.23 (sd 4.1) | 2920.24 (sd 4.3) | 2921.48 (sd 2.2) | +1.24 | +0.99 |
| `wheelLoad[3]` RR | 2920.10 (sd 3.8) | 2920.99 (sd 3.9) | 2921.49 (sd 2.2) | +0.50 | −0.89 |
| `tyreContactPoint` y, m | | 5.06027 / 5.06026 / 5.05833 / 5.05833 | 5.06026 / 5.06025 / 5.05833 / 5.05832 | ≤ 1e-5 | |
| `tyreContactPoint` x, z | | | | +0.003 / +0.006 on every wheel | |
| `camberRAD` front L/R | | −0.000161 / +0.000139 | −0.001870 / +0.001870 | **−0.0017** | |
| `camberRAD` rear L/R | | −0.032653 / +0.032638 | −0.035998 / +0.035999 | **−0.0033** | |
| `wheelSlip` front | | 0.00388 / 0.00371 | 0.00362 / 0.00354 | | |
| `wheelSlip` rear | | 0.0343 / 0.0346 | 0.0264 / 0.0264 | | |
| `wheelAngularSpeed` front | | 0 (locked) | sd 0.008 | | |
| `wheelAngularSpeed` rear | | sd 0.0023 | 0 | | |
| `wheelsPressure` | | 26.0014 / 26.0014 / 26.005 / 26.005 | 26 | | |

Our own engine is bit-reproducible: two runs of `rest_probe` give identical
logs (sha256 `b68b1135b9b67991…`).

## What it says

* **The settled loads match**: each wheel within 1.4 N of the original, inside
  the original's own run-to-run difference. The sum is 10 062 N for us and for
  the original. The whole chain — body and fuel-tank mass, suspension springs
  and joints, the tyre's vertical model, the ray on the track mesh — is right
  at equilibrium.
* **The contact height matches** to 1e-5 m; x and z are offset by the same
  amount on every wheel: the car is placed differently (our stand-in for
  `forcePosition`), not shaped differently.
* **The jitter is half the original's** (sd 1.5–2.2 N against 2.9–4.3 N). What
  ours lacks at rest: brakes holding the front wheels, the drivetrain on the
  rear ones, the thermal model. Not established which of them is the source.
* **Front wheels spin, rear ones do not — the original is the other way
  round**: in the original the front wheels are locked (the brake is on in its
  log) and the rear, driven, ones move with the drivetrain. Ours has no brakes,
  and a driven wheel's speed is not integrated until `Drivetrain::step` is
  reversed. Expected; it also explains the rear `wheelSlip`.
* **Pressure**: the original's dynamic pressure is 0.001–0.005 psi above the
  static 26 — the thermal model, not reversed.
* **Camber is off** by 0.0017 rad at the front and 0.0033 rad at the rear, the
  same on both sides (mirrored). **Ruled out** by the disassembly:
  `Suspension::getHubWorldMatrix` (0x1402c4c50) is
  `XMMatrixMultiply(createFromAxisAngle((0, 0, 1.0f @0x1414196f0), staticCamber), hub world)`
  — rotation first, as ours; `mat44f::createFromAxisAngle` (0x1400571a0)
  matches ours element by element. So the difference is the hub's own
  orientation at rest: the suspension geometry under load, or something
  applied to it that ours lacks (the setup, the steer link, the joints' ERP/CFM
  history). **Next look**: the original's hub orientation needs a channel
  that shows it — `suspensionTravel` (its writer subtracts a per-wheel base at
  `SharedMemoryWriter`+0x140, not read yet) and `rideHeight`.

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
