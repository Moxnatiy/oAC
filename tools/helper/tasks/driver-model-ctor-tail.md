# Task: the tail of `DriverModel::DriverModel`

Read the decompilation of `DriverModel::DriverModel` (acs.exe 0x1400f76d0) —
the file `ghidra_projects/decomp/driver_model.c`, the function between the
headers `==== DriverModel::DriverModel @ 1400f76d0 ====` and
`==== DriverModel::~DriverModel @ 1400fa320 ====`, **only its lines 960 to
1788** (the head, lines 14-960, is already inventoried).

acs.pdb has the class: `DriverModel` is 0x180 bytes; `steerPlayer` +0x88,
`shiftPlayer` +0x90, `shiftDownPlayer` +0x98, `shiftBlender` +0xa0,
`paddleShifts` +0x7c, `shiftHandsInverted` +0x7d, `animationLock` +0x144,
`preLoadRPM` +0x164, `shiftTimings` +0x14c (a `ShiftAnimationTimings` of four
floats: `blendTimeMult`, `positiveTimeMult`, `staticTimeMult`,
`negativeTimeMult`), `headMovement` +0x64 (a `HeadMovement` of five floats:
`maxG`, `rollMaxDeg`, `pitchMaxDeg`, `yawMaxDeg`, `filter`), `neckNode` +0xc8,
`headHideNodes` +0x120, `driver_root` +0x58, `isHR` +0x7a.

Report, one claim per line, what the tail does, in execution order:

* which `.ksanim` file each of `steerPlayer`, `shiftPlayer`, `shiftDownPlayer`
  is loaded from, and under which `Path::fileExists` condition (the strings
  `/animations/steer.ksanim`, `/animations/shift.ksanim`,
  `/animations/shift_up.ksanim`, `/animations/shift_dw.ksanim` appear — say
  exactly which branch and which member each belongs to);
* which ini section and key each `INIReader::getFloat` / `getInt` / `getString`
  reads and into which member it is stored, including the default argument of
  each call when the call has one; note any division or multiplication (for
  example ms to seconds) applied to the value;
* which node names are looked up with `findChildByName` (vtable +0x28) or
  `findChildrenByName`/`findChildrenByPrefix`, what is done with the node found
  (assigned to which member, passed to `AnimationBlender::addTargetNode`,
  `AnimationPlayer::activateNodes`, `addNodeHierarchyToHeadHide`, a
  `std::vector` at some offset), and which error string is printed when a node
  is missing;
* the `[HIDE_OBJECT_N]` / `[HIDE]` loop: how `N` is generated, which key of
  each section is read, what happens to the value;
* every `printf` string in the tail, with the condition that prints it;
* what the strings `hideHead`, `headRoll`, `headPitch`, `headYaw`, `headMaxG`,
  `headFilter`, `DRIVER` are used for (which function receives them);
* what is read from `system/cfg/assetto_corsa.ini` at the end and what is done
  with it, including the argument of `Node::setActive`.

Say "purpose not established" rather than guessing. Never state what a float
expression's grouping is — only which values are read and stored.
