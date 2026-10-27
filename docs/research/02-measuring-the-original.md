# Measuring the original: the shared-memory instrument

Block C (docs/roadmap.md). The original runs under CrossOver
(01-running-the-original.md); `ac_shm_log.exe` runs in the same bottle and logs
its `acpmf_*` pages; the mac side reads the logs.

## The tools

| tool | what |
|---|---|
| `tools/ac_shm_log/` (`build.sh` → `build/windows/ac_shm_log.exe`, mingw-w64) | Windows logger: waits for `Local\acpmf_physics`, spins on `packetId`, keeps a page only when two consecutive copies agree (the writer copies non-atomically — acs.md), logs static once and graphics on change. High priority class + time-critical thread |
| `src/telemetry/include/telemetry/pages.h` | the three pages generated from acs.pdb by `tools/pdb_struct.py` (every offset `static_assert`ed) plus a field table |
| `shm_log_info <log> [--channels]` | records, rate, missed packets; first/last value of every physics channel |
| `telemetry_diff <a> <b> [--summary] [--tolerance x] [--skip f,…] [--by-order]` | pairs physics pages by `packetId` (or by order), prints the first divergence; `--summary`: per channel the largest \|A−B\| |

Command (the game must be started after the logger to catch packet 0):

```bash
C=~/Applications/CrossOver.app/Contents/SharedSupport/CrossOver/bin
$C/wine --bottle assettocorsa build/windows/ac_shm_log.exe 'Y:\Documents\project\OpenAsetto\captures\run.oacshm' 45 &
SteamAppId=244210 SteamGameId=244210 $C/wine --bottle assettocorsa --workdir "$G" "$G/acs.exe"
```

## What was measured (2026-10-21, lotus_elise_sc at magione, no input)

| capture | result |
|---|---|
| `captures/orig_rest1.oacshm` (normal priority, logger started mid-session) | 9972 physics records in 30 s, **packetId 333.3 /s**, 29 packets missed |
| `captures/orig_rest2.oacshm` (high priority) | 10001 records, 333.4 /s, **0 missed** — every physics step of the original recorded |
| graphics page, both | ~120–131 records/s while `packetId` advances **2 per frame** (241/s, 262/s) |
| `orig_start3`, `orig_start4` (logger before the game) | packetId from 0; 12700 / 12570 records |
| `orig_start5` … `orig_start8` (the same, 2026-10-21, for the spread of the rest state; logs `captures/orig_start*.logger.txt`, `.log.txt`) | 12940 / 12978 / 12885 / 12923 records; 1 packet gap in `orig_start7` |
| `orig_respawn8x` (one session, `tools/ac_command.py pit` eight times, 40 s apart from 45 s on) | 122 617 records over 375 s, 7 gaps; **every respawn the same trajectory bit for bit** (03-car-at-rest.md, tenth pass) — a deterministic case of the original. **Taken with the old logger: hundreds of torn packets** (03-car-at-rest.md, nineteenth pass) |
| `orig_respawn8x_v2` (the same scenario, 2026-10-22, the fixed `ac_shm_log`) | 123 047 records over 375 s, 40 gaps, 4 349 overlapping copies rejected; respawns at 11633, 25001, 38366, 51736, 65089, 78454, 91812, 105170; **each equals `rest_probe --respawn 45` bit for bit for 13 300 steps** (twentieth pass) — the reference capture |

These confirm, on the running original, what was read in the binary:

* the physics step is **3 ms** (333.3 packets/s — PhysicsDriveThread::run,
  acs.md);
* `updatePhysics` publishes **once per physics step**;
* the graphics `packetId` goes up by **2 per frame** (SharedMemoryWriter::update).

## The instrument's limits (rule 13)

1. **Packet 0 is an all-zero page** (cg 0, loads 0): the first published
   step carries no car state yet.
2. **`packetId` is not the car's step number.** It counts from the writer's
   first publication, which starts 300 calls after the writer got a car
   (`nullCounts`), and the car is handed over by an event from another thread —
   so how many steps the car has run before packet 0 is not fixed.
3. **The original is not bit-reproducible run to run at rest.** Two sessions
   from packet 0 (`orig_start3` vs `orig_start4`) differ from packet 1 on:
   speed, velocity, slip, wheel loads, angles, CG height. Shifting one run by
   the best whole number of steps (−2, by the CG-height trajectory) still
   leaves no identical page; the mean CG difference is 1e-5 m. The spread over
   the first 45 s: wheel loads up to 17–20 N (≈0.7 %), suspension travel
   ~0.2 mm, contact points ~1 mm, tyre core temperature ~0.002 °C
   (`captures/orig_start_3v4.txt`). Within one run the speed of the car "at
   rest" jitters step to step (0.0164–0.0171 km/h): the resting car is a
   small, noisy, slowly settling system.
