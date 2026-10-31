# 04 — The benchmark: the first renderer measure

The goal: draw what the original draws in its benchmark — first the geometry
alone (no textures, no effects), from the original's camera — and compare
frames.

## What the benchmark is (2026-10-22)

* `race.ini` `[BENCHMARK] ACTIVE=1` turns it on: `RaceManager::loadSessions`
  (0x14013ecb0) reads it into `Sim::benchmarkMode` (0x141559c12, written at
  0x14013ee04) and prints `************ BENCHMARK MODE **************`; a
  benchmark counts as a replay session (`[REPLAY] ACTIVE` or benchmark).
* `RaceManager::initReplay` (0x14013e820): with benchmark mode the replay is
  `content/benchmark/benchmark.acr` (the string at 0x1404cb910), loaded with
  `ReplayManager::load`; otherwise `[REPLAY] FILENAME` under
  `Documents/Assetto Corsa/replay/`. `BenchmarkMode::loadingStartTime =
  ksGetTime()` first.
* `BenchmarkMode::BenchmarkMode` (0x14005b210, class 0xb8: `frameCounter`,
  `minFps` 100000, `maxFps`, `lastFps` −1, `variance`, `startTime`, `avgFps`,
  `isDone`, `resultString`, `initTime`, `totCpu`): `kglSetVSync(0)` and
  **`ACCameraManager::setMode(eCockpit, false, false)`** — the benchmark is
  watched from the cockpit camera of the replay's focused car.
  `generateResultString` writes under `Documents/Assetto Corsa/benchmarks/`.
* `benchmark.acr` (21 697 473 bytes): replay version 15 (log.txt: `Loading
  replay version 15`); the header starts `0f 00 00 00`, a double (30.0?),
  then length-prefixed strings `3_clear` (weather) and `spa` (track), an
  empty layout — the format is not taken down yet (`ReplayManager::load`).

Measured run in the bottle (race.ini edited, backup kept): log.txt —
`[BENCHMARK] ACTIVE: 1`, `REPLAY QUALITY AT 33.333333 Hz`, `ReplayManager MAX
FRAMES COUNT 95588`, `Loading replay version 15`, track `spa` (kn5s 3, spa,
1, 2, 4, 100, 11, 12), cars `bmw_z4_gt3` ×3, `mclaren_mp412c_gt3` ×3,
`mercedes_sls_gt3` ×2, `bmw_m3_gt2`, `ferrari_458_gt2`, `lotus_evora_gx` (by
their data paths), `TIME TO INIT: 17895.56`, `ON REPLAY MODE CHANGED 6`.

## Frames of the original: the game's own F8

`screencapture` is refused to this session and the game's window is a Wine
process computer-use cannot be granted, so frames come from the game itself:
`Sim::onKeyDown` (0x14019a940) `case 0x77` (F8) calls
`ScreenCapturer::takeScreen` (0x140163470), which saves the next frame as
`Documents/Assetto Corsa/screens/Screenshot_<car>_<track>_<date>.jpg` (1512×982
in the bottle's windowed safe mode, JPEG). `tools/ac_key` (`ac_key.exe 0x77`,
in the bottle) posts `WM_KEYDOWN`/`WM_KEYUP` to acs.exe's window — it works.

* `captures/frames/bench_orig_10s.jpg` (not in git): F8 sent 11 s after
  log.txt's `ON REPLAY MODE CHANGED 6` — **the cockpit of the
  mercedes_sls_gt3, lap 1 at the start, 107 km/h in 3rd** on its display: the
  cockpit camera `BenchmarkMode` sets, confirmed.
* `bench_orig_1.jpg` was taken **after the benchmark had ended** (a track
  camera on the same car) — not a benchmark frame (the maintainer pointed it
  out; the first reading "the replay switches to track cameras" was wrong).
* Not solved yet: which replay frame a capture shows (F8 is ±1 s); reading
  `ReplayManager::currentFrame` from memory at the press, or pausing, is the
  candidate.

## The replay file (`ReplayManager::load`, 0x140157680), as far as read

All little-endian; a string is `ksLoadString`: u32 length + that many bytes.

