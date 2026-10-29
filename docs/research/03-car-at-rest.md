# The car at rest against the original (block D)

The first physics comparison: `lotus_elise_sc` at rest in magione's first pit
box (`AC_PIT_0`), our engine against the original's shared memory.

## How it is measured

* **The original**: `captures/orig_rest1.oacshm`, `orig_rest2.oacshm` — two
  separate runs of acs.exe under CrossOver, 30 s each, every physics step
  logged by `tools/ac_shm_log` (0 missed; 02-measuring-the-original.md). The
  car is already settled when the log starts, gear neutral, brake on.
* **Ours**: `tools/rest_probe` — the track's physics meshes from its kn5
  files (both surface files, see below), the car from its data, placed as
  the original places it (from the sixth pass on: the `PIT` spawn set,
  `forceRotation` and `forcePosition` twice; until then the pit's matrix
  raised 0.40 m), 40 000 steps (120 s) of
  `PhysicsEngine::step(0.003f)`, written as the same log format →
  `captures/ours_rest.oacshm`.
* **The comparison**: `shm_log_info <log> --stats <field> --from <s>` — mean,
  standard deviation, min, max and the count of exact zeros; the original's
  logs from 10 s, **ours from 90 s** (from the fifth pass on: once the car
  sleeps, the last millimetre of settling takes about a minute — see below).
  `--dump n` prints a field step by step. A step-by-step `telemetry_diff` is
  meaningless here: the two runs start in different states, and the original
  is not bit-reproducible from run to run anyway.

## Twenty-first pass (2026-10-29): the remaining page channels

**Measure.** The twentieth pass's diff, skipping only `rideHeight` and
`finalFF`.

**Source.** `SharedMemoryWriter::updatePhysics` (acs.md): `tyreWear` =
`wearCurve.getValue((float)virtualKM) · 100.0f` (0x42c80000); `tc` =
`slipRatioLimit` when TC `isActive` (`isPresent` not checked); `abs` when
`isPresent && isActive`; `cgHeight` = `Car::getCGHeight` (0x1402703b0);
`autoShifterOn`, `ballast`, `airDensity`, `brakeTemp`, `brakeBias`,
`currentMaxRpm`. For the flags to match, cfg/assists.ini had to be
applied: `DrivingAssistManager` (ksPhysicsAC.md, "The driving assists"),
now `physics/driving_assists`, read by `rest_probe` from the bottle. It
also carries `FUEL_RATE=0`, which keeps the newly ported fuel consumption
at 0, as on the original.

**Result.** All eight respawns of `orig_respawn8x_v2`: **no divergence
over 13 300 steps, tolerance 0**, on every channel except the two. Without
`--skip`, only `rideHeight` (ours 0) and `finalFF` (the original's up to
0.0097, from pair 24) differ. Both are outputs: `rideHeight` is copied
once per graphics frame (`CarAvatar::setNewPhysicsState`), `finalFF` is
the force feedback (`Car::getSteerFF`, read, not ported).

## Twentieth pass (2026-10-22): the logger fixed — every respawn bit-exact

**The tear.** `SharedMemoryWriter::updatePhysics` (0x140185f20) builds the
page locally and copies it into the mapping front to back, `packetId`
first. `ac_shm_log` kept a page when two consecutive copies agreed — but
under Wine the physics thread can be pre-empted inside that copy, and both
copies then see the same half-written page. **Fix**: copy continuously; for
packet N keep the latest copy after which `packetId` still reads N (a copy
overlapping the start of N+1 fails the re-read, since `packetId` is written
first); write it when N+1 appears — the writer of N+1 cannot start before the
copy of N has ended.

**The capture.** `captures/orig_respawn8x_v2.oacshm`, the same scenario
(Steam in the bottle, `acs.exe` directly, the logger for 375 s, `ac_command.py
pit` eight times 40 s apart from 45 s): 123 047 records; 4 349 copies
rejected for overlapping the next packet, 40 packets missed (32 of them only
ever seen overlapping). Respawns (first all-zero-load packet): 11633, 25001,
38366, 51736, 65089, 78454, 91812, 105170. (In the old capture, step 13 361's
`rpms` 850 → 2 is the next respawn at 24119.)

**Result.** `telemetry_diff captures/orig_respawn8x_v2.oacshm <rest_probe
--respawn 45> --offset <respawn> --steps 13300`, tolerance 0, no
`--tolerate-stale`, skipping only the channels ours does not publish
(`tyreWear, tc, cgHeight, abs, autoShifterOn, rideHeight, airDensity,
brakeTemp, brakeBias, currentMaxRpm, accG, finalFF`): **no divergence over
13 300 steps, for each of the eight respawns.** The car at rest after a
respawn — 40 s of it — is the original's bit for bit.

## Nineteenth pass (2026-10-22): the tyre thermal model

**Measure.** The respawn diff (`telemetry_diff captures/orig_respawn8x.oacshm
<ours> --offset 10758`), now with the temperature channels in it: ours
publishes `tyreCoreTemperature` (`coreTemp`) and `tyreTempI/M/O`
(`getIMO`) like `SharedMemoryWriter`.

