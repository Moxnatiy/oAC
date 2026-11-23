# A driven case: the original's inputs, step by step (block E)

The aim: drive the original in the bottle, record the inputs it actually
used on every physics step, and feed the same inputs into ours — a
telemetry diff of a moving car, with no replay frames and no injected
state.

## How the original takes its inputs

* **No input plugin.** acs.pdb has `ExternalCarControl` (a provider that
  would load a DLL with `fAcquireControls`/`fOutput`/`fInit`/`fShutDown`,
  size 0x1c8), but acs.exe 1.16.4 has no code for it: no public symbol, no
  function. Not a way in.
* **The keyboard provider** (`INPUT_METHOD=KEYBOARD` in the bottle's
  cfg/controls.ini): `KeyboardCarControl::acquireControls` (0x14010f2e0)
  runs on the physics thread, from `Car::pollControls` (0x140274e70), once
  per step, and reads every key with **`GetAsyncKeyState`** — gas (`GAS`,
  0x26), brake (`BRAKE`, 0x28), steering (`LEFT` 0x25, `RIGHT` 0x27,
  through `getKeyboardSteering`), gear up/down, handbrake and the rest —
  gated by `keyboardEnabled` (ICarControlsProvider +0x13). Gas and brake
  ramp (`computeGasCoefficient`), steering follows its own filter.
  `pollControls` does nothing else to the physics: the rest is the
  vibration output (`setVibrations`, vfunc +0x48).
* So the input has to be real input: **`SendInput`** in the bottle (a
  posted `WM_KEYDOWN` does not change the async key state). `tools/ac_input`
  plays a timed script of key and mouse events; tried 2026-10-29: the page's
  gas went 0 → 1 while the key was held.

## The controls lock

`Car::step` (0x140275da0), when `isControlsLocked` or `physicsTime <
lockControlsTime`, overwrites the controls after `pollControls`: gas 0,
**brake 1**, steer 0, clutch 0 — the brake = 1 of every rest capture so far.
Physics reads the lock only there and in `AutoBlip::step`.

* Locked at the session start (`RaceManager::setCurrentSession`), by
  `PitStop::isPitStopDone` (0x1400a9b80) while a pit stop runs, and by the
  session's end lambdas (0x140133c00…, `goToSpawnPosition("PIT")` + lock).
* Unlocked by the ESC menu's **Drive**: lambda 0x140195cf0 —
  `RaceManager::startRace`, `setControlsLock(false)`, the
  `evOnDriveMenuPressed` handlers. The button: `ESCMenu::addButton("drive",
  125)` (0x42fa0000) places it at (1, 125) of the menu, 97×97 (0x42c20000);
  the menu sits at the window's left edge, 100 wide. `ac_input`'s `click 49
  173` presses it (measured: the page's brake left 1 at that step).
* The UDP respawn (`tools/ac_command.py pit`) does **not** lock again. It
  does take the keyboard focus away from the game: a script starts with a
  click in the 3D view (`click 756 491`) to give it back.

## What the page gives as inputs

`SharedMemoryWriter::updatePhysics` writes `gas`, `brake`, `steerAngle`,
`clutch` from `car->controls` **after** the step. Of these:

* **gas, brake, steer** are the provider's values (or the lock's). AutoBlip
  can raise gas to `max(gas, profile)` inside the step, which gives the same
  value when applied again — so the page's gas is safe to feed back.
* **clutch** is not an input here: with the keyboard the auto clutch is
  forced on (DrivingAssistManager), and `Autoclutch::step` overwrites it
  every step.
