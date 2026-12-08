# `acs` (objects linked directly into acs.exe)

Addresses: acs.exe 1.16.4, sha256 `0df569c8…`, ImageBase 0x140000000
(docs/research/00-install.md). Decompilation lives in `ghidra_projects/decomp/`
(not in git); these notes are what was read from it.

## The program's entry: `wWinMain` → `Game::run` → the splash screen (read 2026-10-31)

Decompilation in `ghidra_projects/decomp/entry*.c`, the byte stores of the
splash in `splash.asm`. Ported as `src/app` (`main.cpp`, `debug_log`,
`video_settings`, `race_ini_check`, `car_hints`, `splash_screen`).

**`wWinMain`** (0x1400c29c0), in order:

1. The command line as one wstring; `SetDllDirectoryW(L"system/x64")`.
2. Exact whole-line matches, each a separate tool mode that runs and returns:
   `-request` → `printRequestCode`, `-video_modes` → `printVideoModes`,
   `-test`, `-get_car_range`, `-get_car_bestlap`, `-autodrive` (bodies not
   read); `-online` sets `Sim::forceOnline` and goes on.
3. **`DebugLog::DebugLog`** (0x140217ef0): a UTF-8 codecvt locale;
   `system/cfg/assetto_corsa.ini` **`[LOG] SUPPRESS`** — when the section is
   missing or SUPPRESS is 0: `Documents/Assetto Corsa`, `…/logs`, `…/out`
   created (`Path::createFolder`), then **`_wfreopen(Documents + L"/Assetto
   Corsa/logs/log.txt", L"w", stdout)`** — every `printf` of the program goes
   to log.txt from here. `Path::getDocumentPath` (0x140230890) is
   `SHGetFolderPathW(CSIDL_PERSONAL = 5)`.
4. **`CrashGuard::CrashGuard(L"acs.pdb")`** (0x140218800): when `acs.pdb`
   exists, `Installing CrashGuard Fault Handler` and `InstallFaultHandler`.
5. **`checkRedirect`** (0x1400c1430): `redirect.ini` `[REDIRECT] PATH`, when
   the file is there → `SetCurrentDirectoryW(PATH)`.
6. `SetDllDirectory`'s failure → `ERROR: SetDllDirectory failed`; the delay-
   loaded `python33.dll` and `openvr_api.dll` (each failure: a message box
   `Failed to load Python, exiting` / `…OpenVR…` and `exit(2)`).
7. **`SteamInit`** (below); only when it succeeds does the rest run (else
   straight to the shutdown).
