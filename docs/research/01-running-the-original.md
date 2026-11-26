# Running the original on this Mac

Host: arm64, macOS 27.0.1. Install: depot 244211, manifest 4950336537810395690
(Steam console log, 2026-10-20 23:30: "Depot download complete", 23490 files).

## Runtimes tried

| runtime | result | how |
|---|---|---|
| Homebrew `wine` (Wine Stable.app, x86_64, ad-hoc signed) | killed at start (exit 137) — the app carries `com.apple.quarantine`. Not pursued | `wine --version` |
| **CrossOver 26.3** (`~/Applications/CrossOver.app`), bottle `assettocorsa`, template `win10_64` | **runs `AssettoCorsa.exe`** under wine-mono 10.4.1 (no Microsoft .NET installed) | see below |
| Parallels VM "Windows 11" | `prlctl list -a` reports status `invalid` — not tried | |

## The launcher (`AssettoCorsa.exe`) under CrossOver

Command (run from anywhere; the log goes to `captures/`, never into the install):

```bash
C=~/Applications/CrossOver.app/Contents/SharedSupport/CrossOver/bin
G="$HOME/Documents/project/OpenAsetto/Game Files"
GW='Y:\Library\Application Support\Steam\Steam.AppBundle\Steam\Contents\MacOS\steamapps\content\app_244210\depot_244211'
MONO_PATH="$GW\\launcher\\support" WINEDEBUG=err+all,+mscoree,+seh \
  $C/wine --bottle assettocorsa --cx-log captures/launcher.cxlog --workdir "$G" "$G/AssettoCorsa.exe"
```

The launcher's own log arrives through `OutputDebugString`; it is read out of the
cx-log with `grep 'warn:seh:dispatch_exception "'`.

Findings, in the order they happened:

1. **Without `MONO_PATH`**: `System.TypeLoadException: Could not load type of field
   'AC.Launcher.App:ACshf' ... 'CEF3, Version=49.0.0.0'`. `CEF3.dll` lives in
   `launcher/support`, and `AssettoCorsa.exe.config` has no `<probing>` element, so
   the launcher must resolve it itself (presumably an `AssemblyResolve` handler —
   **not checked**, read it with `ilspycmd`). Mono loads the field's type before that
   handler exists; `MONO_PATH` pointing at `launcher\support` works around it.
2. With `MONO_PATH`: the launcher starts and logs
   `AC Launcher ver. 0.18.115.5097`, `Running on: Microsoft Windows NT 6.2.9200.0 x64`
   (wine-mono reports 6.2), and creates the user tree `~/Documents/Assetto Corsa/`
   (CrossOver maps the bottle's Documents to the macOS one): `cfg/` (race.ini,
   controls.ini, video.ini, launcher.ini…), `logs/launcher.log`, `launcherdata/`,
   `templates/`, `replay/`, `out/`, `lic/`, `plugins/`, `themes/`.
3. Then `SteamAPI_Init() failed; unable to locate a running instance of Steam, or a
   local steamclient.dll`, four "Delayed Steam init" attempts, `Initializing Steam:
   False`, and **exit**. The launcher does not run without a Windows Steam client.
   The macOS Steam client does not count: the bottle needs its own.

## With Steam for Windows in the bottle (2026-10-21)

The game was removed from the macOS client and installed by Steam for Windows
inside the bottle: `drive_c/Program Files (x86)/Steam/steamapps/common/assettocorsa`
(`appmanifest_244210.acf`: buildid 14923034, depot 244211 manifest
4950336537810395690 — the same manifest as before). `Game Files` now points there.

Launched directly (not through Steam) with `SteamAppId=244210 SteamGameId=244210`
and `MONO_PATH='C:\Program Files (x86)\Steam\steamapps\common\assettocorsa\launcher\support'`:

4. `Initializing Steam: True.`, the Steam ID, then CEF starts with its switches
   (among them `disable-gpu`, `remote-debugging-port=30150`,
   `log-file=...\Documents\Assetto Corsa\logs\launcher_debug.log`,
   `user-agent=Assetto Corsa Launcher`).