* Not on the page: the handbrake (no key bound: 0), the gear paddles (none
  pressed; AUTO_SHIFTER=1 shifts — `gear` 1 → 2 is the shifter's).

`telemetry/recorded_controls` reads them by `packetId`; `rest_probe
--inputs <log> --inputs-offset <packet>` sets them before each logged step
(a page the logger missed keeps the previous step's controls, counted).

## The captures

`tools/ac_input/drive_case.sh <out> <script> [seconds] [rest] [--wait n |
--restart]`: the logger, `ac_command.py pit`, `rest` seconds, the script.

| capture | what | result |
|---|---|---|
| `orig_drive_probe` | first unlock (Drive click), gas 2 s | gas reached 1; a later gas press after a respawn did not register (focus) |
| `orig_case1` | unlocked; respawn at 184841, then gas 1.5 s, left 0.4 s, brake 2 s (script `captures/input_case1.txt`) | gas from 189069, 1st gear (AutoShifter) at 189468, steer from 189591, brake from 189758 |
| `orig_unlocked2x` | unlocked; two respawns, no input (298288, 304986) | **the two step-0 pages are identical** |
| `orig_brakehold` | unlocked; brake held across the respawn (92580) | step 0 identical to the unlocked ones |
| `orig_case2` | a fresh session after acs.exe had crashed; `pit` sent after 30 s; Drive; the case 1 inputs | no respawn in the log (no zero-load packet); before it the car carried 10 730 N against its 10 066 N weight, with a pit crew at the car (PitStop) — not understood, not used |

## Lap timing (2026-11-23): the transponder on lap3

The measure: the original's graphics page over lap3 (`orig_lap3.oacshm`,
`shm_log_info --stats <field> --dump N --physics-at`, the new column giving
the last physics packet the logger read before each graphics record)
against `rest_probe`'s transponder events (`SECTOR SPLIT`, `LAP COMPLETED`
with the step counter), same command as the fourth pass.

| | the original (graphics page) | ours |
|---|---|---|
| time lines | — | 2 (AC_TIME_0, AC_TIME_1) |
| sector 0 | `lastSectorTime` 119209 (≡ 1 mod 3: stepCounter % 3 = 1) | 147799 at step 49267 (49267 % 3 = 1) |
| lap | `iLastTime` 179243, valid, `lastSectorTime` → 60034 | 207374 at step 69125, valid, splits 147799 / 59575 |

* **`iCurrentTime` is `transponder.t`** (acs.md / ksPhysicsAC.md): over the
  whole log it is `3·(P − 9228)` for the physics packet P the logger read
  last — 3 ms a step, as `step` adds — and drops to 3 right after the lap.
* **The clock's origin differs**: ours runs from the first step (rest_probe
  sets no race start), the original's from packet 9228 − L (L: how many
  steps the graphics frame's physics state is behind the last packet the
  logger read — not established). The race start (`RaceManager::startRace`:
  drive + 10000 ± 1000 ms on the main thread's rand →
  `setCurrentSessionStartTime`) is not modelled in rest_probe. So the
  absolute times differ by a constant 28590 ms.
