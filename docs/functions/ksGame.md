# ksGame — the game shell (`ksGame.lib`: Game.obj, GameObject.obj, …)

`Game::Game`, `Game::run` and `Game::onIdle` are in acs.md ("The session's
entry", "Game::Game"). This file holds the object tree: `GameObject`,
Game's walks over it, and what the 1.16.4 build puts in it.

Files: `ghidra_projects/decomp/gameobject_tree.c` / `.asm`, `tree_adders.c`,
`tree_adds_only.txt` (`tools/tree_adds.py`), `addgameobject_refs.txt` (not in
git). Ported: `src/ksgame` (`ksgame/game_object.h`, `ksgame/game.h`),
`tests/test_ksgame.cpp`.

## `GameObject` — read 2026-12-01

**Layout** (acs.pdb, 0x58 bytes):

| offset | size | type | field | ctor (0x14023fc30) |
|---|---|---|---|---|
| 0x0 | 8 | vtable | | `GameObject::vftable` |
| 0x8 | 8 | `Game*` | `game` | the argument |
| 0x10 | 0x20 | `wstring` | `name` | the argument (assigned, the argument string then emptied: it is taken by value) |
| 0x30 | 1 | `bool` | `isActive` | true |
| 0x38 | 8 | `GameObject*` | `parent` | null |
| 0x40 | 0x18 | `vector<GameObject*>` | `gameObjects` | empty |

**Virtuals** (acs.pdb): +0x0 the destructor, +0x8 `update(float)`, +0x10
`render(float)`, +0x18 `renderHUD(float)`, +0x20 `renderAudio(float)`, +0x28
`shutdown()`. GameObject's own five are one empty body, **0x140017870** (the
binary folds every empty `void f(float)` / `void f()` into it).

**`~GameObject`** (0x14023fce0): from `gameObjects`' end back to its begin,
each non-null child through its virtual deleting destructor (`vtable[0](child,
1)`); then the vector and the name freed.

**`addGameObject<T>(child)`**: one folded body, **0x140191cf0**, serves 115
instantiations; **0x140191c30** is the same for `ACOperatingSystem`, whose
GameObject base is not at offset 0 (the child pointer adjusted, null kept
null). The child pushed onto `gameObjects` (a `push_back` that copes with an
element of its own vector), then **`child->parent = this`**; returns the
child. Nothing else: no name check, no game pointer set (the child's ctor
took the game).

**`getGameObject<T>()`** (one instantiation per T, e.g. `<Sim>` 0x14006bfb0,
`<CarAvatar>` 0x1400bf640, `<PhysicsAvatar>` 0x140038ca0): the **direct**
children in order, the first that `__RTDynamicCast`s to T; null when none.
**`getGameObjects<T>()`** (`<CarAvatar>` 0x1401887a0): every direct child
that casts, in order. **`getGameObject(wstring name)`** (0x14011f770, the
name by value): the first direct child whose name compares equal
(`wstring::compare`), else null. **`getParent`** (0x14023fd90): `parent`.

`removeGameObject(GameObject*)` and the static `findGameObject(wstring&,
GameObject*)` are declared in acs.pdb but have no public symbol in acs.exe
(never emitted).

## Game's tree — read 2026-12-01

`Game +0x178 root`: **`Game::Game`** (0x140241880) makes it, `new
GameObject(L"ROOT", this)` (0x58 bytes), and sets `isClosing = false`.

**`Game::update(o, dt)`** (0x140243010), **`render`** (0x140242d50),
**`renderHUD`** (0x140242e30), **`renderAudio`** (0x140242dc0) — one shape:
when `o->isActive` is false, nothing (the whole subtree skipped); else
`o`'s own virtual (+0x8 / +0x10 / +0x18 / +0x20) with `dt`, then each child
in order, recursively. The loop compares its pointer against `gameObjects`'
end on every pass, so a child appended during the walk is visited in the
same walk (a reallocation during it would leave the original's iterator
dangling; nothing measured does that).