4. **"At rest" settles slowly.** After spawning, the car rises for tens of
   seconds: CG height 0.3953 m at packet 1, 0.3988 at 300, 0.4038 at 1000,
   0.4083 after ~30 s; wheel loads fall from ~2470/3131 N to ~2115/2922 N. A
   resting measure has to wait for convergence.

What follows for the comparisons to come:

* a **per-step, bit-for-bit** diff against the original needs the same initial
  state; what varies at the start is not established yet — the spawn
  sequence (who places the car, on which thread, at which step) is the next
  thing to read in the binary (`Car::forcePosition`, the session start,
  `OnNewCarLoadedEvent`);
* until then, a measure against the original is a **settled value with the
  original's own run-to-run spread** as its uncertainty — e.g. the four wheel
  loads after 30 s;
* our engine against itself can and must be bit-for-bit (`telemetry_diff`
  with tolerance 0).

## Two race starts (2026-10-22)

race.ini as before (lotus_elise_sc, magione, 26 / 32 °C, no `[WIND]`) plus
`[SESSION_0] TYPE=3 LAPS=1 SPAWN_SET=START STARTING_POSITION=1` (backup of
the old file kept). Steam for Windows started in the bottle first (`steam.exe
-silent`) — without it acs.exe exits. Per run: the logger 4 s before acs.exe,
60 s, then `ac_key close`; logs `captures/orig_race{1,2}.{oacshm,logger.txt,
log.txt}`. log.txt: `goToSpawnPosition PIT`, then `START`, then `STARTING
PHYSICS ENGINE`. Records 17386 / 17414 from packet 0 (26 / 14 gaps).

**They differ from packet 0** (`telemetry_diff orig_race1 orig_race2 --steps
17000 --summary`): wheel loads up to 19 N, suspension travel 0.2 mm, CG
height 6e-5 m, heading 2e-4 rad — the spread of the practice starts above.
`airTemp`, `roadTemp`, `airDensity` are equal. Already at packet 0 the
heading is 2.59462261 against 2.594625, and run 2's CG height trails run 1's
by about one step.

What it is not: the wind (no `[WIND]` → `generateWind` draws nothing, no
`Setting wind` line in either log); the temperatures (equal). Still open:
how many steps run before packet 0 and on which state (the start's
catch-up — log.txt `WAS LATE, HAD TO LOOP n times` — and the writer's
300-call delay); `DynamicTempData`'s curve; the ±1 damage side drawn in
`Suspension::Suspension` (damage is off here).

**Ours against them (2026-10-23).** `rest_probe --race-ini <the race.ini>
--seconds 55` runs the queue's order (PIT spawn, `onNewSession` with 250
steps without collisions, START spawn). Ours logs from its first step, the
original from ~300 writer calls later; with ours' packet N against the
original's packet 0 (`telemetry_diff ours orig_race1 --offset N`), N = 250…
400: rear wheel load up to 20–26 N, heading 3.2e-4 rad — the order of the
original's own spread (19 N, 2e-4). Not bit-for-bit; the original is not
either.

**The rpm fixes the alignment** (2026-10-23). The engine is not "off" in
ours: from the spawn it climbs from 2 rpm to the 850 idle as the original's
does (the Engine's idle torque, ksPhysicsAC.md "Engine"); at ours' step 300
it reads 808, 811, 813, 816, 819, 821 — **the original's packets 0…5 in
both runs** (orig_race1 and orig_race2 alike). With `--offset 300` the
`rpms` channel matches bit for bit over 2000 steps. So **the original's
packet 0 is exactly the 300th physics step after the session's spawns, in
both runs** — the step count before packet 0 does not vary, and the
run-to-run differences (heading at packet 0 2.59462261 against 2.594625)
come from something else that differs between two starts. Still open.

**The ODE world of two starts** (2026-10-28). Two more race starts
(`captures/orig_race_w{1,2}.{case,dump.txt,log.txt}`), each dumped with
`ac_world_dump` 15 s after `TIME TO INIT` (the car at rest), compared with
`world_diff.py` (static fields only): 6 bodies and 21 joints in both; the
masses, inertias, every joint's axes and every anchor are **identical bit
for bit**, except joints 5 and 10 (anchor1/anchor2, ~1e-6). The joints are
in creation order — 0 the fuel tank, then five per suspension (1–5 front
left, 6–10 front right, 11–15 rear left, 16–20 rear right) — so 5 and 10 are
the **front steer links**, which `SteeringSystem::step` reseats every step
from the current pose: they follow the state. (Every `anchor[3]` "difference"
is the unused fourth float of a `dVector3`.) The rear steer links, reseated
once by the setup screen's TOE_OUT change (03-car-at-rest.md, sixteenth
pass), are equal — so that reseat happened on the same pose in both runs.