**Source.** `TyreThermalModel` whole from the disassembly (groupings taken
from the instructions, rule 14): `init`, `buildTyre`, `reset`,
`setTemperature`, `getPatchAt`, `addThermalInput`, `addThermalCoreInput`,
`step`, `getCurrentCPTemp`, `getPracticalTemp`, `getIMO`, and
`Tyre::stepThermalModel`'s inputs; the `[THERMAL_*]` keys and their defaults
(`TyreCompoundDef`'s ctor). Notes: ksPhysicsAC.md, "The tyre's temperature
and grip". The road temperature, `PhysicsEngine +0x104`, is 32 in the
measured session (the page's `roadTemp`); who writes it is not read.

**Why the tyres warm in the air.** `addThermalInput` adds
`thermalInput + roadTemperature` to the contact element every step, contact
or not; with no slip and no rolling that is 32 °C against an ambient of 26,
so the element under the (stationary) phase heats, and the grid and the core
follow. That is the ~3e-5 °C per step seen in the eighteenth pass.

**Result.** `tyreTempI/M/O` and `tyreCoreTemperature` are bit-exact for all
four tyres through step 51 (they part at 52, after the body has diverged).
Step 10 is gone from the diff. The first differences now:

| step | channel | why |
|---|---|---|
| 11 | `tyreDirtyLevel` [2], [3] (4.5e-6 vs 0) | `Tyre::stepDirtyLevel` is not ported |
| 13 | `heading` (1 ulp) | not looked at yet — read after the dirt, which may feed it |
| 20 | `velocity`, `localVelocity`, `localAngularVel` | downstream |

**Then the dirt and step 13.** `Tyre::stepDirtyLevel` ported (ksPhysicsAC.md,
"Dirt"): the rear tyres stand on a surface with `DIRT_ADDITIVE`, so the
dirt grows from step 11 — and the dirt scales `Fx`/`Fy`. The page's
`tyreDirtyLevel` now matches. Step 13's `heading` was **the instrument's**:
`rest_probe` computed heading/pitch/roll with `std::atan2`/`std::asin`, the
original with MSVCR120's `atan2f`/`asinf`; through `core/crt.h` it matches.

**Step 39: Wine's `asinf`.** Everything is bit-exact through step 38. At 39
the page's `wheelSlip[2]` and `camberRAD[2]` part by 1 ulp. `SCTM::solve`
on our step-39 input (op 7) is identical to acs.exe's, and `sctm_search`
fits the original's `wheelSlip` with the camber 1…28 ulp off. The camber is
`−asinf(s)` (`ksCalcCamberRAD`, 0x1402cafe0); `rest_probe --sctm-case`
now prints `s` exactly, and `crt_cmp one … asinf 0x1.14ff86p-5` through the
bottle gives `0.0338196978` against musl's `0.0338196941`: **one of the inputs
where Wine's `asinf` differs from musl's**. `(float)asin((double)x)` is not
Wine's rule either (6.6 % of the recorded inputs differ). Blocked on Wine's
`asinf` (and `acosf`, `sinf`, `cosf`, `log`): its source is LGPL — a hint
that needs the maintainer's permission to read (rule 4).

**Microsoft's own msvcr120.dll gives the same.** The game's
`Steamworks Shared/_CommonRedist/vcredist/2013/vcredist_x64.exe` (sha256
e554425243e3…) holds Microsoft's x64 runtime 12.0.21005 (cabinet `a2`, file
`F_CENTRAL_msvcr120_x64`, sha256 ad32240bb1de…), taken out with
`cabextract` into the scratchpad and placed beside a copy of `crt_probe.exe`
in `build/windows/native/` (not in git). Run with
`WINEDLLOVERRIDES="msvcr120=n"` for that process only — the bottle's
settings are not changed — `crt_probe` reports the native DLL loaded. On all
2 700 000 records of `captures/crt/cases.bin` its results are **identical
bit for bit to Wine's builtin**, and on step 39's camber argument it gives
the same `0.0338196978`. So the five functions where musl differs are MSVC's
behaviour that Wine reproduces (the eighteenth pass's "Wine changed them"
was wrong), and the bottle is as good a reference as Windows for the CRT.

**The CRT closed.** With Wine's source as a hint (maintainer's permission,
00-prior-art.md), the four functions are written in
`src/core/src/msvcrt_math.cpp` from the behaviour: `sinf`/`cosf` keep
musl's octants and `__rem_pio2f` but use Taylor kernels in double (the
doubles nearest ±1/3!…1/9!, ±1/2!…1/10!, with a one-term shortcut below
|x| ≈ 0.0078); `asinf`/`acosf` use another float rational approximation
(degree-4 numerator), `asinf` above 0.5 splits `sqrt(z)` into a 16-bit head
and a tail. `log` needed no Wine code: musl takes an FMA branch where the
compiler defines `__FP_FAST_FMA` (arm64), x86-64's msvcr120 has none;
`oac_musl_prefix.h` undefines it. **All 27 functions now equal Microsoft's
msvcr120 on all 2 700 000 records** (`crt_cmp cmp cases.bin
results_native.bin`: 0 differ).

**Step 39 passes, and the rest is the instrument.** The next "divergence",
step 52, is a **torn read** of the original's page: packet 10810 has the
front suspension of step 52 and everything else of step 51 (bit-equal to
packet 10809); from 53 on the original equals ours again. More follow
(11007, 11035, 11040 — even within one vec3, `localVelocity` z stale while x,
y are new): `ac_shm_log` copies the page while `SharedMemoryWriter` is
writing it. 94 packets of 16 000 repeat `localVelocity` whole; the partial
ones are more. `telemetry_diff --tolerate-stale` counts an element of A as
equal when it is the previous step's value in both logs (printed: 2 543
elements in 448 packets), and `--drop-a` leaves named packets out.

With `--tolerate-stale`, **the respawn is bit-exact on every published
channel for 13 360 steps** (40 s, packets 10758…24118); at 13 361 the
original's `rpms` falls from 850 to 2 — the capture's next respawn, not a
physics difference (not checked further). The logger should be fixed so
that no tolerance is needed: copy the page until two consecutive copies are
byte-identical, and recapture.

## Eighteenth pass (2026-10-22): step 10 — the CRT, SCTM, and the thermal model