* **The sector line is crossed inside the bit-exact window** (packet ≈
  48965, the window ends at 62127): the original's crossing, from its `t`,
  is at packet 48965 − L; ours at the step that pairs with packet 48966
  (±1 in the pairing of our step counter with packets). One to three steps
  apart, with L unknown — **not established as equal**. The instrument that
  settles it: poll the original's `Car::transponder` (+0x1f8: `status[i]
  .lastTime`, `t`) with `PhysicsEngine::stepCounter`, as `ac_setup_probe`
  does for the setup — a live run.
* **The finish is outside the window** (packet ≈ 68975, after the two lost
  packets at 62127): ours' second sector is 153 steps shorter (59575
  against 60034) — the car's own divergence after the unknown inputs, not
  the transponder's.
* The arithmetic matches exactly where it does not depend on the origin:
  `stepCounter % 3` on each crossing time (1 at the sector, 2 at the finish
  in both), the last split = lap − sector (60034 = 179243 − 119209), the
  first crossing of a lap counted only when every line was passed.

Physics unchanged: the run is still bit-exact for 44 975 steps.

### Second look (same day): the transponder read live — equal step for step

`tools/ac_transponder_probe` reads car 0's `TimeTransponder` with
`PhysicsEngine::stepCounter`, the page's packetId, `physicsTime` and
`sessionInfo.startTimeMS` while the bot drives (`lap_case.sh` = lap3's
procedure + the probe). Three runs (`captures/lap_case4..6`); the loggers
lose packets at random, and a lost packet where the steer changes ends the
bit-exact window (lap_case4 at 31949, lap_case6 at 29119), so each run
measures what lies before its first such loss.

* **The clocks**: packet = stepCounter − 301 (the probe's own reads; 302
  when a step falls between them); t = 3·(stepCounter − c) for the whole
  lap; physicsTime + 3 ms a step (lap_case6: 194307 ms over 64769 steps).
* **lap_case5** (respawn packet 13476; no loss that matters before the
  finish): **the sector line at step 45817 and the finish at step 62964 in
  both**; the second sector **51440 ms in both**; the lap valid in both. The
  absolute times differ by exactly 16485 = 3·5495 ms — the original's
  clock starts at step 5495 (the race start), ours at 0. The physics is
  bit-exact through the finish; the first differing channel after it is
  `performanceMeter` (PerformanceMeter, not ported).
* **lap_case6** with the original's race start (`startTimeMS`
  28289.414995605468 at physicsTime 52501.773199999996 on step 14375 →
  `rest_probe --race-start`, moved onto our clock): the first finish
  crossing (the pit lane, an invalid lap) **at step 20750 with time 43337
  in both**; without `--race-start`, 62249. Bit-exact up to the lost packet
  (29120), so the race start's other readers (DynamicTempData) change
  nothing measurable there.

So the lap timer equals the original's: which step a line is crossed on,
its ms (with the race start and `stepCounter % 3`), the splits, validity.
What stays open: the race start inside our own session (RaceManager::
startRace's rand, the Drive), the page's lap fields through RaceTimingServices.

## The spline locator (2026-11-23): equal step for step

`ac_transponder_probe` also prints car 0's `SplineLocator` once per step it
sees (`loc <step> <currentIndex> <normalizedPos bits> <offset bits>
<isOutsideLimits>`); `rest_probe --locator-log` writes ours after every
step; `tools/ac_transponder_probe/loc_cmp.py` compares them (a sample is ours
after its step or after the step before — the probe reads inside the step
its counter names — or torn: each field from one of the two).

* The probe's busy loop cost the loggers packets (lap_case7, 8: 36–37 lost
  by both; bit-exact windows of only ~5000 steps in the pits). With a 1 ms
  sleep per loop (lap_case9) 12 were lost and it still saw 60377 steps.
* **lap_case9** (respawn packet 13254, race start injected), over the
  bit-exact window — steps 13556..29124, the pits, the pit exit, the first
  finish crossing (step 19563, 41823 ms in both) and the track at 56 km/h:
  **14193 samples, 0 differ** — 13022 equal to ours after the step, 1041 to
  ours after the step before, 130 torn; 331 distinct spline indices,
  isOutsideLimits both 0 and 1. lap_case7 and 8 (the pits only): 3941 and
  3854 samples, 0 differ.

## A lap in the app (2026-11-23): `openasetto --drive`

`openasetto --race-ini <race.ini> --drive <capture> <respawn packet>
[<startTimeMS> <physicsTime> <step>]` drives car 0 from a capture: the
physics runs in real time, at step `packet + 301` the car goes back to its
PIT spot (the original's respawn), then every step takes the page's inputs
(`telemetry::RecordedDriver`, moved out of rest_probe — rest_probe still
gives lap_case5's events and its 676436-element diff unchanged). The
transponder's events reach RaceManager through the app's frame
(physics_session's queues → onLapCompleted / onSectorSplit), and the app
prints the page's lap fields after them (`RACE step …`).

lap_case10 (respawn packet 13656, the race start 28414.666086914061 at
physicsTime 52294.404399999999 on step 14049):

| | the original's graphics page | the app |
|---|---|---|
| after the sector line | currentSectorIndex 1, lastSectorTime 116928, completedLaps 0 | the same (the split on step 45066, drained by the frame at 45069) |
| after the lap | currentSectorIndex 0, lastSectorTime 67454, completedLaps 1, iLastTime 184382 | not reached |

The lap is not reached: the app does not inject the rear toe-link anchors
(rest_probe --inject-anchors reads a world dump with tools/ode_oracle's
code), and the capture lost the packet at 45965 (rest_probe diverges there
too); the open-loop replay then leaves the line. A capture without losses
before the finish and the anchors in the app are what is missing.

## Fourth pass (2026-10-31): a lap of magione driven by a bot

**The case.** `tools/ac_drive` (`ac_drive.exe <fast_lane.ai> <s> --pit
<pit_lane.ai> --flip`) drives lotus_elise_sc from the pit box along the
pit-lane line onto the lap line with the keyboard (pursuit steering, speed
from the line's curvature — a driver's choices, nothing of them enters the
physics: the page records the controls each step used). The AI line is
read as `AISpline::loadVersion7` (0x1402a8b80) reads it: version, point
count, lapTime, a u32, then per point vec3f, pointLength, tag (20 bytes).
Session: race.ini, assists.ini, controls.ini of the bottle, copied into
`captures/lap_case/`. Procedure (a fresh acs.exe, nothing driven before the
respawn — a respawn keeps the tyres' heat, lap1 diverged at step 0 on
`tyreTempI`): start, Drive, 30 s, `drive_case.sh <out> magione.drive 175
10`, then `ac_world_dump` for the rear toe anchors. Ours: `rest_probe
--respawn-steps <packet + 300> --seconds 172 --race-ini/--assists-ini/
--controls-ini captures/lap_case/… --inject-anchors <world> 15,20 --inputs
<capture> --inputs-offset <packet>`.

**What it found, in order of the first divergence** (lap2, then lap3):

| steps bit-exact | first divergence | cause | fix |
|---|---|---|---|
| 5841 | `gas` | the cutoff rule took a released-and-pressed key (gas 0 for 68 steps, then the ramp from 0.012, no gear change) for the shifter's cutoff | a drop to 0 is the cutoff only while ours' `gasCutoff` runs, or when the recorded gear rises within the cutoff's length (the shifter cuts only on an upshift, gas > 0.2, 0x1402ba7f0); `RecordedControl::gear` |
| 6876 | `numberOfTyresOut` | `LapInvalidator::currentTyresOut`, not physics; not ported | skipped in the diff |
| 9635 | `wheelSlip[1]` (a few ulp) | `dWorldStep` (the batch: 1 of 1230 cases): a wheel's `q`/`R` — ODE's finite rotation called Apple's `sinf`/`cosf` | ODE's `dSin`/`dCos`/`dAcos`/`dAtan2` → msvcr120's (third_party/ode/OPENASETTO_CHANGES.md) |
| 16385 | tyre 0's load, camber (a curb) | the steep-hit branch of `Tyre::step` (cosA ≤ 0.96) was a stub: the normal is turned by `acosf(cosA) − acosf(0.96)` about `up × n` (createFromAxisAngle 0x140283d63, the row-vector product with the translation row 0x140283d6f..0x140283df4) | ported (tyre.cpp) |
| 21287 | `wheelAngularSpeed[0]` under ABS | ABS (RATE_HZ 240 → every 2nd step) and TC (120 → every 3rd) tick on an accumulated time that the respawn keeps; ours ran 15000 steps before the respawn, the original packet + 300 (`updatePhysics` 0x140186ef0 counts its first 300 calls) | `rest_probe --respawn-steps <packet + 300>` |
| 31597 (lap2) | `speedKmh` | a packet the logger never confirmed: the step's inputs unknown | two loggers at once, merged (`shm_log_merge`) |
| 25159 (lap3) | `wheelSlip[3]` (a few ulp) | (a) the box–trimesh collider: `_cldClipPolyToPlane` (FUN_140387880, and its copy inlined into `_cldClipping`) divides once, `1/(d0 − d1)`, and multiplies — one contact's depth 7.45e-9 where ours was −0 (op 10, step 25157). (b) Not enough: `dSolveLCP` with the box's contacts (n 50, op 2 at steps 25150–25159) differed by 1–30 ulp in x | (a) ported (`collision_trimesh_box.cpp`); (b) next row |
| 25159 (lap3) | the LCP's x, 1 ulp | `dSolveLCP` computes `s = −w[i]/δw[i]` and the N-set's `s2 = −w[k]/δw[k]` as `(−1.0f/δw)·w` (0x14039283e; 0x140392a1a.. unrolled by 4, 0x140392bdf); also `_dLDLTRemove`'s `t = L/d` is RCPPS + one Newton–Raphson step for its first r − r % 8 rows (0x14034c6bc) | ported (`lcp.cpp`, `matrix.cpp`; RCPPS as the bottle computes it: `core/sse_approx.h`, measured by `tools/rcp_probe`) |
| 42766 | `velocity[0]` (1.6 mm/s) | tyre 0 on SAND (system/data/surfaces.ini: `DAMPING=0.1`; magione's own surfaces have 0): Tyre::step puts `addForceAtLocalPos(((−damping)·v)·mass, 0)` on the car body (0x140283fa0..0x140284059) — it was a stub in ours | ported (tyre.cpp; `Tyre` gets the car body) |
| **44975** | `speedKmh` | packets 62127, 62128 lost by both loggers, the steer changing every step there (0.0916 → 0.1005): the two steps' inputs are unknown — **the measurement's end, not the physics'** | a lossless logger (open) |

lap3 is bit-exact for **44 975 steps (135 s)**: the respawn, rest, the pit
lane on the auto shifter, the lap line with throttle, braking with ABS and
TC, curbs and the car's box colliders on them, two spins, grass and sand.
Two loggers still lose packets that only live while the physics catches up
(`WAS LATE, HAD TO LOOP`): 5 at packets 62127–62337, the first two of them
end the comparison.

Instruments added for it: `rest_probe --lcp-steps <from> <to>` (with
`--lcp-case <prefix>`: every LCP of those steps as an op-2 case); **op 11**
(`tools/ode_oracle/kernel_case.h`: one of ODE's matrix kernels —
`_dSolveL1`, `_dSolveL1T`, `_dFactorLDLT`, `_dSolveLDLT`, `_dLDLTAddTL`,
`_dLDLTRemove`, `_dDot` — on a case; `ode_oracle_cmp --gen-kernels <dir> <n>`
writes n cases on random positive definite systems of n 1..64): 700 cases,
all seven kernels identical to acs.exe's; **`tools/rcp_probe`**:
`rcp_probe.exe` runs RCPPS and RSQRTPS on every float in the bottle,
`rcp_table.py` checks that the result depends on sign, exponent and the top
12 mantissa bits only (every entry; under Rosetta 2 `rcp(1.0)` is
0x3f7ff800) and writes `src/core/src/sse_approx_tables.inc`.

New instruments: `PhysicsCore::collideHook` + `rest_probe --collide-case
<prefix> <from> <to>` + op 10 (`tools/ode_oracle/collide_case.h`: a box on
a body against the mesh's nearby triangles through acs.exe's `dCollide`);
`TrackSurfaces::meshData`: 76 of 76 box–curb cases of steps 25140–25162
identical after the clipping fix. **The oracle's world snapshot has no
contact joints**: a batch case on a step with a box contact crashes (op 9's
world rebuild) — to add before the batch can cover collisions.

Not ported, seen on the way: `SpeedLimiter::step` (0x1402bb910: on a
`isPitlane` surface, above 80 km/h `acEngine.electronicOverride = 0`, above
81 `brakeSystem.electronicOverride = RaceEngineer::getOptimalBrake`; the bot
stays below 60 in the pit lane), `LapInvalidator`.

## Third pass (2026-10-30): per-function oracle in batch — the whole case bit-exact

**The method changed.** Instead of narrowing one divergence of one long
capture at a time, every ported function is checked against acs.exe's own
code on every step of a range, in one run:

* **op 9** (oracle_case.h): one generic op for any function — the case lays
  out blocks of memory in acs.pdb's layouts, the pointers between them
  (another block, an acs.exe VA, a body's RigidBodyODE wrapper, a dxJoint*,
  a PhysicsCore on the world) and the call (up to six arguments, floats in
  XMM registers); the result is every block after the call, every body and
  joint of the world, and the return value. A crash inside acs.exe is
  reported with its VA instead of hanging on Wine's debugger.
* Images on our side: `Tyre::acsImage`, `Suspension::acsImage`, and the
  case builders `tools/ode_oracle/tyre_case.h` (Tyre::step's
  addGroundContact, addTyreForcesV10, updateAngularSpeed, updateLockedState,
  stepThermalModel, stepGrainBlister, stepFlatSpot — the thermal patches and
  their connections included), `suspension_case.h` (setSteerLengthOffset, the
  five DistanceJointODE links), `car_case.h` (the Car with its tyres inline,
  AeroMap and wings — AeroMap::step). Ours after a call is the same case
  built again from the state the call left.
* `rest_probe --batch-cases <dir> <from> <to>` writes every case of every
  step of the range (plus op 3 dWorldStep and op 4 suspensions/anti-roll
  bars), `ode_oracle.exe --batch <list>` runs them in one process (5610 cases
  in about two seconds), `tools/ode_oracle/batch_cmp.sh` lists the differing
  ones in step order.

**What it found.** On orig_case3, steps 4950–5136: 5610 cases, **all
identical** — so every ported function computes what acs.exe computes on
our state, and the remaining divergence had to be in the *state itself*:
fields that the original holds and ours does not, invisible to an oracle
fed our images. Hence a third instrument:

* `tools/ac_car_dump` (ReadProcessMemory only, as ac_world_dump): the
  running original's Car (0x3f00 bytes, tyres inline) and its four
  Suspensions; `rest_probe --car-image` writes ours in the same format;
  `tools/ode_oracle/car_diff.py` names every differing field by its path in
  acs.pdb's layouts.

It showed, at rest, three static differences that act only in motion:

1. **`TyreModelData::Fz0` is 2000, not the tyre's FZ0.** The ctor
   (0x14026df19, 0x44fa0000) sets 2000 and initCompounds never writes it;
   FZ0 (2465 for lotus_elise_sc's front) goes to the SCTM and the brush
   model only. addTyreForcesV10's relaxation length `L = (((load / Fz0) ·
   R − R) · 0.3 + R) · 2` and the wear's load ratio read modelData.Fz0
   (Tyre +0x6c). Ours used FZ0: a different L moved the step where the
   relaxation factor `t = hv·dt/L` crosses its 0.04 floor — the jump of
   tyre 0's slip at step 5136.
2. **GRAIN_GAMMA, GRAIN_GAIN, BLISTER_GAMMA, BLISTER_GAIN come from the
   THERMAL section** (outside its hasSection check, after the MAX WEAR
   print), not the compound's: ours read 0 for lotus_elise_sc's 1, 0.4, 1,
   0.4.
3. **SteeringSystem::linearRatio is car.ini's LINEAR_STEER_ROD_RATIO**
   (Car::steerLinearRatio, 0 → 0.003f), copied by Car::Car right after
   SteeringSystem::init — not init's constant 0.003f. Ours diverged on the
   first step with the wheel turned (5187).

Two input-side corrections on the way: a released keyboard key gives 0 at
once (not a ramp), so a drop of the page's gas to 0 is the auto shifter's
cutoff only when the recorded gas comes back within GAS_CUTOFF_TIME (a
look-ahead in the recorded log); the steer-link oracle's ours-after now
carries every block.

**Result: `orig_case3` is identical bit for bit over all 9500 compared
steps** (respawn, rest, throttle in neutral to 8200 rpm, the shifter's cut
and first gear, pulling away, steering, braking); the eight respawns of
orig_respawn8x_v2 stay identical; 24/24 tests.

Remaining static differences in car_diff (no effect with the bottle's
settings): modelData copies ours keeps in the SCTM (lsMult/lsExp, asy,
cfXmult, brakeDXMod, speedSensitivity, camberGain, pressureFlexGain) and
ones ours does not hold (Dy0/Dy1/Dx0/Dx1, flexK, maxWearKM/maxWearMult);
the damage data (explosionTemperature 350, the suspensions' damageData —
damage is not ported, DAMAGE=0); Suspension::steerTorque (read by the
force feedback only).

## Second pass (2026-10-29): what the respawn carries, and 5134 steps of driving

**What survives `forcePosition`: the rear toe links' anchors.** World dumps
(`tools/ac_world_dump`) of one session, 30 s after a locked and after an
unlocked respawn (`captures/orig_world_locked.case`, `…_unlocked.case`),
against ours at the same step (`rest_probe --world-case … --world-step
10000`, `--pre-brake 1/0`): the only parameters that differ are the DBall
anchors of joints 5, 10 (front steer links) and 15, 20 (rear toe links).
The front ones are reseated every step from the current pose
(`SteeringSystem::step`); the rear ones only when a toe setup item
"changes" — at the session start's first step (03-car-at-rest.md, sixteenth
pass) — and keep the pose of that step through every respawn. Copying the
original's rear anchors into ours before the respawn's first step
(`rest_probe --inject-anchors <case> 15,20`, a diagnostic) makes ours' step 0
equal the original's bit for bit (0.003890211, …); the front ones change
nothing. So **the locked/unlocked difference was a coincidence**: the
captures came from different sessions, and the session start — which is not
bit-reproducible between runs (02-measuring-the-original.md) — leaves each
session its own rear anchors. Within one session, locked and unlocked
dumps have the same rear anchors.

**The UDP respawn is sometimes not acted on** (`orig_case2`, the first
`orig_case3`: no zero-load packet). `UDPCommandListener::update`
(0x1401d1570) has no guard; it takes one datagram per call. Not explained;
`drive_case.sh` now checks the log for the respawn and sends again (up to
three times).

**`orig_case3`** (the session of the two world dumps; respawn at 191279;
script `captures/input_case1.txt`): gas from step 4662, the auto shifter's
first gear at 5061, steering from 5187, brake from 5353. Ours: `rest_probe
--respawn 45 --seconds 30 --inject-anchors captures/orig_world_unlocked.case
15,20 --inputs captures/orig_case3.oacshm --inputs-offset 191279`. Three
fixes on the way, none in the physics:

* rest_probe did not publish `clutch` and `steerAngle` (both 0 at rest);
  now `car->controls.clutch`, `.steer`.
* **The page's gas is not always the provider's.** `AutoShifter::step`
  (0x1402ba7f0) runs after `Autoclutch::step` and, while its `gasCutoff`
  runs (`GAS_CUTOFF_TIME=0.30` for lotus_elise_sc: 100 steps), writes
  `controls.gas = 0` — the page shows 0, the auto clutch saw the key's gas.
  The keyboard's gas only ramps (±0.012 per step, measured), so a drop to 0
  from more than one ramp step is the cutoff: rest_probe holds the
  provider's previous gas (counted; a key released inside a cutoff window
  would not be seen).
* **The paddles must be released every step.** The keyboard provider writes
  `gearUp`/`gearDn` from the keys on every step; `AutoShifter::step`
  returns early while either is set, so a request it made must not survive
  into the next step. rest_probe sets both false before each step.

**Result: identical bit for bit for 5134 steps** — 14 s at rest, the gas
ramp in neutral to 8200 rpm, the shifter's request and cutoff, first gear,
the car pulling away to 5.4 km/h. **The first divergence is step 5136**:
tyre 0 (front left, not driven) — its `wheelSlip` 0.187474191 against
0.187454969, then `wheelAngularSpeed[0]` and the body's velocity by a few
ulp. What was checked at that step:

* `dWorldStep` on ours' world before steps 5135 and 5136 (op 3):
  identical to acs.exe's;
* every suspension's and anti-roll bar's step (op 4): identical;
* `SCTM::solve` on ours' tyre-0 input (op 7): identical — so one of the
  model's inputs differs;
* `sctm_search --scan` (new: per input, the relative change within ±5 %
  that reaches the original's ndSlip, with its Fx, Fy): load −0.53 %,
  slip ratio +0.58 %, slip angle +0.0105 %, camber +0.47 %, grip −0.014 %,
  pressure ratio −0.24 %. Load, camber and pressure are on the page and
  equal. The original's wheel-0 spin (2.38e-6 rad/s below ours, inertia
  1.2, radius 0.30) puts its Fx about 0.003 N below ours — the slip-angle
  change gives 0.0024 N, the slip ratio's 0.66 N, the grip's 0.007 N: **the
  slip angle**.
* The slip angle is relaxed (`t = hv·dt/L`, 0.04 (0x1404ada44) floor, the
  low-speed −5.5 (0x1404f8dd8) clamp): ours equals
  `addTyreForcesV10`'s instructions (0x14027f084..0x14027f21f), and
  `atanf` of this step's argument (0x1.366858p-8) is the bottle's bit for
  bit (`crt_cmp one`).

Left: the raw slip angle's own inputs — the hub's point velocity at the
contact (ISuspension vtable +0x10) and the road frame (`roadRight`,
`vec3f::normalize`) — and the relaxed angle's history before 5136, none of
which the page shows. **Next**: an oracle op for the tyre's kinematics
(`addTyreForcesV10` up to the SCTM input, on ours' hub and tyre state), or
publishing ours' slip angle per step against a dump of the original's tyre 0
state.

## Finding (first pass): the respawn carries state that ours does not

`rest_probe --respawn 45 --inputs captures/orig_case1.oacshm
--inputs-offset 184841` diverges at **step 0**: the body velocity (and
local angular velocity, pitch, roll) by up to 9e-5 m/s; tyre temperatures,
rpm, loads, everything else equal. Measured since:

* **The original's respawn depends on what came before it.** Step-0
  velocity `0.003890211, 0.00553567428, 0.00696362136` after resting
  unlocked (3 of 3: `orig_case1`, `orig_unlocked2x` twice, and
  `orig_brakehold`), `0.00384482392, 0.00553206494, 0.00688280677` after
  resting locked (8 of 8, `orig_respawn8x_v2`). Before the respawn the two
  rests differ: unlocked (brake 0) the wheels turn slightly (ω up to 0.006),
  the suspension travel and pitch settle elsewhere (e.g. travel 0.136167 vs
  0.136207 at the front left).
* **It is not the brake at step 0**: the brake held through the respawn
  (0.43 on step 0) gives the unlocked value.
* **Ours depends on nothing before it**: step 0 is the locked value whether
  the 45 s before ran with brake 0 or 1, and after 20 s or 45 s. Our
  `forcePosition` puts the body, the hubs (`attach`), the tyres, the brakes
  and the drivetrain back to fixed values; whatever the original keeps is
  not in that list (ksPhysicsAC.md, "Placing the car").

Candidates not yet measured: a field `forcePosition` / `Car::reset` /
`Tyre::reset` / `Suspension::stop`/`attach` leaves as it was in the
original and ours resets (or the other way round), or an ODE body/joint
quantity. **Next**: `tools/ac_world_dump` of the original at rest unlocked
just before a respawn, against ours (`rest_probe --world-case`), field by
field — the instrument that found the rear steer-link anchors.

Until that is found, a driven case can start only from the locked respawn
ours reproduces, which needs a respawn while locked (a fresh session's
first, as in `orig_respawn8x_v2`) followed by the Drive click; `orig_case2`
was that attempt, and its respawn did not happen.

## Keyboard controls in the app (2026-11-23)

The app now has car 0's controls provider (`physics/keyboard_car_control.h`,
docs/functions/ksPhysicsAC.md "The keyboard provider") and the lock
(`Car::step`, CarAvatar::setControlsLock queued to the physics step's
evOnPreStep). `openasetto --key-script <file>` plays a tools/ac_input
script (same format: `<ms> down|up <vk>`, `<ms> click x y`) from TIME TO
INIT instead of the keyboard; `--controls-log` prints car 0's controls
every 100 steps. The Drive button is the same client point as the
original's (`click 49 173`).

A run (`500 click 49 173`, gear up 0x20 at 2.5 s, gas 0x26 from 3 s, left
0x25 6–7 s, brake 0x28 7.6–9.6 s): locked (brake 1) until the click's fade,
then 0; gas 1 after 0.25 s (gasPedalSpeed 4); first gear, 47 km/h after 3
s; steer −0.24 → −0.82 at 53–58 km/h (speedDeceleringFactor), back towards
0 at steerResetFactor 1.8 after the release; the brake key's
getOptimalBrake 0.41–0.49 down to rest.

**Not measured yet**: the same script into the original (drive_case.sh
with ac_shm_log) against ours. Expect two inputs to differ in time: the
script's clock starts at TIME TO INIT in ours and when ac_input starts in
the bottle, and GetAsyncKeyState's "pressed since the last call" bit has
no SDL counterpart (a press shorter than a frame is lost in ours). The
page's gas / brake / steerAngle per step are the channels to compare.
