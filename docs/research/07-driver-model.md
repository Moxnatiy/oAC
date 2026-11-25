# The driver (`DriverModel`), the steering wheel, and the cockpit camera

Started 2026-11-23. Goal: from a session loaded by `RaceManager`, the car draws
with its driver, the steering wheel turns with the car's `steer`, and the
cockpit camera moves its head with `driver3d.ini [HEAD_MOVEMENT]` — each step
measured, not approximated.

## What exists today (measured in `src/`, 2026-11-23)

| thing | state |
|---|---|
| the car's own steering wheel | **benchmark only**: `main.cpp:1168-1189` applies `Rz(steerDeg · 0.017453292)` to `STEER_HR`'s flattened vertices (`CarAvatar::update` 0x1400db830, `getGraphicSteerDeg` 0x1400d34b0 — docs/research/04-benchmark.md). The **live session** draws the car as ordinary scene-graph nodes (`session_view.cpp:195-244`, `renderPass` at `main.cpp:1284`) and never touches `STEER_HR`: the wheel is static there. `FlattenOptions::preRotate` (`kn5_flatten.h:49`) exists for this and no caller sets it. |
| `steer.ksanim` (the driver's arms) | never loaded. `CarAnimations` (`car_animations.cpp:26-51`) loads `car_shift*`, `car_steer_extra`, doors, wings — not `steer.ksanim`, which belongs to `DriverModel::steerPlayer`. |
| the driver mesh | not drawn: `content/driver/*.kn5` is not read anywhere in `src/`; `session_view.cpp:136` says so. |
| `driver_base_pos.knh` | **no reader** — the row "`.knh` … not found yet" in CLAUDE.md's formats table is still true. |
| skinned meshes | **ported**: `render::SkinnedMesh` (`scene.h:317-362`, `scene.cpp:356-448` — bones buffer slot 13, `offsetMatrix · bone->matrixWS`), the kn5 bone solving (`scene_kn5.cpp:48-159`), the `ksShadowGenSKIN` shadow pass, kgl's `SKINNED` meta. So the driver's rig has somewhere to live; the flatten path used by the benchmark skips skinned nodes (`kn5_flatten.cpp:53`). |
| `AnimationPlayer` | `load`, `setCurrentPos` (0x140209040), `getCurrentPos`, `activateNodes` — **no time-driven `update(dt)`**, which is what `DriverModel::update` calls. |
| cameras | live session: eStart → F6 → `CameraCarManager` (the car's `cameras.ini`). The cockpit camera (`gfx::onBoardCamera`, from `DRIVEREYES` + `ON_BOARD_PITCH_ANGLE` + `camera_onboard.ini`) exists but is used **only** by the benchmark; `main.cpp:917-925` prints that `CameraCockpit` is not ported and forces eCar. No g-force head offset, no shake, no head rotation. |

`DriverModel` in coverage terms: 16 KB, read 74.5 %, ported 0 %.

## What the binary says (`acs.pdb`, acs.exe)

`DriverModel` (class, **0x180 = 384 bytes**, `tools/pdb_type.py`):

| offset | type | name |
|---|---|---|
| 0x0 | `GameObject` | base |
| 0x58 | `Node *` | `driver_root` |
| 0x60 | `bool` | `lockAnimation` |
| 0x64 | `HeadMovement` (0x14) | `headMovement` |
| 0x78 | `unsigned short` | `driverIniVersion` |
| 0x7a | `bool` | `isHR` |
| 0x7b | `bool` | `animationEnabled` |
| 0x7c | `bool` | `paddleShifts` |
| 0x7d | `bool` | `shiftHandsInverted` |
| 0x7e | `bool` | `debugHideHeadMode` |
| 0x80 | `PaddleShiftStatus` | `paddleShiftStatus` |
| 0x84 | `ShiftAnimationStatus` | `shiftAnimationStatus` |
| 0x88 | `AnimationPlayer *` | `steerPlayer` |
| 0x90 | `AnimationPlayer *` | `shiftPlayer` |
| 0x98 | `AnimationPlayer *` | `shiftDownPlayer` |
| 0xa0 | `AnimationBlender` (0x18) | `shiftBlender` |
| 0xb8 | `bool` | `forceHidden` |
| 0xc0 | `CarAvatar *` | `car` |
| 0xc8 | `Node *` | `neckNode` |
| 0xd0 | `mat44f` (0x40) | `nextRestMatrix` |
| 0x110 | `vec3f` | `localAcc` |
| 0x120 | `std::vector<Renderable *>` | `headHideNodes` |
| 0x138 | `float` | `headAnimationTime` |
| 0x13c | `float` | `headAnimationMult` (default 5.0) |
| 0x140 | `float` | `headMaxRAD` (default 0.65) |
| 0x144 | `float` | `animationLock` |
| 0x148 | `float` | `shiftBlendTime` |
| 0x14c | `ShiftAnimationTimings` (0x10) | `shiftTimings` |
| 0x15c | `float` | `oldRpm` |
| 0x160 | `bool` | `preLoadShift` |
| 0x164 | `int` | `preLoadRPM` |
| 0x168 | `int` | `lastGear` |
| 0x170 | `double` | `gearChangeTimer` (default 0.3) |
| 0x178 | `double` | `gearTimer` |

(The layout continues past 0x138 — those are real fields, not padding. The
whole table, the ctor's order and what `update` does: docs/functions/ksCameraYebis.md,
"DriverModel".)

Addresses (`tools/pdb_sym.py`, all `[code]` unless noted):

| method | VA |
|---|---|
| `DriverModel::update(float)` | 0x1400fb5d0 |
| `DriverModel::updateHeadMovement(float &, float &, vec3f &)` | 0x1400fb9a0 |
| `DriverModel::animateHShifter(float)` | 0x1400fa8b0 |
| `DriverModel::animatePaddles(float)` | 0x1400fac40 |
| `DriverModel::setLockedPosition()` | 0x1400fb580 |
| `DriverModel::setVisible(bool)` | 0x1400fb5a0 |
| `DriverModel::getEyesPosition()` | 0x1400fb020 |
| `DriverModel::loadDriverSkin(KN5IO &, INIReader &, wstring const&, wstring const&)` | 0x1400fb260 |
| `DriverModel::getShiftDownPlayerCurrentPosition()` | 0x1400fb080 |

Callers already noted: `CarAvatar::update` (0x1400db830) drives it;
`acs.md:1188` — the pit crew hides the driver with `DriverModel::setVisible(false)`
and `setDoorOpen(true)`; the shifter animations read
`getShiftDownPlayerCurrentPosition` (`acs.md:1204`).

## The data (every `driver3d.ini` of the install, 178 archives, `acd_list`)

The keys, counted over all 178 cars (`acd_list <car> --show driver3d.ini`):

| section | cars | keys (count) |
|---|---|---|
| `[HEADER]` | 4 | `VERSION=2` (all four) — `driverIniVersion` at +0x78 |
| `[MODEL]` | 178 | `NAME` (178), `POSITION` (176) |
| `[STEER_ANIMATION]` | 178 | `NAME` (all `steer.ksanim`), `LOCK` |
| `[SHIFT_ANIMATION]` | 178 | `BLEND_TIME`, `POSITIVE_TIME`, `STATIC_TIME`, `NEGATIVE_TIME`, `PRELOAD_RPM`, `INVERT_SHIFTING_HANDS` |
| `[PADDLE_SHIFT]` | 3 | `INVERT_SHIFTING` |
| `[HEAD_MOVEMENT]` | 58 | `FILTER`, `MAX_G`, `PITCH_MAX_DEG`, `ROLL_MAX_DEG`, `YAW_MAX_DEG` |
| `[CLAIM_ANIMATION]` / `[CELEBRATE_ANIMATION]` | 7 each | `NAME` (`claim.ksanim`), `TIME=4` |
| `[HIDE_OBJECT_0..N]` | 430 nodes | `NAME` (`DRIVER:HELMET`, `DRIVER:GEO_Driver_FACE`, …) |

`[MODEL] NAME` picks the driver mesh: `driver_no_HANS` 82, `driver` 47,
`driver_80` 25, `driver_60` 13, `driver_70` 11 — and `content/driver/` holds
`driver.kn5`, `driver_60(_B).kn5`, `driver_70(_B).kn5`, `driver_80(_B).kn5`,
`2016_Driver.kn5`, `driver_B.kn5`, `Drivers_oculus`.

`[STEER_ANIMATION] LOCK`: 360 ×155, 180 ×14, 240 ×5, 270/225/220/200 ×1.

`[MODEL] POSITION`: `0,0,0` in 170 cars (two spellings — `0, 0, 0` 109 and
`0,0,0` 60), `0.250,0,0` ×4, `0,0,0.5` ×1, `0, -5, 0` ×1, `-0,0,0` ×1.

lotus_elise_sc, the case we verify against: `NAME=driver_no_HANS`,
`POSITION=0,0,0`, `LOCK=360`, shift `BLEND_TIME=100 POSITIVE_TIME=300
STATIC_TIME=102 NEGATIVE_TIME=300 PRELOAD_RPM=7900 INVERT_SHIFTING_HANDS=0`,
hide `DRIVER:HELMET` and `DRIVER:GEO_Driver_FACE`. Its `animations/` holds
`steer.ksanim`, `shift.ksanim`, `car_shift.ksanim`, `car_door_L/R`, `car_wiper`.

## The `.knh` file — **established**

`loadDriverBasePos` (0x1400fb0a0, called from the ctor at 0x1400f8073 with the
path `content/cars/<car>/driver_base_pos.knh`) is the whole reader: a recursive
list of records `int32 nameLength`, UTF-8 name, 16 floats, `int32 childCount`.
Each name is resolved with `Node::findChildByName(name, 1)` **from the driver
kn5's root**, and the matrix is written to `Node::matrix` (+0x8); unknown names
are read and dropped. On the non-HR driver, names starting with `"MODEL:"` get
`"_B"` inserted before the last 4 characters. Written down whole in
docs/functions/ksCameraYebis.md, "`.knh`".

## The measure, per step

1. **`.knh` reader**: `knh_info <file>` reads every `driver_base_pos.knh` of the
   install exactly to its end (like `ksanim_info`/`ai_spline_info`), printing the
   counts and the node names; the lotus_elise_sc node names must include the
   driver's `neckNode` that the binary selects.
2. **The driver in the frame**: `openasetto --shot-at-step <n>` against
   `tools/ac_camera_probe` of the same step, `tools/frame_diff.py --region` on
   the cockpit: the driver's silhouette and the wheel in the original's pixels.
   The steering wheel must be **turned** — for a capture where the bot steers,
   `# step` gives the car's `steer`, and the wheel's screen position follows it.
3. **Head movement**: `updateHeadMovement`'s inputs and outputs are numbers, so a
   probe of the running original (the shape of `tools/ac_setup_probe`: find the
   object by vtable, poll its fields with `ReadProcessMemory`) logging
   `localAcc`, `headAnimationTime` and the eyes position per step, against ours.
4. `--drive` (the recorded case) is the input-driven case for 2 and 3.

## Order of work

1. `DriverModel::loadDriverSkin` + the ctor whole → notes here → `model/knh.h`
   with `knh_info` over the install (measure 1).
2. `DriverModel` in `src/app`: load the driver's kn5 by `[MODEL] NAME`, bind the
   `.knh` skin, apply `[HIDE_OBJECT_N]`, attach it to the car's node; the live
   path draws it (measure 2's first half).
3. The wheel: `getGraphicSteerDeg` + `Rz · orgSteerMatrix` in the live path too
   (the bench already has the rule), and `steerPlayer` on `steer.ksanim` with
   `[STEER_ANIMATION] LOCK`.
4. `AnimationPlayer::update(dt)` (time-driven, `timeLength`, `loopPosition`) —
   needed by 3's animation and by the shifter.
5. `updateHeadMovement` + `[HEAD_MOVEMENT]` + `getEyesPosition` → the cockpit
   camera mode (`CameraCockpit`) so the head is visible from inside.
6. The shift animations (`shiftPlayer`, `shiftDownPlayer`, `shiftBlender`,
   `animateHShifter`, `animatePaddles`) — the H-pattern and paddles.

## Where it stands (2026-11-24)

Done, in the live session (`openasetto`, the bottle's race.ini, lotus_elise_sc
on magione):

* **Steps 1–3 and 5.** `app/car_lod_manager` (CarLodManager whole but the
  pro view: every LOD of lods.ini under BODYTR, STEER_HR / STEER_LR re-seated
  under STEER_TRANSFORM, the LOD / cockpit / steer visibility and isDriverHR
  by distance); the wheel turned by CarAvatar::update's rule;
  `app/driver_model` (both drivers, the `.knh`, steer.ksanim on the hands,
  the head-hide nodes, `[HEAD_MOVEMENT]`, `update`, `updateHeadMovement`);
  `app/camera_on_board` (CameraOnBoard: the g-force offset, the shake, the
  glances). Step 4 was not needed: `DriverModel::update` positions
  steer.ksanim with `setCurrentPos`, not by time.
* **Measured**: the orgSteerMatrix log.txt prints (`|1.000000 0.000000
  0.000000 0.252000|` …, twice — STEER_HR and STEER_LR) is the original's line
  for line (`captures/lap_case10/log.txt`); LOADING lines of the drivers in the
  original's order (HR `driver_no_HANS.kn5`, then `_B`). Frames: the driver
  seated with the hands on the turned wheel (car camera 4), the cockpit view
  from the eyes with the head hidden. **Not compared with the original's
  frames yet** (ac_camera_probe of a cockpit shot is the measure).
* **Corrections to the notes** (from the disassembly, ksCameraYebis.md): the
  neck is `(((roll·pitch)·yaw)·headAnim)·rest`; the angle uses `1/maxG` then
  products; the head meshes are visible **off** board.

**2026-11-25.** Also done:

* **The driver's skin** (`driverSkinFolders`): the section is driver3d.ini
  `[MODEL] NAME`; car 0: Documents' `cfg/driverskin.ini` when it has that
  section, else the car skin's `skin.ini`, keys SUIT, GLOVES, HELMET through
  `loadDriverSkin` (0x1400fb260: `content/texture/driver_<KEY><value>` and,
  from its last `\`, the `_nm` folder, each added when it exists); neither →
  the car skin's folder. log.txt's `SKINNED TEXTURE … FOUND, OVERRIDING` and
  the textureless overrides come out in the original's order (ours prints `/`
  for `\`).
* **The shift animations**: `shift.ksanim` (H shifter, target
  `DRIVER:RIG_Clave_R`/`_L`) or the paddle pair `shift_up`/`shift_dw` with the
  `DRIVER:FINGERS_*` nodes inserted under the hands; the timings (1000 / ms,
  non-finite → 2 / 1 with the original's swapped messages); `AnimationBlender`
  (`addTargetNode` 0x14021b060, `blendAnimations` 0x14021b0f0: lerp of the
  two players' bakedMatrix where both sets are active); `update`'s gear-change
  test; `animateHShifter` (0x1400fa8b0, with the pre-load: rpm above
  PRELOAD_RPM and gas above 0.2 — in neutral under 5 km/h half the rpm and
  0.01) and `animatePaddles` (0x1400fac40). Seen: the right hand going to the
  lever on the first gear.
* **The chase, bonnet, bumper and dash cameras** and **the look-back** —
  ksACCamera.md.

Not ported: the older driver system (no `.knh`), the pro view, TrackIR, VR,
the `hideHead` console command. None of these frames is compared with the
original's yet.