**The CRT.** The maintainer chose the bottle's math as the reference. musl
1.2.5 (MIT) reproduces Wine's msvcr120 bit for bit for 22 of 27 functions
(`tanf`, `atanf`, `atan2f`, `powf`, `expf`, `logf`, `log10f`, `sqrtf`, and
every double function but `log`) on 100 000 inputs each; `asinf` (8.9 %),
`acosf` (2.1 %), `sinf`/`cosf` (0.05 %) and `log` (2 inputs) differ by an ulp
— the same in musl 1.1.24–1.2.5 (not a Wine change: Microsoft's own DLL gives the same, nineteenth pass); built with FMA
contraction musl matches *worse*, so Wine's build has none. Vendored in
`third_party/musl`; the physics calls it through `core/crt.h`. Step 10's own
calls (`sinf`/`cosf` of its slip and camber, `powf` of its loads) agree with
the bottle, and the respawn diff did not move: not this step's cause.

**SCTM::solve through the oracle** (op 7, `rest_probe --sctm-case`): on our
step-10 input acs.exe's own solve differed from ours by 1 ulp in Fx, Mz,
trail. Reading the *instructions* (not the decompilation) showed four
products grouped differently from what Ghidra prints: `vx = cosf(sa)·(speed·sr)`,
`Fx = (x/s)·(fx·dx)·load`, `trail = (3 − 2q)·(q·q)·…`, and `getPureFY`'s
`((1−r)²)·(k·s) + (3−2r)·(r·r)`. Fixed: identical bit for bit on both rear
tyres (CLAUDE.md rule 14 now says to take groupings from the disassembly).

**Still step 10.** The ray against the track (op 8: acs.exe's ODE on the hit
mesh's triangles) is identical bit for bit — pos, normal, depth. Read against
the instructions as well: `addGroundContact`, `addTyreForcesV10` up to the
solve, `getCorrectedD`, `ksCalcContactPatchLength`, `vec3f::normalize`,
`dBodyGetPointVel`, `Suspension::addForceAtPos`. `Track::dynamicGripLevel`
is exactly 1.0 here (SESSION_START 100 · 0.01f, RANDOMNESS 0, no laps); the
wear curve at 0 km is 100 · 0.01f = 1.0. Then `sctm_search`: which single
input of our solve, moved by up to 400 ulp, gives the original's page
`wheelSlip` exactly — for both rear tyres the grip **u, +23…30 ulp** (the
other single-input fits disagree between the tyres or are fields the page
shows equal).

**The cause: the tyre thermal model runs in the original.** The original's
page: after the respawn every core temperature is 26 and the surface
temperatures rise by ~3e-5 °C per step (26.0000305, 26.000061, …, 26.00033
at step 10) even in the air. `u = getCorrectedD(1)·gripMod·grip`, and
`getCorrectedD` multiplies by `thermalMultD = performanceCurve(practicalTemp)`
with `practicalTemp = (cpTemp − core)·0.25 + core` — no longer exactly 26 at
step 10. Ours keeps the temperatures at the reset value (the heat flows are
not ported). Next: `TyreThermalModel` whole.

Found on the way and ported: `TyreExternalInputs` (Tyre +0x578: when active
its load and slips replace the tyre's own); our reset zeroed
`slidingVelocityX/Y` where the original zeroes `rSlidingVelocityX/Y`
(+0x618/+0x61c, older models' fields) — harmless, corrected. Not ported yet:
`stepDirtyLevel` and `stepPuncture`, called right after the solve.

## Seventeenth pass (2026-10-22): the aero — ten steps bit for bit; the CRT

**Step 1.** acs.exe's own `dWorldStep` on our world before step 1
(`rest_probe --world-case … --world-step 1`, the oracle's op 3): identical bit
for bit. So the 1-ulp `velocity` x/z of step 1 came from a force our step
did not apply. At step 0 the car is still (aero is zero at zero airspeed); at
step 1 it moves at ~0.004 m/s, and a drag of ~1e-5 N is enough to move a
horizontal velocity that small by an ulp, while the larger vertical one does
not move — the pattern seen. `AeroMap`/`Wing` were not ported: they are now,
whole (docs/functions/ksPhysicsAC.md, "AeroMap and Wing"), with
`Car::updateAirPressure`, `Tyre::unmodifiedContactPoint` and the wind vector.

**Result.** The respawn's steps **0–9 match the original bit for bit** on
every channel we publish. The first divergence is **step 10**, the first step
with the rear tyres on the ground (wheel loads 757 and 755 N): the rear
wheels' `wheelAngularSpeed` and `wheelSlip` (~20 ulp), `velocity` z by an ulp.

**The C runtime is not the same.** The tyre path calls `atanf`, `asinf`,
`sinf`, `cosf`, `powf` (and the wings `atanf`). `tools/crt_probe` compares
them: `crt_probe.exe` runs in the bottle with `msvcr120.dll` loaded by name,
as acs.exe's import resolves there, on 100 000 inputs per function from
`crt_cmp gen`; `crt_cmp cmp` compares with Apple's libm. **The bottle's
msvcr120.dll is Wine's builtin** (`C:\windows\system32\msvcr120.dll`,
"Wine builtin DLL"; the game ships no native copy; CrossOver 26.3), not
Microsoft's. Against Apple's libm: `sqrtf`, `fmodf`, `floorf`, `ceilf` and
their double forms identical; every transcendental function differs by
**1 ulp** on 0.1–13 % of inputs (`atan2f` 13 %, `acosf` 8 %, `tanf` 7.5 %,
`asinf` 6.8 %, `atanf` 2.5 %, `sinf` 1.9 %, `powf` 0.6 %; double `tan` up to
3 ulp). Not yet shown: that step 10's divergence starts at one of these calls
(the inputs of that step are not captured yet).

What the measured original computes with is therefore Wine's math, not
Microsoft's MSVCR120 — the instrument's own limit (rule 13): on Windows the
same acs.exe would compute other last bits. Which of the two is the
reference is the maintainer's decision.

## Sixteenth pass (2026-10-22): the original's own world — step 0 bit for bit

**The instrument.** `tools/ac_world_dump` (Windows, `build.sh`; allowed by
the maintainer 2026-10-22: it only reads acs.exe's memory with
`ReadProcessMemory`, writes nothing, never touches `.bind`). It finds the
world by scanning the game's writable memory for `dxBody`'s vtable
(0x140512760) whose `dObject::world` points at a `dxWorld` (vtable
0x140512cb8), walks `firstbody`/`firstjoint` and writes the world as an op-3
case (`captures/worlds/orig_rest.case`, taken at rest; the world is read
twice and torn records reported). `tools/ode_oracle/world_diff.py` compares
two such cases field by field — ours from `rest_probe --world-case <p>
--world-step <k>` (`--world-step` new: the k-th logged step instead of the
first).

**What it showed.** Bodies, masses, inertias, flags, damping, the world's
gravity/ERP/CFM, the tank's fixed joint, all 20 links' ERP/CFM and target
distances: identical. The only parameters that differ are the **steer
links' anchors** (joints 5, 10, 15, 20). The front ones are reseated every
step from the current pose (`SteeringSystem::step`), so they follow the
state; but the **rear** ones (15, 20) are asymmetric in the original
(anchor1 x 0.397040516 against −0.397035927) where ours kept the symmetric
construction values (±0.39703998).

**The cause.** `SetupItem::onValueChanged` (acs.pdb +0x60). `initItems`
gives `TOE_OUT_LR` a lambda (`_Do_call` 0x140288f00) calling
`car->suspensions[2]->setSteerLengthOffset(0)` and `TOE_OUT_RR` one
(0x140288ee0) on `suspensions[3]`; `SetupManager::step`'s per-item lambda
(0x140288b20) calls it right after writing a changed value. At session start
the setup screen attaches the toe items and the first step "changes"
`TOE_OUT_LR` from 0.000300 to 0.000300 (log.txt: the float differs in its
last bits), so the rear links are reseated once from the pose of that step.
Ported (src/physics/src/setup.cpp; test_setup).

**Result.** The rear anchors now equal the original's bit for bit
(`world_diff.py` against `orig_rest.case`: only the front steer links
differ, which follow the state). The respawn's first step,
`telemetry_diff captures/orig_respawn8x.oacshm <rest_probe --respawn 45>
--offset 10758 --steps 1`: **every channel we publish is identical bit for
bit** (the remaining entries — temperatures, wear, aids, `accG`,
`cgHeight`, `rideHeight` — are fields our page does not fill yet). The first
divergence moved to **step 1**: `velocity` x and z by **1 ulp** (2.3e-10 at
0.0038 m/s); `localAngularVel` from step 3, `camberRAD` from step 4. It is
amplified as before (5e-8 by step 20).

The third `onValueChanged` lambda (`c6e5c161…`) belongs to the
`INTERNAL_GEAR_n` items (gearbox; not created yet).

## Fifteenth pass (2026-10-22): what force would explain step 0

**The wrench.** `tools/ode_oracle/inverse.cpp` (`ode_inverse`): the step is
linear in the applied forces, and our ODE computes acs.exe's bits, so the
response of the car body's velocity and angular velocity after step 0 to a
unit force and torque on it can be measured on our captured world and
inverted for the original's difference (page packet 10758 against our step
0). Answer, in the body's frame: a force of (0.0007, −0.0005, **0.0224**) N
and a torque of (0.0017, **−0.0400**, 0.00003) N·m — a small lengthwise push
and a yaw torque.

**Every source of force in the physics code, against it.** All 3416
functions of the physics classes decompiled
(`ghidra_projects/decomp/physics_all.c`) and every call through
IRigidBody's force slots (+0xd8 … +0x118) listed. Callers: the suspensions
and the bars (bit-exact, steps 0–2, including the dampers);
`Tyre::addTyreForcesV10` and `Tyre::addGroundContact` (with the wheel above
the ground the load is 0, and `SCTM::solve` 0x14044bc20 returns all zeros for
`load <= 0`); `Tyre::step`'s surface damping (`DAMPING > 0` only — 0 on every
magione surface; written down, not ported); `AeroMap`/`Wing` (zero at zero
airspeed); `HeaveSpring` (skipped at k = 0); `StabilityControl` (above 5
km/h, gain from the assists); `Drivetrain::step2WD` (axle and
`reactionTorques` only); the AI. None adds anything at step 0.

**Ruled out as well:** the colliders, properly this time — the even/odd test
of the fourteenth pass was wrong (the contact group of one parity is only
emptied on the next pass of that parity, so contacts would be present every
step), but a box spanning `collider.kn5`'s hull (`kn5_info --bounds`) and the
`colliders.ini` box, tested against every static geom at the pit spot, touch
nothing (`rest_probe --bbox-contacts 1`). The setup (log.txt's `Setup change`
lines are ours, line for line); `Track::step` (grip level and the AI
recorder only); `evOnForcedPositionCompleted` (only `AIDriver`/`AIDriverDrag`
subscribe); the world's contents (body, tank, rigid axle only for AXLE cars,
hubs; the tank's fixed joint, the 20 links; the bump joint is null).

So by reading, every force and every placement matches, yet the original's
step 0 is the response to a slightly different pre-step world. Running
acs.exe's whole `Car::step` on our state would not settle it: it would
compute what the verified pieces compute, from the same state. What would:
the original's own pre-step world.

## Fourteenth pass (2026-10-21): the page's alignment and the placement

1. **The alignment holds.** Packet 10757 is the resting car (loads 2115 /
   2923 N, travel 0.136, cgHeight 0.408); 10758 is the first step after the
   respawn (loads 0, travel 0.1650001 / 0.1399998 — ours, bit for bit —
   cgHeight 0.437).
2. **The placement.** `Car::forceRotation` (0x140270040) computes as ours,
   operation for operation (`right = (y·0 − z, z·0 − x·0, x − y·0)`,
   `1/√((y²+x²)+z²)`, `up = (0,1,0)`, `back = −dir`, setRotation on body and
   tank, attach every suspension, stop both). Step 0's sensitivity: one ulp
   of the spawn's height or sideways changes nothing; one ulp of the facing
   direction's x moves the lengthwise velocity by 4.6e-8 and the yaw rate by
   3e-8 — the size of the gap. But no nudge of the direction (every
   combination of ±3 ulps on x, y, z: 343 runs, `--ulp-dir/-y/-z`)
   reproduces the original's step 0: the best leaves 2.59e-7 of the
   unchanged run's 2.69e-7. The direction is not the seed.
3. **Steps 1… are amplification, not a second cause.** The gap grows from
   6.6e-8 at step 0 to 1.2e-4 at step 1 and then swings ±3e-4; our own runs
   one direction-ulp apart do the same (8.7e-8 → 7e-5 at step 2 → 9e-4 at
   step 3): the falling car on freshly placed links amplifies any seed by
   10³–10⁴ within a few steps. The oracle at steps 1 and 2: the suspensions
   (dampers now acting) and the bars bit-exact again.
4. **Ruled out as well:** the car's colliders (`colliders.ini`: one box,
   its bottom ~0.15 m above the ground; `addSphereCollider` is an empty
   folded function; the original shows no even/odd-step load difference at
   rest, which contacts — made on alternate steps — would cause); the
   world's ERP/CFM/gravity/damping (set only in `PhysicsCore::PhysicsCore`,
   with our values).

