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

## Second pass (2026-10-22): assists, TC, blankets

**The replay holds no assist state.** The frame's `status` bits
(`recordFrame`): 0x1 actions bit 20, 0x2 `statusBytes & 4` (DRS active), 0x4
`statusBytes & 1` (lights), 0x8 actions bit 6, 0x10 / 0x20 actions bits 0 /
1 (look left / right), 0x40 / 0x80 actions bits 8 / 7, 0x200 gear grinding,
0x400 drift valid, 0x800 lap start, 0x1000 actions bit 10, 0x2000 KERS
charging. `statusBytes` (`Car::getPhysicsState`): 1 lights, 2 DRS available,
4 DRS active. So which assists the recorded session ran is not known.

**TractionControl** ported (`physics/traction_control`, ksPhysicsAC.md
"TractionControl"): mercedes_sls_gt3's `electronics.ini` has TC present and
active, 0.10 slip ratio limit, 130 Hz, from 40 km/h. With it the rpm above
40 km/h comes down to the recording's neighbourhood; below 40 km/h the
wheelspin stays.

**Tyre blankets** ported (`Tyre::stepTyreBlankets` 0x140284f10; `optimumTemp`
from the performance curve). `replay_drive --blankets` (the session's
`allowTyreBlankets` assumed on — not read from the replay): **the launch
wheelspin is gone** — position error 0.07 m at 0.3 s, 0.61 m at 1.2 s, 4.7 m
at 3 s, 15 m at 6 s; across the heading 0.2 m at 1.2 s.

**The next difference: the gearing.** The recorded rpm / speed is ~1.2× ours
in every gear (1st at 1.2 s: 79.5 against 66.2 rpm per km/h; 2nd, 3rd the
same), and our car accelerates less. The recorded car's setup (final drive,
gear set) is not in the replay; ours is the default. Candidates: the setup's
gearing, the tyres' rolling radius. Not settled — finding the recorded
setup (or a recording made with a known setup) comes first.

The limiter: engine.ini `LIMITER=7000`, `LIMITER_HZ=25`, ported before
(`ACEngine`); the earlier ~6900 plateau was it, with the wheels spinning.

## Third pass (2026-10-22): a recording with a known setup — an AI race

