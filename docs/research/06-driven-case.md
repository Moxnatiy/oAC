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