So **the construction is the same in both starts**: what differs is state
only. The physics thread pool is ruled out: with one car it gets no task,
and ODE is stepped single-threaded (ksPhysicsAC.md, `PhysicsEngine::step`
step 6).

**The clock and the controls are ruled out too** (2026-10-28):

* every read of `physicsTime` in the 3416 physics functions
  (`ghidra_projects/decomp/physics_all.c`): differences of two times
  (`updateBodyMass`'s 1000 ms, collisions, gear changes, the AI), the
  session start (`stepWind`, `hasSessionStarted`, the transponder), and
  three absolute ones — `Car::pollControls`' `ksSquareWave(physicsTime,
  100)` (the controller's vibration while ABS acts, an output, not physics
  state), `Engine::step`'s `sin(physicsTime · 0.001 · overlapFreq · rpm ·
  …)` (only when `overlapGain ≠ 0`; lotus_elise_sc's engine.ini has no
  overlap: 0), and `Car::step`'s `lockControlsTime` compare (a race's
  locked controls, both sides on the same clock). `PhysicsEngine::gameTime`
  — the wall time `PhysicsDriveThread::run` passes — is written by the step
  and read by no physics function;
* the controls on every published page of both starts: gas 0, brake 1,
  clutch 0, steer 0, identical.

**What the start does that a respawn does not**, from log.txt (identical
order in all three race logs): after `SESSION INFO RECEIVED`, `Car::
setRequestedFuel: 30` three times and two rounds of `Changing Car:0 tyre:N
compoundindex:1` (lambda `6045af83`, `_Do_call` 0x1400d075c — queued by the
setup screen on the main thread), then the setup items (`Setup change …`
PRESSURE, CAMBER, TOE_OUT), then `WAS LATE, HAD TO LOOP n times` (n = 4, 5,
4 — the catch-up after the load). Ours applies the same values
(`applySetupScreen`: compound `[COMPOUND_DEFAULT] INDEX=1`, fuel 30), on
step 0. Which physics step each of the original's queued changes lands on
is decided by when the main thread queues it — a candidate for the
run-to-run difference.

**Measured: they land on the same step** (2026-10-28). `tools/
ac_setup_probe` (reads acs.exe's memory only, like ac_world_dump) finds the
`Car` by its vtable and polls `PhysicsEngine::stepCounter` with the fuel,
tyre 0's compound and static pressure and suspension 0's static camber,
printing every change with the counters around it. Two race starts
(`captures/orig_race_p{1,2}.probe.txt`), identical:

| step counter | fuel | compound | pressure LF | camber LF |
|---|---|---|---|---|
| 0 (built, before the first step) | 30 | 0 | 26 | 0.0122171 |
| 1 | 30 | **1** | **25** (the compound's) | |
| 1 | | | **26** (PRESSURE_LF) | **0.010471975** (CAMBER_LF) |

The fuel is 30 from construction on; the compound and the setup items are
all in place while the counter reads 1 — within the first step (its
pre-step queue, then `SetupManager::step`), in both runs. So the setup
screen's changes do not explain the run-to-run difference either: the
construction, the controls, the clock, the thread pool and the setup
changes are the same in both starts, and the state still differs at step
300. Not yet compared: the state itself between steps 1 and 300 — the next
probe reads the body's pose each step of the landing.

## Not done yet

* Our engine publishes the same pages (`telemetry::ShmLogWriter`-style output
  from the physics step) — needs a car with suspension and tyres (block D).
* The graphics and static pages' field sources (only the physics page is taken
  down, acs.md).
* The UDP telemetry (port said to be 9996) — not looked at. `UDPCommandListener`
  is not it: it is the original's remote control on UDP 9666 (acs.md), and its
  `0x44` (restart the session) and `0x4b` (car 0 back to the pit spot) can
  repeat the original's start without relaunching it — the way to sample the
  original's own placement spread, as `--shift` samples ours.
  `tools/ac_command.py pit` sends `0x4b`; tried once (`captures/orig_respawn1`,
  03-car-at-rest.md "Eighth pass"): the landing lands inside the page.
