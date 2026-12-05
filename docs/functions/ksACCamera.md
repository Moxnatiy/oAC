# `ksACCamera` — the game's camera modes

Addresses: acs.exe 1.16.4 (docs/research/00-install.md). Decompilation and
disassembly: `ghidra_projects/decomp/camstart.c`, `camstart.asm` (not in git).

## `CameraModeStart` (acs.pdb 0x100) — read 2026-11-23

The start camera: what the screen shows after loading with the ESC menu
up (`ACCameraManager::setMode(eStart)` when `[OPTIONS] DISABLE_SHOW_MODE`
is 0 — docs/functions/acs.md).

Fields: `GameObject` 0x0; `cameras` (vector of ACCamera) 0x58; `camera`
(CameraForward&) 0x70; `phase` 0x78; `currentIndex` 0x7c;
`positionOffset` 0x80; `timePerCamera` 0x8c; `font` 0x90;
`isCameraIndexShowing` 0x98; `offsetLength` 0x9c; `offsetRotation` 0xa0;
`sim` 0xa8; `targetCarPos` 0xb0; `currentTarget` 0xbc;
`targetCarPosBlend` 0xc8; `panVel` 0xcc; `targetPos` 0xd0; `currentPos`
0xdc; `currentVel` 0xe8; `posBlend` 0xec; `isShowingCar` 0xf0;
`trackCameraCounter` 0xf4; `isFirstFrameCounter` 0xf8; `crewSide` 0xfc.