What remains is what can only be run whole: `Car::forcePosition` (its
resets of the drivetrain, brakes and tyres, `Car::reset`) and `Car::step`
around the components. The next instrument: a `Car` image good enough for
acs.exe's own `forcePosition` and `step`.

## Thirteenth pass (2026-10-21): acs.exe's own components as the oracle

`tools/ode_oracle` one level up (ops 4–6, oracle_case.h): Kunos's objects
built in acs.pdb's layout with acs.exe's vtables (`RigidBodyODE` around each
ODE body, `Suspension`, `AntirollBar`, a `PhysicsCore`, a `Car` buffer) and
acs.exe's own functions run on them. On the respawn's first step, every one
**identical bit for bit** to ours:

| what | acs.exe's code run | case |
|---|---|---|
| the four suspensions' forces | `Suspension::step` 0x1402c3390 (it really ran: the body's 8820 N, the hubs' −2310/−2100 N) | `respawn_step0_suspensions` |
| the anti-roll bars | `AntirollBar::step` 0x1402bb640 | `respawn_step0_antirollBars` |
| a suspension's construction (hub placed, the five links' anchors, lengths, erp, cfm) | `Suspension::attach` 0x1402c0fb0, `setSteerLengthOffset` 0x1402c3290, `BallJointODE::setERPCFM` | `build_s0`, `build_s2` (front, rear) |
| the body's and tank's masses | `Car::updateBodyMass` 0x140276c70 (from zeroed masses back to exactly ours) | `respawn_mass` |

Read and equal, with no oracle needed: the tyres add nothing in the air
(`Tyre::step`'s hub torque is `reactionTorques` only); `forcePosition`'s
stop of the hubs (`SuspensionStrut::stop`, shared by `Suspension`: a tail
jump to `hub->stop`); the creation order (body, tank, the tank's fixed joint
in `initCarData` as (tank, body); then each suspension's hub and links);
the tank's placement (`[FUELTANK] POSITION` as read); the fuel (exactly 30
the whole session: no consumption without gas); the wind (`setWind` never
called: no `Setting wind` in log.txt).

Traps found on the way (written into the code and the notes):
`PhysicsCore::createBumpJoint` (0x14039a0b0) is `xor eax, eax; ret` —
folded with the CRT's `_wsetargv`, it creates **no** joint, so
`Suspension::bumpStopJoint` is null and the car has 21 joints, as ours;
`DistanceJointODE`, `FixedJointODE` and `BallJointODE` share one
`setERPCFM` (0x1402cd5a0: `dJointSetBallParam` 13 / 8, each when > 0);
`Suspension::Suspension` calls `rand()` for the damage direction (±1),
which consumes the CRT's sequence — no effect until damage is ported.

Also read and ruled out (same day): the wings — `Wing::step` (0x1402b2bc0)
adds drag and lift only when the wing's local airspeed z is non-zero, and
right after a respawn every body is stopped and there is no wind; the
drivetrain and the driven tyres — `Drivetrain::step2WD`'s and `Tyre::step`'s
only body/hub torques are for AXLE suspensions or `reactionTorques`; the
hubs' mass and inertia (`HUB_MASS`, else 20 kg at 0x1404a686c; the box from
`[…] INERTIA`-less default 0.2/0.6/0.6 at 0x1404ada48/58, the same test
`(x²+y²)+z² == 0`); ODE auto-disable (`RigidBodyODE::setAutoDisable` is only
reached through the vtable, and the original's resting car keeps a velocity
jitter of ~2e-4 m/s, so its bodies are not disabled). Where the difference
shows first: the page values computed from the state *after* step 0 differ
only for the rear wheels (camber 1 ulp, contact heading) — consistent with the
body's different velocity reaching the hubs through the links, not a culprit
of its own.

Sensitivity: one ulp of the spawn's height (±1, +2), like one ulp sideways
(eleventh pass), leaves our step 0 identical. The remaining step-0
difference (~1e-5 relative in the body's lengthwise velocity and its yaw
rate) is therefore not a rounding of the placement, and every input above is
exact. Left to check: the respawn's own functions (`Car::forceRotation`
0x140270040, `Car::forcePosition` 0x14026fe10) through the oracle, and the
assumption that the page's first all-zero-load packet is the first step after
the respawn.

## Twelfth pass (2026-10-21): acs.exe's own ODE as the oracle

The instrument: `tools/ode_oracle` (CLAUDE.md, "Tools") — acs.exe mapped in
the bottle without running its entry point, its functions called on cases
captured from our run, compared bit for bit with ours.