| field | read when | in benchmark.acr |
|---|---|---|
| u32 version | always (`Loading replay version %d`) | 15 |
| f64 `ReplayRecorder::recordIntervalMS` | version ≥ 13 (older: 30.0, 0x4040000000000000) | 30.0 (33.3 Hz) |
| string weather | version ≥ 13 | `3_clear` |
| string track | always | `spa` |
| string track layout | version > 13 | `` |
| `Sim::loadTrack(track, layout)` | — | |
| u32 car count | always | 15 |
| u32 (`currentRecordingIndex`, then set to 0 anyway) | version > 1 | 5549 |
| u32 frame count | version > 7 | 5549 |
| u32 objects per frame | version > 10 | 4 |
| per frame: time (version < 9: f32 converted to half; else u16 half), u16 (version ≥ 10; purpose not established), then `objects` × 12-byte `CompressedTransform` (version > 10, objects ≠ 0) | version > 7 | 52 bytes a frame; the block ends at 0x46756, exactly where car 0 begins |
| per car: 5 strings (`Sim::addCar(model, "", skin)`; `displayName`, `helpKey` ("AC" when empty), `setupManagerVarName` into `DriverInfo`) then `ReplayRecorder::load(stream, version)` (its result is `recordedFrames`), then a u32 (> 9999 handled specially — not read yet) | car count | car 0: `mercedes_sls_gt3`, `si3v`, ``, ``, `0_amg` |

**The cars** (`ReplayRecorder::load`, 0x140160220; version < 15 is refused
with `Loading replay with version <15 is no longer supported` and
`ksGenerateCrash`):

* the five strings: model (`Sim::addCar(model, "", skin)`), driver name
  (`DriverInfo.name`), nation code (`.nationCode`; longer than 3 characters →
  `"AC"`), team (`.team`), skin. (The decompiler types the local as
  `SetupItemText`; the offsets map `displayName`→`name`,
  `helpKey`→`nationCode`, `setupManagerVarName`→`team`.)
* `ReplayRecorderMetaData` {u32 `frameCount`, u32 `numberOfWings`}, then per
  frame: 0x110 bytes of `ReplayFrameV15` (version 15; converted by
  `convertReplayFormat` 0x14015d4b0 into `ReplayFrame` — the converted layout
  drops `transmissionLoad`; not ported), 4 bytes `ReplayFrameAdditionalInfo`
  {`carDirt`, `engineLife`, `turboBoost`, `connected`} (version ≥ 6),
  `numberOfWings` × 4 bytes `ReplayFrameWingStatus` {`angle`, 3 more}. A
  frame whose `status` bit 11 is set is a lap start (`lapFrameIndexCache`).
* back in `ReplayManager::load`: u32 lap count (> 9999: loading stops), then
  that many 8-byte `ReplayLap` {u32 `time`, bool `isValid`}.
* after the cars, version > 9: u32 leaderboard entries, each a row per car of
  five u32 (car index, a float time, an int taken as `> 0`, an int, a float).

benchmark.acr read **to its last byte** this way (`tools/acr_info`): 15 cars
× 4887 frames, 4 wings each; 5549 frames of track objects (4 objects); 9
leaderboard entries. The car frame count (4887) and the frame-information
count (5549) differ — how playback maps one onto the other is not read.

**The pose.** `ReplayRecorder::getPhysicsState` (0x14015d850) sets
`worldMatrix = mat44f::createFromEulerSafe(half→float(worldOrientation),
worldTranslation)` of the playing frame (no blending seen at this site).
`createFromEulerSafe` (0x140155c30) clamps each angle to [−π, π] and zeroes
NaN/∞, then `createFromEuler` (0x140118ef0): starting from identity, `M =
R · M` for `Ry(−e.x)`, `Rx(e.y)`, `Rz(e.z)` — `XMMatrixMultiply`
(0x140056cf0, `__vectorcall`) takes the new rotation in XMM0–3 as the left
operand and the matrix so far through RDX — then `M41..M43 = translation`.
`createFromAxisAngle` (0x1400571a0): `c = cosf(a)`, `s = sinf(a)`, `k = 1 −
c`, `M11 = x·x·k + c`, `M12 = z·s + y·x·k`, `M13 = z·x·k − y·s`, `M21 = y·x·k −
z·s`, `M22 = y·y·k + c`, `M23 = x·s + z·y·k`, `M31 = y·s + z·x·k`, `M32 = z·y·k
− x·s`, `M33 = z·z·k + c`. Ported in `src/replay` (`fromEuler`), test
`test_replay`. Car 0 at frame 0: world (−245.93, 19.37, −631.41), gear 2,
5340 rpm.

## The first frame compared (2026-10-22)

**Which replay frame.** The original's capture shows on the SLS's display
107 km/h, 4481 rpm, 3rd gear (the replay stores gear + 1). Car 0's frames:
350 = 4532 rpm, 107.12 km/h; 351 = 4372 rpm, 105.32 km/h — the capture lies
~0.3 of the way from 350 to 351 (playback blends frames; the blend is not
read yet). Frame 350 is used.

