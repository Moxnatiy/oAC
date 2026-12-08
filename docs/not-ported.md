# Seen, not ported — the register

Every function of acs.exe that a port **met and did not port** is listed here,
with its address, who calls it, what it waits on (the system that is not
ported yet), and where its behaviour is written down, if it was read. CLAUDE.md
rule 18. The generated checklist (`reference/acs-functions.md`) says *which*
functions have no port; this file says *why*, and *what stands in for them*
meanwhile (a default, a skipped branch, a warning), so the stand-in is never
mistaken for the original.

An entry leaves this file in the commit that ports it. A stand-in that changes
behaviour (a skipped branch, a value left at a default) is named in the entry.

Kept since 2026-11-25; earlier gaps are in the notes (`functions/*.md`, "not
ported") and are added here when a port meets them again.

## The car (CarAvatar.obj, ksPhysicsAC)

| function | address | called by | waits on | stand-in now | notes |
|---|---|---|---|---|---|
| `CarAvatar::CarAvatar` (the rest) | 0x1400cd1a0 | `Sim::addCar` | Sim's car list, the network car | pieces in `sim.cpp` (`Sim::load`), `car_avatar.*` | acs.md "CarAvatar" |
| `CarAvatar::~CarAvatar` | 0x1400ceb10 | the Sim | — | members' destructors | — |
| `AbsNotifier::update` / `action`, `TractionControlNotifier`, `EngineBrakeNotifier`, `BrakeBiasNotifier`, `MGUHModeNotifier`, `MGUKDeliveryNotifier`, `MGUKRecoveryNotifier`, `TurboBoostNotifier` (ctors, `update`, `action`) | 0x1400daf90, 0x1400dca70, 0x1400dbde0, 0x1400db510, 0x1400dc170, 0x1400dc480, 0x1400dc770, 0x1400dd070 … | CarAvatar's update | `SystemMessage` (phase 3) | none: no message is shown | not read |
| `SystemMessage::addMessage` | 0x1401b61c0 | `cycleAbsMode`, `cycleTcMode`, `setTurboBoost`, PhysicsAvatar's DRS lambda | phase 3 | a `SYSTEM MESSAGE (not ported)` line on stdout | — |
| `CarAvatar::setDamageLevel` (RaceManager's calls) | 0x1400da020 | RaceManager | RaceManager's callers of it | not called (`Car::setDamageLevel` itself is ported, and the forcePosition lambda's call) | acs.md "CarAvatar's queued calls" |
| `CarAvatar::setBlackFlag` → `Car::setBlackFlag` | 0x1400d9e70 → 0x1402759f0 | the penalties | PenaltyManager | nothing (`blackFlagged` false) | same |
| `CarAvatar::resetPenalty` | 0x1400d9ae0 | RaceManager (mandatory pit) | PenaltyManager (Car +0x3a38) | nothing | same |
| `CarAvatar::getPitstopTime` → `Car::getPitstopTime` | 0x1400d3570 → 0x140271e60 | `lockControlsUntilTime(…, forceToPits)` | the pit stop | the lock lasts `time` only, with a WARNING | same |
| `FuelLapEvaluator::setIgnoreLap` | 0x14028d350 | `CarAvatar::goToSpawnPosition` | FuelLapEvaluator | skipped | same |
| `FuelLapEvaluator::getFuelLaps` | 0x14028d260 | `Car::getPhysicsState` (fuelLaps) | FuelLapEvaluator | −1 (the ctor's) | ksPhysicsAC.md "The physics state" |
| `CarAvatar::getKmPerLiter` | 0x1400d3510 | apps | FuelLapEvaluator | not provided | — |
| `CarAvatar::cycleEngineBrake` → `Engine::setCoastSettings` | 0x1400d2c90 → 0x140288010 | the keys | the engine-brake coast curve (`gasCoastOffsetCurve`) | not provided | acs.md "CarAvatar's queued calls" |
| `CarAvatar::setTurboBoost` → `Engine::setTurboBoostLevel` | 0x1400da9e0 → 0x140288090 | the keys | turbos | not provided | not read whole |
| `Engine::getTurboBoostLevel` | 0x140285dc0 | `Car::getPhysicsState` | turbos | 0 | ksPhysicsAC.md "The physics state" |
| `CarAvatar::cycleERSPower`, `cycleERSRecovery`, `cycleERSHeatCharging`, `getERSPower`, `updateERSCharge` | 0x1400d2a80, 0x1400d2bc0, 0x1400d29e0, 0x1400d33e0, 0x1400dd330 | the keys, CarAvatar's update | ERS / KERS | not provided | lambdas noted in acs.md |
| `CarAvatar::setP2PActivations`, `setP2PStartingActivations` | 0x1400da590, 0x1400da620 | RaceManager | push-to-pass | not provided | — |
| `CarAvatar::setDriverInfo` | 0x1400da0b0 | the session | `Telemetry` (Car +0x3240) | not provided | — |
| `CarAvatar::getEdlOutLevel`, `isEdlEnabled` | 0x1400d3470, 0x1400d8ba0 | apps | EDL | not provided | — |
| `CarAvatar::updateSkidMarks` | 0x1400dd780 | CarAvatar's update | SkidMarkBuffer (phase 2) | none drawn | — |
| `BackfireParams::BackfireParams`, `checkBackfire`; `CarAvatar::resetFlames` | 0x1400cccb0, 0x1400d26b0, 0x1400d9a30 | CarAvatar | Flames (phase 2) | none | — |
| `CarAvatar::setMultVolume`, `resetMultVolume` | 0x1400da3d0, 0x1400d9ab0 | the replay, the menu | their callers (ReplayManager, the menu); CarAudioFMOD is ported | none: CarAudioFMOD keeps audio.ini's mults | read: tyres/engine mult 1.5 or 1.0 |
| `CarAvatar::initGhostCar`, `onStartReplay`, `onStopReplay`, `onPostLoad` | 0x1400d7510, 0x1400d9400, 0x1400d9520, 0x1400d92b0 | the Sim | ReplayManager, GhostCar (phase 5) | none | — |
| `SuspensionStrut::setDamage`, `SuspensionML::setDamage` (and their `resetDamage`, `getDamage`) | 0x1402c6160, 0x1402ca980, 0x1402c6150, 0x1402ca970 | `Car::onCollisionCallBack`, the respawn | SuspensionStrut, SuspensionML (only the DWB `Suspension` is ported) | — (no such car builds) | read: the same as Suspension's on their own SusDamageDef (ksPhysicsAC.md "The damage's other functions") |
| `ICollisionObject::release`, `setUserPointer`, `getUserPointer`, `getMask` of `RBCollisionMesh` / `CollisionMeshODE` | ICollisionObject +0x0, +0x8, +0x10, +0x20 | not read | their callers | only `getGroup` is ported (`physics/collision.h`) | — |
| `Car::onCollisionCallBack` on a null `gd2` | 0x140274b25 | — | — | the original calls `getGroup` through null; ours gives 0 (not reachable with the ported colliders) | ksPhysicsAC.md "Collisions" |
| `CarAvatar::getColliderManager`, `getSuspensionDebugLines`; `assignColliderMaterials`, `makeTyresDoubleFacedShadows` | 0x1400d3140, 0x1400d37d0, 0x1400d2350, 0x1400d9020 | debug views | CarColliderManager as a class, the debug lines | none | — |

## The physics state (Car::getPhysicsState 0x140270d70) — fields left at a default

| field | source | waits on | stand-in |
|---|---|---|---|
| `statusBytes` bits 1, 2 | DRS isAvailable / isActive | DRS | 0 |
| `p2pStatus`, `p2pActivations` | Engine::p2p | push-to-pass | 0 |
| `water` | `water.t` | the water temperature | 0 |
| `kersCharge`, `kersInput`, `kersCurrentKJ`, `kersIsCharging` | KERS / ERS | KERS / ERS | 0 |
| `turboBoostLevel`, `turboBov` | `Engine::getTurboBoostLevel` 0x140285dc0, `bov` | turbos | 0 |
| `lastFF_Pure`, `lastFF_Final` | `lastFF`, the provider's FF gain | the force feedback | 0 |
| drift fields | DriftMode | phase 3 | 0 / false |
| `performanceMeter*` | `PerformanceMeter::getCurrentSplit` | PerformanceMeter | 0 |
| `isGearGrinding`, `gearRpmWindow` | Drivetrain, `getRpmWindowStatus` 0x140266d70 | gear grinding | false, 1 (the ctor's) |
| `rideHeight` below 2 m/s with a MIN_HEIGHT | `RaceEngineer::evalFrontRideHeight` 0x14027a0f0, `evalRearRideHeight` 0x14027a850 | RaceEngineer's ride height | the previous values |
| `antiSquat`, `caster` (car 0) | `RaceEngineer::getAntiSquat` 0x14027b710, `getCasterRAD` 0x14027bb20 | RaceEngineer | 0 |
| `setupState` | SetupManager's rules check | the setup rules (`checkRules`) | Legal (the ctor's) |
| `tyreThermalStates[i].lastSetIMO` | `status.lastTempIMO` | the IMO temperatures | 0 |
| `Car::updateAirPressure`'s other cars' streams | 0x140276ae0 | more than one car | ρ alone (exact with one car) |

## The physics thread and its avatar (PhysicsAvatar.obj, PhysicsDriveThread.obj)

| function | address | waits on | stand-in |
|---|---|---|---|
| `getTimeCorrectedMatrix` | 0x140121fd0 | its time source is not established; unreachable (`useMatrixSmoothing` false) | branch skipped |
| lambdas f40c66b6 → 183286ed (`evOnFlagEvent`) | 0x1401214e0, 0x1401211b0 | the flags | none |
| lambda 8769fcaf ("DRS available for overtake"), `DRSManager::wasRaceSwitchedOn` | 0x140121300, 0x140279510 | DRS, SystemMessage | none |
| lambda 5253f544 → 910a5785 (the session info as a handler) | 0x140121220, 0x1401213f0 | RaceManager's evOnNewSession | `PhysicsSession::create` applies the first session |
| `PhysicsAvatar::setAllowedTyresOut`, `render` | 0x140122350, 0x140122320 | the penalties' tyres-out, DirectInput | none |
| `PhysicsDriveThread::step` (TimerProcess) | 0x140123560 | TimerProcess (dual-core machines) | the std::thread, with a WARNING |
| DirectInput / `DICommandManager` in `run` | — | phase 4 | not polled |
| the dynamic track (`dynamicTrackStatusPT`) | onPhysicsStepCompleted 0x1401221a0 | DynamicTrackManager | {false, 1} |

## The track (TrackAvatar.obj)

| function | address | waits on | stand-in |
|---|---|---|---|
| `TrackAvatar::initPitCrew` | 0x1401ca630 | PitCrew, LollipopCrew (phase 2) | none |
| `TrackObject` (the `AC_POBJECT` nodes) | the ctor | TrackObject (phase 2) | the nodes stay inactive |
| `TrackAvatar::setDynamicGrooveVisibility` | 0x1401cca00 | DynamicTrackManager | none |
| TrackAudio, CameraFacing (the ctor) | — | phases 6, 1 | none |
| `TrackAvatar::~TrackAvatar` | 0x1401c6830 | — | members' destructors |
| the online branches (`update`'s lollipop crews, the dynamic objects' `handshakeServerTimeS`) | 0x1401cca10, 0x1401c9840 | ACClient (phase 8) | skipped |

## The race manager (RaceManager.obj)

| function | address | waits on | stand-in |
|---|---|---|---|
| the getters' `sim->client` branches, `convertRemoteSession` | 0x140136a50 and each getter | ACClient (phase 8) | the offline values |
| `SessionStatusSystemMessage::update` (getRaceText's and getPracticeQualifyText's caller) | 0x140169bc0 | SystemApps | the texts are computed by nobody in the app |
| who writes `CarAvatar::wasInPitlane` (+0x1295) | not read | the pit lane tracking | false (the ctor's): getRaceText's pit-open text shows whenever the window is open |
| renderHUD's pause menu, replay mode, end-session displayer | — | PauseMenu, ReplayManager, EndSessionDisplayer | not visible, off, absent |
| `RaceManager::~RaceManager` | 0x1401332f0 | — | members' destructors |
| `RaceManager::shutdown`'s `sim->replayManager->hasLoadedReplay` | 0x140141333 | ReplayManager | false: an offline session's (the benchmark's RaceManager has no cars, so finalizeCurrentSession returns at once) |

## The Sim (sim.obj)

| function | address | waits on | stand-in |
|---|---|---|---|
| `Sim::addNetCar` | 0x140197c30 | the network (phase 8) | — |
| `Sim::~Sim` | 0x1401956d0 | — | members' destructors; the physics joined |
| `Sim::shutdown`'s `ksgui::GameScreen::shutdown` (the apps' old visibility restored, each Form's vtable +0xb0) | 0x1402510c0 | the apps (ksGUI forms) | skipped |
| `Sim::shutdown`'s `ESCMenu::onShutdown` → `SetupScreen::saveSetupAbsolutePath(Documents\Assetto Corsa\setups\<car>\generic\last.ini)` (with car 0 and a ReplayManager without a loaded replay; the three folders created first) | 0x1400fdf80 | the setup screen's save | not written |
| `Sim::shutdown`'s user FF gain: `WritePrivateProfileStringW(unixName, "VALUE", "%0.3f" of getUserFFGain, Documents/Assetto Corsa/cfg/user_ff.ini)` | 0x14019ea6e | a profile writer (WritePrivateProfileStringW's file format, measured in the bottle) | not written (the reader is ported: the value read stays the file's) |
| `Sim::nextCar`, `previousCar`, `setFocusedCarIndex` | 0x14019a740, 0x14019e180, 0x14019e6b0 | more than one car | car 0 |
| `Sim::evOnCollisionEvent`'s and `Car::evOnCollisionEvent`'s subscribers | Sim +0xa8, Car +0xa0 | who adds handlers is not read | — | no handler: the events are raised to empty lists |
| `Sim::unloadMeshResources` | 0x14019edd0 | not read (frees the meshes' CPU copies) | kept |
| `Sim::getTrackData`, `getNationFlag`, `setSplashLoadingCar`, `addForm`, `activatePauseMenu`, `render`, `renderHUD` | 0x140199640, 0x140199350, 0x14019e7e0, 0x140197ae0, 0x140197840, 0x14019e4b0, 0x14019e4f0 | the apps, the pause menu | `renderHUD`'s start lights are in main.cpp's drawSplash |
| `JsonOutputFile::onlineEndSession` (endSession's, Sim::client set) | 0x14010e1b0 | ACClient (phase 8) | offlineEndSession always |
| `JsonOutputFile::addExtraSessionInfo`'s timeattack / drift / drag entries and the GameMode's `special_event` | 0x14010c5e0 | TimeAttack, DriftMode, DragMode, GameMode | absent (getGameObject finds none): only `bestlap` |
| `JsonOutputFile` in the benchmark (initReplay's cars) | 0x14010c0e0 | the replay's cars as CarAvatars | not made: no race_out.json |

## The renderer (KunosSim)

From the whole-library inventory of 2026-11-25
(`reference/kunossim-functions.md`, `tools/acs_inventory.py --lib KunosSim`:
729 functions, 184 KB; 54 % read and 52 % ported by size). Left out here:
STL instantiations (`vector::_Reallocate`, `_Reserve`, `push_back`, the
`std::function` `_Func_impl` thunks, `codecvt_utf8`) — library code, rule
15 — and destructors whose only job is freeing members. "Not read" means
the purpose below is the name's, not established.

### Reachable in a 1.16.4 session, with a stand-in

| function | address | called by | waits on | stand-in now |
|---|---|---|---|---|
| `GLRenderer::initFullScreenQuad`, `fullScreenQuad` | 0x1401feb30, 0x1401feaa0 | `GraphicsManager`'s ctor; YEBIS' FXAA and depth resolve, `CameraForward::solveBlur` | the post-processing path | `fullScreenQuad` must be false (`gl_renderer.h`) |
| `CameraForward::renderBlurred`, `solveBlur`, `setSolveBlurRenderTarget` | 0x14021fde0, 0x140220280, 0x140220250 | `CameraForward::render` with `useBlur`, `CameraForwardYebis::renderApplyEffect` with motion blur | motion blur (needs ppHDREnabled / YEBIS motion blur) | the scene pass alone (exact while `useBlur` is false, ksCameraYebis.md) |
| `CameraForward::onResize`, `preparePostRenderTargets`, `resetHDR`, `setBloomBaseLevel`, `setBloomLevel`, `setHighPassThreshold` | 0x14021f990, 0x14021fac0, 0x140220150, 0x140220170, 0x140220190, 0x140220230 | the window's resize, PostProcessEffectsUpdater | resizing; the post-process settings | the window is not resized; the two R8G8B8A8 `postTempTargets` not made |
| `HDR::HDR`, `begin`, `reset` | 0x14022d430, 0x14022e0d0, 0x14022e160 | `CameraForward::onResize` only when `hdr` exists | — | none: `hdr` is null from CameraForward's ctor in 1.16.4 (ksCameraYebis.md), so unreachable |
| `GraphicsManager::onResize`, `setTextureRT`, `setDepthTextureRT`, `getShadowMapBias`, `RenderState` | 0x140204330, 0x140204cd0, 0x140204630, 0x140202c90, 0x140201f80 | the cameras, the window | resizing; the render-state stack | `render::` sets the targets itself |
| `GraphicsManager::beginMainRenderPass`, `endMainRenderPass` | 0x140202570, 0x140202840 | `CameraForward::render` | — | none (5-byte bodies: nothing to do in 1.16.4, not read) |
| `GPUProfiler` (ctor, `beginFrame`, `endFrame`, `triggerQuery`, `getQuery`, `hasQuery`, `fetchResults`, `getResults`, `setActive`) | 0x140227f70, 0x140228350, 0x1402283f0, 0x1402288b0, 0x140228500, 0x140228680, 0x1402284a0, 0x140228650, 0x1402288a0 | every pass (`SHADOW_MAP`, `MAIN_PASS`, `CUBEMAP`, `YEBIS`) | the profiler display | no queries |
| `SkyBox`'s cloud list (`CloudBillboard`), `SkyBox::renderClouds` | 0x14021cce0 … | `SkyBox::render` | the clouds | `--clouds` measured from the original (ours, KunosSim.md "The sky") |
| `NodeBoundingSphere` (ctor, `applyNoCull`, `render` (read)) | 0x140218a30, 0x140218b50, 0x140218b80 | the debug view | debug | none |
| `Mesh::Mesh` (read), `Renderable::Renderable` (the Mesh's) | 0x140225ab0, 0x140225cf0 | KN5IO, ShapeBuilder | — | `render::Mesh` built field by field (no ctor cited) |
| `Texture::Texture` ×4 (read), `release` | 0x1401fddc0, 0x1401fde40, 0x1401fde80, 0x1401fdec0, 0x1401fdf10 | KN5IO, the GUI | — | ours wraps `kgl::Texture` |
| `Font::cleanup`, `setColor` ×2 | 0x140200f30, 0x140201530, 0x1402015b0 | ksGUI | — | the colour passed per draw |
| `RenderWindow` (ctor (read), `onKeyDown`, `onKeyUp`, `onChar`, `onMouseWheel`, `onResize`, `onClose`, `hasFocus`, `setFocus`, `step`) | 0x1401fd640, 0x1401fda30, 0x1401fdaa0, 0x1401fd950, 0x1401fdca0, 0x1401fdd20, 0x1401fd9c0, 0x1401fd930, 0x1401fdd90, 0x1401fdda0 | the Win32 message loop | — | SDL's events in `main.cpp` (ours) |
| `Camera::Camera` (read 2026-11-26), `setClearColor` | 0x14020ea40, 0x14020fbe0 | every camera | — | the ctor's fields set for the mirror camera only (`mirror_texture_renderer.cpp`); the scene cameras use `render::Camera`'s defaults |
| `Camera::renderAxis` (read) | 0x14020f360 | `renderPass` when `axisRenderingMode` ≠ 0 | debug | skipped |
| `Curve::print` (read) | 0x140207350 | debug | — | none |
| `AnimationPlayer::isAnimatingNode` | 0x140208d00 | not read | — | — |
| `Node::renderAudio` | 0x14020e5a0 | the scene graph | FMOD (phase 6) | none |

### Not reached by a 1.16.4 desktop session (VR, triple screen, tools)

| function | address | what (from the name unless read) | waits on |
|---|---|---|---|
| `StereoCameraForwardVive` — 30 functions (`StereoCameraVive` ctor, `configureOpenVR`, `initOpenVR`, `UpdateHMDMatrixPose`, `computeEyePoses`, `computeCameraMatrix`, `viveRenderPass`, `render`, `renderNoPP`, `renderYebis`, `renderMirrorTexture`, `finishRendering`, eye distance and render multiplier) | 0x140220b80 – 0x140224620 | OpenVR | VR (phase 8, `ViveManager`) |
| `StereoCameraForward` — 15 functions (ctor, `Init`, `initOculus`, `computeEyePoses`, `computeCameraMatrix`, `oculusRenderPass`, `render` (read), `renderNoPP`, `renderYebis`, `renderMirrorTexture`, `finishRendering`) | 0x140211370 – 0x140213f40 | LibOVR | VR (`OculusManager`) |
| `CameraTripleScreen` (ctor, `TripleScreenData`, `beginVirtualScreenPass`, `renderPass`, a lambda) | 0x1402248e0, 0x140224ba0, 0x140224e30, 0x140225180, 0x140224dc0 | `video.ini` triple screen | the triple-screen mode |
| `DynamicBuffer` (ctor, `commit`, `render`; read 2026-11-26, `mirrors.c`) | 0x14021c360, 0x14021c4e0, 0x14021c540 | a dynamic vertex buffer of `MeshVertex` (0x2c) | its callers not established (not the mirrors) |
| `RenderTarget::~RenderTarget` | 0x14021c150 | not read | ours destroys both kgl targets |
| `StringBlitter3D` (ctor, `blitString` ×2, `blitStringV2`, `getStringWidth`, `initCoords`, `initTexture`, `setColor`, `setScaleConst`), `TextNode` (ctor, `render`) | 0x14020ff70 – 0x140211360, 0x14021ad10, 0x14021ae50 | 3D text | `CarLabel`, `DriverNameDisplayer` (phase 3) |
| `Camera::rotateRoll`, `renderCameraCustomPerspective`, `XMMatrixPerspectiveOffCenterRH` | 0x14020fb30, 0x14020f720, 0x14020ed30 | the free cameras, the stereo projection | `CinematicFreeCamera`, `CameraOnBoardFree` (phase 1), VR |
| `RayPicker` (ctor, `onNode`, `pick`, two lambdas), `Collisions::rayMeshIntersect` | 0x14044c3b0, 0x14044c510, 0x14044c8c0, 0x14044cdd0 | picking a node under the mouse | `DebugVisualizer`, the editor tools (phase 5) |
| `SceneGraphCloner` (ctor, `cloneGraph`, `cloneNode`, `getClonedNode`) | 0x1402179f0, 0x140217a40, 0x140217a80, 0x140217b30 | copying a node tree | its callers not established |
| `MatrixStack` (ctor, `getCurrentMatrix`, `multMatrix`, `popMatrix`, `pushAndSetMatrix`, `reset`) | 0x14044cc00 – 0x14044cd90 | not read | its callers not established |
| `ShapeRenderer::renderBox`, `GLRenderer::spline`, `vertex3fv` | 0x140219270, 0x1401ff940, 0x1401ffc00 | debug drawing | `DebugVisualizer` (phase 5) |
| `Node::printTree` | 0x14020e270 | debug | — |
| `Triangle::computeArea` | 0x14020bcb0 | not read | its callers not established |
| `SignalGenerator::ksSawToothWave`, `ksSquareWave`; `SinSignalGenerator` | 0x14022d2a0, 0x14022d2d0, 0x1402188b0 | signal shapes | their callers not established (AnimatedLights?) |
| `GameTime` ctor, `ResourceStore` ctor, `IndexBuffer` ctor, `ShaderResource` ctor, `MaterialFilter` ctor, `MaterialList` ctor, `Material`'s `MaterialResource` | 0x14044c1d0, 0x1401fff90, 0x140227750, 0x14022d320, 0x140219d30, 0x14022b5a0, 0x140209bd0 | trivial constructors | — (ours build the same fields; ctor not cited) |
| `StackWalker` (16 functions), `Win32FaultHandler`, `InstallFaultHandler`, `CrashGuard` (read), `DebugTimer`, `DebugLog`'s UTF-8 codec | 0x14022e1b0 – 0x140230250, 0x14022d190, 0x14022d180, 0x140218800, 0x1402190f0 | crash dumps and timers (Windows) | not part of the port's behaviour | none |

## The mirrors (MirrorTextureRenderer.obj, CarMirrorManager.obj, VirtualMirrorRenderer.obj)

Ported 2026-11-26 (acs.md "The mirrors"); what they meet and skip:

| function / part | address | waits on | stand-in now |
|---|---|---|---|
| `VirtualMirrorRenderer::shutdown` | 0x1401d20d0 | — (it writes Documents' gameplay.ini `[VIRTUAL_MIRROR] ACTIVE`: the bottle's Documents is the original's) | not written |
| `SystemMessage::addMessage` from `VirtualMirrorRenderer::update` (F11), `acTranslate` | 0x1401b61c0 | SystemMessage (phase 3) | a `SYSTEM MESSAGE (not ported)` line on stdout |
| `Sim::renderScene`'s `node3DGUI` switch around `MirrorTextureRenderer::render` | 0x14019e570 | the 3D GUI node | none (the node does not exist here) |
| `Sim::useMousePitstop`, `isVrConnected` in the virtual mirror | — | the server's settings, VR | false |
| `MirrorTextureRenderer::ghostCar`, `CameraMirror::tyreSmoke` | +0x48, +0x210 | who sets them is not established | null |
| the HQ path (`[MIRROR] HQ` > 0: the MS target, `kglResolveRenderTarget`, the particles through the root) | 0x140114410 | a measurement with HQ=1 | ported, not measured (the bottle runs HQ=0) |
## ksGame (src/ksgame) — the tree drives the update; the objects are proxies

`GameObject` and Game's walks are ported and tested (docs/functions/ksGame.md).
main.cpp's frame is `Game::onIdle`'s: when deltaT > 0, `Game::update`,
`render`, the GUI, `renderHUD`, the camera fade (evOnPostGui) and
`renderAudio` over the root, then the present; evOnEndFrame either way. The
Sim's ported objects sit in the tree in the original's order, with its names
(`Sim::addGameObjects`), as `GameObjectProxy` nodes (app/game_object_proxy.h)
whose update, render and renderHUD call the object's ported ones:
SIM_SCREEN's render is `Sim::renderScene`, the splash's and STARTING_LIGHTS'
renderHUD theirs.

| function / part | address | called by | waits on | stand-in now |
|---|---|---|---|---|
| the objects themselves as `GameObject` subclasses | — | — | each ported class deriving from `ksgame::GameObject` and reaching the Sim through `game` / `getGameObject<T>` | a proxy per object; the object stays a member of `Sim` |
| the other nodes' `render` / `renderHUD`: `Sim::render` (lastDT; the test mode's blur nodes and Sleep(60)), `Sim::renderHUD` (the leaderboard hidden when Tab is up) | 0x14019e4b0, 0x14019e4f0 | the walks (the Sim's node) | `lastDT`'s readers, PhysicsEngine::isTestMode, SessionLeaderboard | the Sim's node has no render / renderHUD; every node but SIM_SCREEN, the splash and STARTING_LIGHTS draws nothing |
| `renderAudio` of any node | 0x140242dc0 walks | `Game::onIdle` | TrackAudio, the GUI's and PitCrew's sounds (phase 6) | the walk reaches CarAudioFMOD's (ported) and nodes with none; `AudioEngine::update` follows it (ported) |
| `Game::isRenderingGui`'s writers | Game +0x8 | Game::Game sets true; others not searched | — | always true |
| `kglSetFontLocale` | (kgl) | `acLocaleSetLocale` for `chs` / `cht` (0x140240980) | kgl's font locale (kglCreateFont's `with locale %S`) | not called: the fonts keep the empty locale |
| `acLocaleSetLocale`'s relative paths | 0x140240980 | `initLocalization` | — (the original reads from its working directory, the install) | ours prefixes `--root`: its error line names the file with that folder in front |
| `KeyboardManager::registerEventHandlers`; WM_CHAR → `onKeyPressEvent` | 0x140243f10 | `KeyboardManager::KeyboardManager` | RenderWindow's events (row above) | main.cpp makes Game::Game's KeyboardManager and calls `onKeyDownEvent` for each SDL key-down (repeats included; the key through `virtualKeyFromScancode`, a US layout's VK codes — ours; the right Shift / Ctrl / Alt have no code there) and for each key script "down"; no WM_CHAR, so `onKeyPressEvent` is never called |
| `ksgui::GUI` as a key listener: `GUI::onKeyDown`, `GUI::onKeyChar`, the controls' key virtuals (+0x78, +0x70) | 0x140254230, 0x1402541e0 | KeyboardManager (the GUI is its first listener, `GUI::GUI` 0x140252132) | ui::Control's keyboard (TextInput, Console…) | not a listener: the Sim is the only one |
| `Sim::onKeyDown` beyond F6, F1 and F7: the tests before the switch (Tab, Ctrl+Shift, the controls.ini keys) and the other cases (ESC, F2–F5, F8, F12, PgUp/PgDn, arrows, +/−, default) | 0x14019a940 | KeyboardManager | the systems each key drives | F6, F1 and F7 only; any other key does nothing |
| Game::Game's JoypadManager; XInputGetState / XInputSetState | 0x140243fa0; xinput imports | Game::Game; `X360Joypad::acquire` / `setVibrations` | the controls (the joypad input provider) | the classes are ported and tested; the app makes none; on macOS the XInput seam is null (no pad) |
| `Camera::getFinalWorldMatrix` (camera vtable +0x20) | 0x14020eed0 | `CameraMouseControl::update` (the listener's matrix) | — (not read) | the camera's `matrix` (the scene camera has no parent) |
| `CinematicFreeCamera` | ctor (0x130 bytes; called from 0x140031270) | `ACCameraManager::ACCameraManager` when Documents' `cfg/video_editing.ini` `[CINEMATIC_CAMERAS] ACTIVE` ≠ 0 | the cinematic camera | no eFree object at all then (`cinematicCameras`): F7 leaves the camera where it is |
| `ACCameraManager::setMode(eFree)`'s tail: `setAudioDistanceScale`, `evOnCameraSelectedIndex`, the `randomMode` reset; `isKeyboardCameraControlEnabled`'s writers | 0x1400340d0 | `Sim::onKeyDown` F7 | setMode's tail not read in order; the camera apps | F7 sets the mode and the near plane only (`CameraMouseControl::setAudioDistanceScale` is ported, not called); keyboard control always enabled |
| `RenderWindow::hasFocus`, GetCursorPos (screen pixels) | — | `ACCameraManager::update`, `CameraMouseControlBase::mouseLook` | — | SDL's window input focus; SDL's global mouse position (points on macOS, not pixels: the look turns per point) |
| `evOnBeginFrame`, `evOnPostUpdate`, `evOnRenderFinished` | Game +0x228, +0x210, — | `Game::onIdle` | their handlers (not read) | not triggered (`isSwappingBuffer` is true: the present) |
| the objects' `shutdown` and deletion through the tree | 0x140242fc0, 0x1402426b0 | `Game::run`'s tail, `Game::~Game` (both run: main.cpp, ksgame::Game) | the objects as GameObjects | the walks reach proxies: ACS_SIM's and RACE_MANAGER's run Sim::shutdown and RaceManager::shutdown (`onShutdown`), the others have none; the objects are destroyed by Sim's member order |
| `Game::run`'s `evOnShutdownRequested`; Game::Game's resize lambda `c037992b` → `GraphicsManager::onResize` | 0x140242eb0; 0x1402420f0 | Game::run; RenderWindow's evOnResize | their handlers; GraphicsManager::onResize (row above) | not triggered; no resize handling. The close lambda `0af82e1d` (0x1402420e0: isClosing = true) is ported: SDL's quit sets `Game::isClosing` |
| `GameObject::getGameObject<T>` lookups | e.g. 0x14006bfb0 | the objects that find the Sim, the CarAvatar, the PhysicsAvatar … by type (one instantiation per type; callers not counted) | the same | members of `Sim` reached directly |
| the TrackObjects (ROOT's children before the Sim), the Sim's unported children, the cameras as ACCameraManager's children, the DriverModels as nodes | — | — | their ports | not in the tree; ACCameraManager's mode switch is one proxy (`CAMERA_MANAGER`); the DriverModels update at the end of CarAvatar::update (car_avatar.cpp), which is their place as its first children |
| `ACCameraManager::setMode`'s `currentGlobalCameraIndex` for eTrack (`cameraTrack->currentSet + 6`) and eOnBoardFree (`CameraTrack::getCameraTrackCount + 6`) | 0x1400340d0 | the mode switch; read by `CarNodeSorter::sort` | CameraTrack | those modes are not ported: the index keeps the last ported mode's (eCockpit 0, eDrivable currentMode + 1) |
| `std::_Sort<Node**, CarNodeSorter::sort's lambda>`'s introsort past 32 children (`_Unguarded_partition` 0x14006b970, `_Median` 0x14006b4e0) | 0x14006b7a0 | `CarNodeSorter::sort` | more than 32 cars | `std::stable_sort`: equal to `_Insertion_sort1` (0x14006b2e0) up to 32 |
| `Sim::update`'s console branch (+0x228 visible: keyboard off, camera manager inactive) | 0x14019f0cd | `Sim::update` | Console | the hidden branch always |
| `ReplayManager::updatePlayState` | 0x14015b9a0 | `Sim::update` | ReplayManager | skipped |

## ksAudioFMOD (src/audio) — Kunos's layer ported, FMOD the user's

AudioEngine, AudioEvent, AudioReverb, AudioOccluder and AudioBankRef are
ported whole (docs/functions/ksAudioFMOD.md). FMOD Studio 1.08.12 itself is
library code (rule 15), not shipped: `--fmod <dir>` names the user's
libraries; without them every call does nothing.

| function / part | address | called by | waits on | stand-in now |
|---|---|---|---|---|
| `FMOD_ErrorString` (fmod_errors.h, inlined) | — | `audioFmodCallError` | FMOD's SDK header | the line prints `FMOD_RESULT <n>` in place of the text |
| `AudioEngine::getPerformanceStats` | 0x1401f98f0 | the performance app | FMOD's `getCPUUsage`, `getBufferUsage`, `getChannelsPlaying` bound | zeros |
| `fmodCallback`'s `ksGenerateCrash` after "Audio device lost" | 0x1401f9580 | FMOD (DEVICELOST) | the crash reporter | the line is printed, the game goes on |
| `AudioEvent::set3DAttributes`' `%S` arguments (the matrix and velocity printed by ksToString) | 0x1401fb370 | — | — | `(non-finite)` |
| `ksgui::GUI::setAudioEngine` and the GUI's sounds | — | `Game::Game` | ksGUI's audio | not called |
| the unported cameras' `AudioEngine::setListener`: `CameraTrack::update`, `CameraHelicopter::update`, `CinematicFreeCamera::update`, `CameraOnBoardFree::update` (two calls) | 0x1400cc71a, 0x1400c8202, 0x14006dbcd, 0x140116188 / 0x1401162e7 | those cameras' updates | the cameras themselves | in those modes the listener stays where the last ported camera left it |
| TrackAudio, PitCrew's, ReplayManager's, PauseMenu's, FormVolumes' audio; `onReplayModeChanged`'s | 0x1401c24c0 … | the Sim | their ports (phase 6) | no event is made by them; only car 0's CarAudioFMOD sounds |

### CarAudioFMOD (src/app/car_audio_fmod) — ported; what it waits on

The object is ported whole (docs/functions/ksAudioFMOD.md, "CarAudioFMOD").
What feeds it is not, yet:

| function / part | address | called by | waits on | stand-in now |
|---|---|---|---|---|
| `ksgui::FormRenderStats` (the form that shows `Sim::update`'s figures) | — | `Sim::Sim` | ksGUI's forms | the figures kept in `Sim::RenderStats`, shown by nobody |
| who sets `Sim::audioPerformanceSpew` (+0x202); its `OutputDebugStringW` line | 0x14019f79d | `Sim::update` | not read; a debugger's output | false; the printf line is ported |
| `std::_Sort<Sim::CarItemCmp>`'s introsort past 32 cars (`_Unguarded_partition` 0x14032b470, `_Median` 0x140191630, the heap fallback) | 0x1401918e0 | `Sim::update` (0x14019f5c8) | opponents (more than one car) | `std::stable_sort`: equal to `_Insertion_sort` (0x14032b240) up to 32 cars |
| who writes `AudioEngine::reverbValue` (+0x70) | not read | — | TrackAudio (likely; not read) | 0: engine_ext at its plain volume and played only on external sounds |
| `evOnDownshiftProtection`'s trigger | not read | Car (the drivetrain's protection) | that event's port | `onDownshiftProtection` is never called |
| `evOnBackfireTriggered`'s trigger: `BackfireParams::checkBackfire` | 0x1400d26b0 | CarAvatar's update | Flames, BackfireParams (phase 2) | `onBackfireTriggered` is never called |
| `DebugTimer` "AUDIO LOAD" around the creation | in `CarAvatar::initCommonPostPhysics` (0x1400d6190) | — | DebugTimer (its line `DEBUG TIMER: AUDIO LOAD:%f` is in the original's log.txt) | not printed |
| `Sim::getFocusedCarIndex`, `carNode->isActive` (CarAvatar::isConnected), `getGameObject<ACCameraManager>` | 0x140199330, Node +0xd8, 0x140062740 | every CarAudioFMOD method | the focus change, network cars, ACCameraManager as one object | car 0 focused, always connected, the Sim's camera fields through `CarAudioHost` |
| the creation's place: inside CarAvatar's initCommonPostPhysics, before CarAnimations | 0x1400d6190 | CarAvatar | CarAvatar as one game object | made in `Sim::addGameObjects` after MIRROR_MANAGER, after the session has loaded |

## ksCommon (src/kscommon) — where the platform stands in, and callers not ported

ksCommon is ported whole (docs/functions/ksCommon.md) and the engine uses
it: every ini goes through `ks::INIReader` (its cache included — cleared
where Sim::Sim clears it), the clock is `ksGetTime` since `ksInitTimer`
(Game::Game's place in main.cpp), the paths are `ks::Path`. What remains:

| function | address | called by | waits on | stand-in now | notes |
|---|---|---|---|---|---|
| `ksTimeSyncAndCheck`, `ksTimerForceTGT` | 0x140238b30, 0x140238bc0 | GameTime::update, wWinMain ([TIMER] FORCE_TGT) | how wWinMain passes FORCE_TGT, GameTime::update's call (not read) | not called: `isUsingQPT` stays 1, the counter's clock | ksCommon.md "Time" |
| `ksSetCurrentThreadAffinityMask` | 0x140239bc0 | PhysicsDriveThread | — | ported (macOS has no affinity mask: the failure line); not called | — |
| `ksGetOSVersionString` | 0x140239a60 | BenchmarkMode::generateResultString | phase 3's benchmark result | `""` (GetVersionExA's failure branch) | — |
| `Path::getFiles` / `getFolders`' order | 0x140230b00, 0x140231260 | md5Folder, RaceManager::getModelSkins, the clouds … | a measurement of Wine's `_wfindfirst` order | sorted by name | acs.md "getModelSkins" |
| `FileChangeObserver` users | — | CarBrakeLights, CarColliderManager, DigitalInstruments, DigitalPanels, Flames, ConsoleRefreshInstruments | those objects (phase 2) | — | every 2 s they clear the INIReader cache and re-read |
| `jsonwriter`'s users, `TagDocumentReader`'s, `md5`'s, `SimpleFileEncrypter`'s | — | JsonOutputFile, WarningReporter; ACHelp, the tutorial; ACClient; RaceManager::initOffline | phases 3, 5, 8 | — | the classes are ported and measured |

## Readers met with a part not read

| function | address | the part | stand-in |
|---|---|---|---|
| `Tyre::initCompounds` | 0x140280800 | its `TEST MAX, LOAD:…` and `cback:` lines (the compound, MAX WEAR AT, SOFTNESS INDEX and COOL FACTOR FINAL lines are printed) | not printed |