1. **`dSolveLCP` on the respawn's first step** (n 26, nub 21): identical bit
   for bit — x and every array the solver leaves. (`nub` is 21, not 26:
   ODE's stepper counts unbounded joints, not rows, so the general Dantzig
   path runs — the same in acs.exe.)
2. **The whole `dWorldStep`** on our world from right before that step,
   rebuilt with acs.exe's own `dBodyCreate`/`dJointCreate*` in creation order
   and stepped with its `dWorldStep`: all 6 bodies (body, tank, 4 hubs) after
   the step identical bit for bit. Checked that it sees single bits: one
   ulp of one 8820 N force in the case changes the result by 1–4 ulp.

So ODE is not where step 0 parts: the difference is in what our Kunos-side
code feeds it. The page agrees: its step-0 values computed **before** the
step — `suspensionTravel`, `camberRAD`, `tyreContactPoint` — are identical to
the original's; those computed after it — the body's velocity — are not. The
gap in force terms: about 0.02 N lengthwise and 0.03 N·m of yaw.

On the way, ported: **`SteeringSystem::step`** (0x1402b81b0) — every step it
calls `setSteerLengthOffset(−(finalSteerAngleSignal · 0.003f))` on both front
suspensions, which re-anchors the steer links at the current pose
(`reseatDistanceJointLocal` rounds differently at every pose), and `Car::step`
7a's `finalSteerAngleSignal = (steerLock · steer) / steerRatio`. Real
behaviour, but not the cause: the step-0 difference moved by only a few
percent. Ruled out: a drivetrain reaction torque (`torqueModeEx` is
`original`), `RigidBodyODE`'s mapping onto ODE (the same calls as ours — its
`stop` tail-calls `dBodySetTorque`).

Next: the oracle one level up — acs.exe's `Suspension::step`, `Tyre::step`,
`AntirollBar::step`… run on objects laid out from acs.pdb, the forces they
add compared with ours.

## Eleventh pass (2026-10-21): the first step after a respawn, function by function

The measure: `telemetry_diff captures/orig_respawn8x.oacshm <ours> --offset
10758 --steps 1 --summary` against `rest_probe --respawn 45` — every channel
of the first page after the respawn.

Every ODE function on `dWorldStep`'s path was disassembled and scanned
(third_party/ode/OPENASETTO_CHANGES.md has the list and the method). Found:

1. **`_dSafeNormalize3`** multiplies by one reciprocal where upstream divides
   three times — ported. The tyres' contact normals (the ray's hit normal)
   went from one ulp off to identical.
2. **`_dSolveL1`'s remainder rows** are vectorised with a reassociated sum —
   ported. It changes our run from step 3 on, not step 0.
3. **`_dLDLTRemove`** divides by `RCPPS` + one Newton–Raphson step — written
   down, not ported (only reached when the LCP drops a row).
4. No FMA anywhere on the path; the rest of what was read computes as
   upstream.

