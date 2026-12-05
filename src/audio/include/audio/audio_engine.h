#pragma once

// ksAudioFMOD (acs.pdb: AudioEngine.cpp's objects) — Kunos's layer over FMOD
// Studio: the engine (banks, the GUID table, the event cache, the listener,
// the master volume and its start-up ramp, occlusion), the events, the 3D
// reverbs and the occluders (docs/functions/ksAudioFMOD.md). FMOD itself is
// the user's library through audio/fmod_api.h; without it the engine is
// silent and every call does nothing (ours).

#include "audio/fmod_api.h"
#include "core/math.h"
#include "kscommon/string_utility.h"

#include <filesystem>
#include <list>
#include <map>
#include <string>
#include <vector>

namespace oac::audio {

using ks::wstring;

// audioLog (0x1401f8da0): vsprintf_s into 256 chars, then
// printf("Audio %s (%s:%d): %s\n", level, file, line, message).
void audioLog(const char* file, int line, const char* level, const char* format, ...);
// audioFmodCallError (0x1401f8970): audioLog(file, line, "FMOD call error",
// "An API call returned %s", FMOD_ErrorString(result)).
void audioFmodCallError(const char* file, int line, fmod::FMOD_RESULT result);
// The global `logged` (0x14155a041): set by the first failing call that
// tests it, which silences the others that test it.
inline bool logged = false;

class AudioEvent;

// acs.pdb EventReverbResponse: AudioEvent +0x40 (0 Off — updateProperties
// sends reverb only to events with 0; 1 On — CarAudioFMOD's external
// events).
enum class EventReverbResponse : int { Off = 0, On = 1 };

// acs.pdb AudioStats (0x1c).
struct AudioStats {
    int numChannels = 0;
    float commandQueueUsage = 0, commandQueueStallTime = 0, handleUsage = 0, handleStallTime = 0, dspCpuUsage = 0,
          updateCpuUsage = 0;
};

class AudioEngine {
public:
    // acs.pdb AudioEngine::GUID (0x10): unsigned int[4] — an FMOD_GUID's bytes.
    using GUID = fmod::FMOD_GUID;
    // acs.pdb AudioEngine::BankEntry (0x40).
    struct BankEntry {
        wstring path;                        // 0x0
        GUID guid{};                         // 0x20
        fmod::FMOD_STUDIO_BANK* bank = nullptr; // 0x30
        int refCount = 0;                    // 0x38
    };

    // AudioEngine::AudioEngine (0x1401f6bf0). `root`: the install (the
    // original's working directory: its relative paths resolve there);
    // `documents`: Documents/Assetto Corsa (INIReaderDocuments);
    // `fmodDirectory`: where the user's FMOD libraries are.
    AudioEngine(const std::filesystem::path& root, const std::filesystem::path& documents,
                const std::string& fmodDirectory = {});
    // ~AudioEngine (0x1401f79f0).
    ~AudioEngine();
    AudioEngine(const AudioEngine&) = delete;
    AudioEngine& operator=(const AudioEngine&) = delete;

    // Ours: the FMOD system exists (the libraries were found and created it).
    bool available() const { return system != nullptr; }

    void parseGUIDs(const wstring& path);          // 0x1401fa8c0
    GUID lookupGUID(const wstring& path);          // 0x1401fa6c0
    bool hasEvent(const wstring& path) const;      // 0x1401f9c60
    void addBankRef(const wstring& path);          // 0x1401f8220
    void removeBankRef(const wstring& path);       // 0x1401fb200
    void addCache(const wstring& path);            // 0x1401f8730
    AudioEvent* getCachedEvent(const wstring& path); // 0x1401f9650
    void releaseCachedEvent(AudioEvent* e);        // 0x1401fb0d0
    void clearCache();                             // 0x1401f8f60
    void registerEvent(AudioEvent* e);             // 0x1401fb060
    void update(float dt);                         // 0x1401fc080
    void updateProperties();                       // 0x1401fc310
    void setListener(const core::mat44f& m, const core::vec3f& velocity); // 0x1401fbb30
    void setDistanceScale(float scale);            // 0x1401fb790
    void setVolume(float volume);                  // 0x1401fbdf0
    void rampVolume(float dt);                     // 0x1401fafa0
    float getVolume(bool target) const { return target ? targetVolume : masterVolume; } // 0x1401f9c50
    void start();                                  // 0x1401fbec0
    void stop();                                   // 0x1401fbfc0
    float listenerDistance(const core::vec3f& p) const; // 0x1401fa610
    core::vec3f getListenerPosition() const;       // 0x1401f9880
    int getDriverNum() const;                      // 0x1401f9830
    wstring getDriverInfo(int id) const;           // 0x1401f96d0
    void setDriver(int id);                        // 0x1401fb7f0
    AudioStats getPerformanceStats() const;        // 0x1401f98f0: not ported (zeros)

    fmod::FMOD_STUDIO_SYSTEM* system = nullptr;    // 0x0
    fmod::FMOD_SYSTEM* lowLevelSystem = nullptr;   // 0x8
    float masterVolume = 0.0f;                     // 0x10
    float targetVolume = 1.0f;                     // 0x14
    std::map<wstring, GUID> registeredGuids;       // 0x18
    std::list<BankEntry> loadedBanks;              // 0x28
    std::list<AudioEvent*> registeredEvents;       // 0x38
    float startUpTime = 0.0f;                      // 0x48
    float timeFromStart = 0.0f;                    // 0x4c
    std::map<wstring, std::vector<AudioEvent*>> freeEvents; // 0x50
    std::list<AudioEvent> cachedEvents;            // 0x60
    float reverbValue = 0.0f;                      // 0x70
    bool playing = true;                           // 0x74