**`Game::shutdownObject(o)`** (0x140242fc0): the children first, in order,
recursively, then `o->shutdown()` (+0x28, a tail jump). `isActive` is not
looked at.

**`Game::deleteGameObjectRec(o)`** (0x1402426b0): the children from the
last to the first, recursively; then `gameObjects` emptied (end = begin, so
`~GameObject` finds nothing to delete) and `o` deleted through its virtual
destructor. **`Game::~Game`** (0x140241eb0) starts with
`deleteGameObjectRec(root)`, then the GUI, the AudioEngine, the
GraphicsManager, `ksShutdownTimer`, the events, the joypad, the keyboard
manager, the window, GameTime.

**`Game::renderHUDOnDemand(dt)`** (0x140242ea0): `renderHUD(root, dt)`.
**`Game::shutdown`** (0x140242fb0, virtual +0x8): `isClosing = true`.
`isGameClosing` / `overrideGameClosing` have no code of their own (inlined).

## What the tree holds (1.16.4, an offline session)

Every `addGameObject` call site (124: `RefsTo.java` on both bodies), the
child's class from the constructor that made it (`tools/tree_adds.py`, each
line then read), the order of the decompiled source; a call's nesting from
its statement's indentation (a call wrapped onto a second line counted at
its statement's). "if …" is the branch
around the call; **"(cond.)"** marks a call inside a branch whose condition
was not read.

**ROOT's children**, in the order they are added:

1. `SplashScreen` — `wWinMain` (0x1400c29c0), before `Game::run`.
2. the track's `TrackObject`s — `TrackAvatar::TrackAvatar` (0x1401c5250)
   adds each one to **`game->root`**, not to the TrackAvatar; this runs
   inside `Sim::Sim`, so before the Sim itself.
3. `Sim` — `SplashScreen::postRender` (0x1401a0e50) after `new Sim(game)`
   returns; then the Sim's `isActive = true`.

**The Sim's children** (`Sim::Sim` 0x140192070 unless named):