**Ours.** `openasetto --benchmark content/benchmark/benchmark.acr
--replay-frame 350 --onboard-ini <bottle>/cfg/camera_onboard.ini --size 1512
982 --screenshot …`: the track's kn5 files, untextured (the debug shading),
from the cockpit camera of KunosSim.md "CameraOnBoard": the SLS's
`DRIVEREYES` (0.391, 0.939, −0.639), `GRAPHICS_OFFSET` (0, −0.40, 0.01),
`ON_BOARD_PITCH_ANGLE` −3.309°, FOV 56 (the bottle's camera_onboard.ini),
near 0.05, far 15000, aspect 1512/982. No cars, no g-force offset, no shake.

**Compared** by an edge overlay (`captures/frames/overlay_350.png`, not in
git: original red, ours green): the buildings, the tree lines, the crane, the
horizon and the track edges lie on each other to a few pixels. The first
version was rolled ~7° the wrong way — `createFromEuler`'s final sign flips
had been missed; with them, `fromEuler` inverts `recordFrame`'s encoding
exactly (test_replay) and the frame lines up.

Left over, and why: a few pixels — the frame blend (~0.3 frame, ~0.15 m),
the g-force offset and the shake (not ported), and the original's own
image (JPEG, post-processing).

## The cars and the cockpit in the frame (2026-10-22)

**LOD.** `CarLodManager` (acs.pdb 0xb0; lods per `CarLodDef` {filename,
in, out, index, nodes, cockpitHR/LR, steerHR/LR}). The ctor reads the car's
`data/lods.ini`: `[LOD_n] FILE, IN, OUT`, `[COCKPIT_HR] DISTANCE_SWITCH`,
`[DRIVER_HR] DISTANCE_SWITCH`. `loadLod` (0x1400e4370) loads
`content/cars/<car>/<FILE>` with the skin's texture folder, hangs it under
`CarAvatar::bodyTransform`, and finds the nodes `COCKPIT_HR`, `COCKPIT_LR`,
`STEER_HR`, `STEER_LR` (and `REAR_AXLE` via suspensions.ini).
`updateLodVisibility` (0x1400e5810): `d' = |sceneCamera position −
bodyMatrix translation| · camera.fov · 0.016666668 (0x3c888889) /
lodDistDivisor` — `lodDistDivisor` is 1.0 (0x141516e80, read only), · 10 in
the track camera mode; every LOD's nodes visible iff `IN ≤ d' < OUT`
(`currentLod`); `d' > COCKPIT_HR DISTANCE_SWITCH` shows `COCKPIT_LR` /
`STEER_LR` and hides the HR ones, otherwise the reverse. Visibility is the
node's flag at +0xd8.

**`GRAPHICS_PITCH_ROTATION`** (ferrari_458_gt2 has one): `[BASIC]` degrees ·
0.017453292 (`CarAvatar::initCommon`); `makeBodyMatrix` then does `body =
createFromAxisAngle(X, pitch) · body` (the rotation is the left operand).

**Ours** (`openasetto --benchmark …`): all 15 cars at frame 350 with their
LOD (car 0 LodA d' 1.1 with the HR cockpit; the nearest others BMW Z4 LOD
A at d' 7.5–11.7, the rest B/C), the track; alpha-blended meshes (glass:
`Kn5Material` alphaBlend without alphaTested) left out, since the debug
view cannot blend them.

**Compared** (`overlay_350.png`): the cars ahead and to the left, the
A-pillars, the windscreen frame, the dashboard's top, the vents, the mirror
and the switch panel lie on the original's edges. Not matching yet, each a
known gap: **the steering wheel** (the original's is turned — `STEER_HR`
animated by the replay's `steer`, not ported), **the driver's hands and
arms** (`driver.kn5`, skinned, not drawn), the displays' contents, the
mirror's image, and everything shaded.

## The steering wheel (2026-10-22)

`CarAvatar::update` (0x1400db830), unless `lockVirtualSteer` with the
cockpit camera: `steerTransformHR.matrix = createFromAxisAngle((0,0,1),
getGraphicSteerDeg() · 0.017453292) · orgSteerMatrix` (the rotation is
`XMMatrixMultiply`'s left operand, 0x1400dbaa8; `orgSteerMatrix` is the
`STEER_HR` node's own matrix). `getGraphicSteerDeg` (0x1400d34b0): `steer /
physics.steerLock · graphicSteerLockDegrees` (just `steer` without a physics
car); `graphicSteerLockDegrees = steerLock`, replaced by the user's
`gameplay.ini [STEER_ANIMATION] MAX_DEGREES` when that is non-zero and
smaller (`CarAvatar::initPhysics`; 0 in the bottle). `steer` = the replay
frame's half at +0xe8. Car 0 at frame 350: −1.396°. Ported (`STEER_HR`
pre-rotated in the flatten); the overlay's wheel spokes, buttons and star now
lie on the original's.

## The driver — what it takes (read, not ported)

`DriverModel` (0x180; ctor 0x1400f76d0, `update` 0x1400fb5d0):
`data/driver3d.ini` (`[HEADER] VERSION`, `[MODEL] NAME` → `content/driver/
<NAME>.kn5`, `_B.kn5` for the LR switch, `[SHIFT_ANIMATION]`,
`[HEAD_ANIMATION]`, `[HEAD_MOVEMENT]`), the car's `driver_base_pos.knh` (a
node hierarchy — format not read), the user's `driverskin.ini` / the skin's
`skin.ini` (`SUIT`, `GLOVES`, `HELMET`), `animations/steer.ksanim`,
`shift*.ksanim`, nodes `DRIVER:RIG_HAND_L/R`, `FINGERS_L/R`, `RIG_Clave_L/R`,
`RIG_Nek`. In `update`: the steer player's position = `(clamp/fmod(steerDeg ·
(−1 / animationLock), ±1) + 1) · 0.5` (`[STEER_ANIMATION] LOCK`) —
`AnimationPlayer::setCurrentPos`. Needs: the `.knh` and `.ksanim` readers,
`AnimationPlayer`, skinning (kn5 skinned vertices/bones are read already),
the head movement.

## Playback (2026-10-22)

`openasetto --benchmark <acr> --replay-frame k` now plays the replay from
frame k in real time (with `--screenshot`, frame k itself):

* **the clock** — `ReplayManager::updatePlayState` (0x14015b9a0):
  `playCounter += |timeMult| · dt · 1000`; while `playCounter ≥
  recordIntervalMS` the frame advances by one modulo the frame count and the
  interval is taken off (timeMult 1, no slow motion, rewind or cut in/out);
* **the blend** — `updateReplayRecorders` (0x14015bc90) gives each recorder
  `t = playCounter / recordIntervalMS`; `ReplayRecorder::getPhysicsState`
  (0x14015d850) reads frame k and frame (k + 1) % count and sets
  `worldMatrix = lerp(k, k+1, t)`, the steer, gas, brake, drivetrain speed
  linearly with the same t (the rewind branch with 1 − t, reversed);
* **`lerp(mat44f, mat44f, float)`** (0x140108600): t == 0 → a, t == 1 → b;
  else `XMQuaternionRotationMatrix` of both (each normalised),
  `XMQuaternionSlerpV`, `XMMatrixRotationQuaternion`, and the translation
  row `(b − a) · t + a`. Ours (`gfx::lerpMatrix`) uses textbook quaternion
  formulas: not checked bit for bit against DirectXMath.

Each car model's LOD kn5s are flattened once in the car's own frame, split
into the body, COCKPIT_HR, COCKPIT_LR, STEER_HR and STEER_LR, and drawn per
car under its blended body matrix; the LOD, the HR/LR cockpit and the
steering wheel's turn are chosen per frame as above. Still not moving: the
wheels and suspensions (the replay's per-wheel transforms), the driver.
`ReplayManager::recordedFrames` is taken as the cars' common frame count
(4887 here; the frame information has 5549 — not read why).

## The shared-memory pages in the benchmark (2026-10-30)

Two runs, `tools/ac_input/bench_capture.sh captures/bench_orig_{a,b}.oacshm
100` (race.ini `[BENCHMARK] ACTIVE=1`, acs.exe started, `ac_shm_log` for
100 s), read with `tools/bench_track.py`:

* **The physics page is never written**: 0 records in both runs. The
  benchmark runs no physics; the cars are the replay's frames.
* The graphics page is written (7501 and 7332 records, `packetId` 150/s):
  `status` 1 (AC_REPLAY) from the replay's start, `iCurrentTime` counts,
  but `carCoordinates` and `normalizedCarPosition` stay **0** in every
  record — the writer publishes no position in a replay.
* So the pages cannot measure a difference between two benchmark runs. Both
  play the same file (`benchmark.acr`); what can differ between runs is only
  which frame a render shows at which wall time, not the trajectories.
  A run-to-run spread of the original's *simulation* needs a session that
  simulates: the driven case (06-driven-case.md).

## Not established yet

* which car the benchmark focuses (car 0 assumed: the capture's file name
  names its model);
* playback timing: the frame blend (`frameBlend`), how 5549 frame-information
  entries map onto 4887 car frames, the replay time at a capture (F8 is
  ±1 s; the frame was found from the dashboard);
* the cockpit camera's g-force offset and shake; `GRAPHICS_PITCH_ROTATION`;
  the user's `view.ini` overrides;
* the other cars (kn5, LODs, the replay's suspension/tyre transforms), the
  car's own cockpit model, and everything shaded (textures, materials,
  lighting) — the next measures against this frame.
