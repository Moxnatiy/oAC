#include "audio/audio_engine.h"

#include "kscommon/ini_reader.h"
#include "kscommon/path.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <fstream>

namespace oac::audio {

using namespace fmod;

void audioLog(const char* file, int line, const char* level, const char* format, ...) {
    // audioLog (0x1401f8da0): vsprintf_s(buffer, 0x100, …), then the line.
    char message[256];
    va_list args;
    va_start(args, format);
    std::vsnprintf(message, sizeof message, format, args);
    va_end(args);
    std::printf("Audio %s (%s:%d): %s\n", level, file, line, message);
}

void audioFmodCallError(const char* file, int line, FMOD_RESULT result) {
    // audioFmodCallError (0x1401f8970): "An API call returned %s" with
    // FMOD_ErrorString(result) — fmod_errors.h's table, not ported: the
    // number instead (docs/not-ported.md).
    char code[32];
    std::snprintf(code, sizeof code, "FMOD_RESULT %d", result);
    audioLog(file, line, "FMOD call error", "An API call returned %s", code);
}

namespace {

// The calls whose failure is logged once (`if (!logged && r != FMOD_OK)
// { logged = true; audioFmodCallError(…) }`).
void checkOnce(FMOD_RESULT r, int line) {
    if (!logged && r != FMOD_OK) {
        logged = true;
        audioFmodCallError("AudioEngine.cpp", line, r);
    }
}
// The calls whose failure is always logged.
void check(FMOD_RESULT r, int line) {
    if (r != FMOD_OK) audioFmodCallError("AudioEngine.cpp", line, r);
}

// The names listDrivers and setDriver print for FMOD_SPEAKERMODE 0..7.
const char* const kSpeakerModes[8] = {"DEFAULT", "RAW", "MONO", "STEREO", "QUAD", "SURROUND", "5POINT1", "7POINT1"};
const char* speakerModeName(int m) { return m >= 0 && m < 8 ? kSpeakerModes[m] : ""; }

// fmodCallback (0x1401f9580): FMOD_SYSTEM_CALLBACK_DEVICELOST (2) —
// getDriver (0x339), "Device lost, current driver is %d" (0x33a), then
// the critical-error box ("Kunos Simulazioni: CRITICAL ERROR\n%S\n",
// "Audio device lost") and ksGenerateCrash — ours prints and goes on.
FMOD_RESULT fmodCallback(FMOD_SYSTEM* system, unsigned int type, void*, void*, void*) {
    if (type == FMOD_SYSTEM_CALLBACK_DEVICELOST) {
        const Api& a = api();
        int driver = 0;
        check(a.System_GetDriver(system, &driver), 0x339);
        audioLog("AudioEngine.cpp", 0x33a, "log", "Device lost, current driver is %d", driver);
        std::printf("Kunos Simulazioni: CRITICAL ERROR\n%s\n", "Audio device lost");
    }
    return FMOD_OK;
}

// listDrivers (0x1401fa320).
void listDrivers(const Api& a, FMOD_SYSTEM* system) {
    int num = 0;
    check(a.System_GetNumDrivers(system, &num), 0x2c7);
    std::printf("----- Listing FMOD audio drivers -----\n");
    for (int i = 0; i < num; ++i) {
        char name[128] = {};
        FMOD_GUID guid{};
        int rate = 0, mode = 0, channels = 0;
        check(a.System_GetDriverInfo(system, i, name, 0x80, &guid, &rate, &mode, &channels), 0x2d1);
        std::printf("Id: %d\n", i);
        std::printf("Name: %s\n", name);
        std::printf("System Rate: %d\n", rate);
        std::printf("Speaker Mode: %s\n", speakerModeName(mode));
        std::printf("Speaker Channels: %d\n\n", channels);
    }
    int current = 0;
    check(a.System_GetDriver(system, &current), 0x2e8);
    std::printf("Currently selected driver: %d\n", current);
}

// checkOutputSanity (0x1401f8e00).
void checkOutputSanity(const Api& a, FMOD_SYSTEM* system) {
    int num = 0, current = 0, output = 0;
    check(a.System_GetNumDrivers(system, &num), 0x346);
    check(a.System_GetDriver(system, &current), 0x347);
    if (num < 1 || current < 0 || num <= current)
        audioLog("AudioEngine.cpp", 0x348, "error",
                 "numDrivers > 0 && currentDriver >= 0 && currentDriver < numDrivers. Currently selected audio driver "
                 "is not valid: numdrivers %d, current %d",
                 num, current);
    check(a.System_GetOutput(system, &output), 0x34b);
    if (output == FMOD_OUTPUTTYPE_NOSOUND)
        audioLog("AudioEngine.cpp", 0x34c, "error",
                 "output != FMOD_OUTPUTTYPE_NOSOUND. Currently active FMOD backend is NOSOUND");
}

// The C runtime's tolower on each code unit (parseGUIDs, lookupGUID,
// hasEvent): only 'A'..'Z' change in the "C" locale.
wstring lowered(wstring s) {
    for (auto& c : s)
        if (c < 0x100) c = static_cast<char16_t>(std::tolower(static_cast<int>(c)));
    return s;
}

// parseGUIDs' hex digit: isdigit → c − '0', else c − 0x57 ('a' → 10).
std::uint32_t hexRun(const wstring& s, std::size_t from, std::size_t to) {
    std::uint32_t v = 0;
    for (std::size_t i = from; i < to; ++i) {
        const char16_t c = s[i];
        const std::uint32_t d = (c < 0x100 && std::isdigit(static_cast<int>(c))) ? c - 0x30u : c - 0x57u;
        v = v << 4 | d;
    }
    return v;
}

} // namespace

// ---------------------------------------------------------------- AudioEngine

std::string AudioEngine::resolve(const wstring& relative) const {
    // The original's relative paths resolve in its working directory, the
    // install (Path::getPlatformSpecificPath leaves them as they are).
    return (root / ks::narrow(relative)).string();
}

AudioEngine::AudioEngine(const std::filesystem::path& root_, const std::filesystem::path& documents,
                         const std::string& fmodDirectory)
    : api(fmod::api(fmodDirectory)), root(root_) {
    // AudioEngine::AudioEngine (0x1401f6bf0): the fields (masterVolume 0,
    // targetVolume 1, reverbValue 0, playing true); INIReaderDocuments
    // cfg/audio.ini, verbose: [SETTINGS] DRIVER_NAME when present (else "").
    wstring driverName;
    if (auto ini = ks::INIReader::open((documents / "cfg" / "audio.ini").string())) {
        ini->setVerboseMode(true);
        if (ini->hasKey(u"SETTINGS", u"DRIVER_NAME")) driverName = ini->getString(u"SETTINGS", u"DRIVER_NAME");
    }
    // system/cfg/audio_engine.ini, verbose: [SETTINGS] LIVE_UPDATE,
    // MAX_CHANNELS (the verbose lines are log.txt's "[SETTINGS] …").
    int liveUpdate = 0, maxChannels = 0;
    {
        ks::INIReader ini((root / "system" / "cfg" / "audio_engine.ini").string());
        ini.setVerboseMode(true);
        liveUpdate = ini.getInt(u"SETTINGS", u"LIVE_UPDATE");
        maxChannels = ini.getInt(u"SETTINGS", u"MAX_CHANNELS");
    }
    // The immediate 0x3f666666 at +0x48 (one 64-bit store: timeFromStart 0).
    startUpTime = 0.899999976f;
    timeFromStart = 0.0f;
    if (!api.loaded) {
        // Ours: no FMOD — one line, then a silent engine.
        audioLog("AudioEngine.cpp", 0, "error", "%s; the audio is off", api.error.c_str());
        return;
    }
    if (api.major == 2)
        audioLog("AudioEngine.cpp", 0, "log", "ours: an FMOD 2.x runtime, called through the 1.08 adapters");
    check(api.Studio_System_Create(&system, 0x10812), 0x364);
    if (system == nullptr) return;
    // Every driver whose getDriverInfo equals DRIVER_NAME is selected
    // (getDriverInfo's string is 128 code units long, so in practice none).
    for (int i = 0; i < getDriverNum(); ++i)
        if (getDriverInfo(i) == driverName) setDriver(i);
    FMOD_STUDIO_ADVANCEDSETTINGS studioSettings{};
    studioSettings.cbSize = 0x14;
    studioSettings.commandQueueSize = 0x80000;
    FMOD_ADVANCEDSETTINGS settings{};
    settings.cbSize = 0x78;
    settings.vol0virtualvol = 0.000500000024f; // 0x3a03126f
    check(api.Studio_System_GetLowLevelSystem(system, &lowLevelSystem), 0x387);
    check(api.Studio_System_SetAdvancedSettings(system, &studioSettings), 0x388);
    check(api.System_SetAdvancedSettings(lowLevelSystem, &settings), 0x389);
    check(api.System_SetSoftwareChannels(lowLevelSystem, maxChannels), 0x38a);
    int rate = 0, mode = 0, speakers = 0;
    api.System_GetSoftwareFormat(lowLevelSystem, &rate, &mode, &speakers);
    std::printf("FMOD running @%d speaker mode:%d speakers: %d\n", rate, mode, speakers);
    check(api.Studio_System_Initialize(system, 0x800, liveUpdate != 0 ? FMOD_STUDIO_INIT_LIVEUPDATE : 0,
                                       FMOD_INIT_3D_RIGHTHANDED, nullptr),
          0x397);
    // registerPlugin(FMODGetDSPDescription_DistanceFilter()) (0x399), then
    // (…_Gain()) (0x39a): FMOD's own example plugins, which acs.exe
    // compiles in; ours are built from the user's SDK and opened from the
    // FMOD folder (fmod_api.h, exampleDspDescription). One missing: ours
    // logs it and goes on (a bank needing it then fails to load in FMOD).
    int registerLine = 0x399;
    for (const char* module : {"fmod_distance_filter", "fmod_gain"}) {
        std::string why;
        if (const FMOD_DSP_DESCRIPTION* d = fmod::exampleDspDescription(module, why))
            check(api.Studio_System_RegisterPlugin(system, d), registerLine);
        else
            audioLog("AudioEngine.cpp", 0, "error", "%s not registered%s", module, why.c_str());
        ++registerLine;
    }
    check(api.System_SetGeometrySettings(lowLevelSystem, 5000.0f), 0x39e); // 0x459c4000
    listDrivers(api, lowLevelSystem);
    check(api.System_SetCallback(lowLevelSystem, fmodCallback, FMOD_SYSTEM_CALLBACK_DEVICELOST), 0x3a3);
    unsigned int bufferLength = 0;
    int numBuffers = 0;
    check(api.System_GetDSPBufferSize(lowLevelSystem, &bufferLength, &numBuffers), 0x3aa);
    audioLog("AudioEngine.cpp", 0x3ab, "log", "Audio DSP buffer size: bufferLength %d, numBuffers %d",
             static_cast<int>(bufferLength), numBuffers);
    unsigned int version = 0;
    check(api.System_GetVersion(lowLevelSystem, &version), 0x3af);
    std::printf("Checking FMOD version %d required: %d\n", static_cast<int>(version), 0x10812);
    if (version != 0x10812)
        audioLog("AudioEngine.cpp", 0x3b3, "error",
                 "fmodVersion == REQUIRED_FMOD_VERSION. A different version of FMOD is required in order to run the "
                 "game");
    parseGUIDs(u"content/sfx/GUIDs.txt");
    addBankRef(u"content/sfx/common.bank");
    playing = true;
}

AudioEngine::~AudioEngine() {
    // ~AudioEngine (0x1401f79f0): clearCache, the common bank's reference,
    // Studio::System::release (0x3c5); the containers.
    if (!available()) return;
    clearCache();
    removeBankRef(u"content/sfx/common.bank");
    check(api.Studio_System_Release(system), 0x3c5);
    system = nullptr;
}

void AudioEngine::parseGUIDs(const wstring& path) {
    // parseGUIDs (0x1401fa8c0): a wifstream over the file (each byte one
    // code unit), getline, ksTrim; for each non-empty line
    // "{xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx} name": Data1 from chars 1–8,
    // Data2 9–12 … (the GUID's text order into FMOD_GUID's bytes), the name
    // from char 39 lowered → registeredGuids[name] = guid.
    std::ifstream in(resolve(path), std::ios::binary);
    std::string raw;
    while (std::getline(in, raw)) {
        wstring line(raw.begin(), raw.end());
        line = ks::ksTrim(line);
        if (line.empty()) continue;
        if (line.size() < 38) continue; // ours: a short line would read past its end
        GUID g{};
        g.Data1 = hexRun(line, 1, 9);
        g.Data2 = static_cast<std::uint16_t>(hexRun(line, 10, 14));
        g.Data3 = static_cast<std::uint16_t>(hexRun(line, 15, 19));
        const std::uint32_t a = hexRun(line, 20, 24);
        g.Data4[0] = static_cast<std::uint8_t>(a >> 8);
        g.Data4[1] = static_cast<std::uint8_t>(a);
        for (int i = 0; i < 6; ++i) g.Data4[2 + i] = static_cast<std::uint8_t>(hexRun(line, 25 + 2 * i, 27 + 2 * i));
        const wstring name = line.size() > 39 ? line.substr(39) : wstring{};
        registeredGuids[lowered(name)] = g;
    }
}

AudioEngine::GUID AudioEngine::lookupGUID(const wstring& path) {
    // lookupGUID (0x1401fa6c0): registeredGuids[lowered path] (operator[]:
    // an unknown name is inserted with a zero GUID).
    return registeredGuids[lowered(path)];
}

bool AudioEngine::hasEvent(const wstring& path) const {
    // hasEvent (0x1401f9c60): equal_range over the lowered path, non-empty.
    return registeredGuids.count(lowered(path)) != 0;
}

void AudioEngine::addBankRef(const wstring& path) {
    // addBankRef (0x1401f8220).
    audioLog("AudioEngine.cpp", 0x4ae, "log", "Loading bank %s", ks::wstring2string(path).c_str());
    const wstring guidPath = u"bank:/" + ks::Path::getFileNameWithoutExtension(path);
    if (registeredGuids.count(guidPath) == 0)
        audioLog("AudioEngine.cpp", 0x4b0, "error",
                 "registeredGuids.count(guidPath). The specified bank was not present in any registered GUID file");
    const GUID guid = lookupGUID(guidPath);
    // A bank of the same GUID already loaded: one more reference.
    for (BankEntry& e : loadedBanks)
        if (std::equal(reinterpret_cast<const std::uint8_t*>(&e.guid), reinterpret_cast<const std::uint8_t*>(&e.guid) + 16,
                       reinterpret_cast<const std::uint8_t*>(&guid))) {
            ++e.refCount;
            return;
        }
    if (!std::filesystem::exists(resolve(path)))
        audioLog("AudioEngine.cpp", 0x4bc, "error",
                 "Path::fileExists(path.c_str()). Tried to add a reference to a bank file that does not exist: %s",
                 ks::wstring2string(path).c_str());
    // Loaded anyway (the path as UTF-8); the entry is kept even when the
    // load fails, its bank then null.
    BankEntry entry;
    entry.path = path;
    entry.guid = guid;
    entry.bank = nullptr;
    entry.refCount = 0;
    if (available()) check(api.Studio_System_LoadBankFile(system, resolve(path).c_str(), 0, &entry.bank), 0x4c4);
    entry.refCount = 1;
    loadedBanks.push_back(entry);
}

void AudioEngine::removeBankRef(const wstring& path) {
    // removeBankRef (0x1401fb200): the entry of that path; one reference
    // less; at zero the bank unloaded and the entry erased.
    for (auto it = loadedBanks.begin(); it != loadedBanks.end(); ++it) {
        if (it->path != path) continue;
        if (--it->refCount != 0) return;
        if (available() && it->bank) api.Studio_Bank_Unload(it->bank);
        loadedBanks.erase(it);
        return;
    }
}

void AudioEngine::addCache(const wstring& path) {
    // addCache (0x1401f8730): when freeEvents[path] is empty, twelve (0xc)
    // AudioEvents of that path made in cachedEvents and pushed onto it.
    std::vector<AudioEvent*>& free = freeEvents[path];
    if (!free.empty()) return;
    for (int i = 0; i < 12; ++i) {
        cachedEvents.emplace_back(this, path);
        freeEvents[path].push_back(&cachedEvents.back());
    }
}

AudioEvent* AudioEngine::getCachedEvent(const wstring& path) {
    // getCachedEvent (0x1401f9650): the last free one, popped; else null.
    std::vector<AudioEvent*>& free = freeEvents[path];
    if (free.empty()) return nullptr;
    AudioEvent* e = free.back();
    if (e != nullptr) free.pop_back();
    return e;
}

void AudioEngine::releaseCachedEvent(AudioEvent* e) {
    // releaseCachedEvent (0x1401fb0d0): stopped (allow fade-out), back on
    // its path's free list.
    if (e == nullptr) return;
    if (available() && e->instance) checkOnce(api.Studio_EventInstance_Stop(e->instance, FMOD_STUDIO_STOP_ALLOWFADEOUT), 0x194);
    freeEvents[e->path].push_back(e);
}

void AudioEngine::clearCache() {
    // clearCache (0x1401f8f60): every cached event destroyed, the free
    // lists erased.
    cachedEvents.clear();
    freeEvents.clear();
}

void AudioEngine::registerEvent(AudioEvent* e) {
    // registerEvent (0x1401fb060): push_back.
    registeredEvents.push_back(e);
}

void AudioEngine::update(float dt) {
    // update (0x1401fc080): the start-up ramp while playing and the volume
    // has not reached its target; the listener (0x40b); for each
    // registered event its position (0x413), the geometry's occlusion from
    // the listener (0x418), the event's volume (1 − direct) · baseVolume
    // (0x41e); Studio::System::update (0x422); checkOutputSanity.
    if (playing && masterVolume != targetVolume) rampVolume(dt);
    if (!available()) return;
    FMOD_3D_ATTRIBUTES listener{};
    checkOnce(api.Studio_System_GetListenerAttributes(system, 0, &listener), 0x40b);
    for (AudioEvent* e : registeredEvents) {
        const float baseVolume = e->baseVolume;
        FMOD_3D_ATTRIBUTES at{};
        checkOnce(api.Studio_EventInstance_Get3DAttributes(e->instance, &at), 0x413);
        float direct = 0.0f, reverb = 0.0f;
        checkOnce(api.System_GetGeometryOcclusion(lowLevelSystem, &listener.position, &at.position, &direct, &reverb), 0x418);
        checkOnce(api.Studio_EventInstance_SetVolume(e->instance, (1.0f - direct) * baseVolume), 0x41e);
    }
    checkOnce(api.Studio_System_Update(system), 0x422);
    checkOutputSanity(api, lowLevelSystem);
}

void AudioEngine::updateProperties() {
    // updateProperties (0x1401fc310): flushCommands; each registered event
    // with reverbResponse 0 gets its channel group's reverb instance 0 wet
    // level 0.001 (0x3a83126f).
    if (!available()) return;
    checkOnce(api.Studio_System_FlushCommands(system), 0);
    for (AudioEvent* e : registeredEvents) {
        FMOD_CHANNELGROUP* group = nullptr;
        if (api.Studio_EventInstance_GetChannelGroup(e->instance, &group) != FMOD_OK) continue;
        if (group != nullptr && e->reverbResponse == EventReverbResponse::Off)
            api.ChannelGroup_SetReverbProperties(group, 0, 0.00100000005f);
    }
}

void AudioEngine::setListener(const core::mat44f& m, const core::vec3f& v) {
    // setListener (0x1401fbb30): position row 4, velocity, forward −row 3
    // (XORPS), up row 2.
    if (!available()) return;
    FMOD_3D_ATTRIBUTES a{};
    a.position = {m.M41, m.M42, m.M43};
    a.velocity = {v.x, v.y, v.z};
    a.forward = {-m.M31, -m.M32, -m.M33};
    a.up = {m.M21, m.M22, m.M23};
    checkOnce(api.Studio_System_SetListenerAttributes(system, 0, &a), 0);
}

void AudioEngine::setDistanceScale(float scale) {
    // setDistanceScale (0x1401fb790): set3DSettings(1, 1, scale) — doppler,
    // distance factor, rolloff.
    if (!available()) return;
    checkOnce(api.System_Set3DSettings(lowLevelSystem, 1.0f, 1.0f, scale), 0);
}

void AudioEngine::setVolume(float volume) {
    // setVolume (0x1401fbdf0): timeFromStart 0, the target; the master
    // group's volume = the target; masterVolume = volume once the start-up
    // time is ≤ 0, else 0 (the ramp brings it up).
    timeFromStart = 0.0f;
    targetVolume = volume;
    if (available()) {
        FMOD_CHANNELGROUP* master = nullptr;
        checkOnce(api.System_GetMasterChannelGroup(lowLevelSystem, &master), 0);
        checkOnce(api.ChannelGroup_SetVolume(master, targetVolume), 0);
    }
    masterVolume = startUpTime <= 0.0f ? volume : 0.0f;
}

void AudioEngine::rampVolume(float dt) {
    // rampVolume (0x1401fafa0): v = (timeFromStart · target) / startUpTime,
    // clamped to [0, target]; timeFromStart += dt; the master group's
    // volume = masterVolume.
    const float target = targetVolume;
    if (target != masterVolume) {
        const float v = (timeFromStart * target) / startUpTime;
        masterVolume = v > target ? target : (v < 0.0f ? 0.0f : v);
    }
    timeFromStart = timeFromStart + dt;
    if (!available()) return;
    FMOD_CHANNELGROUP* master = nullptr;
    checkOnce(api.System_GetMasterChannelGroup(lowLevelSystem, &master), 0);
    checkOnce(api.ChannelGroup_SetVolume(master, masterVolume), 0);
}

void AudioEngine::start() {
    // start (0x1401fbec0): the master group at masterVolume; playing.
    if (available()) {
        FMOD_CHANNELGROUP* master = nullptr;
        checkOnce(api.System_GetMasterChannelGroup(lowLevelSystem, &master), 0);
        checkOnce(api.ChannelGroup_SetVolume(master, masterVolume), 0);
    }
    playing = true;
}

void AudioEngine::stop() {
    // stop (0x1401fbfc0): the master group at 0; not playing.
    if (available()) {
        FMOD_CHANNELGROUP* master = nullptr;
        checkOnce(api.System_GetMasterChannelGroup(lowLevelSystem, &master), 0);
        checkOnce(api.ChannelGroup_SetVolume(master, 0.0f), 0);
    }
    playing = false;
}

float AudioEngine::listenerDistance(const core::vec3f& p) const {
    // listenerDistance (0x1401fa610): sqrtf((dy² + dx²) + dz²) from the
    // listener (get3DSettings' factor fetched, not used).
    FMOD_3D_ATTRIBUTES a{};
    if (available()) api.Studio_System_GetListenerAttributes(system, 0, &a);
    const float dx = a.position.x - p.x, dy = a.position.y - p.y, dz = a.position.z - p.z;
    return std::sqrt(dy * dy + dx * dx + dz * dz);
}

core::vec3f AudioEngine::getListenerPosition() const {
    // getListenerPosition (0x1401f9880).
    FMOD_3D_ATTRIBUTES a{};
    if (available()) checkOnce(api.Studio_System_GetListenerAttributes(system, 0, &a), 0);
    return {a.position.x, a.position.y, a.position.z};
}

int AudioEngine::getDriverNum() const {
    // getDriverNum (0x1401f9830).
    if (!available()) return 0;
    FMOD_SYSTEM* low = nullptr;
    api.Studio_System_GetLowLevelSystem(system, &low);
    int n = 0;
    check(api.System_GetNumDrivers(low, &n), 0x31e);
    return n;
}

wstring AudioEngine::getDriverInfo(int id) const {
    // getDriverInfo (0x1401f96d0): 128 spaces, then mbstowcs(name, 0x80)
    // over them — the name, a terminator, the rest spaces: 128 code units.
    wstring s(128, u' ');
    if (!available()) return s;
    FMOD_SYSTEM* low = nullptr;
    api.Studio_System_GetLowLevelSystem(system, &low);
    char name[128] = {};
    FMOD_GUID guid{};
    int rate = 0, mode = 0, channels = 0;
    check(api.System_GetDriverInfo(low, id, name, 0x80, &guid, &rate, &mode, &channels), 0x32c);
    std::size_t n = 0;
    while (n < 128 && name[n] != 0) {
        s[n] = static_cast<unsigned char>(name[n]);
        ++n;
    }
    if (n < 128) s[n] = 0;
    return s;
}

void AudioEngine::setDriver(int id) {
    // setDriver (0x1401fb7f0): setDriver, getDriverInfo (0x2f7),
    // setSoftwareFormat(its rate, mode, channels) (0x2f9), then the two
    // reports ("FMOD driver switched to:", "Check:").
    if (!available()) return;
    FMOD_SYSTEM* low = nullptr;
    api.Studio_System_GetLowLevelSystem(system, &low);
    api.System_SetDriver(low, id);
    char name[128] = {};
    FMOD_GUID guid{};
    int rate = 0, mode = 0, channels = 0;
    check(api.System_GetDriverInfo(low, id, name, 0x80, &guid, &rate, &mode, &channels), 0x2f7);
    check(api.System_SetSoftwareFormat(low, rate, mode, channels), 0x2f9);
    auto report = [&](const char* title) {
        std::printf("%s", title);
        std::printf("Id: %d\n", id);
        std::printf("Name: %s\n", name);
        std::printf("System Rate: %d\n", rate);
        std::printf("Speaker Mode: %s\n", speakerModeName(mode));
        std::printf("Speaker Channels: %d\n\n", channels);
    };
    report("FMOD driver switched to:\n");
    api.System_GetSoftwareFormat(low, &rate, &mode, &channels);
    report("Check:\n");
}

AudioStats AudioEngine::getPerformanceStats() const { return {}; }

// ----------------------------------------------------------------- AudioEvent

AudioEvent::AudioEvent(AudioEngine* e, const wstring& p, EventReverbResponse r)
    : engine(e), path(p), reverbResponse(r) {
    // AudioEvent::AudioEvent (0x1401f7630): an unknown path logged (0xf9);
    // getEventByID(lookupGUID(path)) (0xfe), loadSampleData (0xff),
    // createInstance (0x100); registered.
    if (!engine->hasEvent(path))
        audioLog("AudioEngine.cpp", 0xf9, "error", "engine->hasEvent(path). Trying to load an FMOD event that does not exist: %s",
                 ks::wstring2string(path).c_str());
    const AudioEngine::GUID g = engine->lookupGUID(path);
    if (engine->available()) {
        const Api& a = engine->api;
        check(a.Studio_System_GetEventByID(engine->system, &g, &description), 0xfe);
        check(a.Studio_EventDescription_LoadSampleData(description), 0xff);
        check(a.Studio_EventDescription_CreateInstance(description, &instance), 0x100);
    }
    engine->registerEvent(this);
}

AudioEvent::AudioEvent(AudioEvent&& o) noexcept
    : engine(o.engine), description(o.description), instance(o.instance), baseVolume(o.baseVolume),
      basePitch(o.basePitch), path(o.path), reverbResponse(EventReverbResponse::Off) {
    // AudioEvent(AudioEvent&&) (0x1401f7580): the handles taken (the
    // reverb response reset to Off), the source emptied and unregistered,
    // this registered.
    o.engine = nullptr;
    o.description = nullptr;
    o.instance = nullptr;
    engine->registeredEvents.remove(&o);
    engine->registerEvent(this);
}

AudioEvent::~AudioEvent() {
    // ~AudioEvent (0x1401f7b30): with an instance — stop (fade-out,
    // 0x194), unregistered, release (0x10c), unloadSampleData (0x10f).
    if (instance == nullptr) {
        if (engine) engine->registeredEvents.remove(this); // ours: an instance-less event (no FMOD) leaves no dangling entry
        return;
    }
    const Api& a = engine->api;
    checkOnce(a.Studio_EventInstance_Stop(instance, FMOD_STUDIO_STOP_ALLOWFADEOUT), 0x194);
    engine->registeredEvents.remove(this);
    check(a.Studio_EventInstance_Release(instance), 0x10c);
    instance = nullptr;
    check(a.Studio_EventDescription_UnloadSampleData(description), 0x10f);
    description = nullptr;
}

bool AudioEvent::isPaused() const {
    FMOD_BOOL paused = 0;
    if (instance) checkOnce(engine->api.Studio_EventInstance_GetPaused(instance, &paused), 0x1ac);
    return paused != 0;
}

bool AudioEvent::isPlaying() const {
    // isPlaying (0x1401fa170): (state − STOPPED) & ~2 ≠ 0 — neither
    // STOPPED (2) nor STOPPING (4).
    int state = FMOD_STUDIO_PLAYBACK_STOPPED;
    if (instance) checkOnce(engine->api.Studio_EventInstance_GetPlaybackState(instance, &state), 0x19a);
    return ((state - FMOD_STUDIO_PLAYBACK_STOPPED) & ~2) != 0;
}

bool AudioEvent::isWithinRange() const {
    // isWithinRange (0x1401fa1c0): sqrtf((dy² + dx²) + dz²) · distance
    // factor ≤ the description's maximum distance.
    if (!instance) return false;
    const Api& a = engine->api;
    FMOD_3D_ATTRIBUTES listener{}, at{};
    float factor = 0.0f, maxDistance = 0.0f;
    checkOnce(a.Studio_System_GetListenerAttributes(engine->system, 0, &listener), 0x1b4);
    checkOnce(a.System_Get3DSettings(engine->lowLevelSystem, nullptr, &factor, nullptr), 0x1b5);
    checkOnce(a.Studio_EventInstance_Get3DAttributes(instance, &at), 0x1b9);
    checkOnce(a.Studio_EventDescription_GetMaximumDistance(description, &maxDistance), 0x1ba);
    const float dx = listener.position.x - at.position.x, dy = listener.position.y - at.position.y,
                dz = listener.position.z - at.position.z;
    return std::sqrt(dy * dy + dx * dx + dz * dz) * factor <= maxDistance;
}

void AudioEvent::resume(bool play) {
    if (instance) checkOnce(engine->api.Studio_EventInstance_SetPaused(instance, play ? 0 : 1), 0x1a6);
}

void AudioEvent::set3DAttributes(const core::mat44f& m, const core::vec3f& v) {
    // set3DAttributes(matrix, velocity) (0x1401fb370): with both finite,
    // the listener's layout (position row 4, forward −row 3, up row 2);
    // else an error line (0x14b).
    const bool finite = std::isfinite(m.M11) && std::isfinite(m.M12) && std::isfinite(m.M13) && std::isfinite(m.M14) &&
                        std::isfinite(m.M21) && std::isfinite(m.M22) && std::isfinite(m.M23) && std::isfinite(m.M24) &&
                        std::isfinite(m.M31) && std::isfinite(m.M32) && std::isfinite(m.M33) && std::isfinite(m.M34) &&
                        std::isfinite(m.M41) && std::isfinite(m.M42) && std::isfinite(m.M43) && std::isfinite(m.M44) &&
                        std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
    if (!finite) {
        audioLog("AudioEngine.cpp", 0x14b, "error", "false. AudioEvent::set3DAttributes called with parameter(s) %s, event: %s",
                 "(non-finite)", ks::wstring2string(path).c_str());
        return;
    }
    if (!instance) return;
    FMOD_3D_ATTRIBUTES a{};
    a.position = {m.M41, m.M42, m.M43};
    a.velocity = {v.x, v.y, v.z};
    a.forward = {-m.M31, -m.M32, -m.M33};
    a.up = {m.M21, m.M22, m.M23};
    checkOnce(engine->api.Studio_EventInstance_Set3DAttributes(instance, &a), 0x148);
}

void AudioEvent::set3DAttributes() {
    // set3DAttributes() (0x1401fb520): the listener's own attributes.
    if (!instance) return;
    FMOD_3D_ATTRIBUTES a{};
    checkOnce(engine->api.Studio_System_GetListenerAttributes(engine->system, 0, &a), 0x13f);
    checkOnce(engine->api.Studio_EventInstance_Set3DAttributes(instance, &a), 0x141);
}

void AudioEvent::setBasePitch(float pitch) {
    // setBasePitch (0x1401fb610): _fdtest(pitch) < 1 (finite) → stored and
    // set (0x16f); else an error line (0x172).
    if (!std::isfinite(pitch)) {
        audioLog("AudioEngine.cpp", 0x172, "error", "false. AudioEvent::setBasePitch called with parameter(s) %f, event: %s",
                 static_cast<double>(pitch), ks::wstring2string(path).c_str());
        return;
    }
    basePitch = pitch;
    if (instance) checkOnce(engine->api.Studio_EventInstance_SetPitch(instance, pitch), 0x16f);
}

void AudioEvent::setBaseVolume(float volume) {
    // setBaseVolume (0x1401fb6d0): as setBasePitch (0x161, 0x164).
    if (!std::isfinite(volume)) {
        audioLog("AudioEngine.cpp", 0x164, "error", "false. AudioEvent::setBaseVolume called with parameter(s) %f, event: %s",
                 static_cast<double>(volume), ks::wstring2string(path).c_str());
        return;
    }
    baseVolume = volume;
    if (instance) checkOnce(engine->api.Studio_EventInstance_SetVolume(instance, volume), 0x161);
}

void AudioEvent::setParameter(const char* name, float value) {
    // setParameter (0x1401fbc40): finite → setParameterValue (0x154); else
    // an error line (0x157).
    if (!std::isfinite(value)) {
        audioLog("AudioEngine.cpp", 0x157, "error", "false. AudioEvent::setParameter(%s) called with parameter(s) %f, event: %s",
                 name, static_cast<double>(value), ks::wstring2string(path).c_str());
        return;
    }
    if (instance) checkOnce(engine->api.Studio_EventInstance_SetParameterValue(instance, name, value), 0x154);
}

void AudioEvent::start() {
    // start (0x1401fbf40): timeline to 0 (0x18c), start (0x18e).
    if (!instance) return;
    checkOnce(engine->api.Studio_EventInstance_SetTimelinePosition(instance, 0), 0x18c);
    checkOnce(engine->api.Studio_EventInstance_Start(instance), 0x18e);
}

void AudioEvent::stop() {
    // stop (0x1401fc040): fade-out stop (0x194).
    if (instance) checkOnce(engine->api.Studio_EventInstance_Stop(instance, FMOD_STUDIO_STOP_ALLOWFADEOUT), 0x194);
}

// ---------------------------------------------------------------- AudioReverb

// acs.exe .rdata 0x1404e81c0: the 24 presets, FMOD_REVERB_PROPERTIES each.
const FMOD_REVERB_PROPERTIES presetProperties[24] = {
    {1000, 7, 11, 5000, 100, 100, 100, 250, 0, 20, 96, -80},
    {1500, 7, 11, 5000, 83, 100, 100, 250, 0, 14500, 96, -8},
    {170, 1, 2, 5000, 10, 100, 100, 250, 0, 160, 84, -7.80000019f},
    {400, 2, 3, 5000, 83, 100, 100, 250, 0, 6050, 88, -9.39999962f},
    {1500, 7, 11, 5000, 54, 100, 60, 250, 0, 2900, 83, 0.5f},
    {500, 3, 4, 5000, 10, 100, 100, 250, 0, 160, 58, -19},
    {2300, 12, 17, 5000, 64, 100, 100, 250, 0, 7800, 71, -8.5f},
    {4300, 20, 30, 5000, 59, 100, 100, 250, 0, 5850, 64, -11.6999998f},
    {3900, 20, 29, 5000, 70, 100, 100, 250, 0, 5650, 80, -9.80000019f},
    {2900, 15, 22, 5000, 100, 100, 100, 250, 0, 20000, 59, -11.3000002f},
    {7200, 20, 30, 5000, 33, 100, 100, 250, 0, 4500, 80, -9.60000038f},
    {10000, 20, 30, 5000, 23, 100, 100, 250, 0, 3400, 72, -7.4000001f},
    {300, 2, 30, 5000, 10, 100, 100, 250, 0, 500, 56, -24},
    {1500, 7, 11, 5000, 59, 100, 100, 250, 0, 7800, 87, -5.5f},
    {270, 13, 20, 5000, 79, 100, 100, 250, 0, 9000, 86, -6},
    {1500, 7, 11, 5000, 86, 100, 100, 250, 0, 8300, 80, -9.80000019f},
    {1500, 162, 88, 5000, 54, 79, 100, 250, 0, 760, 94, -12.3000002f},
    {1500, 7, 11, 5000, 67, 50, 100, 250, 0, 4050, 66, -26},
    {1500, 300, 100, 5000, 21, 27, 100, 250, 0, 1220, 82, -24},
    {1500, 61, 25, 5000, 83, 100, 100, 250, 0, 3400, 100, -5},
    {1500, 179, 100, 5000, 50, 21, 100, 250, 0, 1670, 65, -28},
    {1700, 8, 12, 5000, 100, 100, 100, 250, 0, 20000, 56, -19.5f},
    {2800, 14, 21, 5000, 14, 80, 60, 250, 0, 3400, 66, 1.20000005f},
    {1500, 7, 11, 5000, 10, 100, 100, 250, 0, 500, 92, 7},
};

namespace {
// presetNames (0x14151cba0, 24 wstrings filled at start-up from the
// .rdata literals beside "PADDEDCELL").
const char16_t* const kPresetNames[24] = {
    u"OFF", u"GENERIC", u"PADDEDCELL", u"ROOM", u"BATHROOM", u"LIVINGROOM", u"STONEROOM", u"AUDITORIUM",
    u"CONCERTHALL", u"CAVE", u"ARENA", u"HANGAR", u"CARPETTEDHALLWAY", u"HALLWAY", u"STONECORRIDOR", u"ALLEY",
    u"FOREST", u"CITY", u"MOUNTAINS", u"QUARRY", u"PLAIN", u"PARKINGLOT", u"SEWERPIPE", u"UNDERWATER",
};
} // namespace

AudioReverb::AudioReverb(AudioEngine* e) : engine(e) {
    // AudioReverb::AudioReverb (0x1401f7860): createReverb3D (0x24d).
    if (engine->available()) check(engine->api.System_CreateReverb3D(engine->lowLevelSystem, &reverb), 0x24d);
}

AudioReverb::AudioReverb(AudioReverb&& o) noexcept : engine(o.engine), reverb(o.reverb), wetLevel(0.0f) {
    o.engine = nullptr;
    o.reverb = nullptr;
}

AudioReverb::~AudioReverb() {
    if (reverb == nullptr) return;
    check(engine->api.Reverb3D_Release(reverb), 0x254);
    reverb = nullptr;
}

AudioReverbPreset AudioReverb::getPresetFromName(const wstring& name) {
    // getPresetFromName (0x1401f9a40): the index of an equal name; none →
    // an error line (0x2ba) and Off.
    for (int i = 0; i < 24; ++i)
        if (name == kPresetNames[i]) return static_cast<AudioReverbPreset>(i);
    audioLog("AudioEngine.cpp", 0x2ba, "error", "false. Couldn't find preset with the given name: %s",
             ks::wstring2string(name).c_str());
    return AudioReverbPreset::Off;
}

void AudioReverb::enable(bool on) {
    if (reverb) checkOnce(engine->api.Reverb3D_SetActive(reverb, on ? 1 : 0), 0x271);
}

float AudioReverb::hearValue() const {
    // hearValue (0x1401f9dd0): d = sqrtf((dy² + dx²) + dz²) from the
    // listener to the reverb; d ≥ maxDistance → 0; else (1 − d / max) ·
    // clamp((wetLevel + 80) · 0.01, 0, 1) (0x1404b3724 80.0f, 0x1404ae7d8
    // 0.01f).
    if (!reverb) return 0.0f;
    const Api& a = engine->api;
    FMOD_3D_ATTRIBUTES listener{};
    float factor = 0.0f, minDistance = 0.0f, maxDistance = 0.0f;
    FMOD_VECTOR position{};
    checkOnce(a.Studio_System_GetListenerAttributes(engine->system, 0, &listener), 0x278);
    checkOnce(a.System_Get3DSettings(engine->lowLevelSystem, nullptr, &factor, nullptr), 0x279);
    checkOnce(a.Reverb3D_Get3DAttributes(reverb, &position, &minDistance, &maxDistance), 0x27d);
    const float dx = listener.position.x - position.x, dy = listener.position.y - position.y,
                dz = listener.position.z - position.z;
    const float d = std::sqrt(dy * dy + dx * dx + dz * dz);
    if (!(d < maxDistance)) return 0.0f;
    const float w = (wetLevel + 80.0f) * 0.00999999978f;
    const float wet = w > 1.0f ? 1.0f : (w < 0.0f ? 0.0f : w);
    return (1.0f - d / maxDistance) * wet;
}

void AudioReverb::set3DAttributes(const core::vec3f& p, float minDistance, float maxDistance) {
    if (!reverb) return;
    const FMOD_VECTOR v{p.x, p.y, p.z};
    checkOnce(engine->api.Reverb3D_Set3DAttributes(reverb, &v, minDistance, maxDistance), 0x292);
}

void AudioReverb::setPreset(AudioReverbPreset preset) {
    // setPreset (0x1401fbd10): presetProperties[preset] as they are
    // (wetLevel not updated).
    if (reverb) checkOnce(engine->api.Reverb3D_SetProperties(reverb, &presetProperties[static_cast<int>(preset)]), 0x2ad);
}

void AudioReverb::setProperties(const AudioReverbProperties& p) {
    // setProperties (0x1401fbd70): copied field by field; wetLevel kept.
    const FMOD_REVERB_PROPERTIES r{p.decayTime, p.earlyDelay, p.lateDelay, p.hfReference, p.hfDecayRatio, p.diffusion,
                                   p.density, p.lowShelfFrequency, p.lowShelfGain, p.highCut, p.earlyLateMix, p.wetLevel};
    wetLevel = r.WetLevel;
    if (reverb) checkOnce(engine->api.Reverb3D_SetProperties(reverb, &r), 0x2a8);
}

// -------------------------------------------------------------- AudioOccluder

AudioOccluder::AudioOccluder(AudioEngine* e, int maxPolygons, int maxVertices) : engine(e) {
    // AudioOccluder::AudioOccluder (0x1401f77e0): occlusions 0, double
    // sided; createGeometry (0x1c3).
    if (engine->available())
        check(engine->api.System_CreateGeometry(engine->lowLevelSystem, maxPolygons, maxVertices, &geometry), 0x1c3);
}

AudioOccluder::AudioOccluder(AudioOccluder&& o) noexcept
    : engine(o.engine), geometry(o.geometry), volumeOcclusion(o.volumeOcclusion), reverbOcclusion(o.reverbOcclusion),
      doubleSided(o.doubleSided) {
    o.engine = nullptr;
    o.geometry = nullptr;
}

AudioOccluder::~AudioOccluder() {
    if (geometry == nullptr) return;
    check(engine->api.Geometry_Release(geometry), 0x1ca);
    geometry = nullptr;
}

void AudioOccluder::addTriangle(const core::vec3f& a, const core::vec3f& b, const core::vec3f& c) {
    // addTriangle (0x1401f8890): addPolygon(volume, reverb occlusion,
    // doubleSided, 3, the vertices); failure → an error line (0x1fe).
    if (!geometry) return;
    const FMOD_VECTOR v[3] = {{a.x, a.y, a.z}, {b.x, b.y, b.z}, {c.x, c.y, c.z}};
    int index = 0;
    if (engine->api.Geometry_AddPolygon(geometry, volumeOcclusion, reverbOcclusion, doubleSided ? 1 : 0, 3, v, &index) != FMOD_OK)
        audioLog("AudioEngine.cpp", 0x1fe, "error", "result == FMOD_OK. Failed to add polygon to audio geometry");
}

void AudioOccluder::enable(bool on) {
    if (geometry) checkOnce(engine->api.Geometry_SetActive(geometry, on ? 1 : 0), 0x1ee);
}

void AudioOccluder::setDoubleSided(bool v) {
    doubleSided = v;
    updatePolygonAttributes();
}

void AudioOccluder::setVolumeOcclusion(float v) {
    volumeOcclusion = v;
    updatePolygonAttributes();
}

void AudioOccluder::updatePolygonAttributes() {
    // updatePolygonAttributes (0x1401fc260): every polygon's attributes.
    if (!geometry) return;
    int n = 0;
    checkOnce(engine->api.Geometry_GetNumPolygons(geometry, &n), 0x241);
    for (int i = 0; i < n; ++i)
        checkOnce(engine->api.Geometry_SetPolygonAttributes(geometry, i, volumeOcclusion, reverbOcclusion, doubleSided ? 1 : 0), 0x245);
}

// --------------------------------------------------------------- AudioBankRef

AudioBankRef::AudioBankRef(AudioEngine* e, const wstring& p) : engine(e), path(p) { engine->addBankRef(p); }
AudioBankRef::~AudioBankRef() { engine->removeBankRef(path); }

} // namespace oac::audio