5. `Create main window`, then **`XamlParseException`** constructing
   `AC.Launcher.Controls.ControllerSetupSlimDX`; inner:
   `InvalidOperationException: Instance is read-only` at
   `NumberFormatInfo.set_NumberDecimalSeparator`. The launcher writes a decimal
   separator into a `NumberFormatInfo` that .NET Framework lets it write and Mono
   does not. A wine-mono incompatibility, not a property of the game; the cure is
   Microsoft .NET Framework 4.x in the bottle (not installed: `windows/Microsoft.NET`
   holds only wine-mono's stubs).

## The game (`acs.exe`) under CrossOver — runs (2026-10-21)

Started directly, without the launcher, with Steam for Windows running in the bottle:

```bash
SteamAppId=244210 SteamGameId=244210 \
  $C/wine --bottle assettocorsa --cx-log captures/acs.cxlog --workdir "$G" "$G/acs.exe"
```

It reads the session from `~/Documents/Assetto Corsa/cfg/race.ini` — here the
launcher's default (`lotus_elise_sc` on `magione`) — and writes
`~/Documents/Assetto Corsa/logs/log.txt` (copies kept in `captures/acs-run*-log.txt`).

1. **First run**: crash in `KGLTexture::KGLTexture` ← `kglCreateTextureFromFile` ←
   `Texture::Texture` ← `ResourceStore::getTexture` ← `ksgui::Taskbar::Taskbar` ←
   `ksgui::GUI::GUI` ← `Game::Game` ← `wWinMain` (`acs.cpp` line 450). The game's
   crash handler prints this stack itself, with source lines, from acs.pdb. The
   faulting module was Wine's builtin `d3dx11_43` (texture loading not implemented).
2. **Fix**: Microsoft's DirectX June 2010 redist, which Steam already placed in
   `steamapps/common/Steamworks Shared/_CommonRedist/DirectX/Jun2010`:
   `DXSETUP.exe /silent` in the bottle, plus the override
   `HKCU\Software\Wine\DllOverrides d3dx11_43=native,builtin`.
3. **Second run**: a full session. What `log.txt` says:
   * `LOADING AC VERSION : 1.16.4 (x64)`, Steam name and IDs.
   * `FULLSCREEN=1` without a resolution in `video.ini` → `Could not find a suitable
     video mode` → safe mode, windowed, desktop resolution 1512×982.
   * Adapter `Apple M1 Pro`, 16384 MB; swap chain BufferCount 1, format 28
     (R8G8B8A8_UNORM), windowed.
   * `ODE BUILD FLAGS: ODE ODE_EXT_no_debug ODE_EXT_trimesh ODE_EXT_opcode
     ODE_OPC_16bit_indices ODE_OPC_new_collider ODE_EXT_mt_collisions
     ODE_EXT_threading ODE_single_precision` — the same string as in the binary.
   * `INITIALISING PHYSICS THREAD POOL WITH 4 THREADS` (8 logical CPUs),
     `TimerProcess: OFF`, `USING PHYSICS DRIVEN SUSPENSIONS`,
     `REPLAY QUALITY AT 33.333333 Hz`.
   * 41 lines `WAS LATE, HAD TO LOOP n times` — the fixed-step loop catching up
     (meaning of the message: which loop, which step — not established; find the
     string in `acs.exe`).
   * At exit, telemetry channels with their rates: `LAP_BEACON` @ 100,
     `SUS_TRAVEL_*` @ 200, the rest @ 20 (samples per second as printed — the unit
     is not established).
   * Ends with `CLEAN EXIT`.

Missing pieces it reported, not yet looked at: `system/locales/.ini` (empty locale),
`apps/python/acnotify/acnotify.py not found`, `GEAR COULD NOT FIND GEAR_1..`,
`WARNING: TRACK :: NO POSITION DATA FOUND`, `flames.ini not found`.

## Capturing the loading screen (2026-10-31)

F8 (`ac_key`) needs the Sim, which does not exist while the splash screen
shows (docs/functions/acs.md, "The program's entry"). Tried:

* **GDI from inside the bottle** (a tool that `BitBlt`s the screen DC over
  acs.exe's client rect, every 0.4 s): every frame is black — Wine's GDI does
  not see the D3D11 swap chain's contents on macOS. The tool was removed.
* **macOS `screencapture`** (`tools/ac_input/splash_capture.sh`): fails with
  `could not create image from display` — the process running it has no
  Screen Recording permission. With the permission granted, the script takes
  the frames.
* The computer-use tools capture only macOS applications with a bundle; the
  Wine window is not one.

**Captured** after Screen Recording was granted to Terminal.app (the script
run from there): `captures/splash_orig/frame_*.png`, 3024×1964 — the
1512×982 back buffer doubled by macOS, in the display's profile (Display
P3). Frame 17 is `Loading Car 1: Lotus Elise SC`.

Compared with ours (`openasetto --splash-screenshot`, `tools/frame_diff.py`,
which converts the capture to sRGB and halves it with a box filter):

* the background (26, 26, 26), every quad's position and size, both images
  (AC logo ≤ 1/255, Lotus logo ≤ 4/255 — the doubling's filtering) — equal;
* the version line read `AA: OFF` in the original while video.ini has
  AASAMPLES=2: GraphicsManager's safe mode writes kgl's aaSamples 1 back
  (docs/functions/acs.md) — ported;
* the text is Segoe UI from `content/fonts` (kglCreateFont's own
  collection, docs/functions/acs.md) — ported; what is left: lines 0–3 px
  narrower than the original's (the 1 px drop went with DirectWrite's
  baseline, below). The rasteriser differs
  (FreeType through SDL_ttf here; DirectWrite through FW1FontWrapper under
  Wine there) — not chased: no Kunos code is involved.

0.27 % of the pixels differ by more than 8/255, all of them glyph edges and
the screen-recording indicator in the top right corner of the capture.

## Capturing the ESC menu after loading (2026-10-31)

A game started from a script stays behind the frontmost app, and
`SetForegroundWindow` from inside the bottle does not raise it.
`splash_capture.sh` therefore makes the `acs.exe` process frontmost through
System Events every 2 s. This needs the macOS Automation permission for the
app running the script (asked once, granted by the maintainer). With it,
`tools/ac_input/splash_capture.sh captures/menu_orig 16` gives 28 frames. The
last one (frame 27, about 11 s after start) shows the menu after the fade-in.

Compared with ours (`openasetto --screenshot <bmp> --frames 400`):

* the column's six buttons (drive … race control at y 125 + 100·i, exit at
  H − 97), their ON/OFF textures, and the logo's position are equal. Inside
  the buttons the mean difference is ≤ 0.04/255 and the largest is 2/255
  (the P3→sRGB rounding);