* **ctor** 0x14005f940 (sim, CameraTrack, CameraForward, track, layout):
  GameObject "CAMERA_MODE_START"; timePerCamera 7, offsetLength 1,
  offsetRotation 0.5, targetCarPosBlend 2, panVel 0.4, currentVel 0.1,
  posBlend −2, crewSide −1, phase 1000, positionOffset (1, 5, 1); the
  track's `data/crew.ini` (`content/tracks/<track>[/<layout>]/data/
  crew.ini`) `[HEADER] SIDE` → crewSide = −SIDE; a Font(proportional, 32).
* `update(dt)` 0x140060420: `updateCar(dt)`, the audio listener at the
  camera's matrix.
* **`updateCar(dt)`** 0x140060470: the camera (CameraForward):
  chromaticAberrationEnabled (0x2a9) and lensFlare (0x2aa) true, dofFocus
  (0x1b4) 20, dofFactor (0x1b0) 1, tripleScreenAvailable (0x698) false.
  Car 0 (`Sim::getCar(0)`): **c** = the mean of its four
  `physicsState.tyreContactPoint` x and z (sum · 0.25 (0x3e800000)), y the
  first contact point's y + 1.75 (0x3fe00000); the body matrix
  (`physicsState.worldMatrix`); `side` = −1 when `driverEyesPosition.x` <
  0, else 1; in the pit (`CarAvatar::isInPit`) side = crewSide. The eye
  point `e = (−row3 · 2 + row1 · 3 · side) + c` in x and z (row3, row1 of
  the body), y = c.y. dt capped at 0.5. posBlend < 0 → posBlend 2,
  targetPos = e, targetCarPos = the body's position. targetCarPosBlend >
  1 or isFirstFrameCounter < 100: currentTarget = targetCarPos; a new
  targetCarPos = the body's position + rand() jitter (x, z ± 0.1 by
  rand()·(1/32767 0x38000100)·0.2 − 0.1; y + rand()·…·0 − 0.1); during the
  first 100 frames targetCarPos = currentTarget = the body's position
  (counter + 1); targetCarPosBlend 0; panVel = rand()·(1/32767)·0.2 +
  0.1. posBlend > 1: posBlend 0, currentPos = targetPos, a new targetPos =
  e + jitter (x, z: rand()·(1/32767)·0.6 − 0.3). The look point = lerp(
  currentTarget, targetCarPos, (3 − b·2)·(b·b)) (b = targetCarPosBlend;
  b·b is its own product, 0x140060933, the decompilation prints it
  ungrouped);
  b += dt·panVel while dt < 0.5; posBlend += dt·0.04 (0x3d23d70a); the
  camera matrix = `mat44f::createTarget(e, look)`; fov (0x8) 40, nearPlane
  (0x70) 0.1, farPlane (0x74) 15000 (0x466a6000), exposure (0x19c) 30,
  0x1a4 2000; `setShadowMapsSplits(5, 25, 250, 500)`; phase += dt (dt <
  1); the audio listener.

**Ported** (`src/app/camera_mode_start.cpp`) on car 0's physics state
(`app::PhysicsSession`). Grouping checked against the disassembly: the
blend (above) and `mat44f::createTarget` (0x14005ff60): the squared
lengths are `(x²+y²)+z²` for the heading, `(r.y²+r.x²)+r.z²` and
`(u.y²+u.x²)+u.z²` for the next two, each normalised by one DIVSS of 1.0
and three products. Not checked: no frame of the original's start camera
can be compared pixel for pixel, the rand() jitter depending on the main
thread's seed (srand(now)).

## `CameraCarManager` and the car cameras (read 2026-11-23)

Files: `ghidra_projects/decomp/controls.c`, `initcamcar.c/.asm`,
`camkeys.c`, `setmode.asm`, `simkey.asm` (not in git). Ported:
`src/app/camera_car_manager.h`.

**`CarAvatar::initCameraCar`** (0x1400d47c0): `openINI("content/cars/<car>/
data/cameras.ini")` (data.acd first); the count = CAMERA_0, CAMERA_1, …
while the section exists (only when the file opened), at most 6. Each
camera pushes a default `CameraCarDefinition` (0x4c: matrix 0x0, fov 0x40,
exposure 0x44, externalSound 0x48) = {createLookAt(0, (0,0,1), (0,1,0)),
60, 40, true}; with its section: POSITION, FORWARD, UP (getFloat3), FOV
(≤ 0 → 60), EXPOSURE (≤ 0 → 40); forward and up normalised (length of
(x² + y²) + z², × 1/length), side = n(forward × up), up = n(side ×
forward), side = n(forward × up); rows side, up, −forward, position (w 0,
0, 0, 1); EXTERNAL_SOUND (getInt ≠ 0) when the key exists. Without the
section (not reachable): the default with translation (−i, 4, −4).

**`CameraCarManager`** (GameObject "CAMERA_CAR_MANAGER"; sim 0x58,
camera 0x60, currentCameraIndex 0x68; ctor 0x1400c4470). Every method on
`Sim::getCar(getFocusedCarIndex())->cameras` (CarAvatar +0xfc8):
`getCameraCount` (0x1400c46c0); `nextCamera` (0x1400c4710): + 1, 0 at the
count; `setCurrentCamera(i)` (0x1400c4770): only i < count. **`update`**
(0x1400c47d0): index ≥ count → 0; the camera's dofFactor (0x1b0) 0, fov
(0x8) and exposure (0x19c) the definition's, minExposure (0x1a0) /
maxExposure (0x1a4) = `Sim::hdrLevels` (Sim::initHDRLevels: system/cfg/
lighting.ini [HDR] MIN_EXPOSURE, MAX_EXPOSURE; ctor 0 / 10000),
chromaticAberrationEnabled and lensFlare true, `setShadowMapsSplits(1.3,
80, 250, 500)`, the matrix (0xc) = `XMMatrixMultiply(definition, car's
bodyTransform->matrix)`; `AudioEngine::setListener(the camera matrix, the focused car's physicsState.velocity)` (tail jump 0x1400c4976; ported, Sim::updateCameraManager).

**The mode.** `ACCameraManager::setMode(m, …)` (0x1400340d0): eCar or eFree
→ the camera's nearPlane (0x70) = 0.05 (0x3d4ccccd); eCockpit, eDrivable,
eTrack, eOnBoardFree set currentGlobalCameraIndex; evOnCameraSelectedIndex;
eCockpit / eDrivable persisted. `ACCameraManager::update` (0x1400345e0):
every child object inactive, the mode's one active (eCar → cameraCar).
**F6** — `Sim::onKeyDown` (0x14019a940) case 0x75: in eCar
`CameraCarManager::nextCamera`; otherwise lambda 53d05fae (setMode(eCar))
on the fade and `fadeIn({eFadeColor, sim, Sim::cameraFadeTime})` (Sim
+0x224 = system/cfg/fades.ini [CHANGE_CAMERA_FADE] MS · 0.001). The guards
around onKeyDown's switch are not read. The ctor's
`persistanceCameraMode` = {eCockpit, eChase}, then Documents'
`cfg/camera_manager.ini` [LAST_CAMERA] MODE, DRIVABLE_MODE;
**`loadPreviousSessionUserCamera`** (0x1400337e0, Drive's first press):
CameraDrivableManager::setCurrentCamera(lastDrivableCameraMode), mode =
lastCameraMode with setMode's per-mode work.

Ours: the eCar camera after F6, and after Drive as a stand-in for a
persisted mode that is not ported (the bottle's MODE=0, eCockpit — a
WARNING says so). The car camera of a frame is not compared with the
original's yet.

## `CameraOnBoard` — the cockpit camera (read 2026-11-24)

Files: `ghidra_projects/decomp/onboardcam.c`, `siggen.c`, `siggen2.c`,
`sinsig.asm` (not in git). Ported: `src/app/camera_on_board.h`.

Layout (acs.pdb 0x170): camera 0x58, offset 0x60, sim 0x70, car 0x78,
stillCamera 0x80, gForceMix 0x84, onBoardFov 0x90, gForceLagMix 0x94,
headRotationDegrees 0x98, headRotationAnimation 0x9c, headRotationSpeed
0xa0, shakeMul 0xa4, farPlane 0xa8, lookBackPoints 0xb0,
customCameraSettings 0xc8 ({pitch, yaw} per car), gForceMixCurrentOffset
0xe0, shakeFreq 0xec, shakeScale 0xf8, shakeGenerator 0x108,
isWorldAligned 0x160, trackIR 0x164.

**ctor** (0x1400c84e0): GameObject "CAMERA_ONBOARD"; fov 54, farPlane
15000; stillCamera false, isWorldAligned **true**; gForceMix (−0.002,
−0.002, −0.0025); shakeScale (0.001, 0.0002, 0.00015); gForceLagMix 0.8;
headRotationSpeed 5, headRotationDegrees 60; shakeFreq (100.05 ×3);
randomBlend 0.5; shakeMul 1. Documents' `cfg/camera_onboard.ini` when it
opens: [GFORCES] LAG, [ROTATION] HEAD_MAX_DEGREES, SPEED, [SHAKE] FREQ
(getFloat3), RANDOM, [MODE] IS_WORLD_ALIGNED, FOV (0 → 54) — [GFORCES] MIX
and [SHAKE] SCALE are **not** read. Documents' `cfg/camera_manager.ini`:
gForceMix · [SHAKE] GFORCEX/Y/Z, shakeScale · SHAKEMULT. Per car:
`data/car.ini` [GRAPHICS] ON_BOARD_PITCH_ANGLE · 0.017453f → pitch,
SHAKE_MUL (0 → 1) → shakeMul, ON_BOARD_LOOKBACK_OFFSET (hasKey) → the
look-back point ((right + left)·0.5 + x, top + y, rear + z of
modelBoundaries); Documents' `cfg/cars/<car>/view.ini` [CAMERA]
ON_BOARD_PITCH_ANGLE, when the file exists, **replaces** the pitch with no
conversion; yaw 0.

**update(dt)** (0x1400c9ea0): (dt · the replay's timeMult); heading =
(−body row 3) · −1, up = body row 2, each normalised (√((y²+x²)+z²), ×
1/length); world-aligned: heading flattened (√(z²+x²)), up (0,1,0);
`setFromHeadingUp`; fov, farPlane, nearPlane 0.05 (0x3d4ccccd), name
"ON_BOARD", chromatic aberration and lens flare off,
`setShadowMapsSplits(1.3, 80, 250, 500)`, exposure =
CarAvatar::onBoardExposure, min/max = Sim::hdrLevels. The eyes:
driverEyesPosition through bodyMatrix. Unless VR (or `[VR]
ENABLE_CAMERA_SHAKE` of system/cfg/assetto_corsa.ini): the g-force offset
— `g = gForceMix · accG` per axis, into the world by the body's rotation,
`offset = world + (offset − world) · gForceLagMix`; the shake —
`k = clamp(speed · 0.01, 0, 1)` (0 while still), freqScale = k ·
shakeFreq, scale = k · shakeScale, `shakeGenerator.step(dt)`, `s =
getValue()`; the position = `(shakeMul · offset + s through the body's
rotation) · clamp(speed · 0.3, 0, 1) + eyes`. Then without TrackIR:
`lookLeftRight(dt)` unless actionsState bit 9 (look back) or bits 0 and 1
together → `lookBack()` (the point, rotateHeading(π)).

**`lookLeftRight(dt)`** (0x1400c9b80): s = 1 (bit 0, left), −1 (bit 1,
right); step = dt · headRotationSpeed; target = |s · degrees| · 0.017453;
`step < target − |anim|` → anim += step · s; else when target ≠ 0 and the
signs of s and anim agree → anim = target · s; else back towards 0: `(|anim|
− step) · sign(anim)`, 0 within a step. `rotateHeading(yaw + anim)`,
`rotatePitch(pitch)`.

**The shake generator.** `SignalGenerator3D<SinSignalGenerator>` (0x58):
freqScale 0x8, scale 0x14, randomBlend 0x20, sins[3] 0x28; the ctor sets
both vectors to 1 and steps sins[0] by 0.5, sins[1] by 1.5 (phases). `step`
(0x1400c9e10): each sin stepped by `(((float)rand() · 3.0518509e-5 · dt −
dt) · randomBlend) + dt` — **three main-thread `rand()` per frame** in
eCockpit. `getValue` (0x1400c99d0): the sins' freqScale from the vector
(after their step: the step uses the previous frame's), then `sin_i ·
scale_i`. `SignalGenerator::step` (0x14022d300): `value += (int)(dt · 1000
· freqScale)`; `SinSignalGenerator::getValue` (0x140218930): `sinf((float)
value · 0.001)`.

**Modes.** `Sim::onKeyDown` 0x70 (F1): `setMode(eCockpit)` with no fade
(from eCockpit setMode goes on to eDrivable). `isCameraOnBoard`
(0x1400336f0): the focused car in eCockpit or eDrivable's eDash.

Ours: eCockpit after Drive (the bottle's LAST_CAMERA MODE=0) and on F1; the
glances from the keyboard provider's getAction. Not ported: lookBack
(modelBoundaries), TrackIR, VR, the pause's stillCamera, the exposure, the
audio listener. A frame of ours from the eyes is not compared with the
original's yet. (2026-11-25: lookBack ported — the point from
modelBoundaries below; the rotation is `0x40490efe` = 3.14154005, the
binary's own "π", not 0x40490fdb.)

## `CameraDrivableManager` — the chase, bonnet, bumper and dash cameras (read 2026-11-25)

Files: `ghidra_projects/decomp/drivable.c`, `drivable_ctor.txt`,
`chase.asm`, `look.asm` (not in git). Ported:
`src/app/camera_drivable_manager.h`.

Layout (acs.pdb 0x130): currentMode 0x58 (`DrivableCamera`: eChase 0,
eChase2 1, eBonnet 2, eBumper 3, eDash 4), chaseCamData[2] 0x5c
(`ChaseCamData` 0xc: distance, height, pitchRAD), sim 0x78, camera 0x80,
drivableCameraPositions 0x88 (`DrivableCameraDef` 0x38: bumperCameraPos 0,
bumperCameraPitch 0xc, bonnetCameraPos 0x10, bonnetCameraPitch 0x1c,
chaseCameraPitch 0x20, dashCameraPos 0x24, rotationOffset 0x30,
bumperExternalSound 0x34, bonnetExternalSound 0x35), cameraMatrix 0xa0,
currentOffset 0xe0, lookBackPoints 0xf0, isWorldAligned 0x108,
rotationChase 0x10c, rotationDegrees 0x110, rotationSpeed 0x114,
rotationAnimation 0x118, accGXMul 0x11c, accGZMul 0x120, chaseCamFilter
0x124, chaseIndex 0x128.

**ctor** (0x1400c4a80): chase {4.5, 1.9, 0} twice; isWorldAligned false;
accGXMul 0.4, accGZMul −0.2, chaseCamFilter 3, rotationDegrees 60,
rotationSpeed 1; cameraMatrix identity with (0, 1.9, −4.5); eChase.
`system/cfg/camera_drivable.ini` [ROTATION] MAX_DEGREES, SPEED; Documents'
`cfg/camera_manager.ini` [SHAKE] GFORCEX, GFORCEZ multiply the accG
factors; Documents' `cfg/camera_onboard.ini` [MODE] IS_WORLD_ALIGNED and
[ROTATION] SPEED (replacing camera_drivable's). Per car (the def zeroed
first): `data/car.ini` [GRAPHICS] BUMPER_CAMERA_POS, BONNET_CAMERA_POS,
BUMPER_CAMERA_PITCH and BONNET_CAMERA_PITCH · 0.017453,
DRIVABLE_LOOKBACK_OFFSET (hasKey); `data/dash_cam.ini` [DASH_CAM] POS, EXP
(hasKey) → CarAvatar::dashBoardExposure; camera_manager.ini [AUDIO]
BONNET_EXTERNAL, BUMPER_EXTERNAL (hasKey); the look-back point as
CameraOnBoard's; then `initChaseCamFromINI` (0x1400c61c0):
`system/cfg/chase_cam.ini` [CHASE_0], [CHASE_1] DISTANCE, PITCH (no
conversion), HEIGHT. chaseCameraPitch and rotationOffset stay 0.

`nextMode` (0x1400c6790): +1, past eDash → eChase and true.
`setCurrentCamera(i)` (0x1400c6960): only i < 5.

**update(dt)** (0x1400c6a30): nearPlane 0.1, farPlane 15000; eChase /
eChase2 set chaseIndex 0 / 1 → updateChase; eBonnet, eBumper, eDash their
own; exposure eDash: dashBoardExposure (0 → onBoardExposure), else
outBoardExposure; Sim::hdrLevels; `updateLook(dt)`.

**updateChase** (0x1400c7120): cameraMatrix = identity with (0, height
(−height when worldMatrix.M22 ≤ 0), −distance); k = clamp((speed · 3.6) ·
0.1, 0, 1); splits (10, 50, 150, 500); target offset (x + clamp(accG.x ·
accGXMul, ±0.5) · k, y, z + clamp(accG.z · accGZMul, ±0.5) · k);
currentOffset jumps when `(dy² + dx²) + dz² ≥ 2` or below 2 km/h, else
lerps by clamp(dt · chaseCamFilter, 0, 1); eye = the offset through the
body's rotation from the rear axle's middle ((suspensionMatrix[2] + [3])
translation · 0.5), target = that middle + (−row 3) · −4.0;
`createTarget(eye, target)`; fov 60; `rotatePitch(pitchRAD)`. The glances
(actionsState): neither back nor both sides → rotationChase moves by ±dt ·
rotationSpeed while |r| < rotationDegrees · 0.017453; released, it returns
by dt · rotationSpeed and snaps to 0 within 2 · that · 0.017453 (or on a
sign change); r 0 and no glance → done here; else (or looking back with r
= π and z − 2) the camera's local point (0, height, z) and the heading
vector (−row 3 · −4) rotated about y by r, both through the body, and
`createTarget` again (no pitch).

**updateBonnet** (0x1400c6ba0): splits (2, 30, 150, 500), fov 60,
setFromHeadingUp((−world row 3) · −1, world row 2) — the physics world
matrix, not normalised; `rotatePitch(bonnetPitch)`; the bonnet point
through the world matrix; nearPlane 0.05. **updateBumper** (0x1400c6df0):
splits (10, 50, 150, 500), fov 60, near 0.05; heading and up from
**bodyMatrix**, normalised; `rotatePitch(bumperPitch)`; the bumper point
through the physics world matrix. **updateDash** (0x1400c7b50): splits
(1.3, 80, 250, 500), farPlane and fov CameraOnBoard's, near 0.05,
"DASH_CAMERA", lens flare off; heading and up from the world matrix; the
dash point through **bodyMatrix**.

**updateLook** (0x1400c7de0): only eBonnet, eBumper, eDash: look back (bit
9, or bits 0 and 1) → `lookBack` (0x1400c6660: the point through
bodyMatrix, rotateHeading(0x40490efe)); else CameraOnBoard::lookLeftRight's
animation with rotationDegrees / rotationSpeed, `rotateHeading(rotationOffset
+ rotationAnimation)`.

**setMode(eCockpit)** (F1): from eCockpit → eDrivable; from eDrivable →
`nextMode`, true → eCockpit; otherwise lastDrivingMode. With the bottle's
`DRIVABLE_MODE=4` the first F1 after Drive shows the dash, the second
wraps to the cockpit with eChase, the third the chase camera.

## `modelBoundaries` (read 2026-11-25)

`CarAvatar::modelBoundaries` (+0xf88, `ModelBoundariesCoordinates` 0x18:
front, rear, left, right, top, bottom) is written once, in
`CarAvatar::initPhysics` (0x1400d8525), from
`ModelBoundaries::computeAAModelBoundaries` (0x140218d60) on the
"MESH_COLLIDER" node holding collider.kn5's whole root. The recursion
(0x140218dd0): every `Mesh`'s vertices (stride 0x2c) through its parent's
matrixWS (+0x48); a bound is taken when it is still 0 or the vertex is
beyond it — front max z, rear min z, left min x, right max x, top max y,
bottom min y. Ported: `src/app/model_boundaries.h` (the parent's matrixWS
as the kn5's matrices multiplied down — identity in lotus_elise_sc's
collider). The look-back points of both camera managers:
`((right + left) · 0.5 + off.x, off.y + top, off.z + rear)`, `off` the
car.ini offset.

Ours: F1 cycles cockpit → eDrivable (from DRIVABLE_MODE) as above; the
chase camera behind the car, the cockpit's look-back (W in the bottle's
controls.ini). Not compared with the original's frames yet; the
exposures and the audio flags are read, not used.
