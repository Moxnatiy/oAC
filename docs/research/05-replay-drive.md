# 05 — The car in motion: a replay's inputs through our physics

The benchmark replay (`content/benchmark/benchmark.acr`, docs/research/
04-benchmark.md) is the only record we have of the original's car driven
with inputs: per 30 ms frame the pose, the velocity, the wheel speeds, the
rpm, the gear, the gas, the brake and the steer. `tools/replay_drive` feeds
car 0's recorded inputs into our physics (mercedes_sls_gt3 on spa) from an
injected frame-0 state and compares the trajectory, the speed and the rpm
with the recording.

## What the recording holds (ReplayRecorder::recordFrame, 0x1401609d0)

* `worldTranslation` / `worldOrientation`: `physicsState.worldMatrix`, which
  `Car::getPhysicsState` (0x140270d70) takes from `body->getWorldMatrix()`
  (vtable +0x48) — the physics body itself;
* `velocity`: `physicsState.velocity` (world), halves;
* `wheelAngularSpeed`: halves, positive rolling forward;
* `engineRPM`: half; `gear`: `physicsState.gear` (0 R, 1 N, 2 = 1st …);
* `gas`, `brake`: clamped to [0, 1] then `(char)(255 · x)` (`RANGE_UCHAR`);
* `steer`: half, `physicsState.steer = controls.steer · steerLock`
  (`Car::getPhysicsState`), i.e. degrees of steering wheel;
* no clutch, no handbrake, no assists' state read yet (the `status` bitset
  is not decoded).

## The measure and its limits

* inputs held for the 10 physics steps of each frame (`recordIntervalMS`
  30 / 3 ms) — a choice of the tool;
* **the start is injected**: nothing in the original sets a car from a
  replay frame (`ReplayManager::stopReplayMode` 0x14015b800 only resumes the
  paused physics). The tool sets the body pose, the fuel tank body (kept at
  its offset in the body frame), the linear velocity, an angular velocity
  estimated from frames 0–1, re-attaches the hubs with the body's point
  velocity, the wheel speeds (with `isLocked` cleared — `Tyre::reset`
  leaves it set, which zeroes the speed on the first step), the rear output
  shafts and the drive shaft, the engine speed and the gear
  (`setCurrentGear(force)`);
* gear changes: `setCurrentGear(force)` when the recorded gear changes — the
  original's shift is not ported; clutch 1 throughout (our drivetrain: 1 =
  engaged);
* not the recorded car: setup, fuel, tyre temperatures and pressures
  (ambient 26, road 32 — the rest runs' values; the benchmark session's are
  not known), damage;
* one car only: no other cars, no contact.

So it shows how long and how well our car follows the recorded one — not a
bit-exact comparison.

## First run (2026-10-22)

Two mistakes of the harness found by `--trace` before the numbers meant
anything: the fuel tank body left behind at the construction place (its
joint threw the body to 1000 m/s in one step), and the wheels' `isLocked`.

With them fixed (`replay_drive benchmark.acr --frames 400 --every 20`):

| t (s) | position error (m) | across the heading (m) | km/h recorded / ours | rpm recorded / ours |
|---|---|---|---|---|
| 0.6 | 0.49 | 0.04 | 21.9 / 16.3 | 4832 / 5955 |
| 1.2 | 1.84 | 0.05 | 39.6 / 29.4 | 3144 / 6967 |
| 1.8 | 3.79 | −0.11 | 56.4 / 42.7 | 4324 / 6921 |
| 3.0 | 13.9 | −5.7 | 91.3 / 51.4 | 6876 / 6835 |

The steering follows (the error across the heading stays at centimetres for
the first 1.8 s); **the first divergence is wheelspin**: from the start our
rear wheels run away and the rpm sits near 6900 while the recording stays
at 3100–4800 with the same full gas, so our car accelerates less. Candidates,
none checked yet:

* **traction control** — the recorded `gas` is the driver's input before the
  assists; the SLS GT3's TC (and whatever assists the benchmark session ran)
  is not ported (`TractionControl`, `electronics.ini`);
* cold tyres (our 26 °C) against the recorded car's;
* the engine's rev limiter / power curve on our side.

After ~3 s the car is far off the recorded line (and later off the track),
so the comparison there means nothing yet.

## Next

Read which assists the benchmark replay ran (the frame's `status` bits,
race.ini of the benchmark session if any), then `TractionControl` and the
limiter, and rerun.