And one error of ours outside ODE: **the fuel tank's box** in
`Car::updateBodyMass` is 0.5 × 0.5 × 0.5 (0x140276db9, the constant at
0x1414196ec), not 0.1 × 0.5 × 0.5 as ported from the decompiler (its "0.1"
was the mass clamp's local; docs/functions/ksPhysicsAC.md). With it, at step
0 the roll differs by 5.9e-12 instead of 1.8e-11, the yaw rate by 8.7e-8
instead of 1.3e-7.

Checked and ruled out on the way: a one-ulp move of the spot (7.6e-6 m) leaves
our step 0 identical bit for bit — step 0 is not that sensitive to position;
`resetSuspensionDamageLevel` and `setDamageLevel`, which the respawn calls
after `forcePosition`, only zero damage fields; our order inside
`PhysicsEngine::step` is the original's.

**Still different at step 0**: the body's x and z velocity by 3.6e-8 and
5.7e-8 m/s (~1e-5 relative; lengthwise in the car's frame), the vertical
within 2.3e-9. Not found yet. Audited since and found equal to upstream:
stage 3, `dxStepBody`, `dQMultiply0`, `dRfromQ`, the fixed joint (the
tank), `dBodySetRotation`'s argument (the input R), `Suspension::loadINI`'s
geometry (`(1 − cg)·wb`, `−(cg·wb)`, `track·0.5`). Left: `_dFactorLDLT` and
its two helpers, `_dSolveL1T`, `_dSolveL1`'s 4-row blocks, stage 2c's
`MultiplySub0_p81`, the order the bodies and joints are created in (it
orders the LCP's rows), and the joints' anchors and target lengths on
Kunos's side.

**What it does to the lean**: with these changes the rest state leans the
other way — a respawn ends at −4.59 / −2.92 N (front / rear L − R) against the
original's +3.46 / +2.48, our start at −1.00 / −0.57 N. The loads, travel and
camber jitter, slip and idle rpm stay in the original's range (start, 90–120
s: 2110.2 / 2111.2 / 2920.1 / 2920.7 N; travel sd 3.8e-5…6.2e-5; rpm 850.09).
So the lean's sign is decided by the last bits of the step: it cannot be
matched before the step is bit-exact, and it is no measure of progress until
then. Bit-reproducible run to run.

## Tenth pass (2026-10-21): the lean's sign — the original's respawn is deterministic

**The measurement.** One session of the original with eight respawns 40 s
apart (`tools/ac_command.py pit`, from 45 s on): `captures/orig_respawn8x.oacshm`
(375 s, 7 packets missed). The respawns are found in the page as the first
all-zero-load packet: 10758, 24119, 37646, 50853, 64217, 77586, 90946, 104313.
log.txt shows only five of the eight `goToSpawnPosition` (its tail was lost
when the game was killed); the page shows all eight.

**Every respawn is the same trajectory, bit for bit** — over 13 000 steps after
each, the eight differ on 9–16 pages, and on each such page one respawn
repeats its previous page while the others agree: stale reads of the logger,
not the physics. The respawn of `orig_respawn1` (another session, packet
17495) is the same trajectory too. So the original **is** deterministic from a
respawn, within a session and across sessions; only session starts differ
(02-measuring-the-original.md, limit 3).

The rest state after a respawn (21–39 s after it):

| | front L − R, N | rear L − R, N | `roll`, rad | `suspensionTravel` sd |
|---|---|---|---|---|
| the original, every respawn | **+3.46** | **+2.48** | +4.0e-5 | 3.2e-5 / 2.5e-5 / 3.7e-5 / 4.3e-5 |
| the original, this session's start (18–31 s) | +5.58 | +3.70 | +6.6e-5 | 2.8e-5 … 4.3e-5 |
| the original, eight earlier session starts | −2.3 … +1.6 | −1.6 … +1.0 | | 3.6e-5 … 7.8e-5 |
| ours, start at the measured spot | +2.05 | +1.49 | | 3.7e-5 … 6.3e-5 |

The respawn leans the same way as ours: left-heavy. The seventh pass's
"opposite sign" compared ours with session starts, which scatter.

**Ours against it step by step.** `rest_probe --respawn 45` repeats the
experiment (45 s of session unlogged, then car 0 back on its spot, the log
from there), and `telemetry_diff orig_respawn8x ours --offset 10758` pairs
the original's respawn packet with our step 0. Our start differs from the
respawn already in the camber at step 0 (the setup is applied after our
start's spawns); the respawn removes that: at step 0 the camber is identical,
the suspension travel identical to 1e-7, `heading` identical, `pitch` and
`roll` within 2.4e-11 and 1.8e-11 (a few ulps), the contact normals within one
ulp (5.8e-11), the body's vertical velocity within 1.4e-9 — but its x and z
velocity by 3.5e-8 and 5.5e-8 (~1e-5 relative), the yaw rate by 1.3e-7
(0.1 %). From step 1 on the small channels part (yaw rate, lateral velocity),
the loads follow 1–3 % apart through the landing (the eighth pass's table),
and the rest state ends +2.05 / +1.49 against +3.46 / +2.48.

So the first difference is inside the first `dWorldStep` after the respawn,
from inputs that agree to a few ulps — and the rest state is that sensitive:
0.1 mm of placement flips our lean (seventh pass). The lean's exact value is a
bit-exactness question of the ODE step, not a missing component. What ODE
computes there differently is not established: the next look is each ODE
function on `dWorldStep`'s path against the binary (rule 14, rule 15;
`third_party/ode/OPENASETTO_CHANGES.md` has one so far).

## Ninth pass (2026-10-21): the open question of the eighth pass — the body mass

The eighth pass left a contradiction: by the code nothing runs between the two
spawns (both are queued before `STARTING PHYSICS ENGINE`), yet our fresh car
(`--between 0`) landed far harder than the original's start, and only a car
that had rested first (`--between 1000`) matched.

The difference was the body's mass. `Car::updateBodyMass` only runs when
`physicsTime − lastBodyMassUpdateTime > 1000` ms. Ours started that timer at 0
with a clock at 0 and never called it in the constructor, so for its first
second the body carried `TOTALMASS` (the hubs' masses twice over) — exactly
the landing. The original: `Car::Car` sets `lastBodyMassUpdateTime = −1e8`
(0x14026c857) and calls `updateBodyMass` itself, so the body is sprung from
construction on (docs/functions/ksPhysicsAC.md, "updateBodyMass"). Its own
clock does not matter here, though it is far from 0 as well: `PhysicsEngine`
starts `physicsTime` at `ksGetTime()`, and log.txt prints `RESET PHYSICS
TIMER` right after `STARTING PHYSICS ENGINE`.

Ported (`car_body.h`, `Car::Car`). Now:

* `--between 0` and `--between 1000` give **the same physics pages, step for
  step**, over 50 s (`telemetry_diff`: no divergence over 16 666 steps): what
  runs between the spawns no longer matters; the probe's default is back to 0,
  the code's reading.
* The start against the original (ours at step k + 299 against its packet k):
  packet 1 2469 / 2469 / 3145 / 3143 N against 2471 / 2471 / 3130 / 3132
  (orig 3) and 2468 / 2471 / 3132 / 3134 (orig 5); packet 281 2372 / 2370 /
  3091 / 3089 against 2376 / 2370 / 3082 / 3081 and 2373 / 2372 / 3085 /
  3086; packet 1000 2228 / 2228 / 3010 / 3011 against 2231 / 2229 / 3001 /
  3000 and 2230 / 2226 / 3011 / 3005.
* The 120-s run is step for step the seventh pass's (no divergence over
  40 000 steps), so its rest-state numbers stand. Bit-reproducible
  (sha256 `f1a6456eaedc20ec…`; the header differs from the seventh pass's
  file, the pages do not).

The eighth pass's conclusion "the session start is a respawn of a resting car"
is withdrawn: the start is the fresh car's landing, as the code says. Its
table of the respawn landing stands (the trajectory is the same).

Still open at rest: the sign of the left/right lean (seventh pass) — ours
+2.05 N at the measured spot, deterministic; the original −2.3 … +1.6 N over
eight runs from that spot. `tools/ac_command.py pit` can now sample the
original's spread from one session.

## Eighth pass (2026-10-21): a landing of the original inside its own page

**The instrument.** The original carries a remote control on UDP 9666
(`UDPCommandListener`, docs/functions/acs.md); `tools/ac_command.py pit` sends
it `0x4b`, and car 0 goes back to its `PIT` spot through `goToSpawnPosition` —
the same path a session start uses. Sent 45 s into a session, with the logger
running: `captures/orig_respawn1.oacshm` (150 s, 15 packets missed) and its
`orig_respawn1.log.txt` (three `goToSpawnPosition PIT`). The respawn is at
packet **17495**: `cgHeight` 0.40832 → 0.43699, every load 0 for 11 steps.
For the first time a landing of the original is recorded step by step.

**Ours against it.** `rest_probe --between 1000` lands its asleep car the same
way after its second spawn (log step = steps after the respawn):

| step | orig `wheelLoad` FL / RL, N | ours | orig `localVelocity.y`, m/s | ours |
|---|---|---|---|---|
| 0 | 0 / 0 | 0 / 0 | 0.0055 | 0.0055 |
| 8 | 0 / 0 | 0 / 0 | −0.1182 | −0.1182 |
| 16 | 0 / 3218 | 0 / 3118 | −0.3283 | −0.3317 |
| 24 | 830 / 4072 | 627 / 4100 | −0.4511 | −0.4595 |
| 32 | 4832 / 3677 | 4794 / 3716 | −0.4560 | −0.4684 |
| 48 | 2565 / 3792 | 2609 / 3809 | −0.1815 | −0.1913 |
| 80 | 2680 / 3054 | 2698 / 3079 | 0.0080 | 0.0083 |
| 104 | 2650 / 3236 | 2658 / 3253 | 0.0065 | 0.0069 |
| 200 | 2512 / 3154 | 2521 / 3167 | 0.0051 | 0.0053 |

The free fall is the original's to four digits; the landing's peaks within
1–3 %, the settle within 1 %. What the 3 % at the first contact is: not
established (the step the rear tyres touch, 16, is the same).

**The session start is a respawn of a resting car.** The original's start
logs (`orig_start3` …) begin at packet 1 with 2471 / 3130 N; its own respawn
passes 2474 / 3137 at +280 steps and 2370 / 3081 at +580, against 2371 / 3080
at the start log's packet 300. So the start's first page is ~280 steps after
a landing **of a car that was asleep before it** — the trajectory a fresh car
does not follow: `rest_probe --between 0` (no step between the two spawns, a
fresh car) lands far harder, 3224 / 4023 N at step 300 against 2508 / 3154
for the respawn of a resting car.

**And the code read so far says nothing runs before the spawns.** Both spawn
requests are queued (`CarAvatar::forcePosition` →
`PhysicsAvatar::executeOnPhysicsThread`, a concurrent queue) before
`STARTING PHYSICS ENGINE` (log lines 910, 937 against 1234), and the queue is
drained by `PhysicsAvatar::stepCommandQueue`, a handler of the engine's
`evOnPreStep` (`PhysicsAvatar::PhysicsAvatar`, lambda `ac4834ed`) — at the
start of the first step. `Car::Car` sets `sleepingFrames = 0`
(0x14026d2d3). By that reading the original's start is our `--between 0`, and
the measurement says it is not. Something not read runs steps with the car
resting before the last spawn lands — candidates: another start of the drive
thread (`PhysicsAvatar::pausePhysics(false)` also calls
`PhysicsDriveThread::start`, from `Sim::setPauseMode`, `ReplayManager::load`,
`Sim::onReplayModeChanged`), what else the first pre-step drains, and the
writer's 300-call delay counted on a different clock. The probe's
`--between 1000` stays, now backed by the measurement (it reproduces the
start), not by the code. **Open.**

## Seventh pass (2026-10-21): the lean, the travel jitter, the anti-roll bar

**The original's own spread first.** Four more sessions of the original
from packet 0 (`orig_start5` … `orig_start8`, 02-measuring-the-original.md),
eight runs in all, the rest state from 20 s (orig 1, 2 whole):

| run | `wheelLoad` front L − R, N | rear L − R, N | `suspensionTravel` sd (four wheels) |
|---|---|---|---|
| orig 1 | −0.1 | +0.1 | 4.0e-5 … 7.8e-5 |
| orig 2 | +1.6 | +1.0 | 3.6e-5 … 6.8e-5 |
| orig 3 | −1.0 | −0.7 | 5.0e-5 … 7.4e-5 |
| orig 4 | +0.4 | +0.2 | 3.9e-5 … 5.5e-5 |
| orig 5 | −2.3 | −1.6 | 4.1e-5 … 5.9e-5 |
| orig 6 | −1.9 | −1.5 | 3.9e-5 … 5.1e-5 |
| orig 7 | −2.3 | −1.5 | 4.1e-5 … 5.9e-5 |
| orig 8 | +0.2 | +0.2 | 4.1e-5 … 5.8e-5 |

The original leans too, by up to 2.3 N, run to run (the page's `roll` falls
into two groups, about −3e-5 and −2e-6 rad). So one run of ours against one
of the original says little; the sixth pass's "2 N lean" was inside the
original's range.

**Ours is placement-sensitive.** Moving the spawn by 0.1–20 mm (`--shift`)
changes the rest state: before this pass the front lean went from −5.2 to
+4.7 N over 15 placements and the travel sd from 2.4e-5 to 1.1e-4 — the
landing after the second spawn (a 1-cm fall, the body kicked sideways at up
to 0.15 m/s for a few steps, then asleep) ends in a different spot each time.
The original's runs all start from the same spot and still differ (the open
item of 02-measuring-the-original.md).

**The missing component: the front anti-roll bar.** lotus_elise_sc's
`suspensions.ini` has `[ARB] FRONT=21000`, `REAR=0`; `AntirollBar` was not
ported. Read whole (docs/functions/ksPhysicsAC.md, "AntirollBar") and ported
(`physics/antiroll_bar.cpp`, `test_antiroll_bar`). With it, over 12
placements (0, ±0.1, ±0.5, ±1, ±2, ±5 mm, +10 mm):

| | ours without the bar | ours with the bar | the original (8 runs) |
|---|---|---|---|
| front L − R, N | −5.2 … +4.7 | −1.4 … +7.7 (at 0: +2.05) | −2.3 … +1.6 |
| `suspensionTravel` sd | 2.4e-5 … 1.1e-4 | 3.1e-5 … 9.1e-5 | 3.6e-5 … 7.8e-5 |
| `camberRAD` sd at shift 0 | 1.2e-4 / 1.2e-4 / 8.4e-5 / 9.9e-5 | 6.1e-5 / 5.3e-5 / 4.4e-5 / 4.4e-5 | 5.1e-5 / 5.0e-5 / 4.9e-5 / 3.7e-5 (orig 5) |

The travel and camber jitter now sit in the original's range — the 2× of the
fifth and sixth passes was the bar missing. The start transient is unchanged
within the original's own run-to-run difference (front 2228 / 2228 N at
packet 1000 against 2231 / 2229 in orig 3 and 2230 / 2226 in orig 5).
Bit-reproducible (sha256 `a28b4935bddde66c…`, 120 s).

**The lean is not settled.** Ours with the bar leans left-heavy on most
placements (mean +1.9 N over 12, up to +7.7), the original right-heavy (mean
−0.7 N over 8). What sets the sign in the original is not established; with
only its spawn spot sampled and ours sampled by moving the spawn, the two
spreads are not the same experiment. Not chased further without a source:
the next look is what happens between the two spawns and in the landing
(step 0–300, before the original's page starts).

## Sixth pass (2026-10-21): placing the car as the original does

Ported from the reading in docs/functions/ksPhysicsAC.md ("Placing the car"):
`spawnPositionSet` (`TrackAvatar::initRespawnPositionSet` 0x1401cb8c0 — the
`AC_PIT_n` nodes' local matrices moved onto the ray hit), `Car::forceRotation`
(0x140270040), `Car::forcePosition` (0x14026fe10) with `Car::reset`,
`RaceEngineer::getBaseCarHeight` (0x14027ba00), `Suspension::stop`/`attach`,
`Tyre::reset` (0x140283380), `Drivetrain::setCurrentGear(1, true)`. The probe
calls `forceRotation(−row 3)` + `forcePosition(row 4)` twice, as the
original's log prints `goToSpawnPosition PIT` twice. The `--drop` option and
the probe's own `currentGear = 1` are gone.

**Between the two spawns the physics runs; how long is not measured.** With
the spawns back to back (`--between 0`) the second one drops the car 1 cm
while it still moves, and it lands hard: 14 488 N on a rear wheel at step 300
against the original's 3130 N at its packet 1. With 1000 or 3000 steps in
between the trajectories after the second spawn are **identical** (the car is
asleep by then: the body is `stop()`ped every step, `forcePosition` does not
reset `sleepingFrames`, and the second 1 cm fall happens at rest); 300 steps
differ slightly. The probe's default is 1000 — a count past which the answer
no longer depends on it, not the original's count.

**The start against `orig_start3` / `orig_start4`** (45 s from the session's
start). The original's physics page starts some steps after the spawn; the
offset is not measured. Ours shifted by 299 steps lines up (an alignment for
comparing shapes, fitted by eye — not a measured number, rule 6; it agrees
with the writer's 300 `nullCounts` before its first page,
02-measuring-the-original.md, but the car's hand-over to the writer is not
fixed in steps):

| packet | `wheelLoad` orig 3 | orig 4 | ours (step + 299) |
|---|---|---|---|
| 1 | 2471 / 2471 / 3130 / 3132 | 2470 / 2474 / 3135 / 3133 | 2473 / 2470 / 3142 / 3139 |
| 1000 | 2231 / 2229 / 3001 / 3000 | 2228 / 2228 / 3004 / 3002 | 2229 / 2228 / 3003 / 2998 |
| 4000 | 2114 / 2117 / 2928 / 2929 | 2115 / 2118 / 2925 / 2924 | 2114 / 2117 / 2921 / 2924 |
| 12000 | 2112 / 2111 / 2916 / 2914 | 2111 / 2102 / 2926 / 2921 | 2109 / 2108 / 2924 / 2921 |

`suspensionTravel` follows the same way (packet 1: 0.15479 / 0.14881 front /
rear in orig 3, ours 0.15470 / 0.14922; packet 2000: 0.13813 / 0.14268 against
0.13814 / 0.14276). The whole slow settle — 2470 → 2111 N at the front over
about 40 s — is the original's: it is the sleeping car's settle, not a probe
artefact, and the original's "settled" logs (orig 1, 2) were taken after it.

**The settled window** (ours 90–120 s; orig 1, 2 whole; orig 3, 4 from 20 s):

| channel | orig 1 | orig 2 | orig 3 | orig 4 | ours |
|---|---|---|---|---|---|
| `wheelLoad`, N | 2111.0 / 2111.1 / 2921.3 / 2921.2 | 2111.9 / 2110.3 / 2921.6 / 2920.6 | 2110.9 / 2111.9 / 2921.3 / 2922.0 | 2111.5 / 2111.1 / 2921.3 / 2921.2 | 2109.4 / 2112.1 / 2918.3 / 2922.3 |
| `suspensionTravel`, m | 0.136152 / 0.136151 / 0.141652 / 0.141652 | 0.136148 / 0.136125 / 0.141657 / 0.141631 | 0.136137 / 0.136152 / 0.141647 / 0.141664 | 0.136130 / 0.136126 / 0.141662 / 0.141656 | 0.136043 / 0.136159 / 0.141570 / 0.141684 |
| `suspensionTravel` sd | 4.0e-5 / 5.2e-5 / 4.7e-5 / 7.8e-5 | 6.8e-5 / 3.6e-5 / 4.5e-5 / 6.3e-5 | 5.0e-5 / 5.4e-5 / 6.5e-5 / 7.4e-5 | 3.9e-5 / 5.3e-5 / 4.4e-5 / 5.5e-5 | 1.1e-4 / 8.6e-5 / 1.1e-4 / 8.4e-5 |
| rear `wheelAngularSpeed` sd | 0.0022 / 0.0023 | 0.0023 / 0.0024 | 0.0023 / 0.0023 | 0.0023 / 0.0024 | 0.0023 / 0.0023 |

Bit-reproducible run to run. The loads stay inside 3 N of the original, but
ours now leans: the left wheels carry 1.6–2.6 N less than the right
(the original's four runs: within ±1 N), and the left travel sits 1e-4 m
lower — a roll the dropped car of the fifth pass did not have. The travel
jitter is still 2× the original's, now **without** the settling tail the
fifth pass suspected: the car has been at rest since step 0 in the same way
the original's has. Both are open; neither has a source yet.

## Fifth pass (2026-10-21): the wheel spread, the creep, the car asleep

| channel | orig 1 | orig 2 | ours, 90–120 s |
|---|---|---|---|
| `wheelLoad`, N | 2111.3 / 2109.8 / 2921.2 / 2920.1 | 2110.4 / 2111.4 / 2920.2 / 2921.0 | 2111.0 / 2110.8 / 2920.9 / 2920.5 |
| `wheelLoad` sd, N | 3.2 / 3.0 / 4.1 / 3.8 | 3.6 / 2.9 / 4.3 / 3.9 | 3.5 / 3.0 / 4.4 / 4.3 |
| `suspensionTravel`, m | 0.13616 / 0.13614 / 0.14164 / 0.14161 | 0.13611 / 0.13612 / 0.14163 / 0.14165 | 0.13609 / 0.13607 / 0.14165 / 0.14163 |
| `suspensionTravel` sd | | 4.4e-5 / 3.6e-5 / 3.1e-5 / 6.1e-5 | 1.1e-4 / 6.6e-5 / 8.0e-5 / 8.4e-5 |
| `camberRAD` | | −0.000161 / +0.000139 / −0.032653 / +0.032638 | −0.000133 / +0.000146 / −0.032641 / +0.032651 |
| `wheelAngularSpeed` rear sd, rad/s; zeros | 0.0022 / 0.0023; 2/3 | 0.00224 / 0.00240; 4443 of 6666 | **0.00222 / 0.00231; 6667 of 10000** |
| `wheelSlip` front / rear | | 0.0039 / 0.0037 / 0.0343 / 0.0346 | 0.0042 / 0.0039 / 0.0346 / 0.0346 |
| `velocity` sd x / y / z, m/s | | 2.2e-4 / 4.8e-5 / 2.3e-4 | 2.3e-4 / 4.5e-5 / 2.3e-4 |
| `localAngularVel` sd | | 1.4e-4 / 2.7e-4 / 2.0e-4 | 1.5e-4 / 2.6e-4 / 2.3e-4 (30-s run) |
| `rpms` | 849–852 | mean 850.10, sd 0.34 | mean 850.09, sd 0.36 |
| `wheelsPressure` | | 26.0014 / 26.0014 / 26.005 / 26.005 | 26 / 26 / 26 / 26 |

Bit-reproducible run to run (sha256 `da748e280e760bf5…`, 120 s).

How the 15 % wider rear wheel spread was taken apart:

1. **The tyre's torque at rest is right.** `Tyre::step`'s balance for VERSION ≥ 10
   (0x1402840b1): `rollingResistence − (sign(ω) · max(absOverride · brake,
   handBrake) + localMX) + electricTorque`, as ours; rolling resistance only
   above |ω| > 1. A driven wheel's ω on its non-zero steps is ≈ `dt ·
   loadedRadius · Fx / angularInertia` — the 3-step cycle (non-zero, 0, 0)
   is the same in the original (`--dump`).
2. **The grip: the thermal factor.** `getCorrectedD` multiplies by
   `TyreThermalModel::thermalMultD = performanceCurve(practicalTemp)`; with
   the tyres at the ambient 26 °C, `tcurve_semis.lut` gives 0.929. Ported (the
   heat flows are not: the temperatures stay at ambient — the original's
   `pressureDynamic` shows its core only 0.01–0.03 °C above). The rear
   `wheelSlip` went from 0.0325 to the original's 0.0343 — SCTM's `cf` scales
   with `1 / ((u − 1) · 0.75 + 1)`. Through Fx it moves ω by only 2 %.
3. **The body was creeping.** The page's `velocity` had a steady 0.5 mm/s
   along the car's heading in ours, 0.05 in the original, the same for every
   placement tried (`--shift`, `--drop`). The pit slopes 0.00084 rad along the
   heading (the contact normal); at rest only the tyres' slip holds the car,
   and slip answers velocity, not position, so a constant force makes a
   constant creep. A trace of our tyres (`--trace`) showed the hold itself as
   the formulas predict.
4. **Float32 at x ≈ −71 m.** On most steps the body's position does not change
   at all: one float step there is 7.6e-6 m, and `pos += v · dt` (~1e-6 m)
   rounds back. The positions are frozen; the motion lives in the velocities
   and the joints' error correction. Same in the original (single-precision
   ODE at the same spot) — it explains why the page's mean velocity does not
   integrate to the displacement, not the difference.
5. **The cause: the car sleeps.** `Car::step` (0x140275da0), never ported:
   below 0.5 m/s, with |angular velocity|² < 1, every tyre loaded and no
   gas-and-clutch in gear, a counter runs; past `framesToSleep` (50 steps)
   the body and the fuel tank are `stop()`ped — velocities, force and torque
   zeroed — **every step**, before the components. Nothing slow survives:
   the creep, the mean wheel bias and the slow body motion are gone, and the
   load jitter I had put down to missing components (it was half the
   original's) now matches too — it was the creep's slow motion standing in
   for it. The rear wheel spread is the original's.
6. **The settling is slow once asleep**: with the body's velocity cleared every
   step, the last millimetre of travel takes about a minute; ours drops at
   0.4 m and the original's log starts long after its car was placed. Hence
   the 90–120 s window. Travel and camber sd are still about 2× the
   original's in it — possibly the tail of that settling; not established.

Still open at rest: the front `wheelSlip` 7 % above the original's; the
pressure's 0.001–0.005 psi (the heat flows); `Car::forcePosition` itself
(ported in the sixth pass, above).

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
