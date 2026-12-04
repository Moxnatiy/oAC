# ksAudioFMOD — Kunos's layer over FMOD Studio

acs.pdb's `AudioEngine.cpp` objects (ksAudioFMOD.lib, 107 functions, 23 KB):
`AudioEngine`, `AudioEvent`, `AudioReverb`, `AudioOccluder`, `AudioBankRef`.
Ported in `src/audio` (`audio/audio_engine.h`). FMOD itself is library code
(rule 15): acs.exe ships `fmod64.dll` and `fmodstudio64.dll`, FileVersion
**1.8.12 (build 80229)**; `Studio::System::create(&s, 0x10812)` and the
version check against 67602 (0x10812) name the same release. The SDK's
`sdk/audio/ac_fmod_sdk_1_9` is the designer project, not the runtime.

**Our FMOD**: the maintainer's decision (2026-12-05) is FMOD's own runtime,
supplied by the user (FMOD's licence: not in git). `audio/fmod_api.h` opens
`libfmod` + `libfmodstudio` (`fmod64.dll` + `fmodstudio64.dll` on Windows) at
run time from `--fmod <dir>` and binds the C API's functions, all or nothing;
the build never needs the SDK. Without them `AudioEngine::available()` is
false and every call is skipped (ours).

The banks are RIFF "FEV" files, not encrypted: `content/sfx/common.bank`,
`content/sfx/GUIDs.txt` (3237 lines), each car's `sfx/<car>.bank`.

## Logging

* `audioLog(file, line, level, fmt, …)` (0x1401f8da0): `vsprintf_s` into
  256 chars, `printf("Audio %s (%s:%d): %s\n", level, file, line, msg)`;
  file is `"AudioEngine.cpp"`, line the source line (the numbers below).
* `audioFmodCallError` (0x1401f8970): `audioLog(…, "FMOD call error",
  "An API call returned %s", FMOD_ErrorString(r))` — the string table is
  fmod_errors.h's, inlined; ours prints the number (not-ported.md).
* `logged` (0x14155a041, .data, bool): most run-time calls report a failure
  only while `!logged` and set it — one report per run. The ctor's and the
  dtor's calls, and those marked "always" below, report every failure.

## AudioEngine (0x78)

| offset | field | type | set by |
|---|---|---|---|
| 0x0 | `system` | Studio::System* | ctor |
| 0x8 | `lowLevelSystem` | System* | ctor |
| 0x10 | `masterVolume` | float | 0; setVolume, rampVolume |
| 0x14 | `targetVolume` | float | 1; setVolume |
| 0x18 | `registeredGuids` | map<wstring, GUID> | parseGUIDs |
| 0x28 | `loadedBanks` | list<BankEntry> (path 0x0, guid 0x20, bank 0x30, refCount 0x38; 0x40) | addBankRef |
| 0x38 | `registeredEvents` | list<AudioEvent*> | registerEvent, ~AudioEvent |
| 0x48 | `startUpTime` | float | ctor: 0.9f (0x3f666666, a 64-bit store that also zeroes 0x4c) |
| 0x4c | `timeFromStart` | float | setVolume 0; rampVolume += dt |
| 0x50 | `freeEvents` | map<wstring, vector<AudioEvent*>> | the cache |
| 0x60 | `cachedEvents` | list<AudioEvent> | addCache |
| 0x70 | `reverbValue` | float | 0 (no writer read) |
| 0x74 | `playing` | bool | true; start / stop |

### `AudioEngine::AudioEngine` (0x1401f6bf0), in order

1. The fields above; `INIReaderDocuments("cfg/audio.ini")`, verbose:
   `[SETTINGS] DRIVER_NAME` when the key exists, else "".
2. `INIReader("system/cfg/audio_engine.ini")`, verbose: `[SETTINGS]
   LIVE_UPDATE`, `MAX_CHANNELS` (log.txt: `[SETTINGS] LIVE_UPDATE: 0`,
   `[SETTINGS] MAX_CHANNELS: 256`).
3. `startUpTime = 0.9f`.
4. `Studio::System::create(&system, 0x10812)` (0x364).
5. For i = 0 while i < `getDriverNum()`: `getDriverInfo(i) == driverName` →
   `setDriver(i)`. getDriverInfo's string is 128 code units (below), so a
   short name never matches — the original's behaviour, ported as is.
6. `FMOD_STUDIO_ADVANCEDSETTINGS {cbSize 0x14, commandQueueSize 0x80000, 0…}`;
   `FMOD_ADVANCEDSETTINGS` zeroed, `cbSize 0x78`, `vol0virtualvol`
   0x3a03126f (0.0005f).
7. `getLowLevelSystem` (0x387), Studio `setAdvancedSettings` (0x388),
   low-level `setAdvancedSettings` (0x389), `setSoftwareChannels(maxChannels)`
   (0x38a).
8. `getSoftwareFormat(&rate, &mode, &speakers)`; `FMOD running @%d speaker
   mode:%d speakers: %d`.
9. `Studio initialize(0x800, liveUpdate ? FMOD_STUDIO_INIT_LIVEUPDATE : 0,
   FMOD_INIT_3D_RIGHTHANDED (4), null)` (0x397).
10. `registerPlugin(FMODGetDSPDescription_DistanceFilter())` (0x399),
    `(…_Gain())` (0x39a) — FMOD's example plugins, not ported.
11. `setGeometrySettings(5000.0f)` (0x459c4000) (0x39e).
12. `listDrivers`.
13. `setCallback(fmodCallback, FMOD_SYSTEM_CALLBACK_DEVICELOST = 2)` (0x3a3).
14. `getDSPBufferSize` (0x3aa); `audioLog(0x3ab, "log", "Audio DSP buffer
    size: bufferLength %d, numBuffers %d")`.
15. `getVersion` (0x3af); `Checking FMOD version %d required: %d` (v,
    0x10812); v ≠ 0x10812 → `audioLog(0x3b3, "error", "fmodVersion ==
    REQUIRED_FMOD_VERSION. A different version of FMOD is required in order
    to run the game")`.
16. `parseGUIDs("content/sfx/GUIDs.txt")`, `addBankRef("content/sfx/common.bank")`,
    `playing = true`.

### `~AudioEngine` (0x1401f79f0)

`clearCache`; `removeBankRef("content/sfx/common.bank")`;
`Studio::System::release` (0x3c5); `system = null`; the containers.

### The drivers

* `listDrivers` (0x1401fa320): `getNumDrivers` (0x2c7); `----- Listing FMOD
  audio drivers -----`; per driver `getDriverInfo` (0x2d1) then `Id: %d`,
  `Name: %s`, `System Rate: %d`, `Speaker Mode: %S` (DEFAULT, RAW, MONO,
  STEREO, QUAD, SURROUND, 5POINT1, 7POINT1 by mode), `Speaker Channels:
  %d` + a blank line; `getDriver` (0x2e8), `Currently selected driver: %d`.
* `setDriver` (0x1401fb7f0): `setDriver`; `getDriverInfo` (0x2f7);
  `setSoftwareFormat(rate, mode, channels)` (0x2f9); `FMOD driver switched
  to:` with the five lines; `getSoftwareFormat`; `Check:` with the five lines.
* `getDriverNum` (0x1401f9830): error line 0x31e.
* `getDriverInfo(id)` (0x1401f96d0): a wstring of 128 spaces; `mbstowcs`
  writes the name and its NUL over its start (0x32c).
* `fmodCallback` (0x1401f9580): type 2 → `getDriver` (0x339),
  `audioLog(0x33a, "log", "Device lost, current driver is %d")`,
  `Kunos Simulazioni: CRITICAL ERROR\n%S\n` with "Audio device lost",
  `ksGenerateCrash`.
* `checkOutputSanity` (0x1401f8e00), after every update: `getNumDrivers`
  (0x346), `getDriver` (0x347); num < 1 or cur < 0 or num ≤ cur →
  `audioLog(0x348, "error", "numDrivers > 0 && currentDriver >= 0 &&
  currentDriver < numDrivers. Currently selected audio driver is not valid:
  numdrivers %d, current %d")`; `getOutput` (0x34b) NOSOUND (2) →
  `audioLog(0x34c, "error", "output != FMOD_OUTPUTTYPE_NOSOUND. Currently
  active FMOD backend is NOSOUND")`.

### GUIDs and banks

* `parseGUIDs(path)` (0x1401fa8c0): a `wifstream`; each `getline`, `ksTrim`,
  empty skipped. Hex digit: `isdigit ? c − 0x30 : c − 0x57`. `Data1` =
  chars [1, 9), `Data2` [10, 14), `Data3` [15, 19), `Data4` bytes [20, 24)
  then [25, 37), in the text's order. The name = `substr(39)`, each unit
  `tolower`ed; `registeredGuids[name] = guid` (a repeat overwrites).
* `lookupGUID(path)` (0x1401fa6c0): a lowered copy, `operator[]` — an
  unknown name is **inserted** with a zero GUID.
* `hasEvent(path)` (0x1401f9c60): lowered, `count > 0`.
* `addBankRef(path)` (0x1401f8220): `audioLog(0x4ae, "log", "Loading bank
  %s")`; key = `"bank:/" + Path::getFileNameWithoutExtension(path)`; absent
  → `audioLog(0x4b0, "error", "registeredGuids.count(guidPath). The
  specified bank was not present in any registered GUID file")`; guid =
  `lookupGUID(key)`; an entry with the same guid → `refCount++`, return;
  `!Path::fileExists(path, false)` → `audioLog(0x4bc, "error",
  "Path::fileExists(path.c_str()). Tried to add a reference to a bank file
  that does not exist: %s")` and **goes on**; `loadBankFile(utf8(
  getPlatformSpecificPath(path)), 0, &bank)` (0x4c4); `push_back {path,
  guid, bank, 1}` even when the load failed.
* `removeBankRef(path)` (0x1401fb200): the entry of that path; `--refCount`;
  at 0 `Bank::unload` and erase.
* `AudioBankRef` (0x28: engine, path): ctor 0x1400627c0 `addBankRef`, dtor
  0x140065390 `removeBankRef`.

### The event cache

* `addCache(path)` (0x1401f8730): when `freeEvents[path]` is empty, 12
  (0xc) times `cachedEvents.emplace_back(this, path)` and its pointer onto
  `freeEvents[path]`.
* `getCachedEvent(path)` (0x1401f9650): `pop_back` of the free list, else null.
* `releaseCachedEvent(e)` (0x1401fb0d0): non-null → `stop(ALLOWFADEOUT)`
  (0x194, once), back onto `freeEvents[e->path]`.
* `clearCache` (0x1401f8f60): every cached event destroyed, the free lists
  cleared. `registerEvent` (0x1401fb060): `push_back`.

### Per frame

* `update(dt)` (0x1401fc080), from `Game::onIdle` after `renderAudio`:
  `playing && masterVolume ≠ targetVolume` → `rampVolume(dt)`;
  `getListenerAttributes(0)` (0x40b); per registered event: `v =
  baseVolume`, `get3DAttributes` (0x413), `getGeometryOcclusion(listener,
  event, &direct, &reverb)` (0x418), `setVolume((1.0f − direct) · v)`
  (0x41e); `Studio update` (0x422); `checkOutputSanity`.
* `updateProperties` (0x1401fc310): `flushCommands`; per event whose
  channel group is non-null and `reverbResponse == 0`:
  `ChannelGroup::setReverbProperties(0, 0.001f)` (0x3a83126f). No caller met yet.
* `setListener(m, v)` (0x1401fbb30): position M41..M43, velocity v, forward
  −(M31, M32, M33) (XORPS), up M21..M23; `setListenerAttributes(0)`.
* `setDistanceScale(s)` (0x1401fb790): `set3DSettings(1, 1, s)`.
* `listenerDistance(p)` (0x1401fa610): `sqrtf((dy·dy + dx·dx) + dz·dz)`
  from the listener; `get3DSettings`' distance factor is fetched and not used.
* `getListenerPosition` (0x1401f9880).

### The master volume

* `setVolume(v)` (0x1401fbdf0): `timeFromStart = 0`, `targetVolume = v`,
  the master group's `setVolume(targetVolume)`; `masterVolume = v` when
  `startUpTime ≤ 0`, else 0.
* `rampVolume(dt)` (0x1401fafa0): target ≠ master → `r = (timeFromStart ·
  target) / startUpTime`, `masterVolume = r > target ? target : (r < 0 ? 0
  : r)`; `timeFromStart += dt`; the master group's `setVolume(masterVolume)`.
* `getVolume(target)` (0x1401f9c50): target ? targetVolume : masterVolume.
* `start` (0x1401fbec0): the master group at masterVolume, `playing = true`.
  `stop` (0x1401fbfc0): at 0, `playing = false`.

Who drives it: **Game::Game** (0x140241880, after the GUI) —
`system/cfg/audio_engine.ini` (missing → `ERROR: system/cfg/audio_engine.ini
not found`), `[SETTINGS] ENABLE_AUDIO ≠ 0` or the file missing → `new
AudioEngine`; Documents' `cfg/audio.ini [LEVELS] MASTER` clamped to [0, 1]
(1 without the file) → `Game::masterVolume`; `setVolume(masterVolume)`;
`GUI::setAudioEngine`. **SplashScreen::postRender** (0x1401a0e50), before
`new Sim`: `splash.masterVolume = getVolume(true)`, `setVolume(0)`.
**SplashScreen::renderHUD** (0x1401a0f90) once loaded: `setVolume((1 −
clamp(fade, 0, 1)) · splash.masterVolume)`. **Game::run**'s tail:
`stop`. **Game::~Game**: `delete audioEngine` after the GUI.

## AudioEvent (0x48)

engine 0x0, description 0x8, instance 0x10, baseVolume 0x18 (1), basePitch
0x1c (1), path 0x20 (wstring), reverbResponse 0x40 (EventReverbResponse).

* ctor (0x1401f7630): `!hasEvent(path)` → `audioLog(0xf9, "error",
  "engine->hasEvent(path). Trying to load an FMOD event that does not exist:
  %s")`; `getEventByID(lookupGUID(path))` (0xfe), `loadSampleData` (0xff),
  `createInstance` (0x100); `registerEvent(this)`.
* move ctor (0x1401f7580): the fields taken, `reverbResponse = 0`, the
  source's engine / description / instance nulled, the source unregistered,
  this registered.
* dtor (0x1401f7b30): with an instance: `stop(ALLOWFADEOUT)` (0x194, once),
  unregistered, `release` (0x10c), `unloadSampleData` (0x10f).
* `isPaused` (0x1401fa120, 0x1ac); `isPlaying` (0x1401fa170, 0x19a):
  `((state − 2) & ~2) ≠ 0` — neither STOPPED (2) nor STOPPING (4).
* `isWithinRange` (0x1401fa1c0): listener (0x1b4), distance factor (0x1b5),
  position (0x1b9), `getMaximumDistance` (0x1ba); `sqrtf((dy² + dx²) + dz²)
  · factor ≤ max`.
* `resume(b)` (0x1401fb320): `setPaused(!b)` (0x1a6).
* `set3DAttributes(m, v)` (0x1401fb370): `isFinite(m) && isFinite(v)` → the
  listener's layout (0x148); else `audioLog(0x14b, "error", "false.
  AudioEvent::set3DAttributes called with parameter(s) %S, event: %S")`.
  `set3DAttributes()` (0x1401fb520): the listener's own (0x13f, 0x141).
* `setBasePitch` (0x1401fb610), `setBaseVolume` (0x1401fb6d0),
  `setParameter(name, v)` (0x1401fbc40): `_fdtest(v) < 1` (finite) → stored
  (pitch / volume) and `setPitch` (0x16f) / `setVolume` (0x161) /
  `setParameterValue` (0x154); else `audioLog` 0x172 `"false.
  AudioEvent::setBasePitch called with parameter(s) %f, event: %S"`, 0x164
  `"…setBaseVolume … %f, event: %s"`, 0x157 `"false.
  AudioEvent::setParameter(%s) called with parameter(s) %f, event: %s"`.
* `start` (0x1401fbf40): `setTimelinePosition(0)` (0x18c), `start` (0x18e).
  `stop` (0x1401fc040): `stop(ALLOWFADEOUT)` (0x194).

## AudioReverb (0x18)

engine 0x0, reverb 0x8, wetLevel 0x10.

* ctor (0x1401f7860): `createReverb3D` (0x24d), wetLevel 0. Move
  (0x1401f7840): wetLevel 0, the source nulled. Dtor (0x1401f7c60):
  `release` (0x254).
* `enable` (0x1401f9030): `setActive` (0x271). `set3DAttributes(p, min,
  max)` (0x1401fb5a0, 0x292).
* `setProperties(p)` (0x1401fbd70, 0x2a8): copied, `wetLevel =
  p.wetLevel`. `setPreset(i)` (0x1401fbd10, 0x2ad):
  `setProperties(&presetProperties[i])`, wetLevel not touched.
* `getPresetFromName` (0x1401f9a40): compared with `presetNames`
  (0x14151cba0, 24 wstrings): OFF, GENERIC, PADDEDCELL, ROOM, BATHROOM,
  LIVINGROOM, STONEROOM, AUDITORIUM, CONCERTHALL, CAVE, ARENA, HANGAR,
  CARPETTEDHALLWAY, HALLWAY, STONECORRIDOR, ALLEY, FOREST, CITY, MOUNTAINS,
  QUARRY, PLAIN, PARKINGLOT, SEWERPIPE, UNDERWATER (index 0's text not
  checked); none → `audioLog(0x2ba, "error", "false. Couldn't find preset
  with the given name: %s")`, Off.
* `hearValue` (0x1401f9dd0): listener (0x278), `get3DSettings` (0x279),
  `Reverb3D::get3DAttributes` (0x27d); `d = sqrtf((dy² + dx²) + dz²)`;
  `!(d < max)` → 0; `w = (wetLevel + 80.0f [0x1404b3724]) · 0.01f
  [0x1404ae7d8]` clamped to [0, 1]; `(1 − d / max) · w`.
* `presetProperties` (.rdata 0x1404e81c0, 24 × FMOD_REVERB_PROPERTIES) —
  FMOD's `FMOD_PRESET_*` values: DecayTime, EarlyDelay, LateDelay,
  HFReference, HFDecayRatio, Diffusion, Density, LowShelfFrequency,
  LowShelfGain, HighCut, EarlyLateMix, WetLevel (the table in
  `src/audio/src/audio_engine.cpp`).

## AudioOccluder (0x20)

engine 0x0, geometry 0x8, volumeOcclusion 0x10, reverbOcclusion 0x14,
doubleSided 0x18 (true).

* ctor (0x1401f77e0): occlusions 0; `createGeometry(maxPolygons,
  maxVertices)` (0x1c3). Move (0x1401f77b0); dtor (0x1401f7c20): `release`
  (0x1ca).
* `addTriangle` (0x1401f8890): `addPolygon(vol, rev, doubleSided, 3, v,
  &i)`; failure → `audioLog(0x1fe, "error", "result == FMOD_OK. Failed to
  add polygon to audio geometry")`.
* `enable` (0x1401f8ff0, 0x1ee); `setDoubleSided` (0x1401fb7e0),
  `setVolumeOcclusion` (0x1401fbeb0): the field, then
  `updatePolygonAttributes` (0x1401fc260): `getNumPolygons` (0x241), each
  `setPolygonAttributes` (0x245).

## The callers (the next pass)

CarAudioFMOD (ctor 0x140062830, `renderAudio` 0x1400669b0, `updateWheels`
0x140068730; 18 KB), TrackAudio (ctor 0x1401c24c0; 5 KB), PauseMenu
(0x14011f870), ReplayManager, PitCrew, FormVolumes, the cameras'
`setListener`, `Sim::loadTrack` (0x14019a4c0), `Sim::onReplayModeChanged`.

## Measured

The original's log.txt (bottle, lotus_elise_sc at magione), after the GUI:

```
[SETTINGS] LIVE_UPDATE: 0
[SETTINGS] MAX_CHANNELS: 256
FMOD running @48000 speaker mode:0 speakers: 0
----- Listing FMOD audio drivers -----
Id: 0 / Name: … / System Rate: 44100 / Speaker Mode: STEREO / Speaker Channels: 2
Currently selected driver: 0
Audio log (AudioEngine.cpp:939): Audio DSP buffer size: bufferLength 1024, numBuffers 4
Checking FMOD version 67602 required: 67602
Audio log (AudioEngine.cpp:1198): Loading bank content/sfx/common.bank
```

Ours without FMOD prints the two `[SETTINGS]` lines at the same place, then
`Audio error (AudioEngine.cpp:0): FMOD libraries not found …`. With the
user's FMOD the rest is **not measured yet**.