    const fmod::Api& api;
    std::filesystem::path root;

private:
    std::string resolve(const wstring& relative) const;
};

class AudioEvent {
public:
    // AudioEvent::AudioEvent(engine, path, reverbResponse) (0x1401f7630).
    AudioEvent(AudioEngine* engine, const wstring& path, EventReverbResponse reverbResponse = EventReverbResponse::Off);
    // AudioEvent::AudioEvent(AudioEvent&&) (0x1401f7580).
    AudioEvent(AudioEvent&& other) noexcept;
    AudioEvent(const AudioEvent&) = delete;
    AudioEvent& operator=(const AudioEvent&) = delete;
    ~AudioEvent(); // 0x1401f7b30

    bool isPaused() const;                         // 0x1401fa120
    bool isPlaying() const;                        // 0x1401fa170
    bool isWithinRange() const;                    // 0x1401fa1c0
    void resume(bool play);                        // 0x1401fb320
    void set3DAttributes(const core::mat44f& m, const core::vec3f& velocity); // 0x1401fb370
    void set3DAttributes();                        // 0x1401fb520: the listener's
    void setBasePitch(float pitch);                // 0x1401fb610
    void setBaseVolume(float volume);              // 0x1401fb6d0
    void setParameter(const char* name, float value); // 0x1401fbc40
    void start();                                  // 0x1401fbf40
    void stop();                                   // 0x1401fc040

    AudioEngine* engine = nullptr;                 // 0x0
    fmod::FMOD_STUDIO_EVENTDESCRIPTION* description = nullptr; // 0x8
    fmod::FMOD_STUDIO_EVENTINSTANCE* instance = nullptr;       // 0x10
    float baseVolume = 1.0f;                       // 0x18
    float basePitch = 1.0f;                        // 0x1c
    wstring path;                                  // 0x20
    EventReverbResponse reverbResponse = EventReverbResponse::Off; // 0x40
};

// acs.pdb AudioReverbProperties (0x30), FMOD_REVERB_PROPERTIES' order.
struct AudioReverbProperties {
    float decayTime, earlyDelay, lateDelay, hfReference, hfDecayRatio, diffusion, density, lowShelfFrequency,
        lowShelfGain, highCut, earlyLateMix, wetLevel;
};

// acs.pdb AudioReverbPreset: Off … UnderWater (0 … 23).
enum class AudioReverbPreset : int {
    Off, Generic, Paddedcell, Room, Bathroom, LivingRoom, StoneRoom, Auditorium, ConcertHall, Cave, Arena, Hangar,
    CarpettedHallway, Hallway, StoneCorridor, Alley, Forest, City, Mountains, Quarry, Plain, ParkingLot, SewerPipe,
    UnderWater,
};

class AudioReverb {
public:
    explicit AudioReverb(AudioEngine* engine);     // 0x1401f7860
    AudioReverb(AudioReverb&& other) noexcept;     // 0x1401f7840
    AudioReverb(const AudioReverb&) = delete;
    AudioReverb& operator=(const AudioReverb&) = delete;
    ~AudioReverb();                                // 0x1401f7c60

    static AudioReverbPreset getPresetFromName(const wstring& name); // 0x1401f9a40
    void enable(bool on);                          // 0x1401f9030
    float hearValue() const;                       // 0x1401f9dd0
    void set3DAttributes(const core::vec3f& position, float minDistance, float maxDistance); // 0x1401fb5a0
    void setPreset(AudioReverbPreset preset);      // 0x1401fbd10
    void setProperties(const AudioReverbProperties& p); // 0x1401fbd70

    AudioEngine* engine = nullptr;                 // 0x0
    fmod::FMOD_REVERB3D* reverb = nullptr;         // 0x8
    float wetLevel = 0.0f;                         // 0x10
};

class AudioOccluder {
public:
    AudioOccluder(AudioEngine* engine, int maxPolygons, int maxVertices); // 0x1401f77e0
    AudioOccluder(AudioOccluder&& other) noexcept; // 0x1401f77b0
    AudioOccluder(const AudioOccluder&) = delete;
    AudioOccluder& operator=(const AudioOccluder&) = delete;
    ~AudioOccluder();                              // 0x1401f7c20

    void addTriangle(const core::vec3f& a, const core::vec3f& b, const core::vec3f& c); // 0x1401f8890
    void enable(bool on);                          // 0x1401f8ff0
    void setDoubleSided(bool v);                   // 0x1401fb7e0
    void setVolumeOcclusion(float v);              // 0x1401fbeb0
    void updatePolygonAttributes();                // 0x1401fc260

    AudioEngine* engine = nullptr;                 // 0x0
    fmod::FMOD_GEOMETRY* geometry = nullptr;       // 0x8
    float volumeOcclusion = 0.0f;                  // 0x10
    float reverbOcclusion = 0.0f;                  // 0x14
    bool doubleSided = true;                       // 0x18
};

// AudioBankRef (0x28): a bank held for the object's life.
class AudioBankRef {
public:
    AudioBankRef(AudioEngine* engine, const wstring& path); // 0x1400627c0: addBankRef(path)
    ~AudioBankRef();                               // 0x140065390: removeBankRef(path)
    AudioBankRef(const AudioBankRef&) = delete;
    AudioBankRef& operator=(const AudioBankRef&) = delete;

    AudioEngine* engine = nullptr;                 // 0x0
    wstring path;                                  // 0x8
};

// The reverb presets' FMOD properties (acs.exe .rdata 0x1404e81c0, 24 × 0x30).
extern const fmod::FMOD_REVERB_PROPERTIES presetProperties[24];

} // namespace oac::audio
