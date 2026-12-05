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

### FMOD 2.x (ours, macOS arm64)

FMOD 1.08 has no arm64 macOS build; the nearest available runtime is FMOD
Engine 2.x (the maintainer, 2026-12-05). FMOD's forum states a bank built
by any FMOD Studio version loads in every later Studio API, so 2.x reads
the game's 1.08 banks. `fmod_api.cpp` tells the lines apart by
`FMOD_Studio_System_GetCoreSystem` (2.x only) and keeps one 1.08-shaped
table for AudioEngine; the 2.x signatures are from fmod.com/docs/2.03/api
(read 2026-12-05). What differs, and what the adapter does:

| 1.08 call acs.exe makes | 2.03 | adapter |
|---|---|---|
| `Studio::System::create(&s, 0x10812)` | the header version must be the runtime's own `FMOD_VERSION` (0x0002bbcc) | tries 2.00.00–2.09.99 until one is accepted (ours) |
| `Studio::System::getLowLevelSystem` | `getCoreSystem` | the same signature, the new name |
| `Studio::System::setAdvancedSettings` (0x14 bytes) | 0x20 bytes: + `streamingscheduledelay`, `encryptionkey` | the five fields copied, the new two 0 |
| `System::setAdvancedSettings` (0x78 bytes) | 0x68 bytes: no `maxPCMCodecs`, HRTF settings, stack sizes, `commandQueueSize`; + `maxOpusCodecs`, `maxConvolutionThreads`, `maxSpatialObjects` | the shared fields copied by name (acs.exe sets only `vol0virtualvol`); 2.x checks `cbSize`, so the layout is 2.03's |
| `Studio::System::get/setListenerAttributes(s, i, a)` | + `attenuationposition` | null (the listener's own position) |
| `EventDescription::getMaximumDistance` | `getMinMaxDistance(min, max)` | max |
| `EventInstance::setParameterValue(name, v)` | `setParameterByName(name, v, ignoreseekspeed)` | `ignoreseekspeed` false |
| `System::getVersion(&v)` | `getVersion(&v, &build)` | build dropped; the check against 0x10812 then fails and prints the original's error line, as it would |

Unchanged in 2.03 (checked): every other call `Api` binds, the
`FMOD_3D_ATTRIBUTES`, `FMOD_REVERB_PROPERTIES` and `FMOD_GUID` layouts, the
system callback's signature and `DEVICELOST` (2), `FMOD_INIT_3D_RIGHTHANDED`
(4), `FMOD_STUDIO_INIT_LIVEUPDATE` (1), `FMOD_OUTPUTTYPE_NOSOUND` (2), the
playback states. `registerPlugin`'s `FMOD_DSP_DESCRIPTION` changed layout
in 2.x and needs no adapter: the plugins are built from the runtime's own
SDK (step 10 of the constructor, below).
`tests/test_fmod2` runs the adapters and AudioEngine's constructor against a
stand-in runtime of ours (`tests/fake_fmod2`). With the real 2.03.15
(arm64, 2026-12-05) the session loads common.bank and the car's bank with
no FMOD error (see "Measured"). What 2.x plays differently from 1.08 for
the same bank is a difference of the dependency, not of the port, and is
not measured (no recording of the original's output).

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
    `(…_Gain())` (0x39a) — FMOD's example plugins (`fmod_distance_filter.cpp`,
    `fmod_gain.cpp`), compiled into acs.exe (0x1401fc650, 0x1401fd240; their
    names "FMOD Distance Filter", "FMOD Gain" are in acs.exe's strings). The
    car banks need them: `lotus_elise_sc.bank` names "FMOD Distance Filter",
    and without it FMOD refuses the bank (`FMOD_ERR_PLUGIN_MISSING`, measured
    2026-12-05 with 2.03.15). Ours: FMOD's code, so built from the user's own
    SDK (`cmake -DOAC_FMOD_SDK=<FMOD Programmers API folder>` → 
    `build/<preset>/fmod_plugins/fmod_distance_filter`, `fmod_gain`, loadable
    modules exporting `FMODGetDSPDescription`), put beside the libraries in
    the `--fmod` folder and registered in the same order. The SDK must be the
    runtime's version (the description's layout is the SDK's). A missing
    module is a log line (ours), then FMOD's own error for each bank that
    needs it.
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
  Its callers (RefsTo, 2026-12-05) are the cameras, each at the end of its
  own update, on every path: `CameraModeStart::updateCar` (0x140060ae0) and
  `::update` after it (0x140060457), both with a zero velocity;
  `CameraCarManager::update` (0x1400c4976), `CameraDrivableManager::
  updateBonnet` / `updateBumper` / `updateChase` / `updateDash` (0x1400c6de4,
  0x1400c7118, 0x1400c7b46, 0x1400c7dd4: the view before `updateLook`'s
  glance), `CameraOnBoard::update` (0x1400ca8a7: after the glance) — the
  camera's matrix and the focused car's `physicsState.velocity` (CarAvatar
  +0x4dc); `CameraMouseControl::update` (0x140240142); and, not ported,
  `CinematicFreeCamera::update`, `CameraHelicopter::update`,
  `CameraTrack::update`, `CameraOnBoardFree::update` (two calls). Ported
  for the first six (Sim::updateCameraManager): without them the listener
  stayed at the origin, and every 3D event at the car (the external engine,
  the wheels, the skids) was heard only near magione's start line (the
  maintainer's run, 2026-12-05).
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

## CarAudioFMOD (0x4b8) — read 2026-12-05, ported (`src/app/car_audio_fmod`)

A GameObject "CARAUDIO", child of the CarAvatar. Created by
`CarAvatar::initCommonPostPhysics` (0x1400d6190) after TyreSmoke and
EngineSmoke, before CarAnimations, inside a `DebugTimer` "AUDIO LOAD" (the
original's log.txt: `DEBUG TIMER: AUDIO LOAD:104.055100`), when
`game->audioEngine` (+0x148) is set and `content/cars/<u>/sfx/<u>.bank`
exists (`Path::fileExists`); `sfx/GUIDs.txt`, when it exists, goes through
`parseGUIDs` first. `this->carAudioFMOD` keeps it.

Layout (acs.pdb): `car` 0x58, `cameraManager` 0x60, `hitEvents[3]` 0x68,
`scrapeEvents[3]` 0x80 (unique_ptr), `scrapeDecays[3]` 0x98, `dirtEvent`
0xa8, `bank` (AudioBankRef) 0xf0, `mixVolumes` 0x118, `engineExtEvent`
0x140, `engineIntEvent` 0x188, `gearExtEvent` 0x1d0, `gearIntEvent` 0x218,
`bodyworkEvent` 0x260, `windEvent` 0x2a8; unique_ptrs `downShiftEvent`
0x2f0, `hornEvent` 0x2f8, `gearGrindEvent` 0x300, `backfireExtEvent` 0x308,
`backfireIntEvent` 0x310, `tractionControlExtEvent` 0x318,
`tractionControlIntEvent` 0x320, `transmissionEvent` 0x328, `limiterEvent`
0x330, `turboEvent` 0x338; vectors `wheelEvents` 0x340, `skidExtEvents`
0x358, `skidIntEvents` 0x370; `surfaceEvents` 0x388 (array<SurfaceList{path,
event}, 4>); `enginePosition` 0x428 (0 unspecified, 1 front, 2 rear),
`maxTurboBoost` 0x42c, `skidParams` 0x430, `backfireTriggerReady` 0x444
(not used by any method read), `lastGear` 0x448, `gas` 0x44c and
`bodyworkVolume` 0x454 (SmoothValue{alpha, value}), `skidVolumes[4]` 0x45c,
`skidPitches[4]` 0x47c, `tractionControlDecay` 0x49c, `limiterDecay` 0x4a0,
`turboBovDecay` 0x4a4, `listenerPriority` 0x4a8, `listenerDistance` 0x4ac
(both written each frame by `Sim::update`: the rank among nearer cars out of
the pit and the gap to the next nearer car — acs.md, "Sim::update's listener
block"), `usingCache` 0x4b0. Enums: CollisionSound CAR 0, TRACK 1, OBJECT 2, COUNT 3,
SURFACE 4; GearChangeRequestDirection UpShift 0, DownShift 1;
EventReverbResponse Off 0, On 1.

**MixVolumes** (0x140064a40; 0x24): defaults wind, tyres, surfaces, dirt,
engine, opponents 1, transmission −1, tyresMult and engineMult 1.5. When
Documents' `cfg/audio.ini` (INIReaderDocuments) is ready, `[LEVELS]` WIND,
TYRES, SURFACES, DIRT_BOTTOM, OPPONENTS: `v ≤ 1 ? (v < 0 ? 0 : v) : 1`;
ENGINE: `v ≤ 1 ? (0 ≤ v ? v : 0) : 1`; TRANSMISSION only when `hasKey`:
`v ≤ 1 ? (v < −1 ? −1 : v) : 1`; then transmission == −1 → engineVolume,
else transmission · 3.0f (0x1414196f8) — inside the ready branch, so
without the file it stays −1.

**SkidParams** (0x140065110; 0x14): entryPoint 0.5 (0x3f000000), pitchBase
0.75 (0x3f400000), pitchGain 0.8 (0x3f4ccccd), volumeGain 2.5 (0x40200000),
smoothAlhpa 59.9999962 (0x426fffff); audio.ini ready with `[SKIDS]` →
entryPoint = (ENTRY_POINT · 0.5f) · 0.00999999978f (0x1404ae7d8), MULSS
twice.

**SmoothValue::update(target, dt)** (0x140067eb0): only a finite target
(`_fdtest < 1`); alpha ≠ 0 (UCOMISS, a NaN counts as 0) and not
alpha · dt ≥ 1 → `((target − value) · alpha) · dt + value`; else target.
updateSkids and renderAudio inline the same code.

**The ctor** (0x140062830), in order: GameObject "CARAUDIO"; `dirtEvent`
("event:/common/dirt", Off); `bank` ("content/cars/<u>/sfx/<u>.bank");
`mixVolumes`; engine_ext (On), engine_int (Off), gear_ext (On), gear_int,
bodywork, wind (Off) — each "event:/cars/<u>/<name>"; the unique_ptrs null,
`enginePosition` 0, `skidParams`, `lastGear` 0, every SmoothValue {0.9, 0},
tcDecay 0, limiterDecay 10, turboBovDecay 10, priority 0, distance 0,
usingCache false. Then:
1. for "car", "track", "object": "event:/collisions/<t>/hit" and ".../scrape"
   each made when `hasEvent`; scrapeDecays 0;
2. each when `hasEvent` (Off): horn, "event:/common/ds_protection",
   gear_grind; backfire_ext (On) + backfire_int and tractioncontrol_ext (On)
   + tractioncontrol_int only when both of the pair exist; transmission,
   limiter;
3. `maxTurboBoost` = 0, then for i = 0, 1, … while `CarAvatar::openINI(
   "content/cars/<u>/data/engine.ini")` has `[TURBO_i]`: `+= MAX_BOOST`
   (`v + max`); any section and "/turbo" an event → turboEvent (Off);
4. `wheelEvents.reserve(4)`, four "/wheel" (Off); `skidExtEvents.reserve(4)`,
   four "/skid_ext" (On), each `setBaseVolume(0)`; `skidIntEvents.reserve(4)`,
   four "/skid_int" (Off), each 0 (the reserves keep AudioEvent's move ctor,
   which resets reverbResponse to Off, from running);
5. a handler on CarAvatar's `evOnGearChanged` (lambda d03eec0d,
   `_Do_call` 0x140065910): `(int)current ≠ 1` → `onGearChanged(current ≤
   (float)lastGear ? DownShift : UpShift)`; `lastGear = (int)current`;
6. `openINI("…/data/sounds.ini")` ready with `[ENGINE]`: POSITION through
   `std::transform` with the CRT's lower-case function; "front" → 1, "rear" →
   2;
7. `gas.alpha` = isOpponentCar ? 10.0f (0x41200000) : 0;
   `bodyworkVolume.alpha` = 3.2;
8. handlers on `evOnDownshiftProtection` (lambda 6ab0168b, 0x1400658a0:
   downShiftEvent not playing and the event's guid the focused car → start)
   and `evOnBackfireTriggered` (lambda 4e787c02, 0x140065750: both backfires,
   neither playing, priority < 7 → the int one when shouldUseInternalSounds,
   else the ext one);
9. every skidVolumes/skidPitches alpha = smoothAlhpa; limiterDecay = 0;
   `engine->updateProperties()`.

The gear trigger: `evOnGearChanged` is CarAvatar's
`EventTriggerOnChange<int>`, attached by CarAvatar's ctor to
`physicsState.gear` (old 0), the only entry of `eventTriggers`;
`CarAvatar::update` (0x1400db830) runs them after makeBodyMatrix;
`EventTriggerOnChange<int>::update` (0x1400daef0): attached and value ≠ old
→ handlers({(float)value, (float)old}); old = value.

**Predicates.** `isExternalCamera` (0x1400663d0): a camera manager in eFree
or eTrack. `isOpponentCar` (0x140066460): guid ≠ 0.
`shouldUseInternalSounds` (0x140067810): the focused car with a camera
manager; eCockpit → true, eOnBoardFree → false, eDrivable →
`CameraDrivableManager::shouldUseInternalSounds` (0x1400c69b0: Chase,
Chase2 false; Bonnet `!bonnetExternalSound` (+0x35); Bumper
`!bumperExternalSound` (+0x34); Dash true), eCar →
`!car->cameras[cameraCar->currentCameraIndex].externalSound` (0x4c each,
+0x48); otherwise false.

**`onGearChanged(dir)`** (0x140066670): ev = internal ? gearInt : gearExt;
not playing and priority < 7 → stop, "state" = (dir ≠ DownShift), start.
Returns true.

**`renderAudio(dt)`** (0x1400669b0): the camera manager looked up once
(`getGameObject<ACCameraManager>` on the Sim); `startStopEvents`;
`setEventVolumes`; with `carNode->isActive` (Node +0xd8) false: usingCache →
each surface event released (the pointer kept), usingCache false — and
return. Else: the listener position; vel = physicsState.velocity, (0,0,0)
when any component is not finite; km/h = speed · 3.5999999f (0x40666666), 0
when not finite; four zeroed matrices through `computeTransforms`;
`gas.update(physicsState.gas, dt)`; tcDecay += dt, 0 while
`isTcInAction`; each scrape event: decay += dt, ≤ 1 → "decay", "speed",
start if not playing; else stop. Dirt = (((d0 + d1) + d2) + d3) ·
0.100000001f, clamped to [0, 1]: set3D(m1, vel), "dirtiness", "speed".
engine_ext and engine_int: set3D(m2), "rpms" max(rpm, 1), "throttle"
gas. gear_int and gear_ext set3D(m1). bodywork: its SmoothValue with
`bodyWorkVolume`, clamped to [0, 1], set3D(m1), "susp_travel_speed". wind:
set3D(m4), "speed", "air_pressure" airDensity (1.21019995f, 0x3f9ae7d5,
when 0). horn, gear_grind set3D(m1); ds_protection `set3DAttributes()` (the
listener's). Backfires (both): set3D(m3), "throttle". TC pair: set3D(m2),
"decay". transmission: set3D(m2), "drivetrain_speed", "throttle".
limiter: decay += dt, 0 while `isEngineLimiterOn`; set3D(m2), "decay".
turbo: bovDecay += dt, 0 while turboBov > 0; set3D(m2), "boost"
turboBoost / maxTurboBoost, "bov", "bov_decay". Then updateWheels(vel),
updateSkids(vel, listener, dt), updateSurfaces(dt, vel).

**`computeTransforms(m1, m2, m3, m4)`** (0x140065f20): cockpit = the
focused car in eCockpit. m1 = worldMatrix; m2, m3, m4 its rows 1–3 with row
4 moved, `M3k · c + v` per component. Not cockpit: front = (t0.M4k +
t1.M4k) · 0.5 (tyreMatrix 0, 1), rear likewise (2, 3); m2 row 4 = world's
(unspecified), front (FRONT), rear + row3 · 0.5 (REAR); m3 = rear + row3 ·
−0.5 (0x1404ae808); m4 = rear + row3 · 0.5. Cockpit, L the listener: m2 =
row3 · 0.5 + L (FRONT), row3 · −0.5 + L (REAR), L; m3 = row3 · −0.5 + L; m4
= row3 · 0.5 + L.

**`setEventVolumes`** (0x140067330): ext = isExternalCamera; em = ext ? 2.5
: engineMult; base = (focused || ext ? engineVolume : opponentsVolume) · em;
k = 1 − listenerDistance · 0.0133333337f (0x3c5a740e). horn = base (·
opponents for another car), · k at priority 5–6; bf, lim = base, k · at
5–6; turb = k · base at 4–5; surf = focused ? surfacesVolume : opponents ·
0.3 (0x3e99999a), with ext surfacesVolume (· k at 3–4); scr =
surfacesVolume (· k at 5–6). dirt → dirtVolume; ds_protection → base;
rv = `engine->reverbValue` (+0x70), 0 when `(double)rv < 0.05`
(0x3fa999999999999a); engine_ext → lim, · rv for the focused car with
internal sounds and rv ≥ 0; engine_int, gear_ext, gear_int, bodywork, the
TC pair → base; wind → windVolume; horn; backfires → bf; transmission → em ·
transmissionVolume; limiter → lim; turbo → turb; wheels → tyresVolume;
surface events → surf; hit and scrape → (focused ? 1 : opponents) · scr.

**`startStopEvents`** (0x1400678c0): each event through a lambda
(a584cdb7): car node inactive or condition false → stop; paused → resume;
not playing → start. nf = not the focused car, in =
shouldUseInternalSounds, engineOn = fuel > 0 and engineLifeLeft > 0, hp =
priority > 6, rvNonZero = !nf && in && reverbValue ≠ 0. In order: dirt
(!nf && in && the dirt sum > 0), bodywork (!nf && in &&
!`CarAvatar::isInPit`), wind (!nf), horn (actionsState bit 6 &&
isWithinRange && !hp), gear_grind (!nf && isGearGrinding), tc_ext (!in &&
tcDecay ≤ 10 && !hp), tc_int (!nf && in && tcDecay ≤ 10), transmission (!nf
&& in), engine_ext (engineOn && !(in && !rvNonZero) && isWithinRange &&
!hp), engine_int (!nf && engineOn && in), turbo (priority ≤ 5), each wheel
(!nf), limiter (limiterDecay ≤ 10 && !hp).

**`updateSkids(vel, listener, dt)`** (0x140067f30): the int set when
shouldUseInternalSounds, else the ext set (the other set stopped after the
loop). Mean load (((l1 + l0) + l2) + l3) · 0.125 (0x3e000000), 0 →
0.00999999978. Per wheel (vol 0, pitch 0), on a surface with gripMod ≥
0.899999976 (0x3f666666): a locked wheel — not ((speed ≤ 1 and
|wheelAngularSpeed| ≤ 8) or |slipRatio| ≤ 0.8) — pitch 1.2 (0x3f99999a),
vol = km/h · 0.05 (0x3d4ccccd) in [0, 1]; else speed > 1 and ndSlip ≥
entryPoint: t = (ndSlip − entry) · 0.166666672 (0x3e2aaaab) in [0, 1], r =
load / mean (≤ 0.2 → 0.2, 0x3e4ccccd), vol = (t · volumeGain) · r in [0,
1], pitch = t · pitchGain + pitchBase, > 1.2 → 1.2, < pitchBase →
pitchBase. pitch ≤ 0.1 → 0.1. skidPitches, skidVolumes smoothed; priority <
4 → start if not playing, else volume value 0 and stop. Volume =
(skid · tyresVolume) · f, f = 1 for the focused car, else (external camera
? 1 : 0.6) · opponents; · tyresMult without internal sounds; (1 − d ·
0.0133333337) · v at priority 2–3. setBaseVolume, setBasePitch,
set3DAttributes(tyreMatrix[i], vel). The listener argument is not used.

**`updateWheels(vel)`** (0x140068730): per wheel set3D(tyreMatrix[i], vel),
"brake", "speed" (km/h), "inflation" tyreInflation[i],
"suspension_damage" susDamage[i].

**`updateSurfaces(dt, vel)`** (0x140068450): (no camera manager or not
eTrack/eFree) and the focused car → play; otherwise priority ≥ 3 → every
surface event released and nulled, return; else play. Play: per wheel the
copied `tyreSurfaceDef[i].wavString` (surfaces.ini WAV): empty → the event
released, nulled; else `playSurface(i, "event:/surfaces/" + the name
without its last four characters)`. **`playSurface`** (0x140066700): an
event with another path → released, nulled; none → `getCachedEvent(path)`,
the entry's path set, usingCache true; with an event: start if not playing,
set3D(tyreMatrix[i], vel), "speed". The cached events come from
`AudioEngine::addCache`, called by `Sim::loadTrack` (0x14019a663; ported
2026-12-05, acs.md).

**`onCarHit(f, pos, n, a, speed, category)`** (0x140066480), called by
`Sim::stepPhysicsEvent` (0x14019ed57; ported 2026-12-05, acs.md) with the
event's param2 (the contact depth), vParam1 (pos), vParam2 (normal),
param3 (−1), param4 and ulParam0 (ksPhysicsAC.md, "Collisions"). param4 is
already in km/h (Car::onCollisionCallBack's · 3.5999999); onCarHit's
Speed conversion multiplies by 3.5999999 **again**: km/h = Speed(speed) ·
3.5999999 < 2.0 → nothing. m = identity with row 4 = pos. Index: category 1
→ TRACK, 4 or 8 → CAR, 0x10 → OBJECT, else TRACK. pri = priority < 7.
hit: present and not playing → set3D(m, 0), "impact_speed", start if not
playing and pri. scrape: start if not playing and pri; resume if paused and
pri; set3D(m, 0); its decay 0.

**`~CarAudioFMOD`** (0x1400653e0): the surface events released to the
cache, then the members in reverse order. Game::~Game deletes the tree
before the AudioEngine, so the events go back to a living engine (ours:
main's `DeleteTreeFirst`).

What feeds it and is not ported: docs/not-ported.md, "CarAudioFMOD".

## The callers (the next pass)

TrackAudio (ctor 0x1401c24c0; 5 KB), PauseMenu
(0x14011f870), ReplayManager, PitCrew, FormVolumes, the unported cameras'
`setListener`, `Sim::onReplayModeChanged`. (`Sim::loadTrack`'s cache,
`Sim::stepPhysicsEvent` and the ported cameras' `setListener` are ported.)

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
`Audio error (AudioEngine.cpp:0): FMOD libraries not loaded (…)` with the loader's reason.

Ours with FMOD 2.03.15 on macOS arm64 (`--fmod ~/fmod` with both example
plugins, the same session, 2026-12-05): the same lines in the same order —
`FMOD running @48000 speaker mode:0 speakers: 0`, the driver list (the
Mac's own device, 44100, STEREO, 2 channels), `Currently selected driver:
0`, then `Audio DSP buffer size: bufferLength 512, numBuffers 4` (the
original's 1024 in the bottle: the runtime's and device's default),
`Checking FMOD version 131861 required: 67602` and the original's
version-mismatch error (0x20315 ≠ 0x10812, as expected), common.bank, and
after TIME TO INIT the car's bank — with no FMOD call error. Whether what
is heard matches the original is **not measured**.

By ear (the maintainer, 2026-12-05, a driven lap of magione, after the
cameras' `setListener`): the engine, the tyres and the rest of the car's
sounds play in the cockpit, chase and bonnet views over the whole lap.
A listening check, not a comparison with the original's output.
