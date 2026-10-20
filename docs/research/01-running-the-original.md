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

## Open

* The launcher's UI needs .NET Framework 4.x in the bottle (wine-mono fails, above).
  Not needed to run `acs.exe`: `race.ini` can be written by hand.
* `video.ini` with an explicit resolution, so the game does not fall to safe mode.
* Shared memory and the Python probe under CrossOver: not tried.
