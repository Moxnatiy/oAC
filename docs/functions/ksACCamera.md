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
