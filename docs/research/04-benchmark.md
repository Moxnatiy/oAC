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

## Not established yet

* the replay format's per-car part (`ReplayManager::load`), which car is focused, the
  cockpit camera (`ACCameraManager`, `eCockpit`: the car's `[GRAPHICS]
  DRIVEREYES`? head movement?), the projection (FOV from
  `camera_onboard.ini`?, near/far, aspect);
* which frame/time to compare.