**The recording.** race.ini (the bottle's, backup kept): spa, a race
(`[SESSION_0] TYPE=3 LAPS=1 SPAWN_SET=START`, player starting 3rd), car 0 the
player (mercedes_sls_gt3, not driven), cars 1 and 2 AI mercedes_sls_gt3
(`AI_LEVEL=100 AI_AGGRESSION=0`), `[TEMPERATURE] AMBIENT=26 ROAD=32`; the
user's assists.ini as it is (`TYRE_BLANKETS=0`). The session waits on the
grid until started: `ac_command.py start` (0x45, `Sim::startGame`) 5 s after
log.txt's `TIME TO INIT` — the first run without it left every car idling on
the grid. After 100 s, `ac_key close` (WM_CLOSE): the game shuts down
normally, prints `RETIRING PLAYER FOR QUITTING THE RACE BEFORE THE END` and
`Saving replay: …/replay/temp/AC_<date>_R_mercedes_sls_gt3_spa_`
(`ReplayManager::shutdown` 0x14015b1c0 → `save`; replay.ini `[AUTOSAVE]
ENABLED=1`, `[QUALITY] LEVEL=3` = 30 ms frames). Kept as
`captures/replays/ai_race_spa_sls.acr` (not in git): 3 cars × 3927 frames,
12 track objects a frame; `src/replay` reads it to its last byte. log.txt
also shows the player's car loading a saved setup (`Setup change for Car …
CAMBER_LF from 0.061085 to 0.059341` …); the AI cars print only their tyre
compound (`AI car: 1 setting compound: 1`).

The AI holds 6700–7000 rpm on the grid in neutral (gas 42, brake 216), and
first presses the gas at frame 786.

**The gearing matches.** `replay_drive ai_race_spa_sls.acr --car 1 --start
780`: in 2nd (gear index 3) the recorded rpm / speed is 53.2, ours 53.2. The
benchmark car's ~1.2× was its setup, not our drivetrain.

**What now differs: the launch.** The recorded AI car spins its rear wheels
hard in 1st (frame 1000: fronts 41 rad/s, rears 65; rpm / rear wheel speed
stays 8.57 — the clutch is closed) and modulates the gas every frame (51,
127, 255…), yet it accelerates harder than ours (50.4 against 45.4 km/h at
6.6 s; position error 1.5 m at 6.6 s, 8.5 m at 9 s). Our rear wheels slip
less. Candidates, in order:

1. **`SCTM::solve` at large slip** — the oracle (op 7) has checked it only at
   the rest's small slips; the falloff and maxSlip branches have not run in
   it. Next: an op-7 case from a high-slip step of this drive;
2. the gas held for 10 steps while the AI changes it more often than the
   30 ms frames show;
3. blankets: not used in this session (assists.ini `TYRE_BLANKETS=0`) — the
   run without `--blankets` is the faithful one here.

## Fourth pass (2026-10-22): an AI car is not the plain car

**The injection.** A start mid-acceleration (`--start 1016`) lost the front
wheels' speed on the first step: `Tyre::reset` leaves `oldAngularVelocity`
0, and `updateAngularSpeed` locks a wheel whose sign changed from it. The
tool now sets it with the speed (`Tyre::injectAngularVelocity`, a harness
setter).

**What the AI changes** (docs/functions/ksPhysicsAC.md, "AIDriver"):

* `AIDriver::AIDriver` turns its car's TC and ABS off — our TC was cutting
  the engine every few steps at 5–8 % slip;
* `stepSuperhuman`, every step, cuts the gas to 0.2 · request while the
  driven tyres' ndSlip is above 1 (oversteerTCMult when the rear slides
  more; 4+ and 0.5 · request at the start). The recording samples the gas
  once per 30 ms frame: its frames of gas 51 (= 0.2 · 255) and 127 at the
  start are those cuts. The recorded car holds ndSlip ≈ 1.0 frame after
  frame;
* `stepGasBrake` sets every tyre's `aiMult` to 1.001f on gas without brake —
  `SCTM::solve`'s `useSimpleModel`, asy = 1: no falloff past the peak. At the
  launch (ndSlip ≈ 8, asy 0.85) that is 1/0.85 more force than the plain
  tyre: our launch was 13 % slower until this;
* the AI chose its own setup: log.txt `Setup change … [1] WING_1 from 2 to
  1` — the setup items ARB_* and WING_n are now created
  (`SetupManager::initItems`, 0x140289570);
* forces that are not the car's: a sideways push toward the AI's line, up to
  mass · 2 N, and a push back before brake points, up to mass · 5 N, on
  every AI car but car 0 (`physicsGUID != 0`).

`replay_drive --ai --ai-oversteer 1.176317 --setup WING_1=1` repeats the
first three (the oversteer factor is log.txt's `AI OVERSTEER FACTOR` for car
1; the gas request behind a cut frame is taken as 1 — an inference of the
tool; `isEngaged` and the humanizer's mistakes taken as off). Kept with the
replay: `captures/replays/ai_race_spa_sls.log.txt`.

**Result** (`--car 1 --start 780`, from the grid; respawn diff unchanged —
the ARB/WING items change nothing on lotus_elise_sc at rest):

| t (s) | frame | km/h recorded / ours | rpm recorded / ours | position error (m), across the heading |
|---|---|---|---|---|
| 4.8 | 940 | 6.90 / 6.52 | 4876 / 4640 | 0.04, 0.00 |
| 5.4 | 960 | 20.80 / 20.53 | 6636 / 6618 | 0.08, 0.01 |
| 6.0 | 980 | 35.34 / 35.16 | 3880 / 3822 | 0.11, 0.03 |
| 6.6 | 1000 | 50.39 / 50.29 | 5316 / 5402 | 0.34, 0.31 |
| 7.2 | 1020 | 65.69 / 64.99 | 4680 / 4609 | 1.53, 1.51 |
| 8.4 | 1060 | 97.04 / 96.45 | 6620 / 6506 | 6.48, 6.42 |

The speed follows within 1 % through first gear: from frame 1020 to 1060 the
recording gains 31.35 km/h, ours 31.46. (Injected at 1016 instead, ours
gains 4 % less: the injection's tyres are at 26 °C, the launch's ~30 °C —
`thermalMultD` 0.84 against 0.87 — so the launch run is the measure.)

**What diverges now is sideways**: the error is all across the heading,
from 0.3 m at 6.6 s to 6.4 m at 8.4 s — the AI's sideways push is not
reproduced (it needs the AI's line and offset: the AI spline and
`AIDriver`'s offsets). Off the line, our car meets the kerb after the shift
to second (a rear load of 540 N against the recorded 4900 at 9.0 s) and the
comparison ends there.

## Next

* A recording without the AI's forces: car 0 (`physicsGUID` 0) driven by
  the AI with `useMagicForces` off, or by recorded inputs — who sets
  `useMagicForces` is not read yet;
* the gear change: the recording shows neutral for ~4 frames (CHANGE_UP_TIME
  100 ms); the tool forces each recorded gear, the original's shift
  sequence (`Drivetrain` requests, cutoff, autoclutch) is not ported;
* the wear curve in the grip (`WEAR_CURVE`, TYRE_WEAR=1 here), not ported.

## Fifth pass (2026-10-28): shifts by paddle, the benchmark's car 0

* **Shifts** go through `GearChanger` / `Drivetrain::gearUp/gearDown` (a
  paddle press when the recorded gear changes; `--forced-gears` for the old
  way). Out of a standing N the gear is engaged at once (the request ran
  while the recording still showed N). The AI drive now passes 2nd and 3rd
  without the wheel lock-up of the fourth pass; its own ABS
  (`stepSuperhuman`, `aiAbs`) is applied. It still leaves the line after
  ~10 s (the AI's sideways push, not reproduced).
* **The benchmark's setup, measured**: `acr_info --car 0 --gear-ratios`
  (median engine ω over rear-wheel ω per gear, gas on, no brake): 9.3756,
  7.4999, 5.7061, 4.5002, 3.8672, 3.3215 = the default gears × **3.75**
  (final.rto 12//45) — `--setup FINAL_RATIO=3.75` (the item is ported).
* **Input sampling**: the launch's steering swings (−288°, −41°, −90° in
  successive frames) held for 10 steps gave a 1.5° yaw error in 0.15 s;
  `--lerp-steer` (blending like the replay's playback) halves it. A new
  `yaw` column shows the heading error.
* **Result** (`replay_drive benchmark.acr --car 0 --start 60 --setup
  FINAL_RATIO=3.75 --blankets --lerp-steer`, car 0 has `physicsGUID` 0, no
  AI forces): acceleration to 166 km/h through 2nd–5th, braking with ABS,
  downshifts 5→2 and La Source: **position error ≤ 5.7 m, across ≤ 4 m over
  12 s; speed within 1–2 %**. Remaining: ~1 km/h lost in the first 0.75 s
  after the injection (less rear slip: 0.057 against 0.071 slip ratio), the
  compound unknown (0, 1, 2 change little), blankets assumed.

## Sixth pass (2026-10-28): the assists and the clock

* The car now has Autoclutch, AutoShifter and AutoBlip (ksPhysicsAC.md).
  `--ai` sets them as `AIDriver::AIDriver` does (shifter off, autoclutch on
  for starts and changes, autoblip on). The player car takes `--assists
  c,b,s`, mirroring `DrivingAssistManager`'s cfg/assists.ini. They are off
  by default because the recording's assists are not known. A car's
  `[AUTOBLIP] ELECTRONIC` blips whatever the assist says.
* `--clock-start ms`: AutoBlip compares the absolute `physicsTime` with
  `blipStartTime` (0 from `init`), so a clock that starts at 0 would blip
  through the first `blipPerformTime` ms. The default is the start frame's
  time in the recording (`start · recordIntervalMS`, 1800 ms from frame
  60).
* The injected start also sets the autoclutch's `clutchValueSignal = 1`
  (engaged). Without that, the assist would slip the clutch from 0 over
  the first `1 / clutchSpeed` s: the car is 8 km/h slow at 6 s and 24.7 m
  off at 11.9 s.
* **Result**, the same command as the fifth pass, max position error over
  the first 12 s: `--assists` 0,0,0 5.85 m (unchanged), 1,0,0 and 1,1,0
  5.77 m, `--ai` 5.22 m; speed within 1–2 %.
* **Past 12 s** (not new: HEAD 001960c does the same): after La Source the
  heading drifts (−8° at 12.9 s) and the car leaves the recorded line. Once
  it is off the track the driven wheels and the engine run away to
  −10⁵ rpm. This is open: the first channel to diverge is the yaw after the
  hairpin, and the runaway is a second, separate failure.

## Seventh pass (2026-10-29): the mechanics the car still lacked

* Ported since the sixth pass: `StabilityControl`, the fuel consumption,
  grain / blister / flat spots, the driving assists (ksPhysicsAC.md).
  `replay_drive` keeps the engine's ctor rates (`FUEL_RATE`, `TYRE_WEAR`
  1.0): the benchmark session's assists.ini is not known.
* `--ai` now also does what `AIDriver::acquireControls` does to the
  stability control: `useBeta = true`, `gain = 2.0` (0 within 1 s of a
  collision; collisions not ported).
* **Result**, the sixth pass's command: without `--ai` unchanged up to
  12 s (5.85 m). With `--ai` the car no longer spins out of La Source
  (yaw error −16° at 12.9 s, about −24° after, where before it went to
  −75°); it still leaves the line, and the rear wheels still run away
  (−626 rad/s at 15.8 s).
* What the replay cannot give: a bit-for-bit comparison. Its inputs are
  30 ms frames and its start state is injected, and the rpm already differs
  by 1–5 % at 1 s (6252 against 6556 in 2nd gear: the gearing, fifth
  pass). Bit-exact driving needs the original driven by the same inputs
  per step (CLAUDE.md, "Measuring the original": input).

## Eighth pass (2026-10-30): after the driven case's fixes

The fixes of 06-driven-case.md's third pass (TyreModelData::Fz0 2000, the
grain/blister keys' section, LINEAR_STEER_ROD_RATIO) on the same command:

| | before (seventh pass) | now |
|---|---|---|
| player, 12.9 s | 7.2 m, yaw −25° | 5.5 m, yaw +5° |
| player, 13.9 s | 19.0 m, yaw −75° (spun out of La Source) | 5.3 m, yaw +5° |
| player, 15.8 s | 70.7 m | 7.5 m |
| player, leaves the line | ~13 s | ~19–20 s (16.9 m at 18.8 s, 41.7 m at 20.8 s) |
| `--ai`, 13.9 s | 13.1 m, yaw −24° | 6.3 m, yaw −11° |

What is left is what the replay itself carries: speed 1–2 % and rpm ~5 %
low from the first second (the gearing, fifth pass — not this car's
measured data), the inputs of 30 ms frames, the injected start state; and,
once the car is off the line (~20 s), the drivetrain running away to
−10⁵ rpm (sixth pass), unchanged.

The first 30 s, player (`--frames 1000 --every 50`; the reference is the
recording itself — two runs of the original's benchmark play the same file,
04-benchmark.md, "The shared-memory pages in the benchmark"):

| t s | 1.5 | 3 | 6 | 9 | 12 | 15 | 18 | 19.5 | 21 | 24 | 30 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| position error m | 0.42 | 0.97 | 2.6 | 4.9 | 5.9 | 6.0 | 13.8 | 21.1 | 47.0 | 168 | 588 |
| yaw error ° | 0.1 | 0.3 | 0.8 | 1.9 | 4.3 | 4.7 | 4.8 | 13.0 | 64.8 | −116 | 1.2 |
| our rpm (rec.) | 5490 (5788) | 5390 (5648) | 5640 (5768) | 5251 (5172) | 3725 (3708) | 5048 (5340) | 5678 (6004) | 6072 (6704) | −3159 | −36154 | −94234 |

Above 1 m from 3.1 s. Between 19.5 and 21 s the rear wheels reverse
(+141 → −86 rad/s) with full gas in 5th–6th, and from there they and the
engine run away.