| # | object | where / condition |
|---|---|---|
| — | `OculusManager`, `ViveManager` | `Sim::createCamera` (called at 0x14019261c): the OCULUS / VIVE modes |
| — | `PostProcessEffectsUpdater` | `createCamera`: the YEBIS camera only (`loadDefaultConfiguration` first) |
| 1 | `Console` | |
| 2 | `SharedFileOut` | |
| 3 | `PhysicsAvatar` | |
| 4 | `SharedMemoryWriter` | |
| 5 | `WarningReporter` | |
| 6 | `ScreenCapturer` | |
| 7 | `SystemMessage` | |
| 8 | `SystemNotification` | |
| 9 | `WeatherManager` | |
| 10 | `MicroSectors` | |
| 11 | `RaceManager` | then `RaceManager::loadSessions` (below) |
| | ↳ `initOffline` (0x14013a6c0): `initLighting` → **`SunAnimator`** (to `this->sim`); `Sim::loadTrack` → **`TrackAvatar`**; per car `Sim::addCar` → **`CarAvatar`**; `initGhostcar` (the ghost's objects go to the CarAvatar); `RaceTimingServices` → the **RaceManager's** child | |
| | ↳ `initReplay` (0x14013e820): `initLighting` (0x14013e857) → `SunAnimator`, then **`ReplayManager`** (to `this->sim`) | the benchmark |
| | ↳ `initOnline` (0x14013d160): **`ACClient`** (to `this->sim`; its own: `ACClientVotingManager`, `QOSOverlay`); `Sim::addNetCar`: `NetCarStateProvider` (cond.), `CarAvatar` | |
| 12 | `PushToPassManager` | |
| 13 | `ReplayManager` | if the Sim has none yet |
| 14 | `TimeLimitedTest` | |
| 15 | `PythonInterface` | (cond.); its `PyPlugin`s are its own children |
| 16 | `ComparativeTelemetryRecorder` | (cond.) |
| — | `QuickMenuPitstop` | `ESCMenu::ESCMenu` → `SetupScreen::SetupScreen` (0x14017c010), to the Sim, if Sim +0x1e4 is 0 |
| 17–21 | `RaceEvent`, `HotlapMode`, `TimeAttack`, `DriftMode`, `DragMode` | (cond.): the session's game mode |
| — | (`TrackAvatar::initPitCrew` at 0x140194453: `LollipopCrew` to the TrackAvatar) | (cond.) |
| 22 | `PluginManager` | |
| 23 | `SimScreen` | name `SIM_SCREEN` (ctor 0x140188540, which also shows the GUI's control at game +0x180 → +0x98); no update; **its `render` (0x140188610) is `Sim::renderScene(dt)`** — the 3D scene is drawn by the render walk at this node |
| 24 | `RemoteTelemetryUDP` | |
| 25 | `MouseHider` | |
| 26 | `WrongWayIndicator` | if the session is not Drift |
| 27 | `ACOperatingSystem` | (0x140191c30) |
| 28 | `ACCameraManager` | |
| 29 | `StartingLights` | |
| 30 | `StartingTrackSemaphore` | |
| 31 | `UDPCommandListener` | |
| 32 | `JsonOutputFile` | |
| 33 | `LapInvalidatorAvatar` | |
| 34 | `DriveThroughPenaltyAvatar` | |
| 35 | `LockControlsTimeAvatar` | |
| 36 | `ProximityIndicator` | if not `isVrConnected` |
| 37 | `PitStop` | its `PitCrew` is its own child |
| 38 | `DriverNameDisplayer` | |
| 39 | `DamageDisplayer` | |
| 40 | `FanatecUpdater` | (cond.) |
| 41 | `DebugVisualizer` | |
| 42 | `DrivingAssistManager` | |
| 43 | `EndSessionDisplayer` | |
| 44 | `OverlayLeaderboard` | if more than one car and the session is not Drag |
| 45 | `SteamInterface` | |
| 46 | `SessionLeaderboard` | if more than one car or online |
| 47 | `VirtualMirrorRenderer` | if the Sim has a MirrorTextureRenderer |
| 48 | `FlagManager` | |
| 49 | `FuelLight` | |
| 50 | `BenchmarkMode` | if `benchmarkMode` |

**The TrackAvatar's children** (`TrackAvatar::TrackAvatar`):
`DynamicTrackManager` (its ctor inside a branch; the add after it is not
— what it adds when the branch is not taken is not read), `TrackAudio`,
`CameraFacing`; later `LollipopCrew` (`initPitCrew`, from `Sim::Sim`).

**A CarAvatar's children**, in the order `CarAvatar::CarAvatar` reaches
them (acs.md: `initCommon`, `init3D`, …, `initCommonPostPhysics`):

1. `initCommon` (0x1400d56e0): `BrakeBiasNotifier`,
   `TractionControlNotifier`, `AbsNotifier`, `TurboBoostNotifier`,
   `EngineBrakeNotifier`, `MGUKDeliveryNotifier`, `MGUKRecoveryNotifier`,
   `MGUHModeNotifier` — each (cond.).
2. `init3D` (0x1400d3b90): `initDriver` → `DriverModel` HR, `DriverModel` LR
   (when `data/driver3d.ini` exists); `SuspensionAvatar` ("USING PHYSICS
   DRIVEN SUSPENSIONS") **or** `SuspensionAnimator` ("USING ANIMATED
   SUSPENSIONS"); `CarLodManager`; `ConstrainedObjectsManager`;
   `initMirrorMaterials` → `CarMirrorManager` (cond.); `VisualDamageManager`;
   `RotatingObjects`.
3. `initCommonPostPhysics` (0x1400d6190): `TyreSmoke` (cond.), `EngineSmoke`,
   `CarAudioFMOD` (cond.), `CarAnimations`, `GearShiftShake`,
   `AnalogInstruments`, `CarBrakeLights`, `AnimatedLights`,
   `ReplayRecorder`, `CarColliderRenderer`;
   `SuspensionGraphicsGenerator::generateConnections` (0x1400d6c4c) →
   `SuspensionGraphics` per connection (to `this->car`, cond.); `TyreBlur`,
   `BlurredObjects`, `DigitalInstruments`, `DigitalPanels`, `Flames`,
   `BrakeDiscGraphics`, `DynamicCarEffects`.
4. Later: `RaceManager::initGhostcar` → `CarAvatar::initGhostCar`
   (0x1400d7510): `GhostCarRecorder` (cond.), `GhostCar`;
   `Sim::onPostLoad` → `CarAvatar::onPostLoad` (0x1400d92b0):
   `CarFakeShadow`.

**The ACCameraManager's children** (`ACCameraManager::ACCameraManager`
0x140031270): `CinematicFreeCamera` (cond.), `CameraMouseControl` (cond.),
then unconditionally `CameraOnBoardFree`, `CameraOnBoard`, `CameraTrack`,
`CameraHelicopter`, `CameraCarManager`, `CameraModeStart`,
`CameraDrivableManager` (acs.md "ACCameraManager": the manager keeps only
the current mode's object active).

**`CarAvatar::update`** (0x1400db830), its call order: `updateInPitlaneState`,
the backfire (`checkBackfire`, `evOnBackfireTriggered`), `updateFromChannels`
(only without a `nonReplayPhysicsStateProvider`), `makeBodyMatrix`, the event
triggers, the steering wheel and drivers (`isCameraOnBoard`), car 0's door
(`CarAnimations::setDoorOpen`), `getAIState`, `updateERSCharge` (car 0),
`updateSkidMarks`. **`Game::onIdle`**: `Game::update(root)` and the render
part run only when `gameTime.deltaT > 0`; `evOnPostUpdate` right after the
update walk.

**The app on the tree (2026-12-01)**: main.cpp handles the window's input
(the key script, GetAsyncKeyState's keys, Sim::onKeyDown's F6 / F1, the
mouse into the GUI) before GameTime::update, as RenderWindow::step does
before onIdle; then `Game::update(root, dt)` when dt > 0. ROOT holds the
splash's node and the Sim's (`ACS_SIM`, its update the drain of the
main-thread functions); `Sim::addGameObjects` adds PHYSICS_AVATAR,
WEATHER_MANAGER, RACE_MANAGER, SUN_ANIMATOR, the track's name (TrackAvatar),
CAR_AVATAR (with SUSPENSION_AVATAR, MIRROR_MANAGER, CAR_ANIMATIONS,
CAR_BRAKE_LIGHTS, CAR_FAKE_SHADOW), SIM_SCREEN, CAMERA_MANAGER, STARTING_LIGHTS,
PIT_STOP, DrivingAIDSManager, VIRTUAL_MIRROR_RENDERER — the names read
from each ctor's `GameObject::GameObject` argument (`TrackAvatar` passes
the track's name). Each is a proxy over the ported object (not-ported.md,
"ksGame").

Measured against the build before (b47b503), the same race.ini with a fixed
skin, `--camera captures/camshot7/camera.txt --shot-at-step 3401`: the
benchmark frame pixel-identical; the start frame differs from the old
build's by 0.55–1.56 % of pixels (two runs of the old build differ by
1.33 %); against the original's shot mean |d| 29.78–29.85 (the old build
29.79). The shot now lands on step 3403 where the old build's landed on
3401: PhysicsAvatar::update (which moves `stateStepCounter`) runs only in
frames with deltaT > 0, as Game::onIdle's gate has it, so the counter
moves in larger jumps.