* the edge line (`ESCMenu::render`, x = rect.right = 100) lands in pixel
  column **99** in the original: (38, 38, 38) = 0.5 × 64 + 0.5 × the
  column-darkened scene, with the scene starting undarkened at column 100.
  Ours drew it in column 100. `Screen2D::line` now puts a vertical line on
  the edge x into column x − 1. A horizontal line on an edge is not
  measured. **Since 2026-11-21** the line is the original's — GLRenderer
  eLines through kgl with the `GL` program — and Metal's rasteriser puts it
  in column 99 by itself; the shift is gone (docs/functions/KunosSim.md);
* behind the column the scene differs (the `eStart` camera and the track
  render are not ported), so the 0.7-black column itself is not compared.

The race control screen in the same frame against ours (`RaceControlScreen`,
docs/functions/acs.md): the session tab, SESSION INFORMATION's six rows and
SESSION CONTROL's three buttons are where the original has them — the bars,
the icons, the texts (`RACE 1L`, `RACE not started`, `track grip: 100 %`,
`time: 10:00`, `air: 26°C`, `wind: 0 km/h`, `asphalt: 32°C`,
`single session`). The text's bounding boxes, measured on white pixels:
equal rows for every string after one fix, 0–5 px wider or narrower
(rasterisation). The fix: **DirectWrite puts the first baseline at the
font's OS/2 `usWinAscent`, SDL_ttf at `hhea.ascender`**. Consolas has 1884
against 1521 (of 2048): its titles were 4 px high at size 25 and 2 px at
14. Segoe UI has 2210 in both, but SDL_ttf rounds the ascent to a pixel —
the splash's 1 px. `Screen2D::text` now shifts each string by `usWinAscent
· size − TTF_GetFontAscent`; the splash went from 0.27 % to 0.264 % of
pixels differing. Not compared: the leaderboard on the right (not ported).

## The scene camera of a shot (2026-11-23)

The start camera picks random targets, so a shot of the original and a
frame of ours were never of the same view. `tools/ac_camera_probe/run.sh
<dir> [s]` starts the original, and `s` seconds after TIME TO INIT its
`ac_camera_probe.exe` posts F8 itself and reads the scene camera
(ScreenCapturer → sim +0x60 → sceneCamera +0x238: fov, matrix, near, far,
aspectRatio, the shadow splits) while the shot is pending. The shot is
saved on the third end of frame after F8 (ScreenCapturer's evOnEndFrame
lambda 0x140162b60: frameSkip +0x58 counts while readyToCapture +0xb8 is
set; above 2 → saveScreen, the frame just drawn), so the camera of the
shot is the last one read with frameSkip 2. Measured twice: two distinct
matrices with frameSkip 2 (the frame-2 one and the shot's), so the shot's
is known; the start camera moves less than 1e-5 per frame at 4 s.

`openasetto --camera <dir>/camera.txt` draws from that camera (its shadow
splits too). First result (`captures/camshot`, solid_red — the skin the
original drew, set through `--race-ini`; 4 s): the two frames overlay — the
track, the barrier, the car and the reflections land on the same pixels
within a few. What still differs (`frame_diff --region`, mean |d| over
255; the shot is a JPEG): road 7.9, paint 9.5, grass 14.6, rear deck 25.9,
wheel 68.2. Seen side by side: our specular highlights on the paint are
smaller and brighter than the original's; the wheels' spokes are at
another angle (the wheel's rotation is not the original's); the car sits
a few pixels off (its pose at rest after a session start — not
bit-reproducible, 02-measuring-the-original.md); the GUI is in ours and
not in the shot (ScreenCapturer hides it for the shot).

**The highlights** (second pass, same day). The bright blobs on the
paint are the shader's sun term (`sunSpecular` 12, `sunSpecularEXP` 1500
of CAR_chassis, ksPerPixelMultiMap_damage_dirt): they stay with the cube
map unbound. The probe now also writes the original's
`GraphicsManager::lightingSettings` at the shot; against ours almost every
field differed — the weather (race.ini `[WEATHER] NAME=4_mid_clear`:
weather.ini and its own colorCurves.ini, HDR_OFF_MULT 0.3, ANGLE_GAMMA
3.4) was not ported, so ours lit the scene with system/cfg/colorCurves.ini
alone. With `WeatherManager` ported, and the SunAnimator no longer paused
by the ESC menu, the fields agree but for the sun's angle (0.02°, the
animator's clock), gameTime/cloudOffset and lightColor (no shader reads
it).

**Lossless shots.** ScreenCapturer takes `system/cfg/assetto_corsa.ini
[SCREENSHOT] FORMAT`, but kglSaveScreenCapture (0x1400187b0) saves
`FORMAT=PNG` as a JPEG too (imageFormat 1 falls to D3DX11's JPG); `BMP`
is the lossless one. run.sh switches the install's file to BMP for the run
and puts it back (its hash checked unchanged after).

Result (`captures/camshot4`, grey_metallic, BMP; region mean |d| over
255): grass 0.42, barrier 1.03, road 1.30 — the scene equal but for a few
edge pixels; paint 12.1, rear deck 21.4, wheel 63.4 — the car stands 3 px
right and 3 px up of ours (its pose at rest after a session start; ours
is 30 frames in, the original's 4 s) and the wheels' spokes are at another
angle. The paint's shading and highlights match once that offset is
accounted for (the difference image is edges and the offset's gradients).

**The pose** (third pass). The probe now also writes car 0's CarAvatar
bodyMatrix and physicsState (worldMatrix, tyreMatrix[4],
suspensionMatrix[4]). Two causes: (1) ours never placed the wheels — the
kn5's WHEEL_*/SUSP_*/DISC_* stayed where the model puts them; with
SuspensionAvatar and Tyre::stepRotationMatrix ported the wheel region went
from 67.3/255 to 5.9 (`captures/camshot5`); (2) the body: `openasetto
--shot-after 4` (a shot 4 s of wall time after TIME TO INIT, as run.sh
takes the original's) has the body 3.8 mm lower (worldMatrix y 5.39622
against 5.39999) and a little more tilted; ours settles toward the
original's pose but slower (5.39913 at ~440 frames). That is the physics
of a session start — the open item "what makes two session starts
differ" — not the renderer. With it: paint 7.6, rear deck 12.8, wheel
5.9, road 1.1, grass 0.35.

**Withdrawn the same day** (fourth pass): the body did not settle slower —
the comparison was at different physics times. The probe now records
`PhysicsEngine::stepCounter` (+0x1a8) and car 0's physicsState.worldMatrix
in the same sample as the camera: the original's shot 4 s after TIME TO
INIT is at **step 3380** (10.1 s of physics: its physics thread starts at
`STARTING PHYSICS ENGINE`, during the load). `openasetto --shot-at-step
3380` (`captures/camshot6`): body height 5.3999424 against 5.3999262
(0.016 mm), x 7.6 µm apart — inside the original's own start-to-start
spread (two of its starts: 0.5 mm). Three more timing causes, each from
the binary or a measurement:

* **`GameTime::update`** (0x14044c250) clamps deltaT to 0.2 s: the frame
  after the load adds 0.2 s to the SunAnimator, not the load's seconds.
  Ours used the raw frame time — the sun was 0.05° ahead. Ported
  (`app/game_time.h`); the sun angle now within 0.0005°.
* **The static cube map's camera**: `tools/ac_camera_probe/watch.sh`
  (`--watch`: the scene camera's matrix from the game's start,
  `captures/camwatch`) shows the identity from the camera's creation until
  the first update after loading — Sim::onPostLoad draws the cube from
  (0, 0, 0). Ours drew it from the first frame's camera; now from the
  identity, with the lighting as it is at onPostLoad.
* What remains on the car (paint 4.6, rear deck 5.0, wheel 1.3, road
  0.95, grass 0.36): a smooth tint of the reflections (ours bluer: R −9,
  G −5, B +3.6 on the side) — the sky drawn into the cube lacks the clouds
  (`SkyBox::renderClouds`, not ported) — and a lighter ground under the
  car: the car's fake shadows (body_shadow.png, tyre_*_shadow.png) are not
  ported.
* (2026-11-26) The cube's ground was too bright in ours: the original draws
  the static cube before any frame bound the shadow maps, and the null
  shadow view reads 0 (full shadow) — kgl read it as lit. Fixed (kgl.md
  "A null view", acs.md "The static cube's state"): on camshot7 the
  reflections of the ground went from mean |d| 7.13 to 0.94.

## Open

* The launcher's UI needs .NET Framework 4.x in the bottle (wine-mono fails, above).
  Not needed to run `acs.exe`: `race.ini` can be written by hand.
* `video.ini` with an explicit resolution, so the game does not fall to safe mode.
* Shared memory and the Python probe under CrossOver: not tried.