8. **`changelog.txt`**'s first line (a wifstream, `getline`): `LOADING AC
   VERSION : %S ` then `(x64)\n`.
9. `CoInitializeEx`; **`loadVideoSettings`** (below); `InitKSNetwork`.
10. **`checkRaceINI(&error)`** (below). False → `ERROR: %S\n` and a message
    box with the error, then the shutdown.
11. `initLocalization` (0x1400c15c0): creates `Documents/Assetto Corsa/
    dblocales/` and `…/templates`, writes `templates/template.ini` and
    `en.ini` (`acLocaleSaveTemplate`, `acLocaleSaveDefault` — ksGame.md "LocalizationManager"), then
    `acLocaleSetLocale(cfg/launcher.ini [WINDOW] LANGUAGE)` (no file → `en`).
12. **`Game::Game(L"Assetto Corsa", videoSettings)`** (below).
13. `system/cfg/assetto_corsa.ini`, verbose: `[ASSETTO_CORSA] SLEEP_TIME` →
    `game.sleepTime`, `WARNINGS_AS_ERRORS`, and when `[TIMER]` exists
    `FORCE_TGT` (non-zero → `ksTimerForceTGT(true)`).
14. DirectInput gets the window; **`new SplashScreen(game)`** added to
    `game.root`; **`Game::run`**.
15. Shutdown: `ShutdownKSNetwork`, `CoUninitialize`, `SteamShutdown`, **`CLEAN
    EXIT`**, `fflush`.

**`loadVideoSettings`** (0x1400c18d0): `cfg/video.ini` through
`INIReaderDocuments`; `-----------PRINTING VIDEO INI-----------`, the file's
text (`printCode`), `-----------END VIDEO INI-----------`. `VideoSettings`
(0x50 bytes) — defaults, then the keys (every `getInt` of an empty value is 0,
ksCommon.md):

| offset | field | default | key |
|---|---|---|---|
| 0x0 | `aaSamples` int | 1 | `[VIDEO] AASAMPLES`; < 1 → `WARNING: AASAMPLES was % but set to 1 to avoid crashes` (sic, no conversion) and 1 |
| 0x4 | `width` int | 1680 (0x690) | `[VIDEO] WIDTH` |
| 0x8 | `height` int | 1050 (0x41a) | `[VIDEO] HEIGHT` |
| 0x10 | `hWnd` | null | — |
| 0x18 | `isFullscreen` bool | true | `[VIDEO] FULLSCREEN` ≠ 0 |
| 0x19 | `vSync` bool | false | `[VIDEO] VSYNC` ≠ 0 |
| 0x1c | `anisotropic` int | 4 | `[VIDEO] ANISOTROPIC` |
| 0x20 | `aaQuality` int | 0 | — (not read here) |
| 0x24 | `shadowMapSize` int | 2048 | `[VIDEO] SHADOW_MAP_SIZE`; 0 → 2048 |
| 0x28 | `fpsCapMS` double | 0 | `[VIDEO] FPS_CAP_MS` (getFloat, widened) |
| 0x30 | `dxgiModeIndex` int | 0 | `[VIDEO] INDEX` |
| 0x34 | `worldDetail` int | 5 | `[ASSETTOCORSA] WORLD_DETAIL` |
| 0x38 | `ppHDREnabled` bool | false | `[POST_PROCESS] ENABLED` |
| 0x39 | `ppHeatShimmer` bool | false | `[POST_PROCESS] HEAT_SHIMMER` |
| 0x3a | `ppFXAA` bool | false | `[POST_PROCESS] FXAA` |
| 0x3b | `ppRaysOfGod` bool | false | `[POST_PROCESS] RAYS_OF_GOD` |
| 0x3c | `ppQuality` int | 5 | `[POST_PROCESS] QUALITY` |
| 0x40 | `ppGlare` int | 5 | `[POST_PROCESS] GLARE` |
| 0x44 | `ppDof` int | 5 | `[POST_PROCESS] DOF` |
| 0x48 | `tripleBuffer` bool | false | `[TRIPLE_BUFFER] ENABLED` when the section exists |
| 0x4c | `refresh` float | 0 | `[REFRESH] VALUE` when the section exists |

The getters run in the table's key order except: WIDTH, HEIGHT, AASAMPLES,
ANISOTROPIC, REFRESH, FULLSCREEN, VSYNC, SHADOW_MAP_SIZE, FPS_CAP_MS, INDEX,
WORLD_DETAIL, the POST_PROCESS keys, then the two fix-ups and TRIPLE_BUFFER.
A missing WIDTH/HEIGHT is 0: the graphics then fall back to the desktop
resolution — log.txt (captures/acs-run2-log.txt): `Could not find a suitable
video mode`, `Could not initialize DirectX11 subsystem, trying safe mode with
desktop res 1512 982`, the swap chain `Windowed: 1`. **`GraphicsManager::
GraphicsManager`** (read 2026-10-31, the branch at 0x140201938): the
videoSettings copied in; `kglInit` with them; when it fails, the desktop
window's rect (`GetDesktopWindow`, `GetWindowRect`), the message, and
`kglInit` again with `anisotropic 4, aaQuality 0, aaSamples 1, isFullscreen
0, vSync 0, tripleBuffer 0` and the desktop's width/height (written into
videoSettings, `SetWindowPos`); a second failure → `Safe mode
initialization failed, exiting`, `exit(1)`. After either: when videoSettings'
aaSamples ≠ kgl's and is 1, `DirectX 10.0 card detected, AA is not supported
and was disabled` goes to `errorStrings`; then **`videoSettings.aaQuality`
and `aaSamples` take kgl's values** — so in safe mode the splash's version
line says `AA: OFF` (measured: captures/splash_orig). Why `kglInit` fails
with WIDTH = HEIGHT = 0 (`getDisplayModeDesc` prints `Could not find a
suitable video mode`) is not read; ours takes 0 as the trigger.

**`INIReaderDocuments`** (0x140238350): once, `system/cfg/
inireaderdocuments.ini` `[FOLDER] PROGRAM_NAME` (the install's: `Assetto
Corsa`) → `basePath = Documents + "/" + PROGRAM_NAME + "/"`; the file read is
`basePath + name`. `BYPASS_DOCUMENT_FOLDER`, `CUSTOM_PATH`: not read.

**`checkRaceINI(wstring& error)`** (0x1400c09b0): `cfg/race.ini`
(`INIReaderDocuments`); when it opened:

1. `content/tracks/<[RACE] TRACK>/<[RACE] TRACK>.kn5` must exist, else error
   `<TRACK> : TRACK NOT FOUND \n`, false;
2. `checkIfCarExists([RACE] MODEL, error)`;
3. `n = [RACE] CARS`; for `i = 1, 2, …` while `[CAR_i]` exists, all good so
   far and `i < n`: `[CAR_i] MODEL`, and unless it is `-`,
   `checkIfCarExists` on it.

When race.ini does not open the result is the function's initial flag (not
read: the shortcut was not followed). **`checkIfCarExists(car, error)`**
(0x1400c02c0): `content/cars/<car>/data/lods.ini` through `INIReader` (so
`data.acd`'s `lods.ini` when the archive exists); not ready → error `<car> :
Error cannot find lods.ini for car <car>`, false; else for every `[LOD_n]`
(n = 0, 1, …, while the section exists) `content/cars/<car>/<FILE>` must
exist, else error `content/cars/<car>/<FILE>   NOT FOUND!!`, false.

**`Game::Game(title, videoSettings)`** (0x140241880): `isRenderingGui`,
`isSwappingBuffer` true, `isSuppressingAudioUpdate` false; `GameTime`;
**`RenderWindow`** (the window); keyboard, joypads; `ksInitTimer`;
**`GraphicsManager(videoSettings)`** (D3D11 — the display-mode, adapter and
swap-chain lines of log.txt; not read); `ksgui::GUI`;
`system/cfg/audio_engine.ini` (`ERROR: system/cfg/audio_engine.ini not
found`) `[SETTINGS] ENABLE_AUDIO` → `AudioEngine` (FMOD), `cfg/audio.ini
[LEVELS] MASTER` → `masterVolume`; the `ROOT` GameObject; the window's
closed/resized handlers; `sleepTime = 0`; `gameTime.cappedFPS =
fpsCapMS`; `gameTime.startTime = ksGetTime()`.

**`Game::run`** (0x140242eb0): `while (window.step())` { when `isClosing`,
`evOnShutdownRequested` — and break if still closing; **`onIdle`** }; then
`AudioEngine::stop`, `isClosing = true`, `shutdownObject` for each root
child, the root's shutdown. **`Game::onIdle`** (0x140242730), one frame:
`gameTime.update`; update; render (`GraphicsManager::beginScene`);
screen-space mode, `GUI::render` and **`renderHUD`** of the tree; renderAudio
and `AudioEngine::update`; then `isSwappingBuffer` → **`endScene`** (the
present), else `evOnRenderFinished`; `ksSleep(sleepTime)` unless −1; then
**`evOnEndFrame(gameTime.now)`** (Game +0x240).

**`SplashScreen`** (0x1c8 bytes, acs.pdb):

| offset | field | ctor |
|---|---|---|
| 0x58 | `textures` vector<Texture> | `content/gui/splash.png` when it exists |
| 0x70 | `currentTexture` int | 0 |
| 0x74 | `loadedSim` bool | false |
| 0x78 | `fadeOutCounter` float | = fadeOutMaxCounter |
| 0x7c | `fadeOutMaxCounter` float | `system/cfg/fades.ini [FADE_OUT_LOADING] MS` · 0.001f (0x3a83126f), when the file opened, else 0 |
| 0x80 | `masterVolume` float | 1 |
| 0x88 | `font` Font* | `Font(eFontProportional, 14 (0x41600000), false, false)` — "Segoe UI" through FW1FontWrapper; **`kglCreateFont`** (0x1400198b0: prints `KGL CREATE FONT %S with locale %S`; a non-empty locale turns "Segoe UI" into "Segoe"; weight 400, or 700 bold; style 2 italic; stretch 5) takes the family from **`acFontCollection`**, the DirectWrite collection `CCollectionLoader::CreateEnumeratorFromKey` (0x140017de0) builds from `content/fonts/*.ttf` — the install's own `segoeui.ttf` |
| 0x90 | `screenCount` int | 0 |
| 0x98 | `loader` ksAsync<Sim*>* | null (not used: the Sim is built synchronously) |
| 0xa0 | `currentX` float | 0 (purpose not established) |
| 0xa4 | `oldVSync` bool | graphics' vSync (graphics +0x29); the ctor then forces vSync **on** for the splash (0x14019ff38) |
| 0xa8 | `txLogo` Texture | `content/cars/<car>/logo.png` (loadHints) |
| 0xd0 | `txTrackLogo` Texture | not set in the paths read (null) |
| 0xf8 | `txPhysX` Texture | not used (purpose not established) |
| 0x120 | `messages` vector<wstring> | one: the version line, below |
| 0x138 | `currentMessage` wstring | empty |
| 0x158 | `hints` vector<wstring> | `CarHintLoader::getHints` |
| 0x170 | `serverHints` vector<wstring> | online only |
| 0x188 | `car0name` wstring | `CarHintLoader::getCarName` |
| 0x1a8 | `refreshThread`, 0x1b8 `messagesMutex`, 0x1c0 `refreshEndFlag` | not started in the paths read |

The ctor also: `gui +8 = 0` (the GUI hidden), `game.isSuppressingAudioUpdate
= 1`. **The version line**: `L"Assetto Corsa Steam (64bit)" + changelog's
first line + L" - " + width + L"x" + height` and then `L" AA: OFF"` when
`aaSamples < 2`, else `L" AA: " + aaSamples + L"X"` (no space between
"(64bit)" and the version); no changelog → `Steam Early Access 0.2`.
**`initHints`** (0x1401a0830): `cfg/race.ini`; unless `[REMOTE] ACTIVE` or
`[REPLAY] ACTIVE`, `loadHints([RACE] MODEL)`. **`loadHints(car)`**
(0x1401a0b20): `car0name = car`; `txLogo`; `CarHintLoader(car, L"")`, then
`hints = getHints()`, `car0name = getCarName()`. The handler of
`game.evOnEndFrame` is `postRender`.

**`SplashScreen::renderHUD(dt)`** (0x1401a0f90), W/H = the graphics'
videoSettings width/height (+0x14/+0x18):

1. `tex = textures[currentTexture]`; while not loaded, `currentTexture =
   (currentTexture + 1) % textures.size()` (taken before the step).
2. Screen render targets, depth off, `tex` bound, alpha blend.
3. `a = fadeOutCounter / fadeOutMaxCounter`; colour (0.1, 0.1, 0.1,
   a > 0 ? a : 0) (0x3dcccccd); an untextured quad (0, 0, W, H).
4. Colour (1, 1, 1, a); textured quad at `((uint)(W − texW) >> 1, H/2 −
   (texH >> 1))` (integer halves, `H/2` signed), size texW × texH.
5. `currentMessage` at (W/2, H − 20 (0x41a00000)), scale 1, centred.
6. When loaded: `fadeOutCounter −= min(dt, 0.1f)` (0x3dcccccd); when it is
   ≤ 0 and ≠ 0, **the splash's `isActive = false`** (+0x30, 0x1401a12ba).
7. `txTrackLogo` (when set) at (W/2 + 200 (0x43480000) − (texW >> 1),
   H · 0.33333334f (0x3eaaaaab) · 2).
8. `yLogo = height − 200`; `txLogo` (when set) at (W − texW − 500
   (0x43fa0000), yLogo).
9. Font colour (1, 1, 1, 1); under `messagesMutex`, each message at (0,
   H − 14 + 20·i), scale 0.7 (0x3f333333), left.
10. `car0name` at (W − 20, yLogo), scale 2, right; colour 0.7; each hint at
    (W − 20, yLogo + 40 (0x42200000) + 20·i), scale 1, right.
11. Each server hint at (20, H − 250 (0x437a0000) + 20·i), scale 1, left;
    colour 1.
12. `screenCount++`; when loaded, `AudioEngine::setVolume((1 − clamp(a, 0,
    1)) · masterVolume)`.

**`SplashScreen::postRender`** (0x1401a0e50, on `evOnEndFrame`): once
`screenCount > 0` and not `loadedSim` — i.e. after the first presented frame
— `masterVolume = audio volume`, volume 0; `t0 = ksGetTime()`; **`new
Sim(game)`** synchronously (the whole session load of the next section runs
inside this call, on the main thread); the Sim added to the root, its
`isActive = true` (+0x30), `gui +8 = 1`, graphics' vSync back to `oldVSync`;
**`Sim::onPostLoad`** (0x14019e020: the static cubemap unless the game is
closing — `game->isClosing`, Game +0x270, read through the GameObject's
game pointer —, `CarAvatar::onPostLoad` per car, the replay's start when
one is loaded; "The cube map" below); `loadedSim = true`; `messages` cleared; `isSuppressingAudioUpdate =
false`; a lambda queued with `Sim::executeOnMainThread` (body not read);
**`TIME TO INIT: %f`** = `ksGetTime() − t0` in ms (log.txt: `7266.369200`).

**While the Sim loads**, the only redraws are the messages:
`Sim::setSplashMessage(msg)` (0x14019e860) finds the SplashScreen among the
root's children (`RTDynamicCast`) and calls **`setCurrentMessage`**
(0x1401a1730): the message goes to `messages` when that is empty, else to
`currentMessage`; then **`renderHUD(1.0f)` and `GraphicsManager::endScene`**
— one frame drawn and presented from inside the load. Callers on the offline
path: `TrackAvatar::TrackAvatar` (0x1401c5513 / 0x1401c5596: `loading track
<track>`, or `loading track <track> [<layout>]` with a layout),
`CarAvatar::initCommon` (0x1400d5eed: `Loading Car <guid + 1>: <guiName>` —
`guiName` = `unixName`, replaced by `data/car.ini [INFO] SCREEN_NAME` when
`[INFO]` exists; then `setSplashLoadingCar(unixName)` → `addLoadingCar`
(0x1401a07a0), **empty**). The online path (`ACClient`, `initOnline`) has
its own messages, not read.

**`CarHintLoader(car, config)`** (0x140068860; `hints` 0x0, `carName` 0x18):
the folder is `content/cars/<car>/data/` (config empty) or `…/data_<config>/`;
each file through `INIReader` (so data.acd):

1. `car.ini [INFO] SCREEN_NAME` → `carName` (when the file opened);
2. `tyres.ini [HEADER] VERSION` > 4 → `acTranslate("Tyre Model Version ") +
   VERSION`;
3. `drs.ini`: the first `[WING_i]`, i < 20 (0x14) → `Manually operated DRS.
   Use the assigned control to activate it`;
4. `engine.ini`: any `[TURBO_i]` (i = 0, 1, … while the section exists) with
   `COCKPIT_ADJUSTABLE` ≠ 0 → `Cockpit adjustable Turbo(s). Use assigned
   controllers to operate it`; then `[PUSH_TO_PASS]` exists → `'Push 2 Pass'
   enabled in Practice and Race`;
5. `brakes.ini [DATA] COCKPIT_ADJUSTABLE` ≠ 0 → `Cockpit operated Brake
   Balance. Use assigned controllers to operate it`;
6. `cfg/assists.ini` (Documents) `[ASSISTS] AUTO_BLIP` ≠ 0 → `autoBlip`;
7. `drivetrain.ini` (when it opened): unless `autoBlip`, `[GEARBOX]
   SUPPORTS_SHIFTER` = 0 and `[GEARBOX] AUTO_CUTOFF_TIME` ≠ 0 → `Automatic
   Engine Cut Off: No need to close the gas for upshifts`; then `[AUTOBLIP]
   ELECTRONIC` ≠ 0 → `Electronic Kicker: No need to blip the gas for
   downshifts`. (The branch order is read from the decompilation; its
   destructor flags make it hard to read — check with a car that has both.)

`acTranslate` (the localisation lookup): not read; ported as identity (the
bottle's log has `ERROR: CANNOT OPEN LOCALIZATION FILE`, so no table is
loaded there).

## The ESC menu after loading (read 2026-10-31)

Decompilation `ghidra_projects/decomp/escmenu.c`, `sim_ctor.c`; the ksgui
classes it is built from: docs/functions/ksGUI.md.

**Shown at start** (`Sim::Sim`, 0x140194b03): when no replay is loaded and
the options' (`OptionsManager`, assetto_corsa.ini `[OPTIONS]`)
`DISABLE_SHOW_MODE` is 0 — `ACCameraManager::setMode(eStart)` and **the ESC
menu visible**; otherwise the menu hidden, `RaceManager::startRace(20000
(0x469c4000))` and the free camera's intro mode off. `Sim::activateEscMenu`
(0x140197780): the menu visible, the pause menu, the game screen and the
GUI's taskbar (GUI +0x98) hidden; `activateGameGui` (0x1401977e0) the
reverse.

**`ESCMenu::ESCMenu(sim, gui)`** (0x1400fcb40; 0x260 bytes): Control
`ESCMenu`; `font` = `Font(eFontMonospaced, 20 (0x41a00000))`; `width` 100;
**`setSize(100 (0x42c80000), height)`**; `drawBorder`/`drawBackground` =
0 (the word at +0x110); hidden; `acLogo` = `content/gui/logo_esc_menu.png`;
then, children in this order:

| child | what | position |
|---|---|---|
| `setupScreen` | `SetupScreen(sim)` (not read) | — |
| `butDrive` | `addButton("drive", 125 (0x42fa0000))` | |
| `butDriveFake` | `addButton("drive_VALIDATE", 125)`, `textCoord` (0, 10), its font's `scale` (Font +0x0) = 12 (0x41400000; 0x1400fcf3e) | |
| `butSetup` | `addButton("setup", 225 (0x43610000))`, tag = setupScreen; with race.ini `FIXED_SETUP`: no multiple textures, roll-over colour = unselected, texture `inGameMenu/setup_OFF.png` | |
| `butTime` | `addButton("time", 325 (0x43a28000))` | |
| `butComparativeTelemetry` | `addButton("telemetry", 425 (0x43d48000))`, tag = the form | |
| `comparativeTelemetry` | `ComparativeTelemetry(sim)` (not read): icon hidden, hidden, width W − rect.right − 20, at (rect.right + 10, 0) | |
| `butRaceControl` | `addButton("racecontrol", 525 (0x44034000))`, tag = raceControl | |
| `raceControl` | `RaceControlScreen(sim)` (not read), hidden, at (100, 0), `setSize(W − 100, H)` (0x1400fd48f), its `drawBorder`/`drawBackground` 0 | |
| `timeTable` | `EscMenuTimeTable(sim)` (not read), hidden, at (100, 0), the same size and flags | |
| `butExit` | `addButton("exit", 625 (0x441c4000))` | moved to the bottom by render |

Online (`sim->client`), the race-control button's click is fired at once.
`ESC_MENU_FADE` (fades.ini `MS` · 0.001) → `fadeTime`; who reads it is not
read. A handler on `sim.evOnNewSession` (not read).

**`addButton(name, y)`** (0x1400fddf0): `new ActiveButton(name, gui)`,
`addControl`, `setText("")`, `setPosition(1 (0x3f800000), y)`,
`setSize(97, 97)` (0x42c20000), `drawBorder`/`drawBackground` 0,
`setMultipleTexture("content/gui/inGameMenu/" + name)`.

**Clicks.** Each screen button toggles its screen and selects itself; the
race-control one (lambda `ca532103`, 0x1400fd910): `raceControl.setVisible(
!raceControl.visible)`, then `selectButton(clicked)`. **`selectButton(b)`**
(0x1400ff220): the last selected button's tag (its screen) hidden when
visible, its `selected` cleared; selecting the same button again leaves
nothing selected; else `b.selected = true`, `lastSelected = b`.
`setRaceControlScreen` (0x1400ff2b0): unless it is already the selected
one, `selectButton(butRaceControl)` and the screen shown.

**`onVisibleChanged(v)`** (0x1400fe2c0): every child's `onVisibleChanged(v)`;
when shown, the drive button's status back to unselected and
`message.startReplay` cleared; `evOnESCMenuTriggered({menu, v})`; then
**offline, shown, the camera not `eOnBoardFree` and nothing selected → the
race-control button's click fired** — why the Race Control screen is open
after loading.

**`render(dt)`** (0x1400fe420):

1. car 0's controls locked (`setControlsLock(true)`); the game screen's
   `appInteractionEnabled = true`; the telemetry form resized/moved as in
   the ctor;
2. car 0's `physicsState.setupState`: `UnKnown` → the fake drive button
   shown with `SETUP\nVALIDATING\n\nPLEASE WAIT`, the drive button hidden;
   `Legal` → the fake hidden, drive shown; `Illegal` → the fake shown with
   `SETUP\nINVALID\n\nCLICK TO\nCHECK AGAIN`, drive hidden;
3. triple-screen mode → `setPosition(W · 0.33333334f, 0)`;
4. **a quad (rect.left, rect.top, width, H)** in (0, 0, 0, 0.7)
   (0x3f333333), untextured;
5. **a line (rect.right, 0)–(rect.right, H)** in (0.25, 0.25, 0.25, 0.5)
   (0x3e800000, 0x3f000000);
6. offline: **`acLogo` at (rect.left, 0, 98, 98)** (0x42c40000), colour 1 —
   then straight to 8; online: the session name (`PRACTICE`, `QUALIFY`,
   `RACE`, `SESSION`, or `WAIT TIME`) at (50, 10) scale 0.9 centred, the
   countdown / time left at (50, 40)/(50, 60) — not ported;
7. (online only) the pit teleport before the session start;
8. **`butExit` at (its left, H − its width)**; then `Control::render` (the
   children).

`W`, `H` are the graphics' videoSettings width/height.

## The race control screen (read 2026-10-31)

Decompilation in `ghidra_projects/decomp/racecontrol.c` (the four classes and
`ACStandardLeaderboard`), the offsets the decompiler hides in
`racecontrol.asm`. Ported as `src/app/race_control_*` and `race_session`.

**The bar colours.** A header defines `colTitleBar`, `colDarkBar`,
`colDarkTransp` per translation unit (acs.pdb has 14 copies of each; the
race control reads 0x1415158f0/0x141515900, 0x141515a10…0x141515a30,
0x141515c50). They are static data in `.data`, the same bytes in every copy
read: `colTitleBar` (0.74 0x3f3d70a4, 0, 0, 1), `colDarkBar` (0.21
0x3e570a3d ×3, 1), `colDarkTransp` (0.1 0x3dcccccd ×3, 0.7 0x3f333333).

**`Font(type, scale, italic, bold)`** (0x140200bb0; KunosSim): "Segoe UI"
for eFontProportional, "Consolas" for anything else; `getFontWrapper(family,
italic, bold)` (0x1402010d0) caches one wrapper per `family [+ " Italic"]
[+ " Bold"]` and calls `kglCreateFont(family, italic, bold)` (weight 700 when
bold, style 2 when italic). `blitString(x, y, s, scale, align)`
(0x140200e20): a shadow pass when `shadowed`, then `kglBlitStringWide(…,
scale · this.scale, align, color)`.

**`RaceControlScreen::RaceControlScreen(sim)`** (0x1400b2370), name
`RACE_CONTROL_SCREEN`:

* `RaceControlSessionInfo` at (20, 55), `setSize(290, 203)` (0x41a00000,
  0x425c0000, 0x43910000, 0x434b0000), the word +0x110 cleared;
* **offline** (`sim->client` null): `RaceControlSPSession` at (20,
  sessionInfo.bottom + 15 (0x41700000)), `setSize(290, 100)` (0x42c80000),
  `backColor` = 0x1404b9910 (0.12 0x3df5c28f ×3, 0.8 0x3f4ccccd), byte +0x110
  (drawBorder) 0; the leaderboard `ACStandardLeaderboard(sim, rows, false)`
  with `rows = min(cars, (int)((float)(H − 200) · 0.0327868834 (0x3d064b8a,
  1/30.5)))` (H from `gui->graphics->videoSettings` +0x8), at (325, 55)
  (0x43a28000), `setSize(780, rows · 30.5 + 20)` (0x44430000, 0x41f40000);
* **online**: `RaceControlSessionServer` and `RaceControlVoting` stacked
  below the info with 15 between, 290 wide (the server 325 high, 0x1404b8650;
  the voting 175, 0x1404b1aa8), the voting with the same back colour; `ACChat` at
  (325, 425), 780 × (voting.bottom − 425); a ten-row leaderboard at (325,
  55), 780 wide;
* the leaderboard's `showModeButtons` (+0x18c) = true, added;
* `titleFont` = `Font(eFontMonospaced, 25 (0x41c80000), italic, bold)`.

**`RaceControlScreen::render`** (0x1400b29c0): `Control::render`; from the
world rect's (left + 20, top + 8) (0x41a00000, 0x41000000), per session i:
a quad 290 × 32 (0x43910000, 0x42000000) in `colTitleBar` for the current
session (`getCurrentSessionIndex`) else `colDarkBar`; the text — the
session name through `toupper`, then `acTranslate`; `x2` for a race with
inverted grid positions (`getInvertedGridPositions`: online only); `" "`;
a race that is not timed: `<laps>L`; anything else
`timeToWString((int)(durationMinutes · 60000 (0x476a6000)), true, false)`
and, online, `+` for a race with an extra lap — centred at x + 145
(0x43110000) in the title font, scale 1; for a race with a pit window
(`getPitWindowEnd`, online only) a second quad 152 wide (0x43180000) at x +
290 and `PIT OPEN: lap n` / `PIT CLOSE: lap n` (or `… minutes left` for a
timed race) right-aligned at x + 440, y and y + 16, scale 0.5; then x += 308
(0x439a0000). Online: the voting panel shown in a race or with more than
30000 ms (0x40dd4c0000000000) of the session left.

**`RaceControlSessionInfo`** (ctor 0x1400b3660, name
`RACE_CONTROL_SESSION_INFO`): `titleFont` = Font(monospaced, 14
(0x41600000), italic, bold); `dataFont` = Font(proportional, 14, bold);
textures `content/gui/raceControl/remaining.png`, `conditions.png`,
`time_of_day.png`, `air_temp.png`, `asphalt_temp.png`, `next_session.png`,
`content/gui/wind_indicator.png`; the word +0x110 cleared (0x1400b3d58).

**`RaceControlSessionInfo::render`** (0x1400b3f80): `Control::render`; x, y
the world left/top. A title bar `quad(x, y, width, 20)` in `colTitleBar`,
`SESSION INFORMATION` (translated) at (x + 10, y + 1) in the title font,
white; y += 20. Then six rows, each `quad(x, y, width, 30.5)` (0x41f40000),
its icon `quad(x + 5, y + 8, texture width, height)` (0x40a00000,
0x41000000) in white, its text at (x + 30, y + 6.1) (0x41f00000,
0x40c33333) in the data font, white, left; y += 30.5:

| row | bar | text |
|---|---|---|
| 1 | dark | `getTimeToSessionStart()` > 0: `<NAME> not started`; else `remaining: <NAME> - ` and, for a race that is not timed, `laps − getLapCount(leaderboard[0])` clamped to [0, 9999] + `" L"`, otherwise, when `getSessionTimeLeft() > 0`, `timeToWString((int)left, false, false)` |
| 2 | transp | `track grip: ` (int)(track.dynamicGripLevel · 100 (0x42c80000)) ` %` |
| 3 | dark | `time: ` h `:` mm — `t = (graphics.lightingSettings.angle (+0xd4) + 80) · 0.0625 + 8` (0x42a00000, 0x3d800000), h = floor(t), mm = (int)((t − h) · 60 (0x42700000)), width 2 fill '0' |
| 4 | transp | `air: ` (int)temperatureInfo.ambient `°C ` (a narrow string widened); on the same row `wind: ` (int)(windData.speed · 3.6 (0x40666666)) ` km/h` at x + 170 (0x432a0000), and `quadCentredRotated(x + 155, y + 15, w, h, windData.directionDEG · 0.0174529999 (0x3c8ef998))` with the wind texture |
| 5 | dark | `asphalt: ` (int)temperatureInfo.road `°C` |
| 6 | transp | the current session the last: `single session` (one session) or `last session`; else `next session: <NAME> - ` and its `<laps> L` (a race not timed) or `timeToWString((int)(duration · 60000), true, false)` |

The labels go through `acTranslate`; `<NAME>` is the session name through
`toupper`. `getTimeToSessionStart` (0x14013a0a0) = `currentSession.startTime
− the session clock` (online: the client's session); `getSessionTimeLeft`
(0x140139e60) = `durationMinutes · 60 · 1000 + startTime − clock` (−1 in
replay mode). `temperatureInfo` is `PhysicsAvatar` +0x408
(`getTemperatureInfo` 0x140121fc0 copies it); `windData` +0x310;
`lightingSettings.angle` is written by **`RaceManager::initLighting`**
(0x14013a3d0): when race.ini has `[LIGHTING]`, `SUN_ANGLE`, `TIME_MULT`
(below 1 → 1), `CLOUD_SPEED` → `new SunAnimator(sim, angle, timeMult,
cloudSpeed)` added to the sim, `graphics.lightingSettings.angle = SUN_ANGLE`,
`updateLightingSetttings` (sic).

**`RaceControlSPSession`** (ctor 0x1400b7e90, name `RACE_CONTROL_SESSION`):
`setSize(620, 200)` (0x441b0000, 0x43480000; the screen resizes it);
`titleFont` = Font(monospaced, 14, italic, bold); its Control `font` =
Font(proportional, 20 (0x41a00000)), white. Three ActiveButtons, each
`setMultipleTexture(icon)`, `setText(acTranslate(text))`, at (x, 30)
(0x41f00000), `setSize(40, 40)` (0x42200000), `textCoord = (0, right −
left)`, a click handler, added:

| field | name | icon | text | x | click |
|---|---|---|---|---|---|
| `butRestart` | `BUT_VOTE_NEXT_SESSION` | `content/gui/raceControl/restart_icon` | Restart Session | 45 (0x42340000) | lambda `2800876d` |
| `butSkip` | `BUT_VOTE_RESTART_SESSION` | `…/skip_icon` | Skip Session | 130 (0x43020000) | lambda `209ecef5` |
| `butExit` | `BUT_VOTE_YES` | `…/vote_no` | Exit | 215 (0x43570000) | lambda `1b9330ea` |

(The names are the voting panel's, reused.) **`render`** (0x1400b8870):
`Control::render`, then the title bar `quad(x, y, width, 20)` in
`colTitleBar` and `SESSION CONTROL` at (x + 10, y + 1).

**Sessions** (`RaceManager::initOffline`, the `SESSION_n` loop): for n = 0,
1, … while `[SESSION_n]` exists: `Session()` (0x140094f70: name `UNNAMED`,
type `Pratice`, laps 0, duration 30, startTime 0, forcedPosition −1,
overtime −1); `NAME`; `TYPE` (getInt); 1–2: `DURATION_MINUTES`; 3: `LAPS`,
duration 0, timed false, extra lap false, and when `LAPS` is 0
`DURATION_MINUTES`, timed true, `ADDITITIONAL_LAP` ≠ 0; then
`forcedPosition` = `STARTING_POSITION` when the section has that key, else
`[RACE] CARS`; 4: a flag of initOffline's own; `SPAWN_SET`; pushed.
(Where the decompiler stores the extra lap — through `this` — is not
checked against the instructions.)

**`timeToWString(ms, ticks, hours)`** (0x1400b34c0): s = ms / 1000, h = s /
3600, m = s / 60 − h · 60, sec = s − (h · 60 + m) · 60; ms < 1 → `0'00"`
(ticks) or `0:00`; h < 1 → `%i'%02i"` / `%i:%02i` (m, sec); else with
`hours` `%i'%02i'%02i` / `%i:%02i:%02i`, without `%ih%02im` (h, m).

**`acTranslate(key)`** (0x140240cf0, ksGame's LocalizationManager.obj): the
global `translatedText` map's value when the key is there, else the key.

**`GLRenderer::quadCentredRotated(cx, cy, w, h, angle, textured)`**
(0x1401ff6b0): the world matrix saved; `mat44f::createFromAxisAngle((0, 0,
1), angle)` (0x1400571a0: M11 = M22 = cos, M12 = sin, M21 = −sin — about
z, from `cosf`/`sinf`) times a translation to (cx, cy) as the world
matrix; a quad of corners (±w/2, ±h/2) (row vectors: (x, y) → (x cos − y
sin, x sin + y cos)), uv (0,0) (0,1) (1,1) (1,0); the world matrix put
back.

**Not read yet:** `ACStandardLeaderboard` (its 1700 decompiled lines are in
`racecontrol.c`), `RaceControlSessionServer`, `RaceControlVoting`,
`ACChat`, who writes `PhysicsAvatar::temperatureInfo`/`windData` after the
constructor.

## The race control screen's clicks, the session clock, the fade (read 2026-11-08)

**SESSION CONTROL** (`RaceControlSPSession`'s lambdas): Restart `2800876d`
(0x1400b87e0) → `RaceManager::restartCurrentSession`; Skip `209ecef5`
(0x1400b87c0) → `skipCurrentSession`; Exit `1b9330ea` (0x1400b87a0) →
`sim->game` vtable +0x8 = **`Game::shutdown`** (0x140242fb0: `isClosing =
true` — `Game::run` leaves its loop).

**The ESC menu's buttons** (lambdas in `ESCMenu::ESCMenu`): drive
`5d9b635e` (0x1400fdc30) → `Sim::startGame` when the button `isActive`
(+0x1c6); setup `ac75fad7` (0x1400fd7e0) → without `fixedSetup`
`SetupScreen::switchVisibility` and `selectButton`, with it
`SystemMessage::addMessage("Blocked", "Cannot modify setup for this
session", eDefault)`; telemetry `28ffb82c` (0x1400fd730) → the form's
visibility toggled, then `selectButton`'s body inlined; time `cac113e2`
(0x1400fd9c0) → `timeTable.sessionID = raceControl.getShownSessionID()`,
the table toggled, `selectButton`'s body; exit `c19fbd26` (0x1400fdc70) →
`selectButton`, then `Game::shutdown`.

**`RaceManager::setCurrentSession(i)`** (0x140140df0), when i is a
session: `currentSession = sessions[i]`, `currentSessionIndex = i`;
**`startTime` = 1.7976931348623157e+308 (DBL_MAX) for an offline race,
else `ksGetTime()`** — an offline race is "not started" until its start
sets it; the physics' `penaltyMode` (CutGas in a race, else
InvalidateLap); per car `lockControlsUntilTime(0, 0, false)`,
`resetPenalty(true)`, `pitLaneEntryTime` 0, `wasInPitlane` false; the pit
window times 0, `timeRaceEnded`, `isTimedLastLap`, `isOver` false; the
real-time positions reset (flag 0, −1); `sim.evOnNewSession` fired with
a copy of the session and i; each race status entry 5 (0x40a00000) and
its car's controls unlocked; the multiplayer completed flags cleared;
the client's and the timing services' laps reset; `resetMandatoryPit`.

**The clock.** `getTimeToSessionStart` and `getSessionTimeLeft` compare
with **`game->gameTime.now`** (Game +0x18): `GameTime::update`
(0x14044c250) sets `now = ksGetTime()` (ms) once per frame (`deltaT =
min((now − previous) · 0.001, 0.2 (0x3e4ccccd))`, smoothed). Both are
ksGetTime's milliseconds.

**`restartCurrentSession`** (0x140140d00): with a camera manager — when
its `evOnFadeInFinished` has no handlers, `registerToFadeInEvent(lambda
51a6899a, this)` and `fadeIn({eFadeColor, 0, 1 (0x3f800000), this})`;
with handlers pending, nothing; without a camera manager
`setCurrentSession(current)` at once. Lambda `51a6899a` (0x1401352f0):
`sim->endSessionDisplayer.hide()` when there is one,
`setCurrentSession(current)`.

**`skipCurrentSession`** (0x140141350): when `currentSessionIndex <
sessions − 1`, a camera manager and no pending handlers —
`registerToFadeInEvent(lambda 8b00771a, this)`, `fadeIn({eFadeColor, 0,
2.5 (0x40200000), this})`; returns true either way. Lambda `8b00771a`
(0x140135360): `finalizeCurrentSession` (0x140136b30, not read: 650
lines), `setCurrentSession(current + 1)`, and lambda `10990f4e`
(0x140133ac0) queued on the physics thread: when `windSettings.baseSpeed
> 0`, a new wind — `Speed::fromKMH(…)` and direction `base + rand · 2⁻¹⁵ ·
40 − 20` (0x38000100, 0x42200000, 0x41a00000), printed `Generating wind,
base %f %f -> %f %f`, `PhysicsEngine::setWind`.

**The fade** (`ACCameraManager`: `fadeMode` FadeModeDef {mode, fadeTime,
fadeTotalTime, sender} +0x128, `fadeTexture` +0x140, `fadeColor` +0x168,
`evOnFadeInFinished` Event<bool> +0x178). The ctor (0x140031270): mode
colour, times 0, the texture `content/cars/<car>/ui/fade_texture.png` or
`content/gui/fade/fade_default.png` (`WARNING: Failed to load car default
fade texture`), colour (0, 0, 0); at its end lambda `9999b7b5` on
**`game.evOnPostGui`** (Game +0x1e0) and **`fadeTime = fadeTotalTime =
4`**. `fadeIn(def)` (0x140033690): prints `ACCameraManager::fadeIn`, takes
mode, times and sender. `registerToFadeInEvent(h, sender)` (0x140033ce0):
pending handlers fired (true) and `removeHandler(fadeMode.sender)`, then
`h` added for `sender`. **Lambda `9999b7b5`** (0x140032770), with t =
fadeTime, T = fadeTotalTime: `2T ≤ t` (2 = 0x1404a6864) → the pending
handlers fired and removed, nothing drawn; else `T ≤ t` → fired and
removed, alpha `2 − t/T` (read again after the handlers); else alpha
`t/T`; unless VR, a quad (0, 0, videoSettings width, height) in
`fadeColor` at that alpha; then `t += dt`. The mode and texture are not
read by it. So the session opens clearing from black over 4 s; a restart
darkens over 1 s, restarts at black, clears over 1 s; a skip the same
over 2.5 s.

**Order in a frame** (`Game::onIdle` 0x140242730): `evOnPreGUI`; when
`isRenderingGui`, `GUI::render` and the tree's `renderHUD` (the splash);
then **`evOnPostGui`** — the fade over all of it; the whole render part
only when `gameTime.deltaT > 0`.

Ported: `app/race_manager` (setCurrentSession's session part, restart,
skip, the clock), `app/camera_fade`, the clicks (SESSION CONTROL; the ESC
menu's exit, time, telemetry, race control; setup's selection). Not
ported: the cars' and physics' share of setCurrentSession,
`evOnNewSession`, `finalizeCurrentSession`, the new wind, the end-session
display, `SetupScreen`, `SystemMessage`, the time table and the
comparative telemetry (placeholders).

## The race session (read 2026-11-08)

Decompilation `ghidra_projects/decomp/racemanager_all.c` (every
`RaceManager::`, `StartingLights::`, `RaceTimingServices::` function and
`Sim::startGame`: 17 000 lines), `rm_update.c` (update, filtered),
`startinglights.asm`.

**`Sim::startGame`** (0x14019eb00), the drive button: when car 0's
`physicsState.setupState` (CarAvatar +0x268, CarPhysicsState +0x7d8) is
`Legal` (1) — lambda `86aed2f1` registered on the camera manager's fade
(sender the Sim) and `fadeIn({eFadeColor, 0, escMenu.fadeTime})`.
**Lambda `86aed2f1`** (0x140195cf0), at the dark point:
`escMenu.showLeaderboard` (+0x1b0) = true; **`raceManager.startRace(10000
(0x461c4000))`**; the menu hidden; `cameraOnBoardFree.setIntroMode(false)`;
car 0's `setControlsLock(false)`; `focusedCarIndex` = 0 when there are
cars; `escMenu.evOnDriveMenuPressed(true)`; on the first drive
`driveMenuPressed` (+0x1b1) = true and
`ACCameraManager::loadPreviousSessionUserCamera`.

**`startRace(delay)`** (0x140141470): an offline race whose start is
still ahead (`getTimeToSessionStart() > 0`) — **`startTime = (double)delay
+ gameTime.now + (double)((float)rand() · 3.0518509e-5 (0x38000100) · 2000
(0x44fa0000) − 1000 (0x447a0000))`**: the start 9–11 s after the drive;
lambda `8ad8d2e7` (Ghidra folds its body with `0abb9387`, 0x140135220)
queued on the physics thread: `PhysicsEngine::setCurrentSessionStartTime(
startTime)`. `leaderLastLap = false` either way. `hasSessionStarted`
(0x14013a170): `startTime < gameTime.now`.

**`update(dt)`** (0x140141550), offline:

1. In replay mode or `pauseMode` (+0xa3): `startTime += (double)(dt ·
   1000)` and lambda `0abb9387` (the physics' start time again) — the
   session clock stops; nothing else.
2. `getTimeToSessionStart() < 0` → `resetInvalidStateCarsToPits(dt)`.
3. `duration = durationMinutes · 60 · 1000` (floats, 0x42700000,
   0x447a0000); `elapsed = (float)(gameTime.now − startTime)`.
4. A race: unless `isRaceOver(0)`, `updateCarsRealTimePositions(dt)`; a
   timed race not ended with `duration < elapsed` → `timeRaceEnded`,
   `isOver`; then, while not over, each race-status entry not yet flagged
   whose car has +0xa0c set (purpose not established; reads as retired) →
   the system message `Driver <guid> : <name>` / `Retired`, flagged; once
   over, `updateCarsEndRace(dt)`.
5. `startTime ≠ 0`, `durationMinutes > 0`, `duration < elapsed` and
   `overtime_ms == −1` (0xbf800000): the fastest non-zero best lap over the
   race-status cars (`getBestLap`) · `overTimeMult`, at least 10000
   (0x461c4000), into `overtime_ms`; anything but a qualify gets 0.
6. An offline qualify with `overtime_ms ≥ 0`: every car in the pits gets
   the completed flag (timing services; online the multiplayer flags);
   `allCompleted` while every car has it; car 0 completed and on track,
   the camera idle → lambda `8a29b852` on a 2.5 s fade (not read).
7. **`overtime_ms ≠ −1` and (`overtime_ms < elapsed − duration` or
   `allCompleted` — true for any session but the qualify), a session
   after this one, the camera idle → lambda `1facb2a9` (0x140135270) on a
   2.5 s fade (0x40200000)**: `finalizeCurrentSession`,
   `setCurrentSession(i + 1)`, the new wind (lambda `10990f4e`) — skip's
   body. So a practice moves on as soon as its time is up; a qualify after
   its overtime (or when everyone is in); a lap race never by time.
8. Online: the session results into `mpCacheLeaderboard`, the pit window
   (`pitWindowStartTime`/`EndTime` by laps or minutes), the mandatory-pit
   black flag (`Blackflagged due to Manadatory Pit rule`).

`overTimeMult` (+0xa8): 1.5 from the ctor (0x140132db0), then
`system/cfg/assetto_corsa.ini [RACE] OVER_TIME_MULT` when that section
exists (the install: 1.2).

**`StartingLights`** (0xf0 bytes; ctor 0x1401a1a20): GameObject
`STARTING_LIGHTS`; handlers on `evOnReplayStatusChanged` (`e35e3f25`) and
`evOnPauseModeChanged` (`301fae3a`) (not read); `texOFF` =
`content/texture/off.png`; **six lights** (`eStartLightColour` 0 each);
`colours` = off (0.5, 0.5, 0.5), red (3, 0, 0), green (0, 1, 0)
(0x1414196ec/f8/f0); `randomTimeOffsetStart` and then
`randomTimeOffsetRedWait` = `rand · 3.0518509e-5 · 1000 − 500` (ms);
the track's `<track>/data/startinglights.ini` `[SETTINGS] INTENSITY`,
`EMISSIVE`, the `KS_START_LIGHT_*` materials' `ksDiffuse`/`ksAmbient`/
`ksSpecular`/`ksEmissive` (the 3D lights, not read in detail).
**`renderHUD`** (0x1401a2e80): nothing while the pause menu is visible;
shown (offline) while `!hasSessionStarted` and the session is a race;
`tts = (float)getTimeToSessionStart()`; every 11th call `Starting light
should show. TTS: %f`; with `s = randomTimeOffsetStart`, `span = s + 4000`,
`redAt = s + 3000 + randomTimeOffsetRedWait` (0x1404d9d8c, 0x1404d9d88):
when `tts < s + 15000` (0x1404d9d90) — light k of n (from the left) red
when `tts − redAt ≤ (span / n) · (n − k)`, else off (`lightsON` set by a
red one); the row drawn by lambda `e932deec` (0x1401a1820): from x =
`width · 0.5 − texW · n · 0.5`, y 225 (0x43610000), each `renderLight`
(0x1401a3420: the off texture at its size in the light's colour), x +=
texW; the track lights lit/unlit the same way. Not shown: all off
(`lightsON` cleared, the track lights reset). Green is never used here.

**RaceManager whole — what is read.** Read and ported (`app/race_manager`):
setCurrentSession (session part), restartCurrentSession,
skipCurrentSession, startRace, update (the offline, car-less part),
getTimeToSessionStart, getSessionTimeLeft, hasSessionStarted,
getSessionCount, getSessionInfo, getCurrentSessionIndex,
getInvertedGridPositions, getPitWindowStart/End, getTimetoWait (online
`raceClosingTime`, offline 0), initLighting. Read, not ported (they need
the cars): initOffline's cars (above). Decompiled in `racemanager_all.c`,
not read yet: finalizeCurrentSession (645 lines), onLapCompleted,
isRaceOver, updateCarsEndRace, updateCarsRealTimePositions,
resetInvalidStateCarsToPits, checkMandatoryPit, resetMandatoryPit,
resetCurrentLaps, the lap and split getters (getBestLap, getLastLap,
getLapCount, getLeaderLapCount, getCurrentLap, getSplit, getBestSplit,
isBestSplit, getLaps, getInstanceBestLap, getSessionTotalTime,
getLeaderboard, getCarLeaderboardPosition, getCarRealTimePosition,
getHasCompletedFlag / setHasCompletedFlag), renderHUD (351),
getRaceText (367), getPracticeQualifyText (157), loadSessions, shutdown
(652), initOnline, initReplay, initGhostcar, RaceTimingServices (all).
They all work on cars — laps, sectors, pits — and wait for the physics
in the window.

## The session's entry: from the splash screen to the first physics step (map, 2026-10-22)

The call order, read from the disassembly (`DisassembleByName`, calls only;
`ghidra_projects/decomp/start_calls.txt`). Each step's body is still to be
read unless a note elsewhere says so.

`SplashScreen::postRender` (0x1401a0e50) → **`Sim::Sim`** (0x140192070):

1. `GameObject`, `CommandManager`, `OptionsManager`, the command queue,
   `INIReader::clearCache`, `DebugTimer`;
2. **`srand(ksGetSystemTime())`** — the C runtime's generator seeded from
   the clock: every later `rand`/`ksRand` differs from session to session;
3. `Sim::createCamera`, `Console`, `ACErrorHandler`, `SharedFileOut`,
   **`PhysicsAvatar::PhysicsAvatar`** (0x140120930), **`SharedMemoryWriter`**,
   the GUI, `SkyBox`, `Sim::initSceneGraph`, …, `WeatherManager`,
   `MicroSectors`, **`RaceManager::RaceManager`**, then
   **`RaceManager::loadSessions`** (0x14013ecb0): reads `cfg/race.ini` and
   takes one of `initReplay` (benchmark / replay), `initOnline`,
   **`initOffline`** (0x14013a6c0);
   **`PhysicsAvatar::PhysicsAvatar`** (0x140120930), read whole: the
   GameObject `PHYSICS_AVATAR`; **`PhysicsEngine::PhysicsEngine`**
   (ksPhysicsAC.md, "PhysicsEngine's constructor"); `occupancy 0`,
   `cpuTimeMS 1`, `physicsLateLoops 0`, `windData` zero, the command queue
   (a concurrent queue of `std::function`), **`PhysicsDriveThread`** over the
   engine, `timeMult 1`, `isPaused` true then false, `temperatureInfo` and
   `temperatureInfoPT` {26, 32}, a critical section, `dynamicTrackStatus` and
   `…PT` {off, grip 1}; handlers: `engine.evOnPreStep` (lambda `ac4834ed` —
   `stepCommandQueue`, docs/research/03-car-at-rest.md),
   `driveThread.evPhysicsStepCompleted` (`0315ffb6`), `engine.evOnFlagEvent`
   (`f40c66b6`), `sim.evOnNewSession` (`5253f544`) — their bodies not read;
   `useMatrixSmoothing` true then false.
4. `PushToPassManager`, `ReplayManager`, the pause menu, the apps (forms),
   `PythonInterface`, the game modes (`DragMode`, `DriftMode`, `TimeAttack`,
   `HotlapMode`, `RaceEvent`), `PluginManager`, `RemoteTelemetryUDP`,
   `ACCameraManager`, `StartingLights`, `UDPCommandListener`, …;
5. **`PhysicsAvatar::startPhysics`** (0x1401223a0, the call at 0x140195213):
   prints `STARTING PHYSICS ENGINE` and starts the drive thread
   (`PhysicsDriveThread::run`, below, prints `RESET PHYSICS TIMER`).

**`RaceManager::initOffline`** (0x14013a6c0), in order: `initLighting`; the
race.ini reader (an encrypted race.ini is decrypted with
`SimpleFileEncrypter`); the sessions (`Session::Session` each);
**`Sim::loadTrack`**; `TrackAvatar::initRespawnPositionSet`; `ksRand` and
**`generateWind`**; the slot count (`getMaxSlotsAvailable`, a critical error
when too few); then per car: `ksRand` (skin choice — `isSkinAvailable`,
`getModelSkins`), **`Sim::addCar`** (docs/functions/ksPhysicsAC.md, "Who calls
it"), `armFirstLap`, `setBallastKG`, `setRestrictor`, `setDriverInfo`, for an
AI car `AIDriver` / `AIDriverDrag` and `setControlsProvider`, a lambda on
the physics thread (`executeOnPhysicsThread`), `setSpawnPositionIndex`;
then `initGhostcar`, `setAllowedTyresOut`, the pit and jump-start penalties,
`RaceTimingServices`, `Sim::applyCustomWeather`, **`setCurrentSession`**,
and **`DynamicTempData`** built with two `ksRand`·`Curve::addValue` pairs,
handed to **`PhysicsEngine::setDynamicTempData`**; `resetCurrentLaps`,
`resetMandatoryPit`.

**The car's skin** (read 2026-11-23; ported as `app/skin_choice`), in
initOffline's car loop before `Sim::addCar`: the skin is `[CAR_n] SKIN`
unless **`RaceManager::isSkinAvailable`** (0x14013ebc0:
`Path::folderExists` 0x140230860 — GetFileAttributesW ≠ −1 with
FILE_ATTRIBUTE_DIRECTORY 0x10 — of `content/cars/<model>/skins/<skin>`)
is false or the name is empty: then `Skin %S not available, selecting
random skin` (printf), **`RaceManager::getModelSkins`** (0x140138c20:
`Path::getFolders` 0x140231260 of `content/cars/<model>/skins/*.*` —
`_wfindfirst64i32`/`_wfindnext64i32`, entries with attrib & 0x10, `.` and
`..` skipped by name, in the find's order); no folders → the name stays.
Otherwise a `map<wstring model, int>` local to initOffline: a model not
in it gets `(int)((float)(longlong)size · ksRand())` (0x14013c5b0
CVTSI2SS, 0x14013c5c4 MULSS, 0x14013c5c8 CVTTSS2SI); skin =
skins[map[model]]; map[model] + 1, back to 0 when ≥ size. So the first
car of a model is random, the next ones of the same model walk the list.
The find's order (NTFS's, or Wine's in the bottle) is not measured: ours
sorts by name. Measured (captures/scene_pp_off): race.ini's
`Racing_Green_Stripe` for lotus_elise_sc → the original drew
`solid_yellow`.

**`RaceManager::loadSessions`** (0x14013ecb0), read 2026-10-22: `cfg/race.ini`
through `INIReaderDocuments` (verbose; missing → `race.ini not found`,
critical error); `[BENCHMARK] ACTIVE` → `Sim::benchmarkMode` (prints
`BENCHMARK MODE`); `[REPLAY] ACTIVE` or benchmark → `initReplay`; else
`[REMOTE] ACTIVE` or `Sim::forceOnline` → `initOnline`; else **`initOffline`**.
Then per car a `RaceStatusCarDesc` and a `RealTimeCarDesc`, and
`leaderboardHistory` sized to the session count (offline: `sessions`;
online: `ACClient::getSessionCount`).

**`initOffline`'s keys, in order** (read 2026-10-22): `[RACE] AI_LEVEL`;
`[HEADER] VERSION`, `[SPECIAL_EVENT] GUID` (an official special event's
encrypted race.ini — `ARUMBA_<guid>`); the whole race.ini printed between
`-----------PRINTING RACE INI-----------` and `END RACE INI`; per
`[SESSION_n]`: `NAME`, `TYPE`, `DURATION_MINUTES`, `LAPS`,
`ADDITITIONAL_LAP` (sic), `STARTING_POSITION`, `SPAWN_SET` (with `[RACE]
CARS`, `STARTING_POSITION`); `[RACE] TRACK`, `CONFIG_TRACK` →
`Sim::loadTrack`; **`[RACE] FIXED_SETUP`** → `fixedSetup = > 0`;
**`[TEMPERATURE] AMBIENT`, `ROAD`** (when the section exists) **written
straight into `sim->physicsAvatar->engine.ambientTemperature` /
`roadTemperature`**; `[WIND] SPEED_KMH_MIN`, `SPEED_KMH_MAX` (each clamped to
[0, 40]), `ksRand(min, max)` → `Speed::fromKMH`, `DIRECTION_DEG` (< 0 →
`ksRand(0, 360)`), stored in `windSettings` {baseDirection, baseSpeed},
`generateWind`; **`engine.lockGearboxAtStartTimeMS = (double)ksRand() ·
1000.0 + 5000.0`** (0x14013c109: CVTSS2SD, MULSD 0x141419700, ADDSD
0x1404abb48, into PhysicsAvatar +0x118 = engine +0xc0); `[RACE] CARS` =
max(1, ·), min with the track's `PIT` slots
(0 → `CANNOT HAVE 0 CARS IN RACE.INI`); `[RACE] MODEL`, `MODEL_CONFIG`; per
car `[CAR_n] MODEL` (`-` = the race's), `MODEL_CONFIG`, `SKIN` (see "The
car's skin" below), `AI_LEVEL`,
`AI_AGGRESSION`, `Sim::addCar`, `armFirstLap`, `BALLAST` (`Setting ballast for
car %d to %f`), `RESTRICTOR`, `DRIVER_NAME`, `NATION_CODE`; an AI car gets,
queued on the physics thread, lambda `88e36c2d` (0x140133e00): `level =
(AI_LEVEL ≠ 0 ? AI_LEVEL · 0.01 · global : global) · 0.01`, `new AIDriver`,
`basePush = clamp(level, 0, 1)`, `aggression`, `AI AGGRESSION: %f`,
`setControlsProvider`; `setSpawnPositionIndex("START", …)`;
**`[RACE] PENALTIES`** < 1 → `setAllowedTyresOut(−1)`, `penaltiesEnabled =
false`, else `2`, true; `JUMP_START_PENALTY` (drive-through with too few
pit laps → teleport); `RaceTimingServices`; `[WEATHER] NAME` →
`applyCustomWeather`; `setCurrentSession(0)`; **`DynamicTempData`**:
`baseAir/baseRoad` = the engine's temperatures, `n = (int)ksRand(4, 10)`,
the curve's points (0, 0) and, for i = 1..n, `(i · 7.2e8 / n, ksRand(−20,
20))` (7.2e8 = 0x4e2ba950), then `setDynamicTempData`; `POWER CLASS INDEX`
printed per car; `resetCurrentLaps`, `resetMandatoryPit`.

**`Sim::loadTrack`** (0x14019a4c0): `new TrackAvatar(sim, track, layout)`,
`addGameObject`, `Sim::track` = it, `playerPitPosition` = the argument; then,
with the game's `audioEngine` (Game +0x148): over
`track->surfacesManager.surfaces` (a `std::map<wstring, SurfaceDef>`, key
order) each pair copied, its `wav` (a wchar array, wcslen) into a wstring;
non-empty → the wav without its last 4 characters (`.wav`; a shorter one
would assign a negative length) → `AudioEngine::addCache("event:/surfaces/"
+ name)` (the call at 0x14019a663). Ported in `Sim::addGameObjects` (after
the track's node, before the car's CarAudioFMOD — the same order of audio
calls).
**`TrackAvatar::TrackAvatar`** (0x1401c5250), the call order: GameObject;
**`Track::Track`** (0x140277100: `ksPhysics`, empty surfaces and time
lines, `worldMatrix` zero, no AI recorder, no DRS manager, `dynamicTrack`
{external false, enabled false, sessionStartGrip 1, baseGrip 1, randomGrip
0.01, gripPerLap 0.1, sessionTransfer 0}, then `Track::initDynamicTrack`
(ksPhysicsAC.md) and `DRSManager`); **`SurfacesManager`** (ksPhysicsAC.md,
"The track's physics surfaces"); the splash messages; `init3D`;
**`initPhysics`** (0x1401ca440, the call at 0x1401c5686 — the physics
meshes, ksPhysicsAC.md); `initDynamicObjects`; **`initRespawnPositionSet`**
for `PIT`, `START`, `TIME_ATTACK`; `initTimeLines`; the ideal line
(`data/ideal_line.ai` or the AI line); `data/lighting.ini` (SUN_PITCH_ANGLE,
SUN_HEADING_ANGLE); `DynamicTrackManager`; `TrackAudio`; `data/data.ini`
`[POSITION]` (LATITUDE, LONGITUDE, GMT, NORD_OFFSET — else `WARNING: TRACK
:: NO POSITION DATA FOUND`); `data/sections.ini`; the `AC_POBJECT` track
objects; `TRACK LENGTH: %f` from the best-lap spline.

### `TrackAvatar` whole (read 2026-11-25; `src/app/track_avatar.{h,cpp}`)

Layout (acs.pdb 0x308): `GameObject`; `idealLine` 0x58; `trackObjects` 0x60;
`info` 0x78 (`TrackInfo`: `length`); `unixName` 0x80; `config` 0xa0 (the
layout); `playerPitPosition` 0xc0; `trackLocation` 0xc8
(`SunPosition::Location`: longitude, latitude (double), gmt (int),
nordOffset (double)); `sim` 0xe8; `model` 0xf0; `physicsTrack` 0xf8
(`Track`); `spawnPositions` 0x240; `surfacesManager` 0x250; `displayList`
0x270; `igPhysicalizePrefix` 0x278; `spacePartitioner` 0x298;
`lollipopCrews` 0x2a0; `physicsStats` 0x2b8 (`TrackPhysicsStats`: objects,
tris, groups); `dynamicObjects` 0x2d0; `dynamicTrackManager` 0x2e8;
`sectorDescriptions` 0x2f0 (`SectorDescription` 0x28: in, out, text).

* **The layout's folders.** `Track::Track` (0x140277100) prints `Creating
  physics track: %S [%S]` (unixName, config) and sets `dataFolder` =
  `content/tracks/<track>` or, with a config, `content/tracks/<track>/<config>`
  (`Track::getDataFolder` 0x1401bbb70 returns it; `TrackAvatar::getDataFolder`
  0x1401c8060 forwards) — the data/ files, ai/ and the ideal line come from
  there. The models ini is `content/tracks/<track>/models.ini`, or
  `models_<config>.ini` (init3D and initDynamicObjects build it alike).
  Measured: ours prints the line as the original's log does for magione
  (`Creating physics track: magione []`).
* **`init3D`** (0x1401c8740): `new Model("TRACK " + unixName)`; one KN5IO;
  system/cfg/track_skins.ini `[FOLDER_n] NAME` while present →
  `content/tracks/<track>/skins/<NAME>` (`ADDED TRACK SKIN OVERRIDE: %S`);
  the models ini: **missing** with a config → `Kunos Simulazioni: CRITICAL
  ERROR` / `ERROR, models_[config].ini file is required and not found in:`
  and `ksGenerateCrash`; missing without one → `Model::load(content/tracks/
  <track>/<track>.kn5)`; present → per `[MODEL_n]` while present:
  `Model::load(content/tracks/<track>/<FILE>)`, `POSITION`, `ROTATION`
  (getFloat3) · 0.017453f (0x3c8ef998); when any rotation component is
  non-zero, the model's **last child** (`children.back()`, whether or not
  this load added one) gets `matrix = XMMatrixMultiply(createFromEuler(rot,
  0), matrix)` — the euler matrix in XMM0–3, the left operand (0x1401c95d8 /
  0x1401c961f); then its M41..M43 = POSITION. Then `GraphicsManager::compile`
  and `sim->trackNode->addChild(model)`. The physics (`processPhysicsNode`)
  reads the meshes' vertices as stored: it does not see these transforms.
* **`initDynamicObjects`** (0x1401c9840), after `initPhysics`: the models
  ini's `[DYNAMIC_OBJECT_n]` while present (11 layouts of the install have
  them: drift, spa, ks_barcelona, ks_black_cat_county, ks_nordschleife);
  `PROBABILITY` (getInt); the main thread's `rand()`: `((float)rand ·
  3.0518509e-05f) · 100.0f < (float)PROBABILITY` (COMISS/JNC) or the section
  is skipped; `MULT` (getFloat2 → getVector2 0x140236300: two wcstok
  tokens) → `count = (int)(((float)rand · k) · ((b + 1.0f) − a) + a)`
  (CVTTSS2SI); per copy: `FILE` loaded with KN5IO; `POS_MODE == "RANDOM"`
  → `RND_POS_CENTER`, `RND_POS_RANGE` (→ `pos_range`), three draws z, y, x,
  each `((float)rand · k) · (r − (−r)) + (−r)`, plus the centre (z and y as
  `rnd + c`, x as `c + rnd`); `VEL_MODE == "RANDOM"` → `RND_VEL_BASE`,
  `RND_VEL_RANGE`, the same three draws; `org_pos = pos`; online
  (`sim->client`) `pos += handshakeServerTimeS · vel` (not ported); compiled,
  `model->addChild(node)`, pushed (`DynamicTrackObject` 0x38: node, pos,
  pos_range, vel, org_pos). A mode other than RANDOM leaves 0. **A FILE that
  does not exist** (drift names 11.kn5 and 12.kn5, absent from the install):
  `KN5IO::load` (0x1402151a0) creates its `KN5: <file>` root, reads the
  failed ifstream anyway — `VERSION=1` (the initial value), `Loading 0
  textures`, 0 materials, `loadBinaryV1` makes one empty `Node` (type 0)
  under the root, and that child is returned: the object exists, moves,
  draws nothing.
* **`update(dt)`** (0x1401cca10): online, each car's lollipop crew's
  visibility from its ping (not ported); then **`updateDynamicObjects`**
  (0x1401ccb30): `pos = dt · vel + pos` per component (MULSS, ADDSS), into
  the node's M41..M43 — no bound, no reset.
* The ctor's **data/data.ini** `[POSITION]` present → LATITUDE, LONGITUDE
  (getFloat widened to double), GMT (getInt), NORD_OFFSET; else `WARNING:
  TRACK :: NO POSITION DATA FOUND`. **data/sections.ini** `[SECTION_n]`
  while present: IN, OUT (getFloat), TEXT. `getSectorDescription(npos)`
  (0x1401c80c0): the first with `in < npos < out`, its text; else "".
  Measured: magione prints the warning and `TRACK LENGTH: 2455.793701`, as
  the original's log.
* Small ones: `getConfig` (0x1401c8020), `getAISpline` (0x1401c8010: the
  recorder's best-lap spline), `getSplineRecorder` (0x1401c82f0),
  `getMaxSlotsAvailable(set)` (0x1401c8090: `spawnPositions[set].size()`),
  `setDynamicGrooveVisibility` (0x1401cca00: the DynamicTrackManager's —
  not ported), `ksRandVec3f(range)` (0x1401cc4e0: z, y, x as above).
  `addPhysicsMesh` (0x1401c78e0) and `getSurfaceDescFromMeshName`
  (0x1401c8300) are ksPhysicsAC.md's "The track's physics surfaces".
* Not ported: `initPitCrew` (0x1401ca630, the pit crews — phase 2),
  `TrackObject` (AC_POBJECT), `DynamicTrackManager`, `TrackAudio`,
  `CameraFacing`, the dtor.

The rand order: the dynamic objects draw inside `Sim::loadTrack`, before
initOffline's `generateWind` and the cars' skin draws; ours draws them right
after `initLighting` (`TrackAvatar::drawDynamicObjects`) and loads their
kn5s with the scene.

**`Sim::addCar`** (0x1401978a0): `new CarAvatar(sim, model, config, skin)`
(0x12a8 bytes), appended to `cars`, spawn indices `PIT` and `START` = its
index, `goToSpawnPosition("PIT")`, the game object added, `evNewCarLoaded`.
**`CarAvatar::CarAvatar`**: GameObject, `CarPhysicsState`, `CarPhysicsInfo`,
two command queues, `CarRaceInfo`, `checkACD`, `initCommon`, `init3D`,
`BackfireParams`, **`initPhysics`**, `PhysicsCarStateProvider`,
`TrackAvatar::getSpawnPosition`, `initCommonPostPhysics`, the console
variables. **`CarAvatar::initPhysics`**: **`Car::Car`** (ksPhysicsAC.md),
the console lines, `RaceEngineer` (front caster, max power/torque, KPI),
`initControls`, the max turbo boost; then, when `content/cars/<car>/
collider.kn5` exists, `LOADING COLLIDER MESH FILE: %S`, `KN5IO::load`, the
mesh = **root->nodes[0]->nodes[0]** (RTTI-cast to Mesh), `makeBodyMatrix(
identity)` and **`Car::initColliderMesh(mesh, matrix)`** (ksPhysicsAC.md),
the mesh compiled with `MESH_COLLIDER_MATERIAL` (a debug view).

**The new session** (read 2026-10-23). `RaceManager::setCurrentSession(0)`
(in initOffline) fires `Sim::evOnNewSession`; two handlers act on the
physics, each by queueing onto the physics thread:

* `PhysicsAvatar`'s (lambda `5253f544`, 0x140121220 — registered in
  PhysicsAvatar's ctor, so first) queues lambda `910a5785` (0x1401213f0):
  `PhysicsAvatar:: SESSION INFO RECEIVED`; `SessionInfo {index, startTimeMS =
  session.startTime, type, timeSecs = durationMinutes · 60 (0x42700000),
  laps}` → **`PhysicsEngine::setSessionInfo`** (0x140264560: the copy, then
  `core->resetCollisions()` — IPhysicsCore +0x0, 0x1402cd570:
  `dJointGroupEmpty(contactGroupDynamic)`, `dJointGroupEmpty(contactGroup)`);
  the `evOnNewSessionPhysics` handlers (`Car::onNewSession` 0x140274c30:
  `isRetired = false`, a black flag cleared with an `evOnFlagEvent`,
  `PerformanceMeter::reset` — none touches the step's state); then
  **`core->setNoCollisionSteps(250)`** (IPhysicsCore +0x98, 0xfa):
  `PhysicsCore::step` skips the collision pass for the next 250 steps.
* `CarAvatar::onNewSession` (0x1400d91c0): `goToSpawnPosition(the current
  session's spawnSet)` — `START` for a race — and, with a physics car,
  lambda `0d49ab5f` (the transponder reset).

`PhysicsEngine::hasSessionStarted(t)` (0x140263c70) = `t + startTimeMS <
physicsTime`; `setCurrentSessionStartTime` (0x140264590) writes
`startTimeMS`.

**`PhysicsAvatar::startPhysics`** (0x1401223a0): `STARTING PHYSICS ENGINE`;
`PhysicsDriveThread::start` unless already started. The first step's
`evOnPreStep` drains the queue in its order: the PIT spawn of `addCar`, the
session lambda, the session's spawn, the transponder reset. Ported:
`PhysicsEngine::onNewSession`, `PhysicsCore::resetCollisions`; `rest_probe`
runs that order (the session from `--race-ini`'s `[SESSION_0]`).

Ported: `physics/session_setup` (`applyRaceIni`: FIXED_SETUP, TEMPERATURE,
the WIND settings without their random draw, PENALTIES).

The open question of 02-measuring-the-original.md (two session starts of the
original differ, a respawn does not) had a candidate here: the clock-seeded
`rand`. Read (2026-10-22):

* **`RaceManager::generateWind`** (0x140137ba0) queues a lambda on the
  physics thread (0x140133ac0): only when `windSettings.baseSpeed`
  (RaceManager +0xb8, from race.ini `[WIND]`) > 0 — `rand()` for the speed
  (`Speed::fromKMH`), `rand() · 2⁻¹⁵ (0x38000100) · 40 − 20` degrees added to
  `baseDirection`, `printf("Generating wind, base …")`, then
  **`PhysicsEngine::setWind(speed, deg)`** (0x1402645a0): `createFromAxisAngle
  ((0,1,0), −deg · 0.017453292)`, `wind.vector` = its row 3 · speed,
  `wind.directionDeg`, `wind.speed`; prints `Setting wind %f kmh direction: %f
  deg`. Without `[WIND]` there is no wind, and no rand drawn.
* **`DynamicTempData`** (ctor 0x140132cd0): `temperatureCurve`,
  `temperatureStartTime` 0, `baseRoad` 26, `baseAir` 26.
  **`PhysicsEngine::setDynamicTempData`** (0x140141210): when `baseAir` is 0,
  `baseAir = max(baseAir, 1)`, `baseRoad = max(baseRoad, 1)`; then copies it
  into `PhysicsEngine::dynamicTemp`. The curve's two random points
  (initOffline) and who reads `dynamicTemp` during the session: not read.
* `rand` callers on the physics side (`RefsTo ksRand / rand`):
  `Suspension::Suspension` (0x1402c08d6: `damageData` +0x4 = ±1 —
  `rand · 3.0518509e-5 · 100 < 50` → −1, else +1; the damage's side),
  `SuspensionStrut::SuspensionStrut`, `SuspensionML::SuspensionML`,
  `Track::initDynamicTrack`, `Car::getPitstopTime`, the AI.

## `SteamInit` (0x1401a7950) — DLC keys

After `SteamAPI_Init` (failure: `ERROR: Steam init failed`) it prints the Steam
name, IDs, sets up the crash guard, then for each DLC asks
`SteamApps()->BIsDlcInstalled(appId)` (ISteamApps vtable slot +0x38) and, when
true, registers the DLC's key twice: `KN5IO::addDLCKey(key)` (kn5 gate,
KunosSim.md) and `FolderEncrypter::keys.push_back(key)` (data.acd header gate,
ksCommon.md). The pairs, as immediates in the code:

| DLC app id | key | | DLC app id | key |
|---|---|---|---|---|
| 347990 (0x54f56) | 673425 (0xa4691) | | 509350 (0x7c5a6) | 313233 (0x4c791) |
| 404430 (0x62bce) | 912125 (0xdeafd) | | 526060 | 919969 |
| 423630 (0x676ce) | 781233 (0xbebb1) | | 540710 | 835647 |
| 467980 (0x7240c) | 243591 (0x3b787) | | 540711 | 591346 |
| 493190 (0x78686) | 743221 (0xb5735) | | 619680 | 517311 |
| | | | 675590 | 912346 |

(Extracted with `grep` over `ghidra_projects/decomp/steaminit.c`: the
`(plVar3,0x…)` argument and the following `addDLCKey(0x…)`.) These are exactly
the eleven non-zero keys found in kn5 headers. Our engine has no Steamworks: it
takes "installed" from the Steam client's own record — a `dlcappid` under
`InstalledDepots` in `steamapps/appmanifest_244210.acf` (all eleven are there in
this install).

## `SharedMemoryWriter` — the acpmf pages

Layouts: docs/reference/shared-memory.md (acs.pdb). Decompilation:
`ghidra_projects/decomp/shm.c`. Methods: ctor 0x140185430,
`initSharedMemory` 0x140185f70, `update(float)` 0x140186230 (a GameObject:
once per graphics frame), `updatePhysics(const double&)` 0x140186ef0,
`writeStatic` 0x1401877c0.

### Setup (ctor, `initSharedMemory`)

Three mappings, in this order: `Local\acpmf_static` (index 0),
`Local\acpmf_graphics` (1), `Local\acpmf_physics` (2) —
`CreateFileMappingW(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, 0x250,
name)` and `MapViewOfFile(h, FILE_MAP_ALL_ACCESS, 0, 0, 0x250)` for **all
three, 0x250 bytes each** (the size of the physics page). Failure: a message
box `CreateFileMapping failed` / `MapViewOfFile failed`, and the log line
`ERROR: SharedMemoryWriter :: ERROR initializing shared memory`. Then the ctor
subscribes `updatePhysics` to `Event<OnPhysicsStepCompleted>` and a handler to
`Event<OnNewCarLoadedEvent>`, and reads `cfg/race.ini` `[SESSION_0]
SPAWN_SET` (== `HOTLAP_START` → `hotlapMode`).

### `updatePhysics` (0x140186ef0) — once per physics step

Called through a lambda on `OnPhysicsStepCompleted` (0x140185f20), i.e. on the
physics thread, once per 3 ms step. Nothing happens without a car. **The first
300 calls only count** (`sharedMemories[2].nullCounts < 300`). After that,
every call:

1. builds the page in a local `SPageFilePhysics` (`memset` 0x250);
2. `packetId = sharedMemories[2].packetId++` (the value before the increment —
   +1 per step);
3. fills the fields (table below);
4. copies the 0x250 bytes into the mapping with plain 8-byte moves,
   front to back. **Not atomic**: a reader can see a page half of one step and
   half of the next. `packetId` is the first 8 bytes written.

| field (offset) | source |
|---|---|
| `packetId` 0x0 | the counter above |
| `gas` 0x4, `brake` 0x8 | `car->controls.gas`, `.brake` |
| `fuel` 0xc | `(float)car->fuel` (a double) |
| `gear` 0x10 | `drivetrain.currentGear` (raw) |
| `rpms` 0x14 | `(int)Drivetrain::getEngineRPM()` (truncated) |
| `steerAngle` 0x18 | `car->controls.steer` |
| `speedKmh` 0x1c | `Car::getSpeed() * 3.6f` (`__real@40666666`) |
| `velocity` 0x20 | `Car::getVelocity()` |
| `accG` 0x2c | `car->accG` |
| per wheel i (4×): `wheelSlip` 0x38, `wheelLoad` 0x48, `wheelsPressure` 0x58, `wheelAngularSpeed` 0x68, `tyreDirtyLevel` 0x88, `camberRAD` 0xa8 | `tyres[i].status` fields at −0x44, −0x6c, −0x10, −0x5c, −0x30, −0x68 from `status.lastTempIMO` (0x70 in `TyreStatus`): `ndSlip` 0x2c, `load` 0x4, `pressureDynamic` 0x60, `angularVelocity` 0x14, `dirtyLevel` 0x40, `camberRAD` 0x8 |
| `tyreWear` 0x78 | `tyres[i].modelData.wearCurve.getValue((float)status.<double at −8>) * 100.0f` |
| `tyreCoreTemperature` 0x98 | `tyres[i].thermalModel.coreTemp` |
| `suspensionTravel` 0xb8 | `suspensions[i]->getStatus().travel` (vtable +0x48, `SuspensionStatus` +0) minus `physicsInfo.bumpStopsDn[i]` (writer +0x140+4i = `physicsInfo` (+0xc8) +0x78); `physicsInfo` is a copy of `CarAvatar::physicsInfo` taken on `OnNewCarLoadedEvent` (lambda 0x140185d70). That `bumpStopsDn` is the suspension's own (negated `BUMPSTOP_DN`): measured, the static page's `suspensionMaxTravel = bumpStopsUp − bumpStopsDn` is 0.08 / 0.12 for lotus_elise_sc's 0.02/0.06, 0.05/0.07 |
| `carDamage` 0xe0 [0..3] | the car's float array at +0x3de0; [4] = `damageZoneLevel[4]` |
| `brakeTemp` 0x15c | `brakeSystem.discs[i].t` |
| `tyreTempI/M/O` 0x170/0x180/0x190 | `TyreThermalModel::getIMO` |
| `tyreContactPoint` 0x1a4, `tyreContactNormal` 0x1d4, `tyreContactHeading` 0x204 | `tyres[i].contactPoint`, `.contactNormal`, `.roadHeading` |
| `heading` 0xd0, `pitch` 0xd4, `roll` 0xd8 | from `body->getWorldMatrix()`: `pitch = asinf(clamp(M32, -1, 1))`; if `M12 == 0 && M22 == 0`: `heading = 0`, `roll = atan2f(M21, M11)`; else `heading = atan2f(-M31, M33)`, `roll = atan2f(-M12, M22)` |
| `drs` 0xc8 | `1.0f` if DRS present and active, else 0 |
| `tc` 0xcc | `tractionControl.slipRatioLimit` if TC active, else 0 |
| `abs` 0xfc | `abs.slipRatioLimit` if present and active, else 0 |
| `cgHeight` 0xdc | `Car::getCGHeight()` |
| `numberOfTyresOut` 0xf4 | `lapInvalidator->currentTyresOut` |
| `pitLimiterOn` 0xf8 | `speedLimiter.isLimiting` |
| `kersCharge` 0x100, `kersInput` 0x104, `kersCurrentKJ` 0x150 | ERS present: `ers.charge` (as float), `ers.input`, `ers.currentJ * 0.001f`; else KERS present: `kers.charge`, `kers.input`, `kers.currentJ * 0.001f`; else 0 |
| `autoShifterOn` 0x108 | `autoShift.isActive` |
| `rideHeight` 0x10c | `avatar->physicsState.rideHeight[0..1]` — **a per-frame value**: `PhysicsAvatar::onPhysicsStepCompleted` (0x1401221a0) fills `currentStates` with `Car::getPhysicsState` every step, but `CarAvatar::physicsState` takes it in `setNewPhysicsState` from `CarAvatar::update`, once per graphics frame. `getPhysicsState`: speed ≥ 2.0f or `setupManager.minimumHeight_m` ≤ 0 → `computeRideHeight(i, groundPlane)` (0x14026fc90) for i = 0, 1; else `RaceEngineer::evalFrontRideHeight` / `evalRearRideHeight`. Not ported |
| `turboBoost` 0x114 | `drivetrain.acEngine.status.turboBoost` |
| `ballast` 0x118, `airDensity` 0x11c | `car->ballastKG`, `aeroMap.airDensity` |
| `airTemp` 0x120, `roadTemp` 0x124 | `ksPhysics->ambientTemperature`, `->roadTemperature` |
| `localAngularVel` 0x128 | `Car::getLocalAngularVelocity()` |
| `finalFF` 0x134 | `Car::getFinalFF()` |
| `performanceMeter` 0x138 | `(float)performanceMeter.getCurrentSplit().t` |
| **`engineBrake` 0x13c** | **`avatar->currentERSPowerIndex`** (the field's name and its source disagree — that is the code) |
| `ersRecoveryLevel` 0x140, `ersPowerLevel` 0x144, `ersHeatCharging` 0x148, `ersIsCharging` 0x14c | only with ERS: `avatar->currentERSNormalizedRecharge`, `getERSPower().first`, `currentERSRecovery != 0`, `physicsState.kersIsCharging`; else 0 |
| `drsAvailable` 0x154, `drsEnabled` 0x158 | DRS present: `drs.isAvailable`, `drs.isActive`; else 0 |
| `clutch` 0x16c | `car->controls.clutch` |
| `isAIControlled` 0x1a0 | the controls provider is an `AIDriver` (`dynamic_cast`) |
| `brakeBias` 0x234 | `BrakeSystem::getFrontBias()` |
| `localVelocity` 0x238 | `Car::getLocalVelocity()` |
| `P2PActivations` 0x244, `P2PStatus` 0x248 | only when `p2p.enabled`: `avatar->physicsState.p2pActivations`, `.p2pStatus`; else 0 |
| `currentMaxRpm` 0x24c | `avatar->physicsState.limiterRPM` — per frame like `rideHeight`; `getPhysicsState` takes ACEngine vfunc +0x8, `getLimiterRPM` |

What this means for measuring: the physics page is a **per-step** record (one
`packetId` per 3 ms step), so a reader that polls fast enough sees every step;
a reader must re-check `packetId` after copying to reject torn pages — and
two identical copies in a row are not enough: under Wine the physics thread
can be pre-empted inside the copy, leaving a half-written page for a while
(hundreds of torn packets in `captures/orig_respawn8x`). `ac_shm_log` keeps,
for packet N, the latest copy after which `packetId` still reads N, and
writes it when N+1 appears (03-car-at-rest.md, twentieth pass); the
first 0.9 s of a session are not published.

### `update(float)` (0x140186230) — graphics, once per frame

Calls `writeStatic` first. Then the first 30 frames (`nullCounts < 0x1e`) only
record the car's position; after that the graphics page is built in a local
(`memset` 0x130) and copied in. **`packetId` is incremented twice per frame**
(once at the start, once when it is stored), so the graphics page's
`packetId` goes up by 2 per frame. Fields: not taken down yet.

### `writeStatic` (0x1401877c0) — once

When there is an avatar and a car and `staticWrote` is false: builds the
static page (`memset` 0x2ac), `smVersion = L"1.7"`, …, sets `staticWrote` and
copies **0x2ac bytes into the 0x250-byte mapping** — it does not fault only
because the view is backed by a whole 4 KiB page. A reader has to map the
section with size 0 (all of it) and may then read 0x2ac bytes.

## CarAvatar's queued calls (read 2026-11-25; `src/app/car_avatar.cpp`)

Each of these returns at once without a physics car, and otherwise queues a
lambda with `PhysicsAvatar::executeOnPhysicsThread` (decompiled whole into
ghidra_projects/decomp/caravatar_lambdas.c); the lambda's Car field is
named by its acs.pdb offset.

| CarAvatar method | address | lambda | on the physics thread |
|---|---|---|---|
| `setControlsLock(b)` | 0x1400d9f00 | fcfb54b1 | `Car::lockControls(b)` |
| `setControlsProvider(p)` | 0x1400d9f90 | da14ae35 | `Car::setControllerProvider(p)` |
| `lockControlsUntilTime(t, s, pits)` | 0x1400d8e20 | 82079022 | pits: `lockControlsUntil(getPitstopTime(…).total · 1000 + t, s)`, car 0 a main-thread message (not ported); else `lockControlsUntil(t, s)` |
| `forcePosition(m)` | 0x1400d2f30 | 08739c0c | first, on the main thread, car 0's `sim->pitStop->state = Undefined`; then `forceRotation(−row 3)`, `forcePosition(row 4, true)`, `setDamageLevel(0)`, `resetSuspensionDamageLevel` (ported: `physics::forceSpawnPosition`) |
| `goToSpawnPosition(set)` | 0x1400d3ae0 | — | main thread: `goToSpawnPosition %S`, `TrackAvatar::getSpawnPosition(set, raceInfo index)`, `fuelLapEvaluator.setIgnoreLap(true)` (not ported), `forcePosition` |
| `armFirstLap` | 0x1400d2300 | b580276a | `transponder.armFirstLap()` |
| `resetTimeTransponder` | 0x1400d9b70 | 0d49ab5f | `transponder.reset()` (also `onNewSession`'s) |
| `setAbsEnabled(on, present)` | 0x1400d9bc0 | e474c10f | `abs.isActive` (+0x959) = on; with present `abs.isPresent` (+0x958) too |
| `setTcEnabled(on, present)` | 0x1400da950 | c20ca043 | the same on `tractionControl` (+0xa01, +0xa00) |
| `cycleAbsMode(dir)` | 0x1400d2850 | d71a477d | main thread reads `abs.isPresent`: false → SystemMessage "ABS" "Not available" (eABS); else `if isPresent: ABS::cycleMode(dir)` |
| `cycleTcMode(dir)` | 0x1400d2d60 | d9dfe53a | the same for TC (`TractionControl::cycleMode`) |
| `setStabilityControl(v)` | 0x1400da8c0 | d8d0fc56 | `stabilityControl.gain` (+0x34f0) = `0 < v ? v : 0` |
| `setAutoBlip(on)` | 0x1400d9c50 | 61f776a6 | `autoBlip.isActive` (+0x3340); off with `drivetrain.isShifterSupported` (+0x7d8) → `drivetrain.autoCutOffTime` (+0x8e0) = 0 |
| `setAutoShifter(on)` | 0x1400d9d50 | ab7cdad9 | `autoShift.isActive` (+0x33e8); the provider's vtable +0x38 (`onAutoShifterChanged`) |
| `setHeadlights(on)` | 0x1400da340 | 365270ae | `lightsOn` (+0x3c7c) |
| `setGentleStop(on)` | 0x1400da280 | a23e8c24 | `isGentleStopping` (+0x3a81): `Car::step` then gas 0, brake 0.2f (0x3e4ccccd, 0x140276140) |
| `setUserFFGain(g)` | 0x1400dad50 | 36e9a2bd | CarAvatar's `userFFGain` on the main thread; `Car::userFFGain` (+0xec, 1.0 from Car::Car) |
| `modifyUserFFGain(d)` | 0x1400d90f0 | e01e7b5c | d ≠ 0: `clamp(d + gain, 0, 200.0f)` (0x43480000) both sides; returns the gain |
| `setFFMult(v)` | 0x1400da160 | f9335739 | `Car::ffMult` (+0x1e4: 0.003 from Car::Car, car.ini `[CONTROLS] FFMULT · 0.001f` in initCarData) |
| `setTyreCompound(t, i)` | 0x1400dabd0 | 6045af83 | `Changing Car:%u  tyre:%d  compoundindex:%d`, `Tyre::setCompound(i)` |
| `setBallastKG(kg)` | 0x1400d9de0 | 2ac618b7 | `Setting ballast for car %d to %f Kg`, `Car::setBallastKG` (0x1402759e0: the field) |
| `setRestrictor(v)` | 0x1400da6b0 | 4c6ff5ab | `Setting restrictor for car %d at: %f`, `Car::setRestrictor` (0x140275d10: v · 0.0025f (0x3b23d70a), clamped to [0, 1], NaN → 1, into `acEngine.restrictor`) |

Not ported yet (their physics is not): `cycleEngineBrake` (56e00bcf →
`Engine::setCoastSettings` 0x140288010 on gasCoastOffsetCurve), the ERS
cycles (`cycleERSPower` +0x3768, `cycleERSRecovery` +0x377c ← int · 0.1f,
`cycleERSHeatCharging` +0x3788), `setDamageLevel` (`Car::setDamageLevel`),
`setBlackFlag`, `resetPenalty` (PenaltyManager +0x3a38), `setP2PActivations`
(+0x584), `setP2PStartingActivations`, `setDriverInfo` (the telemetry's
driver name, Car +0x3260 inside `telemetry`), `setFrontBias` (BrakeSystem
+0x2ca0's lambda 6daa985b), the replay hooks.

**The getters** (read the physics car from the main thread, mid-step, as the
original does; 0/false without one, the network car's provider not ported):
`getBallastKG` (0x1400d3110), `getFFMult` (0x1400d3490),
`getStabilityControl` (0x1400d37b0: gain), `getRestrictor` (0x1400d3600 →
`Car::getRestrictor` 0x140272140: `roundf(acEngine.restrictor · 400.0f)`,
0x1404b374c), `isAbsAvailable` / `isAbsEnabled` (isActive && isPresent) /
`isTcAvailable` / `isTcEnabled` / `isTcInAction` (0x1400d8a90..0x1400d8de0),
`isAbsInAction` (0x1400d8ae0: `0.1f < physicsState.brake` and some tyre's
absOverride ≠ 1), `getABSMode` / `getTCMode` (0x1400d3050 / 0x1400d3820 →
`getCurrentMode` 0x14028ebc0 / 0x14028f9b0: inactive {0, 0}; a CURVE {mode +
1, count}; else {1, 1}), `getWingAngle(i)` (0x1400d3aa0: `hasController ?
inputAngle : angle`), `isCurrentLapValid` (0x1400d8b50: not in a replay and
`transponder.getCuts() == 0`), `getActiveDriverModel` (0x1400d30b0),
`getRoadDirection` (0x1400d3630: `Spline::getSplineDirection` 0x1401ee1d0 of
the best-lap spline at the body's translation — fewer than 2 points → 0;
`i = closestPointIndex`, `j = wrapIndex(i + 1)`, j == i → i − 1; `p[j] −
p[i]` normalised with `((dy² + dx²) + dz²)`, SQRTSS, 1/len), `isVisible` /
`setVisible` (0x1400d8e00 / 0x1400dade0: bodyTransform's isActive; set also
each suspension avatar's sus (vtable +0x10, `getSusTransform` 0x1401b3820)
and wheel (+8, `getWheelTransform` 0x1401b3830) transforms),
`getGraphicsOffset` / `setGraphicsOffset` / `setGraphicsPitchRotation`. The
body matrix moved from PhysicsSession into `CarAvatar::bodyMatrix`.
`getScreenName` (0x1400d36a0: `Car::screenName` — car.ini `[INFO]
SCREEN_NAME` in initCarData — else `"REMOTE_CAR"`), `getPackerRange(i)`
(0x1400d3540: ISuspension +0x68, `Suspension::getPackerRange` 0x14029cf60
`MOVSS XMM0,[RCX+0x2c]`), `getAILapsToComplete` (0x1400d3090: −1 from
Car::Car), `isRequestingPitStop` (0x1400d8d70), `hasPenalty` (0x1400d3b70:
`penaltyTime > 0 ? penaltyTimeAccumulator : 0`), `isMinSpeedPenaltyClear
Disabled` (0x1400d8d40) — the Car fields with Car::Car's values; their
writers (pit stop request, AI, PenaltyManager) are not ported.
`checkACD` (0x1400d2400, the first call of CarAvatar's ctor): when data/
has files and data.acd exists, each through `FolderEncrypter::check`
(0x14023ba90): `Checking encryption on data file: %S file:%S agains:%S`;
not in the archive → `FILE DOES NOT EXISTS IN DATA`; equal → `ok`; else
`CHECK FAILED. Size real: %d  encrypted:%d`, and at the first differing
character i `DIFFERENCE AT:%d`, `REAL:\n%S`, `ENCR:\n%S` from `i − 10 < 1 ?
0 : i − 10` (the window's end clamp not read). No car of the install has
both, so the original prints nothing.
Not ported: `getKmPerLiter` (FuelLapEvaluator), `getEdlOutLevel` /
`isEdlEnabled` (EDL).

**The tyre compounds** (read 2026-11-25). `Tyre::setCompound(i)`
(0x1402834e0), after copying the def: `currentCompoundIndex = i`,
`status.dirtyLevel = 0`, `status.virtualKM = 0`, `TyreThermalModel::reset`,
`Tyre::reset`, then `car->evOnTyreCompoundChanged({tyre index, i})` (ours
lacked the resets and the event; orig_case3 stays byte-identical with
them). `Tyre::initCompounds` (0x140280800): with `[HEADER] VERSION > 3`
`SHORT_NAME` is read and the def's **name becomes `NAME (SHORT)`**, printed
`LOADING TYRE COMPOUND %S`; the wear curve's lowest point (from 100,
strictly below) is printed `MAX WEAR AT: %f vKM , mult %f` **and stored as
the compound's `modelData.maxWearKM` / `maxWearMult`** (the loop's locals
sit at TyreModelData +0x1f0 / +0x1f4 of the def being built, its wearCurve
at +0x58) — so `Car::getPhysicsState`'s `wear` is `min(virtualKM /
maxWearKM, 1)`, not −1 as this file said before. `Car::Car`: when the four
tyres' compound counts agree, tyres[0]'s names into `tyreCompounds`, each
printed `TYRE COMPOUND: %S`; else `ERROR: Tyre compound count does not
match!` (measured: ours prints `TYRE COMPOUND: Street (ST)` / `Semislicks
(SM)` as the original's log). CarAvatar's handler on the event pushes into
`chTyreCompound`; `updateFromChannels` pops it after the laps and splits:
`currentTyreCompoundIndex[tyre] = compound` and its own
`evOnTyreCompoundChanged({tyre, compound, physicsInfo.tyreCompounds
[compound]})`. Ours applies the setup screen's compound before the handler
exists (PhysicsSession::create), so the indices are taken from the tyres
once when the CarAvatar is attached. Getters: `getTyreCompoundIndex`,
`getTyreCompound(i, current)` (current → `tyreCompounds[index]`; else
compound i's `shortName` +0x28), `getCurrentCompoundIdealPressure` /
`StaticPressure` (car 0: `(int)` modelData.idealPressure (def +0x94) /
pressureStatic (+0x358)).

**Spline distances**: `getDistancesOnSpline(other, &ahead, &behind)`
(0x1400d3330) and `getTimeDifferenceOnSpline(other)` (0x1400d3860): the
normalized positions' differences, below 0 + 1.0f, times the best-lap
spline's length; the time: `behind ≤ ahead` → `−(behind / other's speed)`,
else `ahead / own speed`, a speed ≤ 0.1f (0x1414196e0) taken as 0.1f, then
· 1000.0f (0x141419720) widened to double.

**Front bias** `setFrontBias(dir)` (0x1400da1f0, lambda 6daa985b) →
`BrakeSystem::setManualFrontBias` (0x14028e5d0): with `hasCockpitBias`;
`biasOverride == −1` first takes `frontBias`; `v = (float)dir · biasStep +
biasOverride`; `v > limitUp` → limitUp, `v ≥ limitDown` → v, else (NaN too)
limitDown. **Slip stream** `setSlipStreamEffects(receive, speed)`
(0x1400da740, a jump to `Car::setSlipStreamEffects` 0x140275d40 with a
physics car): `Car::setSlipStreamEffects: receive:%f speed_factor:%f`,
`slipStreamEffectGain = 1.0`, `slipStream.speedFactor = speed · 0.5f`
(DrivingAssistManager: car 0's `(max(SLIPSTREAM, 1), 1)` — measured: the
line as the original's). Small getters: `getAutoBlip`, `getAutoShifter`,
`getControlsProvider`, `getSetupManager`, `getTimeTransponder`.

`setSpawnPositionIndex(set, i)` (0x1400da760): `"PIT"` with a physics car →
`pitPosition = getSpawnPosition("PIT", i)` and the same written straight
into `physics->pitPosition` (Car +0x3a90) from the main thread; then
`CarRaceInfo::setSpawnPositionIndex`. `isInSpawnPosition(set)` (0x1400d8c40):
the track avatar found by RTTI among the Sim's game objects; `|physicsState.
worldMatrix row 4 − spawn row 4| < 1.0f` (`((dy² + dx²) + dz²)`, the root
skipped at 0). `ABS::cycleMode` (0x14028eae0) and `TractionControl::
cycleMode` (0x14028f8e0) are the same code on each one's fields: not
present → nothing; an empty CURVE toggles `isActive`; off → on at mode
`count − 1` (dir < 1) or 0; on, dir > 0: `(mode + 1) % count` (unsigned),
0 → off; on, dir ≤ 0: mode 0 → off, else mode − 1; then `slipRatioLimit =
valueCurve.getValue((float)mode)`.

## `PhysicsAvatar` — the physics' game object and its snapshot (read 2026-11-25)

Ported: `src/app/physics_avatar.{h,cpp}`, `physics_drive_thread.{h,cpp}`,
`concurrent_queue.h`, `sim.h` (Sim's channel). Layout (acs.pdb, 0x498): the
`GameObject`; `engine` +0x58; `evOnStepCompleted` +0x2d0; `evOnFlagEvent`
+0x2e8; `occupancy` +0x300; `cpuTimeMS` +0x304; `useMatrixSmoothing` +0x308;
`physicsLateLoops` +0x30c; `windData` +0x310 (`WindData`: `speed`,
`directionDEG`); `commandQueue` +0x318 (a `concurrent_queue<std::function>`);
`driveThread` +0x340; `timeMult` +0x3f8; `isPaused` +0x3fc; `sim` +0x400;
`temperatureInfo` +0x408 and `temperatureInfoPT` +0x410 (`TemperatureInfo`:
ambient, road); `mutex` +0x418; `currentStates` +0x440; `wingStates` +0x458;
`dynamicTrackStatus` +0x470 and `…PT` +0x478 (`enabled`, `currentGripLevel`);
`penaltyRecords` +0x480.

* **The two threads.** `PT` fields belong to the physics thread, the others
  to the main thread; the only shared data are `currentStates`, `wingStates`
  and `dynamicTrackStatusPT` under `mutex`, and the two queues.
* **`executeOnPhysicsThread`** (0x140121f20): `_Internal_push` into
  `commandQueue`. **`stepCommandQueue`** (0x1401223e0), the ctor's
  `evOnPreStep` handler (lambda ac4834ed): `_Internal_pop_if_present` until it
  fails, each function called — one pushed during the drain runs in it.
* **`onPhysicsStepCompleted`** (0x1401221a0), the drive thread's
  `evPhysicsStepCompleted` handler (lambda 0315ffb6), after every step:
  `updateCrossThreadValues`; under the mutex
  `PhysicsEngine::getPhysicsStates(currentStates, wingStates)` and
  `dynamicTrackStatusPT = {track.dynamicTrack.enabled || isExternal,
  track.dynamicGripLevel}`; then `DRSManager::wasRaceSwitchedOn(car 0)` → a
  main-thread lambda (8769fcaf: system message "DRS available for overtake",
  "RACE CONTROL"); then `evOnStepCompleted({physicsTime, &currentStates})`.
* **`updateCrossThreadValues`** (0x1401228a0): engine ambient/road ≠
  `temperatureInfoPT` → PT takes them and a main-thread lambda (ff490ca0,
  0x140121b10) writes `temperatureInfo` (+0x408, +0x40c). Engine wind
  direction or speed ≠ **`windData`** (the main thread's copy) → a main-thread
  lambda (11151673, 0x140121a60) writes `windData.directionDEG` (+0x314) and
  `windData.speed = Speed::Speed(speed)` (0x140239990: `MOVSS [RCX],XMM1` —
  the value itself). Until the main thread has run one, every step posts
  another.
* **`update(dt)`** (0x140122480), once per frame, unless `isPaused`:
  `physicsLateLoops`, `occupancy`, `cpuTimeMS` from the drive thread's atomics;
  under the mutex copies of `currentStates`, `wingStates`, and
  `dynamicTrackStatus = …PT`; with `useMatrixSmoothing` and `timeScale ≤ 1`
  each state's matrices through `getTimeCorrectedMatrix` (0x140121fd0) —
  `useMatrixSmoothing` is set true then false in the ctor and no other writer
  was found (physengine_all.c), so that branch is never reached and is not
  ported (its time source, a double at `GameObject`-relative +0x18, not
  established); then, when the copy's count equals `sim->cars`' count,
  `CarAvatar::setNewPhysicsState(state[i], dt)` and `car->wingsStatus =
  wings[i]` for each car in order.
* **`startPhysics`** (0x1401223a0): `STARTING PHYSICS ENGINE`, then
  `driveThread.start()` unless `hasStarted`. **`pausePhysics(p)`**
  (0x140122300): `isPaused = p`; false → `driveThread.start()` (which, started,
  only clears its `isPaused`); true → `driveThread.isPaused = true`.
  **`shutdown`** (0x140122360): `driveThread.stop()` if started,
  `DirectInput::cleanup` if `useDirectInput`. **`render`** (0x140122320):
  paused with DirectInput → `forceFF(0)`. `setAllowedTyresOut` (0x140122350):
  `engine.allowedTyresOut`. `getTemperatureInfo`, `getDynamicTrackStatus`:
  the main thread's copies.
* **Lambda 5253f544** (`sim.evOnNewSession`) → `executeOnPhysicsThread(lambda
  910a5785)`: `PhysicsAvatar:: SESSION INFO RECEIVED`; `SessionInfo{index,
  startTimeMS = newSession.startTime, type, timeSecs = durationMinutes ·
  60.0f (0x42700000), laps}` → `PhysicsEngine::setSessionInfo`;
  `evOnNewSessionPhysics`; core vtable +0x98 with 250. Ours applies the first
  session in `PhysicsSession::create` (not as a handler) — moving it is the
  RaceManager batch's.
* **Lambda f40c66b6** (`engine.evOnFlagEvent`) → main-thread lambda 183286ed
  → `evOnFlagEvent`: the flags are not ported.

### `Sim::executeOnMainThread` (0x140199240) and its drain

`_Internal_push` into `Sim::chFunctions` (+0x288, a `BufferedChannel`).
`Sim::update` (0x14019ef90) pops until empty after counting the connected
cars and before `CarNodeSorter::sort`.

### `Sim::update` (0x14019ef90) whole — ported 2026-12-08

`ghidra_projects/disasm_sim_update.txt`, `decomp/sim_all.c`. The ACS_SIM
node's update, in order:

1. `benchmarkMode` (the global 0x141559c12, 0x14019efd8) →
   `game->gui->isActive` (+0x180, +0x8) = false, every frame.
2. `connectedCarsCount` (+0x1fc) = 0, +1 per `cars` entry with
   `CarAvatar::isConnected` (0x1400d8b40).
3. `chFunctions` drained (below).
4. `CarNodeSorter::sort(carsNode)` (0x14006be30) — ported (below,
   "CarNodeSorter").
5. The console (+0x228) by its first byte (visible): hidden → car 0's
   controls provider, when there is one, gets `keyboardEnabled` (+0x13)
   true if it was false; visible → false if it was true. Then
   `Node::setActive(cameraManager, !visible)` (0x14019f1d3).
6. `stepPhysicsEvent` (0x14019f1db).
7. FormRenderStats (+0x258), `a` = dt clamped to [0, 1] (COMISS with 1.0f
   0x1414196f0, then 0; NaN → 0):
   `simulationOccupancy = ((float)physicsAvatar->occupancy − old) · a +
   old` (CVTDQ2PS, SUBSS, MULSS, ADDSS); `cpuTime = ((float)((game->
   stats.cpuTime / (double)(dt · 1000.0f)) · 100.0) − old) · a + old`
   (0x141419720 = 1000.0f, 0x1404ad318 = 100.0, CVTPD2PS). The new
   occupancy ≥ 99.0f (0x1404d967c) → `SystemMessage::addMessage("WARNING",
   L"CPU OCCUPANCY > 99% " (0x1404d8690), eDefault)` every frame it holds.
   `renderAudioTime = (float)game->stats.renderAudioTime`; `physicsLate =
   (float)min(physicsAvatar->physicsLateLoops (+0x30c), 10000)`.
8. The listener block (below), then `getPerformanceStats`: its
   `updateCpuUsage` (+0x18) → `fmodUpdateUsage` (+0x1c8). With
   `audioPerformanceSpew` (+0x202; its writer not found) two lines: the
   CHANNELS line (0x1404d86c0) through `swprintf` to `OutputDebugStringW`,
   and L"Audio performance stats|%d|%f|%f|%f|%f|%f|%f|%f" (0x1404d87d0)
   through `printf("%S\n")` — numChannels, commandQueueUsage,
   commandQueueStallTime, handleUsage, handleStallTime,
   `game->stats.renderAudioTime`, dspCpuUsage, updateCpuUsage.
9. `changingCameraTrigger` (+0x270, `Trigger::ignoreSubsequentTrue`
   0x14023b3a0) on car 0's `physicsState.actionsState` bit 5
   (ChangingCamera): on the press, the first of the Sim's children that
   `__RTDynamicCast`s to ACCameraManager gets `setMode(eCockpit, false,
   false)` (0x1400340d0) — what F1 does.
10. The ReplayManager's first byte set → `updatePlayState(dt)`
    (0x14015b9a0) — not ported.

**GameStats** (Game +0x150, acs.pdb 0x28), written by `Game::onIdle`
(0x140242730) from `ksGetQPTTime` (ms): t0 before `Game::update`; t1 after
it and evOnPostUpdate → `updateTime` (+0x8, 0x140242860); t2 after
`beginScene` and `Game::render` → `renderTime` (+0x18, 0x1402428d8); t3
after `GUI::render`, `renderHUD` and evOnPostGui → `cpuTime` (+0x0, t3 −
t0, 0x140242983) and `renderHUDTime` (+0x10, t3 − t2, 0x140242991); t4 / t5
around `renderAudio` and `AudioEngine::update` → `renderAudioTime` (+0x20,
`(double)(float)(t5 − t4)`, 0x140242a1a). Game::Game zeroes them.

Ours: `Sim::update` (src/app/sim.cpp), `Sim::setModeCockpit` (shared with
F1), `Sim::RenderStats` (the form's figures; the form is not ported),
`ksgame::Game::stats` filled in main.cpp's frame. Checked: the app runs a
session to a screenshot unchanged; the CPU warning, the change-camera
action and the benchmark's GUI switch are not exercised by a test.

### CarNodeSorter — ported 2026-12-08

acs.pdb: 0xf8 bytes, a `Node` (0x0–0xe0), `std::map<Node*, CarAvatar*>
cars` 0xe0, `Sim* sim` 0xf0. Sim::initSceneGraph makes it as "CARS"
(`Sim::carsNode`). Decompilation: `ghidra_projects/decomp/carnodesorter.c`;
the comparison from the disassembly of `_Insertion_sort1` (0x14006b2e0).

* **ctor** (0x14006bb60): `Node(name)`, the map empty, `sim`.
* **`addCar(node, car)`** (0x14006bdf0): `addChild(node)` (vtable +8), then
  `cars[node] = car`. Called by `CarAvatar::init3D` (0x1400d3b90) with the
  car's CARNODE.
* **`sort()`** (0x14006be30), from `Sim::update` after the main-thread
  functions: `idx = sim->cameraManager->currentGlobalCameraIndex` (+0xdc);
  for each child in `nodes` order, `cars[child]` (`operator[]`: a missing
  key is inserted null and then dereferenced — every child comes through
  addCar), `child->priority` (+0xb0) = 10 when `CarAvatar::getGuid`
  (0x1400d3500, guid +0x1158) equals `idx`, else 0. Then
  `std::_Sort(nodes, lambda dd0236c3…)` (0x14006b7a0); the lambda,
  inlined, is `a->priority < b->priority` (`MOV ECX,[RDI+0xb0]; CMP
  ECX,[RAX+0xb0]; JGE`) — ascending, so the camera's car is drawn last.
  Up to 32 children `_Sort` is the insertion sort (stable); past 32 the
  introsort (not ported, `std::stable_sort` in its place).
* **`currentGlobalCameraIndex`** (ACCameraManager +0xdc): 0 in the ctor
  (0x140031270); `setMode` (0x1400340d0) writes it after the mode switch —
  eCockpit 0, eDrivable `cameraDrivable->currentMode + 1` (eChase2),
  eTrack `cameraTrack->currentSet + 6`, eOnBoardFree
  `CameraTrack::getCameraTrackCount + 6`; eCar and eFree leave it — then
  passes it to `evOnCameraSelectedIndex`. It is a camera index, and sort
  compares it with car guids: with the cockpit camera car 0 is last, with
  the chase camera (index 1) car 1. Ours: `Sim::setModeGlobalCameraIndex`
  for the two ported modes; eTrack / eOnBoardFree are not (not-ported.md).

Ported: `src/app/car_node_sorter.h`, `session_view.cpp` (CARS),
`sim.cpp`; test `tests/test_car_node_sorter.cpp`.

### The session's exit: `RaceManager::shutdown`, `Sim::shutdown`, `JsonOutputFile` — ported 2026-12-08

Decompilations: `ghidra_projects/decomp/sim_shutdown.c`,
`json_output_file.c`, `shutdown_gui.c`; the lap loop's bounds and the
later loops' starts from `disasm_jof.txt`. Game::run's shutdown walk goes
children first (ksGame.md), so the RACE_MANAGER node's shutdown runs before
the ACS_SIM node's: the session is finalized, then the file written.

* **`RaceManager::shutdown`** (0x140141320, 33 bytes): `sim->replayManager`
  (Sim +0x1b0) not null and its `hasLoadedReplay` (+0xb8) false → tail
  jump to `finalizeCurrentSession` (0x140136b30), which raises
  `evOnSessionEnd`.
* **`Sim::shutdown`** (0x14019e9e0): `gameScreen` → `ksgui::GameScreen::
  shutdown` (0x1402510c0: each `oldAppsOpened` index's control
  `setVisible(true)`, then every Form child's vtable +0xb0); `escMenu` →
  `ESCMenu::onShutdown` (0x1400fdf80: with a SetupScreen, car 0 and a
  ReplayManager without a loaded replay, `createFolder` of
  `Documents\Assetto Corsa\setups`, `…\setups\<unixName>`, `…\generic`,
  then `SetupScreen::saveSetupAbsolutePath(…\generic\last.ini)`);
  `writeOutputJson`; `swprintf_s(50, L"%0.3f", car 0's getUserFFGain)` →
  `WritePrivateProfileStringW(car 0's unixName, L"VALUE", it,
  getDocumentPath() + L"/Assetto Corsa/cfg/user_ff.ini")`.
* **`Sim::writeOutputJson`** (0x14019f950): the first game object of the
  Sim that `__RTDynamicCast`s to JsonOutputFile → `writeOutputFile`.
* **The user FF gain's reader**: `CarAvatar::initCommonPostPhysics`'s end
  (after DynamicCarEffects), guid 0 only: `INIReaderDocuments(L"cfg/
  user_ff.ini", false)` ready and `hasSection(unixName)` → `setUserFFGain(
  getFloat(unixName, L"VALUE"))`, `User FF gain loaded and set to %f`.

**`JsonOutputFile`** (acs.pdb 0xc0: GameObject, `sim` 0x58,
`currentSessionType` 0x60, `root` 0x68, `sessions` 0x88, `sessionCounter`
0xa8), the Sim's child 32 "JSON_OUTPUT_FILE":

* **ctor** (0x14010c0e0): `sessionCounter.resize(getSessionCount())`; root
  `"track"` = the TrackAvatar's name, or `name + "-" + getConfig()` when
  the config is not empty (not escaped); `"number_of_sessions"`; a handler
  on `evOnSessionEnd` (lambda 3b84ba4a, `_Do_call` 0x14010c4f0 → a jump to
  `endSession`).
* **`endSession(ev)`** (0x14010d310): an Object: `"event"` =
  `sessionCounter[getCurrentSessionIndex()]`, `"name"` (escaped),
  `"type"` (int), `"lapsCount"` (`laps`), `"duration"` (`durationMinutes`,
  Value(float) 0x14023cbb0); `Sim::client` null → `offlineEndSession`,
  else `onlineEndSession` (0x14010e1b0, not read); the counter + 1; the
  Object appended to `sessions`.
* **`offlineEndSession(o, ev)`** (0x14010d730): `lapTotals` (int, one per
  car, 0) and `best` (JSONLap {lapCount 0, lapTime 0xffffffff} —
  `_Uninit_def_fill_n` 0x14010c000). Per car i (Sim::cars order), when
  `ev.result.laps` is not empty: a copy of `laps[i]` (by index, 0x14010d839);
  `limit = count >= session.laps ? session.laps : count` (signed: CMP;
  CMOVGE 0x14010d883), 0 → count; for j < limit (unsigned): an Object
  `"lap"` j, `"car"` guid, `"sectors"` (the splits), `"time"` = −1 when
  the lap is invalid and the session is not a Race (OR EDX,−1 at
  0x14010da4f) else the time, `"cuts"`, `"tyre"` (the compound, escaped),
  appended to `laps`; then `time < best[guid].lapTime` (unsigned) and
  `time ≠ 0` and `isValid` → `best[guid] = {j, time}`; `lapTotals[guid]` + 1.
  Then `"laps"`, `"lapstotal"`, `"bestLaps"` (per car i: `{"car" i, "time",
  "lap"}` of `best[guid]`, only when the time ≠ −1), and for a Race
  `"raceResult"` (`result.positions`). Both later loops start at 0 (EBX /
  R15D zeroed; the decompiler's reuse of one variable reads otherwise).
* **`writePlayers`** (0x14010edb0): root `"players"`, per car `"name"`
  (driverInfo.name), `"car"` (unixName), `"skin"` (`Path::getFileName(
  getCurrentSkin())`), each escaped.
* **`addExtraSessionInfo`** (0x14010c5e0): an Array: for the session type
  TimeAttack (`"timeattack"`, `"points"`), Drift (`"drift"`, `"points"`,
  `"combos"`, `"levels"` = currentLevel + 1), Drag (`"drag"`, `"total"`,
  `"wins"`, `"runs"`, `"reaction_time"` = carStatus[0] +0x2c · 1000
  (0x447a0000), −1 (0xbf800000) above 100000 (0x47c35000), `"max_speed"`)
  when that game object exists; the first GameMode child with
  `conditions.size() ≥ 0` → `"special_event"` (`"guid"`, `"max"`,
  `"tier"`); always `{"name": "bestlap", "time":
  getInstanceBestLap(getCar(0))}`; root `"extras"`.
* **`writeOutputFile`** (0x14010ecc0): writePlayers, root `"sessions"`,
  addExtraSessionInfo, `FileWriter::WriteFile(getDocumentPath() +
  L"\\Assetto Corsa\\out\\race_out.json")`.

**Measured**: the original's own race_out.json (2026-11-26, magione,
lotus_elise_sc, a one-lap race left before its end) against ours after a
session of the same race.ini: byte-identical — `\r\n` line ends included
(ksCommon.md, FileWriter) — but for the skin, which initOffline draws at
random (ours drew another).

Ported: `src/app/json_output_file.h`, `race_manager.h` (shutdown),
`sim.cpp` (shutdown, writeOutputJson, the reader, CarAvatar's unixName /
currentSkin / driverInfo), `game_object_proxy.h` (`onShutdown`); test
`tests/test_json_output_file.cpp`.

### `Sim::update`'s listener block (0x14019f39d–0x14019f64c) — ported 2026-12-05

After `stepPhysicsEvent` and the FormRenderStats lines (`+0x1c0` = the
game's double at +0x170 as float; `+0x1c4` = `min(physicsAvatar +0x30c,
10000)` as float — not ported). Only when `game->audioEngine` (+0x148) is
not null (JZ 0x14019f851):

1. A local `std::vector<Sim::CarItemCmp>` (acs.pdb, 0x10: `car` 0x0,
   `dist` 0x8). For each of `Sim::cars` (+0x208..+0x210) with
   `CarAvatar::isConnected` (0x1400d8b40): `dist =
   AudioEngine::listenerDistance({+0x254, +0x258, +0x25c})` — the
   translation row of `bodyMatrix` (+0x224) — call at 0x14019f42d;
   `push_back`.
2. `std::_Sort` (0x1401918e0) with the lambda `a.dist < b.dist`
   (ascending; the COMISS in `_Insertion_sort` 0x14032b240). MSVC 2013's
   `_ISORT_MAX` is 32: up to 32 elements the result is the insertion
   sort's, which keeps equal keys in order.
3. `R14D = 0`, `XMM6 = 0` (zeroed at 0x14019f1ef, callee-saved, read only
   by COMISS until here). In sorted order: `carAudioFMOD (+0xe18)
   ->listenerPriority (+0x4a8) = R14D` (0x14019f5ea);
   `->listenerDistance (+0x4ac) = dist − XMM6` (SUBSS 0x14019f5f6,
   0x14019f604); `XMM6 = dist`; `CarAvatar::isInPit` (0x1400d8bd0) false
   → `++R14D`. So the priority is the number of nearer cars that are out
   of the pit, and the distance is the gap to the next nearer car (the
   nearest car's own distance).
4. `AudioEngine::getPerformanceStats` (0x14019f638) into a local; its
   float at +0x18 → `formRenderStats +0x1c8`; with `audioPerformanceSpew`
   (+0x202) a line is printed (not ported).

Ours: `Sim::updateCarAudioListeners`, called after `stepPhysicsEvent` in
the `ACS_SIM` object's update. Car 0 is the only car: priority 0, distance
its own listener distance.

### `Sim::stepPhysicsEvent` (0x14019ebd0) — ported 2026-12-05

Called by `Sim::update` at 0x14019f1db: after the chFunctions drain,
`CarNodeSorter::sort`, the six `CarAvatar::getControlsProvider` calls and
`Node::setActive`. `_Internal_pop_if_present` on
`physicsAvatar->engine.eventQueue` (ksPhysicsAC.md, "ACPhysicsEvent") until
empty (the local event's defaults before the first pop: −1 floats, zero
vectors and pointers). Per event of type 0:

1. `CollisionEvent` (acs.pdb, 0x2c) {`carIndex` 0x0 = `param1` by
   CVTTSS2SI (32-bit, 0x14019ec72), `normalForce` 0x4 = `param2`, `pos` 0x8
   = `vParam1`, `normal` 0x14 = `vParam2`, `impactAngle` 0x20 = `param3`,
   `relativeSpeed` 0x24 = `param4`, `colliderCategory` 0x28 = `ulParam0`}
   to every `Sim::evOnCollisionEvent` (+0xa8) handler (a null std::function
   → `_Xbad_function_call`).
2. `carIndex < 0` or ≥ `cars.size()` → `printf("ERROR: Trying to send a
   collision to car out of bounds: %d cars: %u\n")`; else, when
   `cars[carIndex]->carAudioFMOD` (CarAvatar +0xe18) exists,
   `CarAudioFMOD::onCarHit(param2, &vParam1, &vParam2, param3, param4,
   ulParam0)` (ksAudioFMOD.md).

Other event types are popped and dropped.

### `PhysicsEngine::getPhysicsStates` (0x140263ac0)

Both vectors resized to cars + `additionalPhysicsProviders` when their size
differs (so the elements **persist** between steps); per car
`Car::getPhysicsState(&states[i])`, `Car::getWingState(&wings[i])`; then the
providers' vtable +8 / +0x10.

### `CarAvatar::setNewPhysicsState(state, dt)` (0x1400da420)

`guid ≠ 0` (not the player): k = `dt · 10.0f` (0x41200000) clamped to
[0, 1]; `steer`, `gas`, `brake` = `(new − old) · k + old`. Then the whole
0xb70 bytes copied into `physicsState` (+0x268). `CarPhysicsState`'s ctor
(0x1400bee60) zeroes everything but: each `tyreSurfaceDef` (vibrationLength
1.5, gripMod 1, isValidTrack true), `engineLifeLeft` 1000, `setupState`
Legal, `gearRpmWindow` 1, `tyreThermalStates[i].mult` 1, `tyreInflation[i]`
1, `wearMult[i]` 1, `fuelLaps` −1.

### `PhysicsDriveThread`'s constructor (0x140122a60), `start`, `stop`

Fields: `timeScale` 1, `useDirectInput` true, `useTimerProcess` true,
`setAffinityMask` false, `startTime = ksGetTime()`, the rest 0. Then
`system/cfg/assetto_corsa.ini`: with `[THREADING]`, `Initialising threading
with: %d cores` (ksGetNumberOfProcessors), the reader in verbose mode
(`[THREADING] KEY: value` per key read), `SET_THREAD_AFFINITY_MASK` ≠ 0 and
more than 4 processors → `setAffinityMask`; `USE_TIMER_PROCESS` −1 → cores
< 3, else ≠ 0; `TimerProcess: ON` / `OFF`. `setAffinityMask` →
`ksSetCurrentThreadAffinityMask(2)` on the main thread. Documents'
`cfg/controls.ini [HEADER] INPUT_METHOD` = `EXTERNAL` → `useDirectInput`
false. The bottle's log (8 cores, the shipped ini): the four lines, `TimerProcess:
OFF` — the std::thread path. **`start`** (0x140123480): once — a std::thread
on `run`, or `new TimerProcess(3 ms, step)`; then `hasStarted`; later calls
clear `isPaused`. **`stop`** (0x140123820): `shuttingDown`; join, or delete
the TimerProcess and `ksSleep(500)`. **`pause`** (0x140123140): `isPaused`.
The dtor: `shuttingDown`, `std::terminate` if the thread is still joinable.
`run`'s first-pass IPhysicsCore vtable +8 is **`PhysicsCore::initMultithreading`**
(0x1402ccc60, slot read from the vtable at 0x140500608):
`dAllocateODEDataForThread(~0)` — without it ODE's trimesh colliders crash on
the physics thread (measured: ours segfaulted in
`COdeTls::GetTrimeshCollidersCache` before it was called). `run`'s paused
branch calls **`PhysicsEngine::stepPaused`** (0x140265320): car 0's controls
provider, when present, `setVibrations({0})` (vtable +0x48) and `sendFF(0, 0,
0)` (+0x18).

Not ported: DirectInput / `DICommandManager`, the affinity masks, TimerProcess
and `PhysicsDriveThread::step` (0x140123560), `isTestMode`'s ×20.

A known divergence of ours: `run`'s first pass seeds the physics thread's C
runtime generator (`srand(ksGetSystemTime())`), and the original's queued
`generateWind` draws after it; ours (`PhysicsSession::create`) draws the wind
before the thread exists, from the generator's default seed. Through
`srandPhysicsThread` the seed now reaches nothing — the queued initOffline
lambdas are the RaceManager batch's.

## `PhysicsDriveThread` — the physics loop

Layout (`tools/pdb_type.py "Game Files/acs.pdb" PhysicsDriveThread`, size 0xb8):

| offset | type | name |
|---|---|---|
| 0x0 | `bool` | `hasStarted` |
| 0x4 | `std::atomic<unsigned int>` | `physicsLateLoops` |
| 0x8 | `std::atomic<int>` | `occupancy` |
| 0xc | `std::atomic<float>` | `cpuTimeAtomic` |
| 0x10 | `Event<double>` | `evPhysicsStepCompleted` |
| 0x28 | `double` | `timeScale` |
| 0x30 | `bool` | `useDirectInput` |
| 0x34 | `float` | `cpuTimeLocal` |
| 0x38 | `bool` | `shuttingDown` |
| 0x40 | `double` | `currentTime` |
| 0x48 | `double` | `startTime` |
| 0x50 | `PhysicsEngine &` | `engine` |
| 0x58 | `bool` | `isPaused` |
| 0x60 | `TimerProcess *` | `tProcess` |
| 0x68 | `std::thread` | `thread` |
| 0x78 | `bool` | `useTimerProcess` |
| 0x79 | `bool` | `setAffinityMask` |
| 0x7a | `bool` | `isPhysicsInitialized` |
| 0x80 | `double` | `lastStepTimestamp` |
| 0x88 | `DirectInput *` | `directInput` |
| 0x90 | `DICommandManager` | `diCommandManager` |

Methods: ctor 0x140122a60, dtor 0x140122fb0, `pause` 0x140123140,
`run` 0x140123150, `start` 0x140123480, `step` 0x140123560, `stop` 0x140123820.

### `PhysicsDriveThread::run` (0x140123150)

The thread body. Until `shuttingDown`:

1. **Once**, when `!isPhysicsInitialized`: `srand((uint)ksGetSystemTime())`; if
   `setAffinityMask`, `ksSetCurrentThreadAffinityMask(4)`; call vtable slot +8 of
   `engine.getCore()` (an `IPhysicsCore` method — which one: not established);
   set `isPhysicsInitialized`.
2. If `directInput` is null and `useDirectInput`, take `DirectInput::singleton()`.
3. **Not paused**:
   * if `PhysicsEngine::isTestMode` (static bool), `timeScale = 20.0`;
   * `now = ksGetTime() * timeScale` — **milliseconds** (double; see `ksGetTime`
     in ksCommon.md);
   * if `now - currentTime > 1000.0` (double immediate 0x408f400000000000): print
     `RESET PHYSICS TIMER`, `currentTime = now` — after more than a second behind,
     the backlog is dropped, not run;
   * while `currentTime < now` (written as `currentTime <= now && now != currentTime`):
     * poll DirectInput and step `diCommandManager` (when it is in use) — **input
       is read once per physics step**, before the step;
     * `t0 = ksGetQPTTime()`;
     * `currentTime += 3.0` (double 0x4008000000000000) — **the step is 3 ms**;
     * `engine.step(0.003f, currentTime, now)` — `dt` is the float 0.003f
       (0x3b449ba6 = 0.003000000026077032), the second argument is the step's own
       time, the third the wall time it is catching up to;
     * `cpuTimeLocal = (float)(ksGetQPTTime() - t0)`;
     * `occupancy = min(int(cpuTimeLocal * 0.33333334f * 100.0f), 300)` — the step's
       CPU time as a percentage of the 3 ms budget, clamped at 300 (the float
       constants 0x3eaaaaab and 0x42c80000; the clamp is `299 < x → 300`);
     * call every handler of `evPhysicsStepCompleted` with `engine.physicsTime`;
   * after the loop: if at least one step ran, `lastStepTimestamp = now` (Ghidra
     also shows a call into a folded allocator stub here — what it is: not
     established); if more than one ran, print `WAS LATE, HAD TO LOOP %d times`, and
     when `now > 30000.0` ms (0x40dd4c0000000000) also increment `physicsLateLoops`
     — late loops in the first 30 s are printed but not counted.
4. **Paused**: poll input as above, `occupancy = 0`, `cpuTimeLocal = 0`,
   `engine.stepPaused()`, `ksSleep(10)`.
5. `cpuTimeAtomic = cpuTimeLocal`; `ksSleep(0)`; repeat.

What follows from it:

* The physics rate is **333.33 Hz** — one step per 3 ms of `ksGetTime()` —
  established here, at the source (the CLAUDE.md "hearsay" row).
* The step count is driven by the wall clock, in milliseconds, as a double. The
  float `dt` handed to the step is a constant; it does not vary with timing.
* `timeScale` multiplies the clock (20× in test mode).
* The step's order within a step — what `PhysicsEngine::step` (0x140264760) does —
  is the next function to read.

Matches the running original: `log.txt` prints `WAS LATE, HAD TO LOOP n times`
(41 times in captures/acs-run2-log.txt, under CrossOver).

## `UDPCommandListener` — remote control, not telemetry

Built unconditionally by `Sim::Sim` (the call at 0x1401946f4, between
`StartingTrackSemaphore` and the next object). This is **not** the UDP remote
telemetry: it is a remote control for the session and the cameras.

**Constructor** (0x1401d0f30): a `GameObject` named `UDPCOMMAND_LISTENER`;
`socket(AF_INET, SOCK_DGRAM, 0)` (ws2_32 ordinal 23), bound to
`INADDR_ANY` (`htonl(0)`, ordinal 8) port **9666** (`htons(0x25c2)`, ordinal 9);
a failed bind prints `ERROR: BINDING LISTENER SOCKET UdpCommandListener`.

**`update(float)`** (0x1401d1570), once per frame: `select` on the socket
with the frame's argument in the timeout (ordinal 10), at most one datagram per
call (`recv`, up to 0xfbc bytes, ordinal 17). Byte 0 is the command, byte 1
an argument where one is used:

| byte 0 | what it does |
|---|---|
| 0x42 | the `Sim`'s virtual slot +0x8 — **which method is not established** |
| 0x43 | fade, then camera mode `eCockpit` (lambda `b43090e5`, 0x1401d13e0) |
| 0x44 | `RaceManager::restartCurrentSession` |
| 0x45 | `Sim::startGame` |
| 0x46 | fade, then focus the previous car (`0ef6d36d`, 0x1401d1250) |
| 0x47 | fade, then focus car 0 (`580681a2`, 0x1401d1310) |
| 0x48 | fade, then focus the next car (`4d92bba0`, 0x1401d12b0) |
| 0x49 | in car-camera mode `CameraCarManager::nextCamera`; otherwise fade, then mode `eCar` (`bdd0c6e4`, 0x1401d1400) |
| 0x4a | fade, then mode `eTrack` (`0304b909`, 0x1401d11f0) |
| 0x4b | car 0 → `goToSpawnPosition("PIT")` (a condition guards it — not read) |
| 0x4c | the same, then `Sim::activateEscMenu` and `ESCMenu::setRaceControlScreen` |
| 0x4d | fade, then focus car `byte 1` (`c9308712`, 0x1401d1420) |
| 0x4e | fade, then focus the car whose session id is `byte 1` (`ACClient::getNetCarFromSessionID`; `6fe0215b`, 0x1401d1360) |
| 0x4f | car `byte 1` → `goToSpawnPosition("PIT")` |
| 0x50 | car 0 → `CarAvatar::setGentleStop(true)` |
| 0x51 | `RaceManager::skipCurrentSession` |
| other | nothing |

For the measurements this is an instrument the original carries itself: from
inside the bottle a datagram `0x44` restarts the session, `0x4b` puts the car
back on its pit spot through the very path a session start uses — many
placements of the original without relaunching it (02-measuring-the-original.md).

The UDP remote telemetry is `RemoteTelemetryUDP` (log.txt: `RemoteTelemetryUDP
:: creating socket on port 9996`; acs.pdb: ctor 0x1401468e0, `listen`
0x140146cc0, `onLapUpdateEvent` 0x1401473a0, `update` 0x140147660,
`updateListeners` 0x140147680, `updateRTCarInfo` 0x1401477c0) — not read yet.

## `CarAnimations` (CarAnimations.obj, acs.pdb 0xa8) — read 2026-11-23

Made by `CarAvatar::initCommonPostPhysics` (0x1400d66ba), a GameObject
`CAR_ANIMATIONS`. Fields: `car` 0x58, `CarAnimation* shiftUp` 0x60,
`shiftDown` 0x68, `shift` 0x70, `carSteerExtra` 0x78, `vector<WingAnimation*>
wings` 0x80, `unique_ptr<CarAnimation> door` 0x98, `float
doorAnimationTarget` 0xa0 (ctor 0). `CarAnimation` (0x30): `bool active` 0x0,
`Animation animation` 0x8, `float time` 0x20, `float direction` 0x24,
`unique_ptr<AnimationPlayer> player` 0x28.

**ctor** (0x140060ba0), in order, each only when `Path::fileExists`:
`content/cars/<unixName>/animations/car_shift_dw.ksanim` → shiftDown,
`car_shift_up.ksanim` → shiftUp, `car_shift.ksanim` → shift,
`car_steer_extra.ksanim` → carSteerExtra — each an `Animation::load` and an
`AnimationPlayer(animation, car->bodyTransform, eOnlyAnimated)`. Then
`data/wing_animations.ini` (`CarAvatar::openINI`: data.acd first): `[HEADER]
VERSION` (1 without the section); `[ANIMATION_i]` from 0 while the section
exists: a WingAnimation (0x48) with `FILE` (under `animations/`), `MIN`
(`zero`), `MAX` (`one`), `WING` (`wingIndex`), `INVERTED` (when the key
exists, ≠ 0), `SPEED` (version > 1 only), its player as above. Last the
door: `car_door_L.ksanim` (0x1404add48), or `car_door_R.ksanim`
(0x1404add88) when `0 > driverEyesPosition.x` (COMISS 0x140061a84,
CarAvatar 0x218); when the file exists, `door` with its player.

**`setDoorOpen(bool)`** (0x140062140): doorAnimationTarget = 1 or 0.
**Who**: `CarAvatar::update` (0x1400db830): for car guid 0 while the camera
manager's mode is `eStart`, the active driver model hidden
(`DriverModel::setVisible(false)`) and `setDoorOpen(true)` (0x1400dbbf2);
otherwise `setDoorOpen(false)` (0x1400dbc05), then the dash-camera checks.

**`update(dt)`** (0x140062160): carSteerExtra's player at `0.5 −
(steer / steerLock)·0.5` (physicsState.steer, physicsInfo.steerLock; DIVSS
CarAvatar +0x4c4 by +0xe40, MULSS 0.5 (0x1414196ec), SUBSS from 0.5,
`setCurrentPos(p, false)`). `physicsState.steer` = `controls.steer ·
steerLock` (`Car::getPhysicsState` 0x140270d70); `physicsInfo.steerLock` =
`Car::steerLock` (`CarAvatar::initPhysics` 0x1400d7660) — car.ini
`[CONTROLS] STEER_LOCK`. Ported (`app/car_animations`); in the install 6
cars have the file (bmw_z4*, ks_porsche_911_gt3_r_2016) — not checked on a
frame of the original yet. Each
wing: a value from the car's `wingsStatus[wingIndex]` +0xc (angle) — `(a −
zero)/one` or, inverted, `|(min(a, one) − zero)/one − 1|` — clamped to
[0, 1], moved at most `speed·dt` from the player's position when speed > 0;
shiftUp and shift follow the active driver model's `shiftPlayer` position,
shiftDown `DriverModel::getShiftDownPlayerCurrentPosition`; the door:
`d = target − pos`; when `dt ≤ |d|`, pos + sign(d)·dt (sign −1, 0 or 1 by
the d ≤ 0 / 0 ≤ d tests), else the target itself.

## `CarBrakeLights` (CarBrakeLights.obj, acs.pdb 0xf0) — read 2026-11-23

A GameObject `CAR_BRAKE_LIGHTS`, made by `CarAvatar::initCommonPostPhysics`
(0x1400d674e — after CarAnimations, 0x1400d66ba). The car's emissive lights
from `data/lights.ini`: brake lights, head lights, flashing, pit-lane and
KERS lights, each a mesh whose own copy of its material gets its
`ksEmissive` set every frame.

Fields: `car` 0x58, `vector<CarLightsVars> vars` 0x60, `frontLightsOn` 0x78,
`frontFlashLightsOn` 0x79, `lightTriggerCount` 0x7c (0; not read further),
`Trigger frontLightsTrigger` 0x80 (not used by the functions read),
`lockedLights` 0x8c, `flashingTime` 0x90, `flashingBlink` 0x94,
`flashingCount` 0x98, `flashingRepeat` 0x9c (int), `hasPitLights` 0xa0,
`pitLightsOn` 0xa1, `pitLightTime` 0xa4, `pitLightBlink` 0xa8,
`hasKersLights` 0xac, `kersLightsOn` 0xad, `kersLightTime` 0xb0,
`kersLightBlink` 0xb4, `observeINI` 0xb8 (float, the ctor's 0: the
reload-on-change branch never runs), `FileChangeObserver observer` 0xc0
(on `content/cars/<car>/data/lights.ini`). `CarLightsVars` (0x30): `mesh`
0x0, `matvar` 0x8, `colors` 0x10, `colorsOff` 0x1c, flags `brake` 0x28,
`normal` 0x29, `pitline` 0x2a, `kers` 0x2b, `flash` 0x2c.

**ctor** (0x1400ddbb0): every field 0 / false, the observer, `car`, then
`loadLights`.

**`getVars(mesh)`** (0x1400de020): the index of the entry for that mesh,
−1 when none.

**`loadLights`** (0x1400de0b0): `CarAvatar::openINI(data/lights.ini)`
(data.acd first), `setVerboseMode(true)`. When the file is not ready only
the last step (the ksRand) runs. Else, `version` = 1;
when `[HEADER]` exists: `VERSION` (getInt), and, each only when the key
exists, `FLASHING_BLINK_TIME` → flashingBlink, `FLASHING_REPEAT` →
flashingRepeat (`(int)getFloat`); then `pitLightBlink = kersLightBlink =
flashingBlink`, then `PITLINE_BLINK_TIME` → pitLightBlink,
`KERS_BLINK_TIME` → kersLightBlink, `NO_LIGHT_SWITCH` → lockedLights
(getInt ≠ 0), each when the key exists.

Then `[BRAKE_i]`, i from 0 while the section has `NAME`: every node the
car's `bodyTransform` finds by that name (`findChildrenByName`, vtable
+0x30) that is a Mesh:
* `printf("ADDING BRAKE LIGHT: %S\n", mesh name)`;
* the mesh's material replaced by a new copy of it (`Material(const
  Material*)`, a fresh shared_ptr) — every time a section names the mesh;
* no `ksEmissive` var on the copy: `printf("ERROR MATERIAL BRAKE SHADER:
  %S\n", shader name)` and the console line `ERROR: BRAKE LIGHT <NAME>
  CAN'T FIND ksEmissive var` — no entry;
* else the entry (`getVars`, or a new zeroed one at the end): `mesh`,
  `colors = getFloat3(COLOR)`; `colorsOff` = 0 when version < 2, else
  `getFloat3(OFF_COLOR)` (zeros when the key is missing); `brake = true`;
* `a = getLDRScale(colorsOff)`, `b = getLDRScale(colors)`, `f = a ≤ b ? b :
  a`; when `1 < f`: `printf("Scaling down brake colors for PP off, factor:
  %f\n", f)`, `printf("%s: (%f , %f , %f)\n", "COLOR", colors)`, `s = 1/f`
  (DIVSS), each of colors and colorsOff multiplied by s, then the same print
  with `"COLOR scaled"`.

Then `[LIGHT_i]`, i from 0 while the section has `NAME`: every Mesh found
by that name: `printf("ADDING LIGHT OBJECT %S\n", NAME)` (the section's
name string, not the mesh's), the material copied as above, no
`ksEmissive` → `printf("ERROR MATERIAL LIGHT SHADER: %S\n", shader name)`
and `ERROR: LIGHT LIGHT <NAME> CAN'T FIND ksEmissive var`. Else four
independent checks in order, each on the entry `getVars` finds (or a new
one): `FLASH` (key exists and getInt ≠ 0) → `flash`; `PITLINE` (same) →
`hasPitLights` and `pitline`; `KERS` (same) → `hasKersLights` and `kers`;
no `SPECIAL` key → `normal`. Each of them sets `mesh`, `colors =
getFloat3(COLOR)`, `colorsOff = getFloat3(OFF_COLOR)` when the key exists
and version > 2, else the material var's current value (`MaterialVar::
getFloat3`, the kn5's ksEmissive), its flag, then the scale: `f =
std::max(getLDRScale(colors), getLDRScale(colorsOff))`; when `1 < f`:
`printf("Scaling down light colors for PP off, factor: %f\n", f)`,
`vec3f::print(colors, "COLOR")`, `colors /= f`, `colorsOff /= f`,
`vec3f::print(colors, "COLOR scaled")`. `vec3f::operator/=` (0x1400dde00)
is `r = 1/f` (DIVSS) and three MULSS; `vec3f::print` (0x1400e02a0) is
`printf("%s: (%f , %f , %f)\n", label, x, y, z)` (0x1404c03c0).

Last, ready or not, `pitLightTime = ksRand(2, 3)` — a draw of the main
random sequence.

**`GraphicsManager::getLDRScale(v)`** (0x140202bb0): 1 when
`videoSettings.ppHDREnabled` (+0x48 — `[POST_PROCESS] ENABLED`); else `m =
x > yz ? x : yz` with `yz = y > z ? y : z` (COMISS, JBE: a NaN takes the
second), and `m` when `m ≥ 1`, else 1 (JC: NaN → 1).

**`update(dt)`** (0x1400e0450):
1. in a replay, `dt · replayManager.timeMult`;
2. `observeINI ≠ 0` and the file changed → reload (never: observeINI 0);
3. when `vars` is not empty and `vars[0].matvar` is null: every entry's
   `matvar = mesh->material->getVar("ksEmissive")` (the copy's);
4. `frontLightsOn = !lockedLights && (physicsState.statusBytes & 1)`
   (`Car::lightsOn`, `Car::getPhysicsState`);
5. flashing: when `actionsState.state` bit 10 (the controls provider's
   action 10, 0 while the controls are locked), flashingTime 0,
   flashingCount 0, flashingRepeat ≠ 0 and flashingBlink ≠ 0:
   `frontFlashLightsOn = !frontLightsOn`, `flashingTime = flashingBlink`,
   `flashingCount = (float)flashingRepeat`. While flashingTime ≠ 0: it
   becomes `max(flashingTime − dt, 0)` (`t − dt ≤ 0 → 0`); at 0, when
   frontFlashLightsOn ≠ frontLightsOn, or else when `--flashingCount` (−1.0f)
   is ≠ 0: frontFlashLightsOn flips and flashingTime = flashingBlink;
6. `inPit = CarAvatar::isInPitlane()`. With hasPitLights: inPit and
   pitLightTime 0 → pitLightsOn, pitLightTime = pitLightBlink; while
   pitLightTime ≠ 0 it counts down the same way, and at 0 with pitLightsOn
   → off, pitLightTime = pitLightBlink. With hasKersLights: the same with
   `!inPit && physicsState.kersIsCharging` (the ERS's isCharging) for
   kersLightsOn / kersLightTime / kersLightBlink;
7. each entry, in order, writing `matvar.fValue3` and `ShaderVariable::set`
   by the var's type:
   * `brake`: `physicsState.brake > 0.01` (0x3c23d70a; `controls.brake`) →
     colors; else colorsOff when frontLightsOn, else (0, 0, 0);
   * in the pit lane: `kers` → colorsOff; then `pitline` → on =
     pitLightsOn; or else `flash` with flashingCount ≠ 0 → on =
     frontFlashLightsOn; or else `normal` → on = frontLightsOn;
   * outside it: `pitline` → colorsOff; then `kers` → on = kersLightsOn; or
     else the same flash / normal choice;
   * `on` → colors, else colorsOff.

**`CarAvatar::isInPitlane`** (0x1400d8c30) reads the byte at **+0x129c**,
which acs.pdb names the low byte of `float pitLaneExitTime`: here the
compiled CarAvatar does not match acs.pdb's layout. The writer
`updateInPitlaneState` (0x1400dd6d0) uses +0x129c / +0x129d / +0x12a0 /
+0x12a4 the way acs.pdb's `inPitlane` 0x1294 / `wasInPitlane` 0x1295 /
`pitLaneEntryTime` 0x1298 / `pitLaneExitTime` 0x129c read — the fields lie 8
bytes further than acs.pdb says (from where is not measured). It sets
`inPitlane` = any of the four `physicsState.tyreSurfaceDef[i].isPitlane`
(+0x640 + 0xc8·i = physicsState 0x268 + 0x328 + 0xb0), then the entry /
exit times and `RaceManager::checkMandatoryPit`. `Car::getPhysicsState`
copies a tyre's SurfaceDef only when its `surfaceDef` is not null, so a
tyre off any surface keeps the last copy.

The rest of `lights.ini`'s keys the install uses (`INTENSITY` in
lotus_elise_sc's `[BRAKE_1]`) are not read by acs.exe.

**Ported** (`app/car_brake_lights`, `GraphicsManager::getLDRScale`
regrouped to the COMISS order). Measured 2026-11-23 against the original
with `[POST_PROCESS] ENABLED=0` (`session_shot.sh captures/startcam_orig
4`): the log's `ADDING BRAKE LIGHT` / `Scaling down …` / `COLOR` /
`COLOR scaled` / `ADDING LIGHT OBJECT` lines are the original's, text and
order, but each name finds one mesh in ours and three in the original
(`LIGHT_BRAKE` ×3, `F_lights_anabbaglianti` ×3, `LIGHTS_DASH` ×1): the
original's `bodyTransform` also holds the LOD models' nodes, ours only
LOD A — not ported. On the frame (start camera, controls locked: brake 1)
the rear lights are lit (1, 0, 0) as in the original's shot. Inputs not
ported: `Car::lightsOn` stays false (no controls provider), action 10 is 0
(the controls locked), `kersIsCharging` false (no ERS); `isInPitlane`
from each tyre's last surface, sampled per frame (the original per step).

## `PitStop` (PitStop.obj, acs.pdb 0x240) — the pit indicator, read 2026-11-23

Made by `Sim::Sim` (0x140194818). Fields (acs.pdb): `evPitStopCommit`
0x58, `evPitStopOver` 0x70, `strategies` 0x88, `displayingPitMenu` 0xa0,
`pitTimer` 0xa4, `pitRandomModifier` 0xa8 (ctor 0), `maxPitTimer` 0xac,
`currentStrategyIndex` 0xb0, `fuelTime` 0xb4, `repairTime` 0xb8, `tyreTime`
0xbc, `indicatorOnlyInPitline` 0xc0 (ctor true), `mouseSteeringEnabled`
0xc1, `avatar` 0xc8, `sim` 0xd0, `Model* pitIndicator` 0xd8, `vec3f
pitPosition` 0xe0, `desiredTyreCompound` 0xf0, `font` 0x110, `PitStopState
state` 0x120 (ctor **Finished**), `parentControl` 0x128, the GUI's buttons
0x130..0x180, textures 0x188/0x1b0/0x1d8, `newCompound` 0x200, `wings`
0x208, `psi` 0x220, `getFuel` 0x238, `rbody`/`rsusp`/`rengine` 0x23c..e.
`PitStopState`: Idle 0, WaitingForDriver 1, Choosing 2, Operating 3,
Finished 4, Undefined 5. The ctor draws no random number.

**The indicator (ctor 0x1400a55d0).** `new Model("PIT_INDICATOR")`,
`Model::load("content/objects3D/pit_indicator.kn5")` with a fresh KN5IO,
`GraphicsManager::compile`, `sim->trackNode->addChild` (vtable +8); its
matrix (all four rows) = `TrackAvatar::getSpawnPosition("PIT",
car 0's getSpawnPositionIndex("PIT"))` and `pitPosition` its translation.
`CarAvatar::getSpawnPositionIndex` (0x1400d3730) →
`CarRaceInfo::getSpawnPositionIndex` (0x1400e8050) =
`spawnPositionIndex[set]` (a `map<wstring, int>`: `operator[]`, 0 for a key
never written). Then Documents' `cfg/gameplay.ini` (INIReaderDocuments):
`[PIT_INDICATOR] ONLY_IN_PITLINE` → `indicatorOnlyInPitline = 0 < value`
when the key exists (not read by the functions below).
`pit_indicator.kn5`: one material `PIT_indicator` (`ksPerPixelAT`, alpha
test → eAlphaToCoverage), one mesh `Pit_Indicator`, a 512² DXT5 texture.

**`update(dt)`** (0x1400ab190), the indicator's part: car 0 black-flagged
(CarAvatar +0x1000) → return. In a replay, a session other than Race /
Qualify / Practice, or `sim->pauseMenu` visible (+0x110, Control +0x150)
→ indicator inactive (Node `isActive` +0xd8), return. `isRaceOver(0)` or
`sim->escMenu` visible → state Undefined. Then by state: **Idle**: car 0
`isInPitlane` → indicator active, WaitingForDriver; **WaitingForDriver** →
`isInPitPosition` and the pit menu (not ported); **Finished**: inactive,
then `isCarOutOfPitArea`; **Undefined**: inactive, `pitTimer = 0`, then
`isCarOutOfPitArea`; out of the area → Idle; **default**: inactive, Idle.
Last, car 0 not in the pit lane and state ≠ Undefined → Idle.
`isCarOutOfPitArea` (0x1400a9840): not `isInsidePitArea` → indicator
**active**, true. `isInsidePitArea` (0x1400a9af0): `d² = (dy² + dx²) + dz²`
of pitPosition − car 0's bodyMatrix row 4 (CarAvatar +0x254..0x25c), `d =
d² == 0 (or NaN) ? 0 : SQRTSS`, `d < 3` (0x1414196f8; SETC).

So on a grid start (far from the pit box) the first update makes the
indicator active and the state Idle — it shows at the pit box.

**Ported** (`app/pit_stop`): the indicator's creation and those states;
WaitingForDriver / Choosing / Operating keep their state (the pit menu is
not ported); the pause menu and isRaceOver are false. **Measured**
(`tools/ac_pit_probe/run.sh 5`, 2026-11-23, magione, race from the grid):
the original's PitStop is in state Idle, `pitPosition` (-71.1407013,
5.05911636, -75.6775208) = AC_PIT_0 after the ray, the indicator active,
its matrix and matrixWS the spawn matrix — ours holds the same values.

The indicator's texture is a red marker (its opaque texels average RGB
(235, 40, 47)) on a thin upright panel up to 4 m tall. The green
triangles on the asphalt in the original's start-camera shots are not it:
they lie ahead of the car (z < −98), where no PIT spawn is, while the
indicator sits behind the start camera there. They are the ideal line
(below).

## `IdealLine` (IdealLine.obj, acs.pdb 0xe8) — read 2026-11-23

A Node `IDEAL_LINE` holding one Mesh (`idealLineMesh` 0xe0): the driving
assist's racing line, a strip coloured by the AI line's gas and brake.

**Made by** `TrackAvatar::TrackAvatar` (0x1401c58de): when
`<data folder>/data/ideal_line.ai` exists — `printf("IDEAL LINE FROM FILE:
%S\n")`, an AISpline `loadFast` of it, `IdealLine(spline, graphics,
&physicsTrack)`; else `printf("IDEAL LINE FROM AI LINE\n")` and the AI
recorder's best-lap spline (fast_lane) (0x1401c594f). Then
`GraphicsManager::compile` and `sim->trackNode->addChild`.

**ctor** (0x140109d10; `ghidra_projects/decomp/spline.asm`): Node
"IDEAL_LINE"; a SplineStripBuilder with `textureStep = 4` (0x1404a6868),
`width = 2` (0x1404a6864); Documents' `cfg/assists.ini` opened (not
read). For `t = 0; t < 1; t += 5 / spline.length()` (5 0x141419708, COMISS
JC): `pl = payloadAtPosition(t)`; `g = pl.brake > 0.1` (0x1414196e0) ? 0 :
`pl.gas > 0.9` (0x1404ae7e8) ? 1 : 0.5; a RayCastResult zeroed; the
provider's `rayCast(splineToWorld(t), (0, −1, 0), &hit, 100)` (vtable +8 =
`Track::rayCast` 0x140278bb0; 100 0x1404abb78) — its result not checked;
`addPoint((hit.pos.x, hit.pos.y + 0.09, hit.pos.z)` (0.09 0x1404c52d8),
normal `(0, 1, 0)`, colour `((1 − g)·3, g·3, 0)` (3 0x1414196f8), alpha
1)`. After the loop once more at `t = 5 / length` (closing onto the start).
`buildMesh`; its material a new `Material("IDEAL_LINE", graphics)` with
shader `ksIdealLine`, `blendMode = 1` (eAlphaBlend, +0xa0); the mesh's
`isTransparent` (+0xe2) = true, `castShadows` (+0xe0) = false; `txDiffuse`
= `ResourceStore::getTexture("content/texture/ideal_line.png", false)`;
the mesh added as the node's child.

**Shown**: `DrivingAssistManager` (ctor 0x1400fbd90) reads Documents'
`cfg/assists.ini [ASSISTS] IDEAL_LINE` (getInt ≠ 0) into `idealLine`
(+0x60) and sets `sim->track->idealLine->isActive` (Node +0xd8) to it; its
`update` (0x1400fcb20) sets it again every frame; `setIdealLine`
(0x1400fcb00) both.

Ported: `app/ideal_line`.

## The cube map — `Sim::initCubemaps`, `Sim::initStaticCubemap` (read 2026-11-23, `ghidra_projects/decomp/cubemap_users.c`, `cubemap_lambdas.c`)

The renderer's side (CubeMap, CubeMapRenderer, Camera::render) is in
KunosSim.md, "Cube maps".

* **`Sim::initCubemaps`** 0x1401997a0, called from `Sim::Sim`
  (0x14019451d): `INIReaderDocuments(L"cfg/video.ini")`; when it is ready:
  `[CUBEMAP] SIZE` (getInt — a missing key is 0), `[CUBEMAP]
  FACES_PER_FRAME` (getInt; ≥ 7 → 6, < 0 → 0) into `sceneCamera->
  cubeMapRenderer.facesPerFrame`, `[CUBEMAP] FARPLANE` (getFloat; ≠ 0 →
  `setCameraNearFarPlanes(0.01 (0x3c23d70a), far)`), and two handlers on
  the renderer's events: evOnRenderBegin → `TrackAvatar::
  setDynamicGrooveVisibility(trackAvatar (Sim +0x150), false)` (lambda
  0x1401969f0), evOnRenderEnd → `(…, true)` (0x140196bc0). Then
  `CameraForward::setCubemapSize(SIZE)` — 512 (0x200) when the file was not
  read. The install's video.ini: SIZE 512, FACES_PER_FRAME 0, FARPLANE 500.
* **`Sim::initStaticCubemap`** 0x14019a2a0, from `Sim::onPostLoad`: a
  `KN5IO(graphics)`; `content/tracks/<track name (Track +0x0)>/
  cubemap_model.kn5` when `Path::fileExists`, else
  `content/objects3D/cubemap_model.kn5` (no track of the install has its
  own); `KN5IO::load` (its LOADING MODEL / VERSION / Loading N textures
  lines), `GraphicsManager::compile`; facesPerFrame kept, set to 6;
  `CubeMapRenderer::render(sceneCamera->cubeMapRenderer, sceneCamera->
  cubeMap, the model, sceneCamera)`; facesPerFrame back; the model deleted
  (vtable +0, flag 1). With FACES_PER_FRAME 0 these six faces are the only
  ones the cube ever gets: the reflections are of that model and the sky,
  never of the track.
* `content/objects3D/cubemap_model.kn5` (kn5_info): version 5, 6
  textures, materials `grass-temp` (ksMultilayer) and `trees-cub`
  (ksPerPixelAT, alpha tested), meshes `Plane009` (9 vertices) and
  `Line263` (72) under `FBX: cube.FBX`.

Ported: `app/sim_cubemaps` (SceneCubeMap = CameraForward's renderer and
cube, initCubemaps, the static cube's load and draw), drawn by the session
each frame after the shadow maps. Differences: the static cube's six
faces are drawn at our first scene frame (ours draws only inside a frame)
with what the original has inside onPostLoad: the scene camera's identity
(measured: `tools/ac_camera_probe/watch.sh`, the camera stays the identity
from its creation until the first update after loading — the cube is
drawn from the world's origin) and the lighting kept at that point; the groove
handlers are not added (the groove is not ported); the per-frame call
gets the whole scene for `blurredNode` (with 0 faces a frame it is not
read).

**The static cube's state, measured** (2026-11-26, `captures/lightwatch`:
`tools/ac_camera_probe/watch.sh`, which now logs
`GraphicsManager::lightingSettings` — Camera +0x1c8 graphics, +0x74 —
beside the camera from the game's start):

* The draw itself is visible: the only time before the first frame that
  ambient, horizon, sky and lightColor go ×1.5 and back is SkyBox::render's
  cube-camera branch (graphics.ini `[DX11] SKYBOX_REFLECTION_GAIN` = 1.5)
  — at 13851 ms, 34 ms before the first frame's sun update, after the
  weather (11186 ms). Ours, at onPostLoad, holds the same 45 floats but
  lightColor — ours keeps the ctor's (1, 0.97, 0.92), the original has
  (0.599, 0.581, 0.551) from before the camera exists (who writes it is
  not read) — and gameTime (25.86 against 0). Neither reaches a shader:
  `updateLightingSetttings` does not upload lightColor, gameTime is only
  the clouds'.
* **The shadows**: Camera::render binds no shadow maps, and before the
  first frame nothing has set the pixel slots 6–8 nor the shadow matrices
  (zero). `ksMultilayer` (the model's ground) then takes cascade 0 (the
  shadow coordinates are 0, inside ±1) and reads a null view: 0, full
  shadow — the ground in the cube is lit by the ambient only. Ours read
  the null view as a depth-0 texel under the slot's LESS comparison,
  which passes for the negative reference (0 − bias): lit, ~2.9× brighter
  (kgl.md, "A null view"). Fixed in kgl: the mirror seen from outside
  (below, "The mirrors") went from (71, 70, 40) to (24, 26, 17), the
  original's (24, 26, 17). The start camera's frame (`captures/camshot7`,
  `--race-ini` with its skin 0_racing_green, step 3401): the 6.7 % of
  pixels the fix changes (the paint's reflections of the ground) went from
  mean |d| 7.13 to 0.94 against the original's shot, the signed mean from
  (+8.1, +7.5, +4.0) to (−0.1, −0.3, −0.1); the whole frame 9.46 → 8.96.
  The benchmark frame pixel-identical.

## The weather — `WeatherManager`, `Sim::applyCustomWeather` (read 2026-11-23, `ghidra_projects/decomp/weather.c`, `sim_weather.c`, `initoffline.c`)

* `RaceManager::initOffline`, after `RaceTimingServices`: when race.ini
  **has the section** `[WEATHER]`, `Sim::applyCustomWeather([WEATHER]
  NAME)`.
* **`Sim::applyCustomWeather(name)`** 0x140198010: `SkyBox::
  updateCloudsGeneration(sceneCamera's skyBox, name)`; the WeatherManager
  found among the game objects (`__RTDynamicCast`) → its
  `applyCustomWeather(name)`; then `content/weather/<name>/weather.ini`
  through INIReader: when it has `[CAR_LIGHTS]`, `FORCE_ON` (getInt) →
  `CarAvatar::setHeadlights(≠ 0)` on every car (the install's 1_heavy_fog,
  2_light_fog, 6_mid_clouds, 7_heavy_clouds have the section).
* **`WeatherManager`** (0x80; ctor 0x1401d8020: GameObject
  "WEATHER_MANAGER", `sim`, `lastCustomWeatherName` empty).
  **`applyCustomWeather(name)`** 0x1401d8110: `Loading custom weather: %S`;
  `content/weather/<name>/weather.ini` and `…/colorCurves.ini`; mult = 1
  (0x3f800000), or — when `graphics->videoSettings.ppHDREnabled` (+0x48) is
  off and the colorCurves.ini opens — its `[HEADER] HDR_OFF_MULT`; the
  weather.ini exists (`Path::fileExists`) → `WeatherGenerator::loadPreset(
  it, graphics, mult)` (KunosSim.md), else `ERROR: Could not find: %S`; the
  colorCurves.ini exists → `GraphicsManager::loadLightingSettings(it)`,
  else the same error; the name kept in lastCustomWeatherName.

Ported: `app/weather_manager` with `simApplyCustomWeather` (the clouds'
generation first, KunosSim.md "Clouds"; not ported: the headlights). Ours
calls it after the cars, as RaceManager::initOffline does, so the main
thread's rand reaches it in the original's order. Measured: see
KunosSim.md, "The lighting".

The SunAnimator's pause (0x1401adc35) is `sim->pauseMenu` (Sim +0x110,
the in-race PauseMenu) visible — ours paused it on the ESCMenu shown after
loading, wrongly; fixed.

## The car's fake shadows — `CarFakeShadow` (acs.pdb 0x158), read 2026-11-23 (`ghidra_projects/decomp/fakeshadow.c`)

Fields: `width` 0x58, `length` 0x5c, `car` 0x60, `sim` 0x68, `txBody`
(Texture) 0x70, `txWheels[4]` 0x98, `tyreSideSize` 0x138, `bodyRefHeight`
0x13c, `heightGain` 0x140, `ambientGain` 0x144, `shFakeCarShadows` 0x148,
`localGL` 0x150.

* ctor 0x1400e0d80: GameObject "CAR_FAKE_SHADOW"; `localGL =
  graphics->createGLRenderer(6)`; a handler (lambda 9221bd8e →
  onNodeRenderEvent) on **`sim->carFakeShadowsNode->evOnRender`** (a
  NodeEvent in the Sim's scene graph — where, not read: Sim::initSceneGraph);
  `shFakeCarShadows = getShader("ksFakeCarShadows")`; INIReader on
  `content/cars/<unixName>/data/ambient_shadows.ini` (data.acd through
  INIReader); `tyreSideSize = 0.3`; not ready → width 2, length 4; else
  `[SETTINGS] WIDTH`, `LENGTH` (getFloat); `ambientGain = 0.5`,
  `bodyRefHeight = 0`, `heightGain = 0`; `content/cars/<car>/
  body_shadow.png` exists → `loadShadows`, else `generateFakeShadow`
  (0x1400e1430, not read).
* `loadShadows` 0x1400e1eb0: `txBody = resourceStore->getTexture(
  content/cars/<car>/body_shadow.png, false)`; `txWheels[i]` likewise from
  `content/cars/<car>/tyre_<i>_shadow.png`, i = 0..3.
* `onNodeRenderEvent(e)` 0x1400e22b0: only in the Opaque pass, the car
  `isConnected`, and the camera not a cube-map camera. `localGL.begin(
  eQuads, shFakeCarShadows)`; `color3f(3, 0, 3)` (0x40400000); world
  identity; texture slot 0 = txBody; depth no-write; alpha blend; cull
  front. The body quad: the four corners (∓width, 0, ∓length) — (−w, −l),
  (−w, +l), (+w, +l), (+w, −l) — through bodyTransform's matrix (row
  vectors: `x·M1j + M2j·0 + z·M3j + M4j`), each corner's y then set on
  `physicsState.groundPlane`: `y = (n·p + d) · (−1 / (n·(0, −1, 0))) · −1
  + y` (0 when n·(0,−1,0) = 0), plus 0.01 (0x3c23d70a); uvs (0, 1), (0,
  0), (1, 0), (1, 1); end. Then per wheel i: begin; texture 0 =
  txWheels[i]; m = suspensionMatrix[i]; heading = −row 3 minus its
  projection on the contact normal n (`h − (h·n)·n`), normalised (unless
  the length is 0); `setFromHeadingUp(m, heading, n)`; translation
  (suspensionMatrix[i].M41, tyreContactPoint[i].y, suspensionMatrix[i].M43);
  world = m; the quad (∓s, 0.01, ∓s) with s = tyreSideSize: (−s, −s) uv
  (0, 1), (−s, +s) (0, 0), (+s, +s) (1, 0), (+s, −s) (1, 1); end. After
  the four: depth normal, cull front.

Read afterwards (`fs_deps.c`, `fs_deps.asm`, `fakeshadow_render.asm`,
`isconn.asm`, `nodeevent.asm`):

* `physicsState.groundPlane` (+0x774): `Car::getPhysicsState` builds
  `plane4f(tyres[0], [1], [2].unmodifiedContactPoint)`; `plane4f(a, b, c)`
  0x140117ed0: n = (c − a) × (b − a) as (cz·by − cy·bz, cx·bz − cz·bx,
  cy·bx − cx·by), l² = (ny² + nx²) + nz², l² ≤ 0 or NaN → n 0, d 0; else
  n · (1/√l²), d = −((n.y·a.y + n.x·a.x) + n.z·a.z).
* `tyreContactPoint`/`tyreContactNormal` are `Tyre::contactPoint` (+0x3f4)
  and `contactNormal` (+0x400).
* `CarAvatar::isConnected` 0x1400d8b40: `carNode->isActive` (+0x210 →
  +0xd8).
* The corner transform: `((x·M1j + M2j·0) + z·M3j) + M4j`, the ground
  height `((((n.x·x + n.y·y) + n.z·z) + d) · (−1/denom)) · −1 + y` with
  denom = `(n.x·0 + n.y·−1) + n.z·0` — 0 → 0 (not y) — then + 0.01. The
  wheel heading: `dot = ((hx·nx) + hy·ny) + hz·nz`, `h − dot·n`,
  normalised by `1/√((y² + x²) + z²)` unless 0.
* **The scene graph** — `Sim::initSceneGraph` 0x140199d70: ROOT →
  BLURRED (TRACK, SKIDMARKS, **CAR_SHADOWS** — a NodeEvent) and UNBLURRED
  (BEFORE_CARS_NODE — NodeEvent, CARS — a CarNodeSorter, PARTICLES_NODE,
  RENDER FINISHED — NodeEvent), added in that order. Meshes draw during the
  traversal (`Mesh::render`; KunosSim.md: the PvsProcessor is fed by
  nothing), so the shadows land after the track and before the cars.
  `NodeEvent::render` 0x14021e5c0: when isActive (+0xd8) each evOnRender
  handler, then `Node::render`.
* ksFakeCarShadows: the pixel shader's alpha = `tex.r · 1.2`
  (0x3f99999a), its colour the fog's (`cbLighting[6].yzw` by the vertex
  shader's fog factor); the vertex colour (3, 0, 3) is not read by it.

Ported: `app/car_fake_shadow`, `render::NodeEvent`, our scene now the
Sim's graph (`app/session_view`: the track's Model under TRACK, the car
under CARS; the ideal line and the pit indicator under TRACK, as
`sim->trackNode->addChild`). Not ported: `generateFakeShadow` (cars
without body_shadow.png). Measured (`captures/camshot6`, step 3380): the
road around the car — pixels > 8/255 from 0.56 % to 0.044 %.

## The wheels — `SuspensionAvatar` (acs.pdb 0xe0), read 2026-11-23 (`ghidra_projects/decomp/susavatar.c`, `addmodel.asm`, `noderadius.c`)

`CarAvatar`'s ctor (0x1400cddc0) makes `carNode` "CARNODE" (a
NodeBoundingSphere) and `bodyTransform` "BODYTR" under it (the body
matrix; the LOD models go under it, CarLodManager::loadLod); car.ini
`[GRAPHICS] USE_ANIMATED_SUSPENSIONS` (getInt) 0 → `USING PHYSICS DRIVEN
SUSPENSIONS`, a SuspensionAvatar game object; else `USING ANIMATED
SUSPENSIONS`, a SuspensionAnimator (0xf0, not read).

Fields: `wheelTransforms[4]` 0x60, `susTransforms[4]` 0x80,
`discTransforms[4]` 0xa0, `rearAxle` 0xc0, `car` 0xc8, `graphicsRadius[2]`
0xd0, `isGraphicsRadiusInitialized` 0xd8.

* ctor 0x1401b2fe0: GameObject "SUSPENSION_AVATAR"; for each wheel a Node
  "WHEEL_TR", "SUS_TRANSFORM", "DISC_TRANSFORM", each `carNode->addChild`.
* `addModel(model)` 0x1401b32b0 (ISuspensionAvatar slot 0; CarLodManager::
  loadLod calls it for every LOD after ConstrainedObjectsManager::addModel):
  `content/cars/<car>/data/suspensions.ini` through `CarAvatar::openINI`;
  for i = 0..3, `model->findChildByName(name, true)` (vtable +0x28) on
  `wheelNames[i]` (WHEEL_LF, RF, LR, RR), `susNames[i]` (SUSP_*),
  `discNames[i]` (DISC_*): found → its matrix the identity with M41 =
  `[GRAPHICS_OFFSETS] <key>` (getFloat; the wheel's and the disc's key is
  the wheel's name, the suspension's its own), then `wheelTransforms[i] /
  susTransforms[i] / discTransforms[i]->addChild(node)` — Node::addChild
  (0x14020dd80) first removes a child from its old parent (vtable +0x20).
  `REAR_AXLE` found → a "REAR_AXLE_TRANSFORM" under carNode made once,
  the node identity and moved under it. The first call: `graphicsRadius[0]
  = get_node_radius(wheelTransforms[0], 0)`, `[1]` of `wheelTransforms[2]`,
  `GRAPHICS RADIUS: %f %f`.
* `get_node_radius(node, r)` 0x1401b2490: a Mesh (RTTI) → the largest
  |vertex.y| of its vertices (0x2c stride) when above r; then each child.
* `update(dt)` 0x1401b3840: `wheelTransforms[i]` and `discTransforms[i]`
  matrix = `physicsState.tyreMatrix[i]`, `susTransforms[i]` =
  `suspensionMatrix[i]` (world matrices: CARNODE is the identity);
  rearAxle = suspensionMatrix[2] with the translation `(s2 + s3) · 0.5`.

Ported: `app/suspension_avatar`; our scene now has CARNODE → BODYTR as
the original. Measured (`captures/camshot5`, blue_metallic):
`GRAPHICS RADIUS: 0.300470 0.317173` equal to the original's log; the
wheel region of the frame from 67.3/255 to 5.9.

## Lap records — `RaceTimingServices` (0xc0), `LapDB` (0xb0), the page's lap fields — ported 2026-11-23

Decompilation `ghidra_projects/decomp/racemanager_all.c`, `lapdb.c`,
`updatefromch.c`, `timeline.c` (SharedMemoryWriter::update); the helper
model's step list of `onLapCompleted` (`ghidra_projects/helper/
rts_onLapCompleted.jsonl`) checked against the lines used.

**From the physics thread to the game thread.** The transponder fires
`Car::evOnLapCompleted` / `evOnSectorSplit` on the physics thread;
CarAvatar's handlers push them into `lapQueue` (+0x11f8) and `splitQueue`
(+0x1220) (BufferedChannel, a concurrent queue). `CarAvatar::update`
(0x1400db830) calls **`updateFromChannels`** (0x1400dd390): every queued
lap first (CarAvatar::evOnLapCompleted), then every split
(evOnSectorSplit), then the tyre-compound channel and the collider mesh's
matrix. RaceManager's lambda 12a6a1fd (0x140135260) on evOnLapCompleted
calls `RaceManager::onLapCompleted`; RaceTimingServices' lambda f13f7862
(0x1401443f0) on evOnSectorSplit calls its `onSectorSplit`.

**`RaceManager::onLapCompleted(ev)`** (0x14013f380): `RaceTimingServices::
onLapCompleted(ev)` first; then offline: a qualify with `overtime_ms > 0`,
or a race — lap race: `leaderCompletedLaps = max(it, ev.lapCount)`, then
`isRaceOver(carIndex)` sets isOver (not read); timed race: after
`timeRaceEnded`, the extra lap logic — and the car's `setHasCompletedFlag`;
finally RaceManager's own evOnLapCompleted handlers.

**`RaceTimingServices`**: ctor (0x140143c60) GameObject
"RACE_TIMING_SERVICE", a handler on the Sim's evOnNewSession, per car
`getLapDB` and the evOnSectorSplit handler, `updateLeaderboard`.
**`getLapDB(car)`** (0x140144dc0): by the car pointer, made on first use
(`LapDB(car)` 0x140143bb0: empty, lastLapStartTime = (u32)(int64)
ksGetTime()); an invalid guid → "RaceTimingServices CRITICAL ERROR!
INVALID GUID CAR REQUESTED", ksGenerateCrash.

**`onLapCompleted(ev)`** (0x140145300): **`!ev.isValid` → nothing is
recorded**; the car's LapDB with `hasCompletedLastLap` → "Ignoring lap %d
from car %d because the session is over"; a Lap {lapTime, cuts, isValid =
cuts == 0, compound = CarAvatar::getCurrentCompoundShortName}. **Only while
`bestSplits` is non-empty** (resetCurrentLaps sized it): a 0 pushed onto
currentSplits, the first `sectors − 1` splits summed into it (int), then
`last = lapTime − sum` — the last sector; with cuts 0 the global and the
personal best of that sector; the lap's splits = currentSplits. Then
`bestLapSplit = lapTime − bestLap.time`; the lap pushed; `totalTime +=
lapTime`; with cuts 0: a faster (or first) lap becomes bestLap (time,
splits, cuts, isValid, compound) and `globalBestlap`; `instanceBestTimes[car]`
replaced unless it holds a time ≤ this one. Last: currentSplits emptied,
`lastLapStartTime = (u32)(int64)ev.eventTime`, `updateLeaderboard`.
**`onSectorSplit(ev)`** (0x140145940): currentSplits[i] = sectorTime
(missing earlier sectors filled with 0); with bestSplits and cuts 0 the
global / personal best of sector i. **`onNewSession`** (0x140145870):
every LapDB `reset` (0x140145bb0), the list emptied (the old LapDBs are not
freed) and made again. **`resetCurrentLaps`** (0x140145d30; RaceManager::
resetCurrentLaps from `initOffline`'s end and `setCurrentSession`):
bestSplits = sector-count zeros, globalBestlap 0, per car
personalBestSplits zeros, currentSplits emptied. The getters: getLapCount =
laps.size(); getLastLap the last (or an empty Lap); getBestLap; get/
setHasCompletedFlag. `update` (0x140146650) rebuilds and sorts the
leaderboard each frame; `getCarLeaderboardPosition` its 1-based index (−1
absent) — not ported.

**The graphics page** (`SharedMemoryWriter::update`, the page built in a
local from `local_1d8` = packetId; field = 0x1d8 − the local's offset):
completedLaps (0x84) = `RaceManager::getLapCount`; position (0x88) =
getCarLeaderboardPosition; **iCurrentTime, iLastTime, iBestTime (0x8c..)
= `avatar->physicsState.lapTime / lastLap / bestLap`** — the transponder's
t, lastLap, bestLap through Car::getPhysicsState, once per frame;
sessionTimeLeft; distanceTraveled (+= |body moved| since the last frame);
isInPit = CarAvatar::isInPit; **currentSectorIndex (0xa4) = the current
lap's split count; lastSectorTime (0xa8) = its last split, or with none the
last lap's last split (0 without one)**; numberOfLaps = the session's laps;
normalizedCarPosition (0xf8) = `car->splineLocatorData.npos` read straight
from the Car. On lap3 the page shows iLastTime one record before
completedLaps: the physics state reaches the frame before the queued event
is drained (not modelled — ours has no frame loop for it yet).

Ported: `app/race_timing_services` (LapDB, the ctor's LapDBs, getLapDB,
onLapCompleted, onSectorSplit, onNewSession, resetCurrentLaps, the getters,
`pageLapFields`). Test: `tests/test_race_timing_services.cpp` — lap3's
events give the original page's transitions (0/0/0 → 0/1/119209 →
1/0/60034). Not ported: the queues and their wiring into the app,
RaceManager::onLapCompleted's race-over logic, the leaderboard, the other
split getters, shutdown.

## RaceManager whole — the car-side functions (read 2026-11-23)

`tools/decomp_view.py ghidra_projects/decomp/racemanager_all.c <addr>…`
(the decompilation without its noise); `rm_lambdas.c`, `israceover.asm`,
`rm_misc.asm`. Online (ACClient) branches are the multiplayer block's and
are not ported; replay-mode branches wait for ReplayManager.

**acs.pdb's CarAvatar is 0x12a0 bytes; `Sim::addCar` allocates 0x12a8.**
`resetMandatoryPit` clears a qword at +0x12a0, past the PDB's layout, and
`isRaceOver` compares a float at +0x1278 where the PDB has `bool
isHeatChargingBatteries`. The PDB's CarAvatar is short by 8 bytes
somewhere; the fields used here up to +0x1298 (wasInPitlane +0x1295,
pitLaneEntryTime +0x1298) agree with the code. What +0x1278 and +0x12a0
are is not established (a live read of a CarAvatar would settle it).

**The getters** (offline: the RaceTimingServices call, else the stated
fallback): getBestLap() → `raceTimingServices->globalBestlap`, 0 without
it; getHasCompletedFlag / setHasCompletedFlag → RTS; getInstanceBestLap →
RTS::getInstanceBestTime, without RTS `physicsState.bestLap`; getLapCount →
RTS, without it `physicsState.lapCount`; getLaps → RTS (replay: the
replay's); getLastSplit, getSplit (both), getBestSplit, isBestSplit (0
time → false) → RTS; getLeaderLapCount → `currentSession.
leaderCompletedLaps`; getLeaderboard → RTS (replay: the replay's);
getLeaderboardFromSession(i): i ≥ the current index → getLeaderboard, else
`leaderboardHistory[i]`; getSessionHistory(i): `sessionHistoryList[i]` or
an empty OnSessionEndEvent; getSessionTotalTime(car) → RTS::getTotalTime
truncated to int; getCurrentSession / Index / Type → the fields;
getInvertedGridPositions, getPitWindowStart/End, hasExtraLap,
getTimetoWait → online only (offline 0 / false); isOfficialSpecialEvent →
the field; resetCurrentLaps → RTS::resetCurrentLaps.
**getCarLeaderboardPosition(car)** (0x140137ee0): replay → the replay's;
RTS → its position, −1 → `getCarRealTimePosition(car)`; no RTS → −1.

**`isRaceOver(car)`** (0x14013eae0): a race only — a lap race over when
the car's `getLapCount ≥ laps`; once `isOver`: the car's completed flag,
or it is in the pits, or `1.0f > float at CarAvatar +0x1278` (COMISS + JA
at 0x14013eba1; the field above) → true; else false.

**`getCarRealTimePosition(car)`** (0x140137f90): replay → 0; a race not
started → the car's `getSpawnPositionIndex("START")`; else its index in
`carsRealTimePosition` (by guid); absent → `throw logic_error("guid not
found in getCarRealTimePosition")`.

**`updateCarsRealTimePositions(dt)`** (0x1401428b0): each entry whose car
has `physicsState.normalizedSplinePosition < 0.5` (+0x984) while
getTimeToSessionStart < 0 → `crossedForTheFirstTime = true`; sorted by
lambda bb2d590c (0x140134bf0): a car not retired (`raceEngineer->car->
isRetired`, Car +0xf0) before a retired one, connected before not
(CarAvatar::isConnected), more laps (getLapCount) first; equal laps of 0:
crossed-for-the-first-time first; equal laps: the larger
normalizedSplinePosition first. Then per position i: approxPos −1 → i;
`approxPos = ((float)i − approxPos)·dt + approxPos`; sorted again by
approxPos ascending (lambda 9c0ab8d3).
**Sorting**: MSVC 2013's `std::_Sort` sorts up to 32 elements by
insertion (`_ISORT_MAX` 32: the `0x20 <` test in its code) — stable; so
`std::stable_sort` gives the same order for ≤ 32 cars (the leaderboard
too). Over 32 it is an introsort — not ported.

**`updateCarsEndRace(dt)`** (0x140142650): for every race-status entry:
`isRaceOver(guid)` → if the car is not in the pits, `resetTimer −= dt`;
below 0, for car 0 with a camera manager and no fade pending: lambda
254d89be (0x140133c00: `goToSpawnPosition("PIT")`, `setControlsLock(true)`)
on a 2.5 s fade (0x40200000). Any entry not over → done. All over: with no
EndSessionDisplayer or it inactive (GameObject::isActive +0x30) and no fade
pending: lambda 76cc1ff4 (0x140133c90: the session leaderboard hidden;
every car not in the pits to "PIT"; every car's controls locked;
`EndSessionDisplayer::displayResults`) on a 2.5 s fade.

**`resetMandatoryPit`** (0x140140600): per car `lockControlsUntilTime(0,
0, false)`, `resetPenalty(true)`, pitLaneEntryTime 0 (+0x1298),
wasInPitlane false (+0x1295), the qword at +0x12a0 0; then the pit window
0/0. **`checkMandatoryPit(car, t0, t1)`** (0x140136830): car 0 only, with a
pit window; reads ACClient's session — online only.

### `loadSessions`, `finalizeCurrentSession`, `SessionResultProcessor` (read 2026-11-23)

**`loadSessions`** (0x14013ecb0): Documents `cfg/race.ini` (INIReaderDocuments,
verbose); not readable → "race.ini not found", CRITICAL ERROR, crash.
`[BENCHMARK] ACTIVE` (when the section exists) → `Sim::benchmarkMode`
(prints "************ BENCHMARK MODE **************"); `[REPLAY] ACTIVE` ≠ 0
or benchmark → `initReplay`; else `[REMOTE] ACTIVE` ≠ 0 or
`Sim::forceOnline` → `initOnline`; else `initOffline`. Then per car the
race-status entry {car, 5.0, false, 0, 5.0} and the real-time entry {car,
false, −1}; `leaderboardHistory.resize(session count)`; offline lambda
12a6a1fd on every CarAvatar::evOnLapCompleted (→ onLapCompleted), online
lambda 52460f58. initOffline makes the RaceTimingServices near its end
(0x14013a6c0, the `new` at its line ~4602), then `resetCurrentLaps`,
`resetMandatoryPit`. Ported as `RaceManager::attachCars`.

**`finalizeCurrentSession`** (0x140136b30), offline: an OnSessionEndEvent
{the current session (copied field by field), a SessionResult}; a race
not over for car 0 (`!isRaceOver(0)`) → "RETIRING PLAYER FOR QUITTING THE
RACE BEFORE THE END" and car 0's `raceEngineer->car->isRetired = true`
(Car +0xf0); then `SessionResultProcessor(sim).getCompleteAIResults()`
(the "lambda 25321809 ctor" in the decompilation is SessionResultProcessor's
ctor folded by the linker: it stores the Sim) into the result; `total`
sized to the car count, for each car of `result.positions` the sum of its
laps' times (as floats) into total[guid]; for each car of `positions` a
LeaderboardEntry {car, total[guid], bestLaps[guid].time, lapCount[guid],
race, car->isBlackFlagged, hasCompletedLastLap 1} appended to
`leaderboardHistory[current index]`; `sessionHistoryList` grown to the
index and the event stored there; RaceManager's evOnSessionEnd handlers.
The online branch takes ACClient's laps and best laps.

**`SessionResultProcessor`** (acs.pdb: `sim` 0x0; the static `res`
SessionResult): **`getCompleteAIResults`** (0x140166c70): by the session
type — practice and qualify `processQualifyResults`, race
`processRaceResults`, drag `processDragResults`, anything else
`fetchBasicResults` — then a copy of `res`. **`fetchBasicResults`**
(0x140166230): res.laps emptied, then per car `RaceManager::getLaps(car)`
appended; positions = car-count × −1; then over `RaceManager::
getLeaderboard()` in order: position k = the entry's guid when
`isRaceOver(guid)`, else −1. **`processQualifyResults`** (0x140167110):
per car a BestLap {car, getBestLap(car), getLaps(car)} (0x68 bytes) and
the smallest best time (from 0x7fffffff); the overall best among cars with
laps; when that best is below `getSessionTimeLeft()`, every car but car 0
gets simulated laps — (int)(timeLeft / its best) of them, or 1 without
laps — built from the overall best lap (600000 when no car had one), with
rand (·3.0518509e-5 0x38000100), 0.7f (0x3f333333), 100 (0x42c80000) and
the cars' guiName compared … — read on in the next pass (not ported yet).

**`processQualifyResults`, completed** (0x140167110, the disassembly
`srp_q.asm`): res.laps, positions, lapCount, bestLaps emptied; a BestLap
{car, bestLap = getBestLap(car), laps = getLaps(car)} per car, the
smallest bestLap.time from 0x7fffffff; the overall best: among cars with
`getLapCount ≠ 0` the smallest getBestLap time (from 0x7fffffff), with its
car, `found`. When `(int)smallest < (int)getSessionTimeLeft()`: for every
BestLap whose car's guid ≠ 0, n = 1 without laps, else (int)(timeLeft /
(double)bestLap.time) simulated laps, each: lap = the overall best; not
found → time 600000; found and the overall best car's guiName (+0x178)
differs from this car's → the fastest getBestLap among cars of this car's
guiName with laps, when faster than lap; the car with more than one lap →
its own bestLap instead; `t0 = lap.time`; **`lap.time += (int)((((float)
rand() · 3.0518509e-5f) − 0.7f) · 100.0f)`** (CVTDQ2PS, MULSS, SUBSS
0x3f333333, MULSS 0x42c80000, CVTTSS2SI — the main thread's rand); each
split `−= (int)((float)(int)(t0 − lap.time) / (float)splitCount)`; the
BestLap's bestLap replaced when 0 or slower; the lap appended. Then per
BestLap: res.bestLaps ← bestLap, res.laps ← laps, res.lapCount ← laps
count; the BestLaps sorted by lambda 36ece0bc (`_Med3` 0x1401640a0: a
before b when a.time ≠ 0 and (b.time = 0 or a.time < b.time)); positions
← their guids in that order.

**`processRaceResults`** (0x140167f30), read in part: fetchBasicResults;
every car not over → positions[getCarRealTimePosition(car)] = guid; car 0
not over → its guid moved to the end of positions; then per position: a
car null → res.laps cleared and, for cars 1.. not retired (Car::isRetired),
lapCount ← the session's laps, the retired ones their getLapCount — and
return; a car not retired with no laps → the same; a retired car →
`disqualifyCar(car, positions)`. Then per car its average lap
(`getAverageLap`, an empty Lap without laps); for cars 1.. not retired and
not over: `iVar = laps − getLapCount` (1 once the session isOver) simulated
laps each `time = (int64)((float)time + d)` with `d = (((float)rand() ·
3.0518509e-5f · 2.0f) − 1.0f) · delta` and every split `+= d / count`
(`delta`: a variable — not read yet); then per car (not retired) the sum
of its laps' times and its lap count into DataOrderStruct {guid, laps,
total} (0xc), retired ones into DataOrderStructRetired {guid, laps} (8);
each sorted (lambdas f7bb001a, e351d569 — not read yet); positions = the
finishers in order, then the retired.

**`processRaceResults`, completed**: `delta` is the global float at
0x1415197e0 (`?delta@@3MA`), **500.0** in the image (.data; who writes it
is not read). Each simulated lap: `d = ((((float)rand() · 3.0518509e-5f) ·
2.0f) − 1.0f) · delta` (0x38000100, 0x40000000, 0x3f800000), `time =
(u32)(int64)((float)time + d)`, every split `= (u32)(int64)(d / (float)n +
(float)split)` (n the split count, + 2⁶⁴ when negative as size_t). The
finishers' sort (lambda f7bb001a, `_Med3` 0x140164130): more laps first,
equal laps the smaller total time; the retired ones' (lambda e351d569,
`_Insertion_sort1` 0x140163ba0): **fewer laps first**. DataOrderStruct
{avatarIndex, lapCount, totalTime} (0xc), DataOrderStructRetired
{avatarIndex, lapCount} (8). **`disqualifyCar(car, positions)`**
(0x140166100): its guid moved to the end. **`getAverageLap(car)`**
(0x140166730): laps = `getLaps(car, false)`; the result's splits = zeros,
as many as the last lap's; more than one lap → the first dropped; exactly
one → with a current lap that has splits, the lap's split 0 = the current
lap's split 0 and its time = the sum of its splits; then the time and
each split summed over the laps and divided (unsigned 64-bit) by their
count (none → a division by zero in the original; only called with laps).
**`processDragResults`** (0x140166d70): positions resized to 2; the laps
from the `DragMode` game object's map (car → laps) — DragMode is not
ported, nor is this.

**In the app (2026-11-23)**: `app/physics_race_cars.h` is the one car's
IRaceCars over PhysicsSession (isInPit as CameraModeStart's, the spline
position from SplineLocatorData, the transponder's lap counts and t, the
tyres' loads; the black flag, the physics state's isRetired, the compound
short name, the mandatory-pit penalties not ported). `main.cpp` attaches it
before setCurrentSession(0), routes setCurrentSession's penalty mode and
startRace's start time into the PhysicsEngine (`setCurrentSessionStartTime`
0x140264590), and each frame, before RaceManager::update, hands the
transponder's queued laps to `onLapCompleted` and splits to the timing
services (updateFromChannels' order: laps first). PhysicsSession gives the
physics an offline race's `startTimeMS = DBL_MAX` (the session's start,
copied by PhysicsAvatar's lambda 910a5785) so the lap clock stands until
the Drive's startRace. Not measured in the app: no lap is driven there yet.

### RaceManager's texts, renderHUD and the session getters (read and ported 2026-12-08)

`ghidra_projects/decomp/rm_hud.c`, `ghidra_projects/disasm_rm_text.txt`.
Every getter below has a `sim->client` branch (ACClient's
`RemoteSession` through `convertRemoteSession` 0x140136a50: time →
durationMinutes, laps, name, type, isTimedRace, spawSet "START" for a race
else "PIT", "PIT" for a spectator, startTime) — the multiplayer's, not
ported. Offline:

| function | address | offline |
|---|---|---|
| `getCurrentSession` | 0x140138220 | a copy of `currentSession` |
| `getCurrentSessionType` / `getCurrentSessionIndex` | 0x140138300 / 0x1401382d0 | the fields |
| `getSessionInfo(i)` | 0x140139d70 | `sessions[i]` for 0 ≤ i < count, else `Session()` |
| `getInvertedGridPositions`, `getPitWindowStart`, `getPitWindowEnd`, `getTimetoWait`, `hasExtraLap` | 0x140138550, 0x140138d60, 0x140138d40, 0x14013a130, 0x14013a150 | 0, 0, 0, 0.0, false |
| `getSplit(car)` | 0x14013a010 | online and not car 0 → −1; RaceTimingServices', else −1 |
| `getSplit(car, i)`, `getBestSplit(i, global, car)`, `getLastSplit(car, i)` | 0x14013a070, 0x140137eb0, 0x1401389d0 | RaceTimingServices', else 0 |
| `isBestSplit(i, t, global, car)` | 0x14013eaa0 | t 0 → false; RaceTimingServices', else false |

**`getPracticeQualifyText`** (0x140138d80): `left = (int)getSessionTimeLeft()`
(CVTTSD2SI); `left > −1` → `timeToWString(left, false, false)`. Else a
practice: durationMinutes 0 (UCOMISS 0x140138f93) → "", else
acTranslate("PRACTICE OVER"); car 0's completed flag and a qualify →
"QUALIFY OVER"; otherwise "OVERTIME". (Online: the client's
`hasPlayerFinished` picks PRACTICE OVER / QUALIFY OVER.)

**`getRaceText`** (0x140139150). `toStart = (float)getTimeToSessionStart()`
(CVTSD2SS), compared with 10000 (0x1404c5f30 = 0x461c4000); its int is
CVTTSS2SI of the float (the decompiler prints `(int)dVar9`, the
instructions convert the float). "Pit open" = `pitWindowStartTime > 0 &&
pitWindowEndTime == 0 && !car0.wasInPitlane (+0x1295)`; the end lap is
the client's `pitWindowEnd`, offline 0 (MOVZX of R12W).

* A lap race (`!isTimedRace`, 0x14013970f): a wstringstream gets either
  `leader + 1` (operator<<(unsigned)), L" / " (0x1404cbbb8), `laps`
  (operator<<(int)), " " (narrow, 0x1404b9854) when toStart < 10000, or
  `timeToWString((int)toStart)`. Then `leader == laps − 1` → "LEADER IS ON
  FINAL LAP"; `laps ≤ leader` (unsigned) → offline car 0's lap count
  below laps "FINAL LAP" else "RACE OVER" (online by `hasPlayerFinished`).
  Pit open → append L"  -  PIT OPEN (" (0x1404cbb08) +
  `std::to_wstring(unsigned)` (0x14005c8f0) of `end − leader − 2` + L"L)"
  (0x1404cbbc0) — unsigned, so offline it wraps (4294967294 at leader 0).
* A timed race: toStart ≥ 10000 → `timeToWString((int)toStart)` (online
  with a pit window: + L" - " + the translated "Remember to add min. 1
  litre…"). Else `left = (int)getSessionTimeLeft()`; `left < 1` → offline
  "" (online: RACE OVER / FINAL LAP / LEADER HAS 2 LAPS TO GO / LEADER IS
  ON FINAL LAP by the client's flags). `!(startTime < game->now)` (COMISD
  0x1401393b3) → "". Pit open → `timeToWString(left) + "  -  PIT OPEN (" +
  timeToWString((int)((double)(int)(end · 60000) − (now − startTime))) +
  ")"` (IMUL 0xea60, CVTDQ2PD, two SUBSD, CVTTSD2SI); else
  `timeToWString(left)`.

Its one caller is `SessionStatusSystemMessage::update` (0x140169bc0, not
ported), with `getPracticeQualifyText` twice.

**`renderHUD`** (0x14013f960): nothing while the pause menu or the ESC menu
is visible or in replay mode. A qualify with `carsRaceStatus[0]`'s car in
the pit and completed → acTranslate("Qualify finished waiting for") + " " +
the count of `carsRaceStatus` cars not completed + " " + acTranslate("cars"),
`font->blitString((float)(graphics.width / 2), 90 (0x42b40000), text, 1,
eAlignCenter)` — the width an int (+0x14), divided as an int. Then, a race
only, `isRaceOver(0)`, the end-session displayer absent or hidden, car 0
not black-flagged: a wstringstream "Race" " : " position, "st"/"nd"/"rd"
(positions 1–3) else "th", " " "place" endl, "Session Over" endl, every
word through acTranslate, blitted the same way. The font: the ctor's
`Font(eFontProportional, 24 (0x41c00000), false, false)` (0x140132db0),
white (Font::Font 0x140200bb0 sets color 0xffffffff, currentAlpha 1).

Ours: `RaceManager::getSessionInfo`, the getters, `getPracticeQualifyText`,
`getRaceText`, `renderHUD` (src/app/race_manager.*), the HUD drawn by the
RACE_MANAGER node (`Sim::renderRaceManagerHUD`); test_race_manager_cars.
Not checked against a frame of the original yet.

## The car's 3D: init3D, CarLodManager, the wheel and the drivers (read 2026-11-24)

Files: `ghidra_projects/decomp/caravatar_init.c`, `driver.c` (not in git).
Ported: `src/app/car_lod_manager.h`, `driver_model.h`, `session_view.cpp`,
`main.cpp`.

**`CarAvatar::init3D`** (0x1400d3b90), in order: the car node
(`NodeBoundingSphere` radius 4, `CarNodeSorter::addCar`), `bodyTransform`;
**`initDriver`** (0x1400d7380: when `data/driver3d.ini` exists,
`DriverModel(this, graphics, true)` → driverModel_HR, then `(…, false)` →
driverModel_LR, each a game object of the CarAvatar and its root added to
bodyTransform); …; the node **"STEER_TRANSFORM"** → steerTransformHR, added
to bodyTransform, bodyTransform added to the car node; then the
`ConstrainedObjectsManager`, the suspension avatar and CarLodManager. So
bodyTransform's children: the HR driver, the LR driver, STEER_TRANSFORM,
the LOD models.

**`CarLodManager`** (acs.pdb 0xb0: debugMode 0x58, lods 0x60, car 0x78,
font 0x80, currentLod 0x88, cockpitHRDistance 0x8c, driverHRDistance 0x90,
proViewNodes 0x98; `CarLodDef` 0x68: filename, in 0x20, out 0x24, index
0x28, nodes 0x30, cockpitHR 0x48, cockpitLR 0x50, steerHR 0x58, steerLR
0x60). **ctor** (0x1400e2f80): GameObject "CAR_LOD_MANAGER", a monospaced
Font 24; `data/lods.ini` (openINI): [COCKPIT_HR] DISTANCE_SWITCH (0 → 2.0);
driverHRDistance 15, [DRIVER_HR] DISTANCE_SWITCH when the key exists;
[LOD_n] while the section exists: FILE, IN, OUT (the record starts {0,
10000}), index n; `loadLod` for each; car 0: the "lodDebug" console
variable; a handler on the game's Event<float> (+0x210).
**`loadLod(def)`** (0x1400e4370): a KN5IO with `content/cars/<car>/skins/
<getCurrentSkin>`; `KN5IO::load(content/cars/<car>/<FILE>)`,
`GraphicsManager::compile`; the model into def.nodes and under
bodyTransform; `data/suspensions.ini`; `printf("INIT LOD:%d")`; for i in
0..3 the model's `wheelNames[i]`, `susNames[i]`, `discNames[i]` when found
→ def.nodes; REAR_AXLE → def.nodes; **LOD 0 only**: `initNoBodyNodes`
(0x1400e3fa0: `data/proview_nodes.ini` read when newer than the kn5, else
**written into the install** — "CREATING proview_nodes.ini"), then
`STEER_HR`: steerTransformHR.matrix = orgSteerMatrix = its getWorldMatrix
(`mat44f::print` of it — log.txt's four `|…|` lines, column by column), its
matrix the identity, into def.nodes, `steerTransformHR->addChild(it)`,
def.steerHR; missing → "ERROR: CANNOT FIND STEER_HR IN FILE: " on the
console. **Every LOD**: `STEER_LR` likewise but without the two matrices
(its world printed); COCKPIT_HR, COCKPIT_LR; `ConstrainedObjectsManager::
addModel`, `suspensionAvatar->addModel(model)`.
**`updateLodVisibility`** (0x1400e5810): d = `(|camera − bodyMatrix
translation| (√((dy²+dx²)+dz²), 0 when 0) · fov · 0.016666668) /
lodDistDivisor` (1.0 at 0x141516e80; · 10 in eTrack); currentLod −1; per
LOD: its nodes active iff `!(d < in || out ≤ d)` (currentLod = index); d >
cockpitHRDistance: both cockpits → HR off, LR on (only LR: LR on); both
steers → HR off, LR on; else: HR on and LR off when both (only one: that one
on); `car->isDriverHR = d ≤ driverHRDistance`; the pro view's nodes off on
LOD 0 with useProView on board. `update` (0x1400e57c0): every proViewNode
active.

**`CarAvatar::update`** (0x1400db830), the 3D part after `makeBodyMatrix`
and bodyTransform's matrix: unless `lockVirtualSteer` on board,
`steerTransformHR = XMMatrixMultiply(createFromAxisAngle((0,0,1),
getGraphicSteerDeg() · 0.017453 (0x3c8ef998)), orgSteerMatrix)`, else
orgSteerMatrix; with lockVirtualSteer each driver's `lockAnimation` = on
board (and `setLockedPosition` on board); `driverModel_HR` active =
isDriverHR, LR the other; the shown one: car 0 in eStart → `setVisible
(false)` and the door open; else the door closed, `setVisible(!dash)`
(eDrivable's eDash on the focused car), steerTransformHR/LR active the
same, `hideArmsInCockpit` → `setVisible(!onBoard)`, `hideSteer` → the same
and the steer transforms `!onBoard`; then getAIState, ERS, skid marks, the
filtered speed. `lockVirtualSteer`, `hideArmsInCockpit`, `hideSteer`:
`initCommonPostPhysics` (0x1400d6190), Documents' `cfg/video.ini`
[ASSETTOCORSA] LOCK_STEER, HIDE_ARMS, HIDE_STEER when the section exists.
`graphicSteerLockDegrees` (initPhysics): `physics->steerLock`, replaced by
Documents' `cfg/gameplay.ini` [STEER_ANIMATION] MAX_DEGREES when non-zero
and smaller.

Measured: ours prints the original's orgSteerMatrix lines exactly
(`captures/lap_case10/log.txt`). Not ported: the pro view
(`proview_nodes.ini` — the original writes it into the install, rule 5),
the constrained objects, the console's lodDebug HUD.

## The mirrors — `MirrorTextureRenderer`, `CarMirrorManager`, `VirtualMirrorRenderer` (read 2026-11-26)

Decompilation `ghidra_projects/decomp/mirrors.c`, disassembly `mirrors.asm`
(the camera fields Ghidra leaves as `_padding_`), `kglresolve.asm`
(`Camera::Camera`, `isCameraOnBoard`, `isVirtualMirrorOn`); the Sim's side
in `sim_ctor.c`, `sim_render.c`; the CarAvatar's in `caravatar_init.c`.

### Who makes what

* `Sim::Sim` (0x140192070, after the SkyBox, initSceneGraph and the
  WarningReporter, 0x140192c7e): with `cfg/video.ini` (Documents) ready
  and `[MIRROR] SIZE` ≠ 0 → `mirrorTextureRenderer` (Sim +0x180) =
  `new MirrorTextureRenderer(this)`. Later (0x1401951db), when it exists:
  `virtualMirrorRenderer` (Sim +0x280) = `addGameObject(new
  VirtualMirrorRenderer(this))`; with `isVrConnected`, its node set
  inactive. `isVirtualMirrorForced` (+0x1e2) starts the game at once
  (`startGame`), as autoDrive does.
* `CarAvatar::init3D` (0x1400d3b90, at 0x1400d45c0) →
  `initMirrorMaterials` (0x1400d75f0): when the Sim has a
  mirrorTextureRenderer, `addGameObject(new CarMirrorManager(this,
  &mirrorTextureRenderer->texture))` (0x78 bytes).
* `CarAvatar::mirrorPosition` (+0x120): `initCommon` reads car.ini
  `[GRAPHICS] MIRROR_POSITION` (getFloat3) into it, then `DRIVEREYES` into
  `driverEyesPosition`, then **`mirrorPosition.y, .z = driverEyesPosition.y,
  .z`** — only MIRROR_POSITION's x survives (lotus_elise_sc: (0.0,
  0.875721, −0.217415)). The ctor and `initCommon` zero it first. The
  console has `mirrorpos.x/y/z` on car 0's.

### `MirrorTextureRenderer` (acs.pdb 0x68)

| offset | field | type |
|---|---|---|
| 0x0 | `texture` | `Texture` (0x28: kid, fileName) |
| 0x28 | `renderSmoke` | bool |
| 0x29 | `hasBeenRendered` | bool |
| 0x30 | `sim` | Sim* |
| 0x38 | `rendering` | bool |
| 0x39 | `highQuality` | bool |
| 0x40 | `camera` | CameraMirror* |
| 0x48 | `ghostCar` | GhostCar* — never set in these functions (purpose not established) |
| 0x50 | `renderTargetMS` | RenderTarget* |
| 0x58 | `renderTargetNormal` | RenderTarget* |
| 0x60 | `nullShadowRenderTarget` | RenderTarget* |

**Ctor** (0x140113c40): every field zero / false / null, `sim`.
`cfg/video.ini` (Documents): `highQuality = [MIRROR] HQ > 0`; `size =
[MIRROR] SIZE` (int); `height = size / 4` as a signed division (CDQ, AND 3,
SAR 2 at 0x140113e3b). With `highQuality`: `renderTargetMS =
RenderTarget(graphics, eR16G16B16A16_MS, size, height, colour, depth, 1)`.
Always: `renderTargetNormal = RenderTarget(graphics, eR16G16B16A16, size,
height, true, true, 1)`; `nullShadowRenderTarget = RenderTarget(graphics,
eR32F, 1, 1, false, true, 1)` (depth only). `texture` = `Texture(
renderTargetNormal)` (0x1401fde40: `kglCreateTextureFromRT(kidColor)`).
`camera = new CameraMirror("MIRROR_CAMERA", graphics)`; `camera->
renderTarget` (+0x190) = `renderTargetMS` (null without HQ); `camera->skyBox`
(+0x98) = the scene camera's (`Sim::getSceneCamera` +0x98); `camera->maxLayer`
(+0x1ac) = 0 (int 0 → 0.0f). `system/cfg/assetto_corsa.ini` (verbose):
with `[MIRRORS]`: `fov` (+0x8) = `FOV`, `farPlane` (+0x74) = `FAR_PLANE`
(getFloat); without: 10 (0x41200000), 400 (0x43c80000). Then `aspectRatio`
(+0x1a8) = `(float)size / (float)height` (CVTDQ2PS both, DIVSS at
0x14011423f); with `highQuality`, `farPlane` = 800 (0x44480000).
`cfg/video.ini` again: when ready, `renderSmoke = [EFFECTS]
RENDER_SMOKE_IN_MIRROR > 0`. The camera's other fields are `Camera::Camera`'s
(KunosSim.md "Camera::Camera"): nearPlane 0.1, clear mode ColorAndDepth,
clear colour (0, 0, 0, 1), clearDepth 1.

The bottle's values (2026-11-26): video.ini `[MIRROR] SIZE=512`, `HQ=0`,
`[EFFECTS] RENDER_SMOKE_IN_MIRROR=1`; assetto_corsa.ini `[MIRRORS] FOV=10`,
`FAR_PLANE=400` → a 512 × 128 R16G16B16A16_FLOAT target, aspect 4, fov
10°, far 400, no MS target.

**Dtor** (0x1401143a0): `Texture::release`, the MS and normal targets and
the camera deleted (vtable +0); `nullShadowRenderTarget` is not deleted.

**`render(dt)`** (0x140114410), its profiler counter
`MirrorTextureRenderer::render`:

1. `rendering = true`; the ideal line's `isActive` (`sim->track` +0x150 →
   `idealLine` +0x58 → Node +0xd8) kept and set false;
2. `nullShadowRenderTarget->clear()` (colour (0,0,0,1)… — it has only a
   depth: depth 1); `setShadowMapTexture(i, nullShadowRenderTarget)` for
   i = 0, 1, 2, 3; `setShadowMapMatrix(i, identity)` for i = 0, 1, 2 (not
   3);
3. with `renderTargetMS`: `kglSetSamplerPS(samplerStates.samplerAniso
   (GM +0x3d0), 0)`, target = MS; else `kglSetSamplerPS(samplerLinearSimple
   (GM +0x3f8), 0)`, target = normal; `setRenderTarget(target)`;
   `setViewport(0, 0, normal->width, normal->height)`;
4. the focused car (`getCar(getFocusedCarIndex())`): `camera->matrix`
   (+0xc) = its `bodyTransform->matrix` (Node +0x8, four MOVUPS);
   `car->setVisible(false)`; then `camera->matrix =
   XMMatrixMultiply(T, camera->matrix)` with `T` the identity whose fourth
   row is `(mirrorPosition.x, .y, .z, 1.0)` (rows 0x1404ae810/820/830, the
   1.0 from 0x1414196f0) — row vectors: the camera sits at mirrorPosition
   in the body's frame, with the body's axes, so it looks along the body's
   −z (backwards: the camera looks down its row 3's negative);
5. `camera->renderOpaque(sim->rootNode, dt)`;
6. without `highQuality`: when `renderSmoke`,
   `camera->renderTransparent(sim->particlesNode, dt)`; with it:
   `particlesNode->isActive` kept, set to `renderSmoke`,
   `renderTransparent(sim->rootNode)`, restored;
7. `camera->renderTransparent(sim->beforeCarsNode, dt)`;
8. `car->setVisible(true)`; with the MS target:
   `kglResolveRenderTarget(MS->kidColor, normal->kidColor, 1)` (src, dst:
   kgl.md); `kglSetSamplerPS(samplerAniso, 0)`;
9. `rendering = false`; the ideal line's `isActive` restored;
   `hasBeenRendered = true`.

No render target is set back: the caller's next pass sets its own.

**Who calls it**: `Sim::renderScene` (0x14019e570) after
`WorldMatrixTraverser::traverse(rootNode)` and before the scene camera's
render (vtable +0x38): with a mirrorTextureRenderer, when
`isCameraOnBoard(focused car)` — or the mirror has never been rendered —
or the virtual mirror's node is active and `isVirtualMirrorOn()`; the 3D
GUI node (`node3DGUI` +0x2b8, when it exists) inactive around the call.
So outside the cockpit the mirror texture keeps the last frame drawn.

### `ACCameraManager::isCameraOnBoard(car)` (0x1400336f0), `isVirtualMirrorOn` (0x140033760)

`isCameraOnBoard`: `car->getGuid()` equals `sim->getFocusedCarIndex()`
and (`mode` (+0x120) = eCockpit (0), or `mode` = eDrivable (2) with
`cameraDrivable` (+0xc0)`->currentMode` (+0x58) = eDash (4)).
`isVirtualMirrorOn`: `(mode & ~2) == 0` — eCockpit or eDrivable.

### `CarMirrorManager` (acs.pdb 0x78: GameObject 0x58, `car` 0x58, `objects` 0x60)

`MirrorObject` (0x28): `mesh` 0x0 (Mesh*), `inMaterial` 0x8,
`outMaterial` 0x18 (shared_ptr<Material>).

**Ctor** (0x1400e5f20): GameObject "MIRROR_MANAGER"; `car`;
`CarAvatar::openINI("content/cars/<unixName>/data/mirrors.ini")` (data.acd
first, as every car file). When ready, for i = 0, 1, … while the section
`MIRROR_<i>` exists: `name = [MIRROR_i] NAME`;
`Node::getNodeChild<Mesh>(car->bodyTransform, name, true)` (recursive);
when the mesh exists **and has a material** (Mesh +0x138):

* `inMaterial = new Material("MIRROR_IN", graphics)`: `setShader(
  "ksPerPixel")`, `setTexture("txDiffuse", texture)`, `ksDiffuse` 0,
  `ksAmbient` 0, `ksEmissive` (1, 1, 1), `ksSpecular` 0, `ksSpecularEXP`
  1.0 (0x3f800000);
* `outMaterial = new Material("MIRROR_IN", graphics)` (the same name):
  `setShader("ksPerPixelReflection")`, `setTexture("txDiffuse",
  texture)`, `ksDiffuse` 0, `ksAmbient` 0, `ksEmissive` (1, 1, 1),
  `ksSpecular` 0, `ksSpecularEXP` 255.0 (0x437f0000), `fresnelMaxLevel`
  1.0;
* `{mesh, inMaterial, outMaterial}` pushed into `objects`.

The mesh's own material is not kept: `update` replaces it in the first
frame. A missing mesh, or one without a material, is skipped silently.
lotus_elise_sc: `MIRROR_0` CHASSIS_mesh_SUB4, `MIRROR_1` L_DOOR_mesh_SUB1,
`MIRROR_2` R_DOOR_mesh_SUB1.

**`update(dt)`** (0x1400e6fc0): `onBoard = isCameraOnBoard(car)`; each
object's `mesh->material` (+0x138) = `onBoard ? inMaterial : outMaterial`
(a shared_ptr copy).

### `VirtualMirrorRenderer` (acs.pdb 0x78)

| offset | field | type |
|---|---|---|
| 0x0 | GameObject | 0x58 |
| 0x58 | `nodeVirtualMirror` | Node* |
| 0x60 | `sim` | Sim* |
| 0x68 | `keyboardTrigger` | Trigger (0xc) |
| 0x74 | `tripleScreenPassesCount` | int (0 from the ctor; not used in these functions) |

**Ctor** (0x1401d1ab0): GameObject "VIRTUAL_MIRROR_RENDERER"; `sim`;
`nodeVirtualMirror = new Node("VIRTUAL_MIRROR")` added to `sim->rootNode`
(vtable +8, addChild) — an empty node, only its `isActive` is used; a
handler on the Game's `evOnPreGUI` (Game +0x1c8) calling
`renderVirtualMirror(dt)` (lambda b0a8ece4, `_Do_call` 0x1401d1e70). With
`sim->useMousePitstop` and not `isVrConnected`: the node active, done.
Else: inactive; `cfg/gameplay.ini` (Documents): when ready and
`[VIRTUAL_MIRROR]` exists, `isActive = [VIRTUAL_MIRROR] ACTIVE ≠ 0`.

**`update`** (0x1401d2190): `keyboardTrigger.ignoreSubsequentTrue(
GetAsyncKeyState(0x7a) ≠ 0)` (VK_F11) and not `isVrConnected`: with
`useMousePitstop` the node forced active and the system message
("VIRTUAL MIRROR", "Virtual Mirror is forced ON by the Server"); else
toggled, the message ("VIRTUAL MIRROR", "ON" / "OFF"), both through
`acTranslate`.

**`shutdown`** (0x1401d20d0): when not (useMousePitstop and not VR):
`WritePrivateProfileStringW("VIRTUAL_MIRROR", "ACTIVE", isActive ? "1" :
"0", <Documents>/Assetto Corsa/cfg/gameplay.ini)`.

**The handler** (lambda b0a8ece4, `_Do_call` 0x1401d1e70, `vmlambda.c`):
`renderVirtualMirror(dt)` only when `nodeVirtualMirror->isActive` — F11's
switch.

**`renderVirtualMirror(dt)`** (0x1401d1ea0): only when
`isVirtualMirrorOn()`. `setDepthMode(eDepthOff)`,
`setScreenSpaceMode()`; with `W`, `H` the video mode (`videoSettings.width`,
`.height`, CVTDQ2PS):

    h = (H * 0.00092592591f) * 128.0f          // 0x3a72b9d6 = 1/1080; 0x1404dfabc
    w = (h * 0.0078125f) * 512.0f              // 0x1404dfab8, 0x1404c0b1c
    x = (W - w) * 0.5f                         // 0x1414196ec

`setBlendMode(eOpaque)`, `setCullMode(eCullNone)`, `clearTextureSlot(0)`,
`setTexture(0, mirrorTextureRenderer->texture)`; the colour 1.0, or 0.3
(0x1404ada54) when `videoSettings.ppHDREnabled` (GM +0x48);
`gl->begin(eQuads, null)`: (u, v) (1, 0) at (x, 85), (1, 1) at (x, 85 + h),
(0, 1) at (x + w, 85 + h), (0, 0) at (x + w, 85) (85: 0x1404b3728; `x + w`
is one ADDSS of the two); `end`; `clearTextureSlot(0)`. The u runs 1 → 0:
the image is flipped left to right.

### Not ported with this pass

`VirtualMirrorRenderer::shutdown`'s write into Documents' gameplay.ini
(the bottle's Documents is the original's: ours does not write the
original's settings); the F11 system message (SystemMessage, phase 3);
`useMousePitstop` (the server's) and VR (both false here); the 3D GUI
node's switch around the mirror's render (`node3DGUI`, not ported). The
HQ path (MS target, resolve) is ported but not measured: the bottle runs
HQ=0. All in not-ported.md.

Ported: `app/mirror_texture_renderer.*`, `app/car_mirror_manager.*`
(with `getNodeChild<Mesh>`), `app/virtual_mirror_renderer.*`,
`CarAvatar::initMirrorPosition`, the Sim's share in `app/sim.cpp`.

### Measured (2026-11-26)

* **log.txt**: ours prints the original's `Creating render target 512
  128`, `[MIRRORS] FOV: 10.000000`, `[MIRRORS] FAR_PLANE: 400.000000` right
  after the first `Update Clouds Generation` (`captures/lap_case10/log.txt`
  lines 389–391) — one colour target (HQ=0; the null-shadow target has no
  colour, so no line).
* **The cockpit** (`captures/mirror_orig`: `tools/ac_camera_probe/run.sh
  <dir> 6 0x70`, F1 one second after TIME TO INIT, the shot at step 4315;
  ours `--key-script` (F1) `--camera` `--clouds` `--shot-at-step 4315`):
  the rear-view mirror (CHASSIS_mesh_SUB4, inMaterial) region
  [1090,165]–[1390,240]: mean |d| 2.08/255, median 0, signed mean per
  channel within ±0.5, 3.7 % of pixels > 8 — all on edges (the fence posts,
  the trees' outline, the far bridge); the main view's road 0.96, 0.3 %.
* **Outside** (`captures/mirror_orig_f6`: F1, then F6 ×3 — car camera 2,
  behind the seat — shot at step 4913; ours with the same keys): the
  rear-view mirror carries outMaterial. `ksPerPixelReflection_ps` (dxbc_msl
  `--dump`): with `cb5[0].z` (isAdditive) 0 the colour is
  `lerp(texture·emissive + specular, cubemap, f)`, `f = min(pow(1 − n·v,
  fresnelEXP) + fresnelC, fresnelMaxLevel)`; outMaterial leaves fresnelEXP
  and fresnelC at 0 → `f` = 1: **the mirror seen from outside shows the
  cube map, not the mirror texture** (with `[CUBEMAP] FACES_PER_FRAME=0`
  the static cube map's ground). First the original's was dark olive,
  median (24, 26, 17), ours (71, 70, 40): the cube's ground lit in ours,
  in shadow in the original (the null shadow view — "The cube map",
  "The static cube's state"). With kgl's null view fixed (2026-11-26; the
  original's skin, orange_metallic, in `--race-ini`): median (24, 26, 17)
  equal; region [750,365]–[890,415] mean |d| 0.61, 0.32 % of pixels > 8
  (was 26.3, 67 %); the scene through the windscreen 0.57.
* The benchmark frame (no mirrors: `!bench`) pixel-identical to HEAD's,
  its log the same; the start camera frame (fixed skin, camshot7's camera)
  differs from HEAD's only on the door mirror (outMaterial now), 0.15 % of
  pixels.

### `Node::getNodeChild<Mesh>(name, recursive)` (0x1400e5d50)

Each child in order (`nodes` +0x90): its name (+0xb8) compared with
`name`; equal and `__RTDynamicCast` to `Mesh` non-null → that mesh; else,
with `recursive`, `getNodeChild<Mesh>` on that child, a hit returned.
Null when no child has it. A SkinnedMesh is not a Mesh (acs.pdb: both
derive from Renderable).