**The render part (2026-12-04)**, `Game::onIdle` read whole
(0x140242730): everything from `Game::update` to `ksSleep` is inside
`deltaT > 0` — `update(root)`, `evOnPostUpdate`,
`GraphicsManager::beginScene`, `render(root)`, `setScreenSpaceMode`,
`evOnPreGUI`, then **only when `isRenderingGui`** (Game +0x8; Game::Game
sets it true) `GUI::render` and `renderHUD(root)`, `evOnPostGui`,
`renderAudio(root)`, `AudioEngine::update`, `endScene` when
`isSwappingBuffer` (else `evOnRenderFinished`), `ksSleep(sleepTime)`
unless −1. `evOnBeginFrame` (after `GameTime::update`) and `evOnEndFrame`
run every pass. A pass with deltaT = 0 draws and presents nothing.

Who draws what: `Sim::render` (0x14019e4b0) only stores `lastDT` (and in
`PhysicsEngine::isTestMode` hides the blurred / unblurred nodes and
sleeps 60 ms); the scene is `SimScreen::render` → `Sim::renderScene`
(0x14019e570, its only caller, `RefsTo`). `Sim::renderHUD` (0x14019e4f0)
hides the SessionLeaderboard when Tab (`GetAsyncKeyState(9)`) is up, the
ESC menu or the end-session displayer is shown. The splash's
`renderHUD` (0x1401a0f90) is reached by the walk (ROOT's first child) and,
alone, by `setCurrentMessage` during the load; `StartingLights::renderHUD`
(0x1401a2e80) by the walk.

The app follows it: main.cpp's pass is GameTime, then (deltaT > 0) the
walks, the GUI between `render` and `renderHUD`, the camera fade as
evOnPostGui, the present and the sleep; `endFrame` (evOnEndFrame: the
splash's postRender) every pass. The splash node's `isActive` is the
SplashScreen's own.

So one frame's `update` runs, for an offline session: the splash, the track
objects, then the Sim's own update and its children in the order above —
RaceManager (and its RaceTimingServices) before the SunAnimator, the
TrackAvatar and the cars; each CarAvatar before its own children; the
camera manager after the cars; the pit stop, the assists and the virtual
mirror after the cameras. `render`, `renderHUD`, `renderAudio` walk the
same order.

## `LocalizationManager` — read 2026-12-04

LocalizationManager.obj: free functions over five globals —
`currentLocale` (0x14151d190, wstring), `strings` (0x14155a638,
map<wstring, wstring>: the setup screen's texts), `translatedText` (the
in-game texts, acTranslate's map), `setupHelp` (0x14155a618) and
`tutorial` (0x14155a628), both `TagDocumentReader`. Ported whole:
`src/ksgame/localization_manager.h` (test `test_localization`).

| function | address | what |
|---|---|---|
| `acLocaleGetCurrentLocale` | 0x1402403d0 | currentLocale. Caller: `ACHelp::ACHelp` |
| `acLocaleGetSetupHelpText(name)` | 0x140240410 | `setupHelp.getText(name).text`. Callers: `SetupElectronics::setSpinner`, `SetupGearManager::addSetupItem`, `SetupTab::addItem` |
| `acLocaleGetString(key)` | 0x1402404a0 | `strings[key]` — `operator[]`, a missing key is inserted empty. Callers: `SetupScreen::loadINI` (4), `SetupTab::SetupTab` |
| `acLocaleSaveDefault(file)` | 0x1402404f0 | `wofstream(file, ios::out (2), prot 0x40)`: `"[STRINGS]"` endl, then each `strings` entry in map order `key "=" value` endl |
| `acLocaleSaveTemplate(file)` | 0x140240740 | the same, `key "="` endl |
| `acLocaleSetLocale(locale)` | 0x140240980 | below |
| `addStr(key, value)` | 0x140240e40 | `strings[key] = value`. Caller: `loadSetupINI` |
| `loadMainINI(ini)` | 0x140240ee0 | not `ready` → `ERROR: CANNOT OPEN LOCALIZATION FILE: %S` (the ini's file name), false. Else for each key of `[STRINGS]` (`getKeyes`): value = `getString("STRINGS", key)`; `"\\n"` → `"\n"` in the key, then in the value (find from 0, replace, continue after the replacement); `translatedText[key] = value`; true |
| `loadSetupINI(ini)` | 0x1402414e0 | not `ready` → false (no message). Else every section (`getSections`), every key: `addStr(key, getString(section, key))`; true |
| `acTranslate(key)` | 0x140240cf0 | translatedText's value, or the key |

**`acLocaleSetLocale(locale)`**: `locale == "chs"` → `kglSetFontLocale(L"zh-CN")`,
`"cht"` → `L"zh-HK"`; `currentLocale = locale`; `CURRENT LOCALE %S`;
INIReaders on `system/locales/<locale>.ini` and
`system/locales/setup/<locale>.ini`; `INIReader::crashAtError` saved and set
false; `loadMainINI(main) && loadSetupINI(setup)` → `setupHelp.load(
system/locales/setup/<locale>.tag)`, `tutorial.load(
system/locales/tutorial/<locale>.tag)`, crashAtError back, true; else
crashAtError back, `WARNING: Set locale failed`, false. Nothing is cleared
first: a second locale adds to the maps.

**`initLocalization`** (acs, 0x1400c15c0): `Path::createFolder(
getDocumentPath() + "/Assetto Corsa/dblocales/")` and `…/templates`;
`acLocaleSaveTemplate(…/templates/template.ini)`, `acLocaleSaveDefault(
…/en.ini)`; `INIReaderDocuments(L"cfg/launcher.ini", false)`: not ready →
`acLocaleSetLocale(L"en")`, else `acLocaleSetLocale([WINDOW] LANGUAGE)`.
`strings` is empty that early, so both files are `[STRINGS]\r\n`.

**Measured** (2026-12-04): the bottle's `dblocales/en.ini` and
`templates/template.ini` (written by the original) are the 11 bytes
`[STRINGS]\r\n`; ours writes the same bytes (sha1 0be6301a…). The user's
launcher.ini has no `LANGUAGE`, so the original runs with locale `""`:
its log.txt prints `CURRENT LOCALE `, `ERROR: CANNOT OPEN LOCALIZATION
FILE: system/locales/.ini`, `WARNING: Set locale failed` — ours prints the
same three lines (the file name with the install's folder in front: ours
reads from `--root`, the original from its working directory). So in the
measured setup no text is translated.

## `KeyboardManager` — read 2026-12-04

`KeyboardManager` (0x30): `renderWindow` (0x8), `listeners` (0x10, vector
of `IKeyEventListener*`), `focusListener` (0x28). `IKeyEventListener`:
`onKeyDown(const OnKeyEvent&)` +0x0, `onKeyChar(unsigned)` +0x8;
`OnKeyEvent` / `OnKeyCharEvent` one `unsigned int` each.

* ctor (0x140243200): empty, then `registerEventHandlers` (0x140243f10):
  two lambdas (`5aa559ce…`, `77005e3f…`) added to the RenderWindow's
  `evOnKeyDown` / `evOnKeyChar`, each calling the matching method.
* `onKeyDownEvent` (0x140243b20): the focus listener's `onKeyDown`, then
  each listener's in order — the count taken before the loop.
  `onKeyPressEvent` (0x140243ba0): the same with `onKeyChar(e.key)`.
* `addGodListener` (0x140243960) push_back; `getFocus` (0x1402cedb0) sets
  the focus; `releaseFocus` (0x140243f90) clears it only for the focus.
  `removeListener`, `clearListeners`: declared, no code in the build.

Ported: `src/ksgame/keyboard_manager.h` (test `test_ksgame_input`).

**Where the events come from** (read 2026-12-04): `WndProc` (0x140030940)
passes every WM_KEYDOWN (0x100) to `kglOnKeyDown(wParam)` — lParam's
repeat bit is not looked at, so a held key's auto-repeats arrive too;
WM_KEYUP (0x101) to `kglOnKeyUp`, WM_CHAR (0x102) to `kglOnChar`;
WM_SYSKEYDOWN is not routed (DefWindowProc). RenderWindow's ctor sets
those to the free `onKeyDown` (0x1401fda30) / `onKeyUp` (0x1401fdaa0),
which trigger `rw->evOnKeyDown` / `evOnKeyUp` with `{wParam}`. The
listeners: `ksgui::GUI` (added in `GUI::GUI`, 0x140252132, during
Game::Game — the first) and the Sim (`Sim::Sim`, 0x1401944df);
`Console::show` and `Console::operator<<` take and release the focus.

**The app (2026-12-04)**: main.cpp holds Game::Game's KeyboardManager; each
SDL key-down (auto-repeats included) or key script "down" becomes
`onKeyDownEvent({VK})` before Game::onIdle; the Sim is its listener
(`Sim::onKeyDown`: F6, F1). Checked with `--key-script` (F6 at 5 s, shot at
9 s): F6 gives car 0's car camera, F1 the cockpit, none the start camera.

## `JoypadManager`, `X360Joypad` — read 2026-12-04

`JoypadManager` (0x8): `unique_ptr<Joypad>`; its ctor (0x140243fa0) makes
an `X360Joypad`. `Joypad` is an interface (acquire, getLeftStick,
getRightStick, getLeftTrigger, getRightTrigger, getButtonMask,
setVibrations; no virtual destructor). `X360Joypad` (0x18): `state`
(`_XINPUT_STATE`, 0x8).

* `acquire` (0x140243ff0): the state zeroed, `XInputGetState(0, &state)`.
* sticks (0x140244050, 0x1402440b0): MOVSX, CVTDQ2PS, MULSS by
  3.05185095e-05f (0x38000100 at 0x1404a6860); triggers (0x140244090,
  0x1402440f0): MOVZX, CVTDQ2PS, MULSS by 0.00392156886f (0x3b808081 at
  0x1404abae4).
* `getButtonMask` (0x140244010): over `buttonMappings` (0x14151d1b0,
  .data, 14 `{XInput bit, JoypadButton}` pairs: RB, LB, A, B, X, Y, left,
  right, up, down, LThumb, RThumb, Start, Back), `1 << (button & 31)` per
  set bit.
* `setVibrations(l, r)` (0x140244110): each × 65535.0f (0x477fff00 at
  0x1404f1198), CVTTSS2SI to 64 bits, the low 16 bits; `XInputSetState(0)`.

Ported: `src/ksgame/joypad.h`; XInput is a seam (`xinputGetState`,
`xinputSetState`), null on macOS.

## `CameraMouseControl` — read 2026-12-04, ported 2026-12-04

`CameraMouseControl` (0xb0, a GameObject): `base` (CameraMouseControlBase,
KunosSim, 0x58), `initialized` (0x98), `prevPosition` (0x9c),
`distanceScale` (0xa8). Ctor (0x14023fda0): `base.moveSpeed = 25`;
`system/cfg/camera_track.ini` `[CAMERA_SETTINGS] DISTANCE_SCALE` →
`distanceScale = 1 / value` when the file is read. `update` (0x140240040):
`base.update(dt)`; the camera's position; the velocity `(pos − prev) ·
(1 / dt)` (zero on the first call); `AudioEngine::setListener(camera
matrix (vtable +0x20), velocity)`; prev = pos. `setAudioDistanceScale`
(0x140240020): `AudioEngine::setDistanceScale(distanceScale)`. A child of
ACCameraManager (cond.). The update's arithmetic, from the instructions:
`k = 1.0f (0x1414196f0) / dt` (DIVSS), then `k · (pos − prev)` per
component; the zero velocity is stored as two zero writes before
`setListener`. `distanceScale` is not written when camera_track.ini is
not read (the install's has `DISTANCE_SCALE=7`).

**Who makes it, and when it runs** (`ACCameraManager::ACCameraManager`
0x140031270): Documents' `cfg/video_editing.ini` (INIReaderDocuments)
ready, with a `[CINEMATIC_CAMERAS]` section and `ACTIVE` ≠ 0 → a
`CinematicFreeCamera` (0x130) named `MOUSE`, kept in
`cinematicMouseControl`; otherwise a `CameraMouseControl` named `MOUSE`
on the manager's camera, kept in `mouseControl` — the manager's first
child either way. `ACCameraManager::update` (0x1400345e0) clears every
child's `isActive`, then in eFree sets `mouseControl->isActive =
RenderWindow::hasFocus && isKeyboardCameraControlEnabled` (the latter
true from the ctor). eFree comes from `Sim::onKeyDown`'s F7 (0x76, at
0x14019d82f): `CMP byte [Sim + 0x200]` — `allowFreeCamera`, Sim::Sim's
system/cfg/assetto_corsa.ini `[CAMERA] ALLOW_FREE_CAMERA > 0` (the
install's is 0) — then `setMode(eFree, false, false)`, which writes the
scene camera's nearPlane 0.05f (0x3d4ccccd) twice (the !param_2 branch
and the per-mode switch) and calls `setAudioDistanceScale`.

Ported: `src/app/camera_mouse_control.h` (the GameObject, under the
CAMERA_MANAGER node), `render/camera_mouse_control_base.h` (KunosSim.md,
"CameraMouseControlBase"); Sim's `allowFreeCamera`, F7, and the eFree
camera — the original's one scene camera, here `Sim::sceneCamera`, the
camera of the last frame drawn. The AudioEngine calls are in
docs/not-ported.md. Checked: tests/test_camera_mouse_control.cpp; F7 with
the install's `ALLOW_FREE_CAMERA=0` leaves the start camera (a key-script
run). eFree itself is not exercised in the app on this install (it needs
the key set in the install's own assetto_corsa.ini).

## `Game::~Game`, Game::Game's lambdas, Game::run's tail — read 2026-12-04

* **`Game::~Game`** (0x140241eb0): `deleteGameObjectRec(root)`; the GUI
  (deleting destructor, vtable +0x10); the AudioEngine; the
  GraphicsManager (vtable +0x0); `ksShutdownTimer`; the event vectors
  (evOnShutdownRequested, evOnEndFrame, evOnBeginFrame, evOnPostUpdate,
  evOnRenderFinished, evOnPostGui, evOnPreGUI); the JoypadManager's pad;
  `~KeyboardManager`, `~RenderWindow`, `~GameTime`.
* Lambda **`0af82e1d`** (`_Do_call` 0x1402420e0, on the window's
  `OnWindowClosedEvent`): `game->isClosing (+0x270) = true`.
* Lambda **`c037992b`** (`_Do_call` 0x1402420f0, `OnWindowResizeEvent`):
  `GraphicsManager::onResize(graphics (+0x138), width, height)`.
* **`Game::run`** (0x140242eb0) after its loop: `AudioEngine::stop`,
  `isClosing = true`, `shutdownObject` on each of the root's children in
  order, then the root's `shutdown` (vtable +0x28).

The app: `ksgame::Game`'s destructor runs `deleteGameObjectRec` and
`ksShutdownTimer` (the GUI, graphics and window are main's own and die
with its scope); main's `isClosing` is `Game::isClosing`, set by the ESC
menu's quit (Game::shutdown) and by the window's close (SDL's quit, the
lambda); after the loop main runs Game::run's tail.
