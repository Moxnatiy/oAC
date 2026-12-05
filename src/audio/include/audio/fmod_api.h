#pragma once

// The FMOD runtime as acs.exe uses it (ksAudioFMOD; docs/functions/ksAudioFMOD.md).
// acs.exe links FMOD Studio 1.08.12 (fmodstudio64.dll / fmod64.dll, FileVersion
// "1.8.12 (build 80229)"; AudioEngine::AudioEngine passes header version
// 0x10812 to Studio::System::create, 0x1401f6bf0). FMOD is not ours to ship
// (its licence): the program loads the user's own FMOD Studio API libraries
// at run time (dlopen) and calls FMOD's C API — the same functions the C++
// API acs.exe calls wraps. Without them every handle stays null and the
// engine is silent.
//
// The structures are acs.pdb's (the FMOD 1.08 headers' layouts, as the game
// was built with them), each offset asserted. Only what acs.exe touches is
// declared.
//
// FMOD 1.08 has no arm64 macOS build; there the nearest available runtime
// is FMOD Engine 2.x (rule 15a, docs/research/00-prior-art.md), whose
// Studio API reads 1.08's banks. When the user's libraries are 2.x (they
// export FMOD_Studio_System_GetCoreSystem), `load` binds the 2.x functions
// behind the same 1.08-shaped table below: eight calls changed name,
// arguments or structure (fmod_api.cpp, docs/functions/ksAudioFMOD.md
// "FMOD 2.x"); the rest have the same C signatures in both.

#include <cstddef>
#include <cstdint>
#include <string>

namespace oac::audio::fmod {

using FMOD_RESULT = int;
constexpr FMOD_RESULT FMOD_OK = 0;
using FMOD_BOOL = int;

// Opaque handles.
struct FMOD_SYSTEM;
struct FMOD_CHANNELGROUP;
struct FMOD_GEOMETRY;
struct FMOD_REVERB3D;
struct FMOD_DSP_DESCRIPTION;
struct FMOD_STUDIO_SYSTEM;
struct FMOD_STUDIO_BANK;
struct FMOD_STUDIO_EVENTDESCRIPTION;
struct FMOD_STUDIO_EVENTINSTANCE;

// acs.pdb FMOD_VECTOR (0xc), FMOD_3D_ATTRIBUTES (0x30).
struct FMOD_VECTOR {
    float x, y, z;
};
struct FMOD_3D_ATTRIBUTES {
    FMOD_VECTOR position; // 0x0
    FMOD_VECTOR velocity; // 0xc
    FMOD_VECTOR forward;  // 0x18
    FMOD_VECTOR up;       // 0x24
};
static_assert(sizeof(FMOD_3D_ATTRIBUTES) == 0x30);

// acs.pdb FMOD_GUID (0x10).
struct FMOD_GUID {
    std::uint32_t Data1;    // 0x0
    std::uint16_t Data2;    // 0x4
    std::uint16_t Data3;    // 0x6
    std::uint8_t Data4[8];  // 0x8
};
static_assert(sizeof(FMOD_GUID) == 0x10);

// acs.pdb FMOD_REVERB_PROPERTIES (0x30).
struct FMOD_REVERB_PROPERTIES {
    float DecayTime, EarlyDelay, LateDelay, HFReference, HFDecayRatio, Diffusion, Density, LowShelfFrequency,
        LowShelfGain, HighCut, EarlyLateMix, WetLevel;
};
static_assert(sizeof(FMOD_REVERB_PROPERTIES) == 0x30);

// acs.pdb FMOD_ADVANCEDSETTINGS (0x78).
struct FMOD_ADVANCEDSETTINGS {
    int cbSize;                           // 0x0
    int maxMPEGCodecs;                    // 0x4
    int maxADPCMCodecs;                   // 0x8
    int maxXMACodecs;                     // 0xc
    int maxVorbisCodecs;                  // 0x10
    int maxAT9Codecs;                     // 0x14
    int maxFADPCMCodecs;                  // 0x18
    int maxPCMCodecs;                     // 0x1c
    int ASIONumChannels;                  // 0x20
    char** ASIOChannelList;               // 0x28
    int* ASIOSpeakerList;                 // 0x30 (FMOD_SPEAKER*)
    float HRTFMinAngle;                   // 0x38
    float HRTFMaxAngle;                   // 0x3c
    float HRTFFreq;                       // 0x40
    float vol0virtualvol;                 // 0x44
    unsigned int defaultDecodeBufferSize; // 0x48
    unsigned short profilePort;           // 0x4c
    unsigned int geometryMaxFadeTime;     // 0x50
    float distanceFilterCenterFreq;       // 0x54
    int reverb3Dinstance;                 // 0x58
    int DSPBufferPoolSize;                // 0x5c
    unsigned int stackSizeStream;         // 0x60
    unsigned int stackSizeNonBlocking;    // 0x64
    unsigned int stackSizeMixer;          // 0x68
    int resamplerMethod;                  // 0x6c (FMOD_DSP_RESAMPLER)
    unsigned int commandQueueSize;        // 0x70
    unsigned int randomSeed;              // 0x74
};
static_assert(sizeof(FMOD_ADVANCEDSETTINGS) == 0x78);
static_assert(offsetof(FMOD_ADVANCEDSETTINGS, ASIOChannelList) == 0x28);
static_assert(offsetof(FMOD_ADVANCEDSETTINGS, vol0virtualvol) == 0x44);
static_assert(offsetof(FMOD_ADVANCEDSETTINGS, profilePort) == 0x4c);
static_assert(offsetof(FMOD_ADVANCEDSETTINGS, geometryMaxFadeTime) == 0x50);
static_assert(offsetof(FMOD_ADVANCEDSETTINGS, randomSeed) == 0x74);

// acs.pdb FMOD_STUDIO_ADVANCEDSETTINGS (0x14).
struct FMOD_STUDIO_ADVANCEDSETTINGS {
    int cbSize;                    // 0x0
    unsigned int commandQueueSize; // 0x4
    unsigned int handleInitialSize; // 0x8
    int studioUpdatePeriod;        // 0xc
    int idleSampleDataPoolSize;    // 0x10
};
static_assert(sizeof(FMOD_STUDIO_ADVANCEDSETTINGS) == 0x14);

// The enum values acs.exe passes (its immediates, docs/functions/ksAudioFMOD.md).
constexpr unsigned int FMOD_SYSTEM_CALLBACK_DEVICELOST = 2;     // setCallback's mask; fmodCallback's type test
constexpr unsigned int FMOD_INIT_3D_RIGHTHANDED = 4;           // Studio::System::initialize's flags
constexpr unsigned int FMOD_STUDIO_INIT_LIVEUPDATE = 1;        // its studioflags with LIVE_UPDATE
constexpr int FMOD_STUDIO_STOP_ALLOWFADEOUT = 0;
constexpr int FMOD_STUDIO_PLAYBACK_STOPPED = 2;               // isPlaying: (state − 2) & ~2
constexpr int FMOD_OUTPUTTYPE_NOSOUND = 2;                    // checkOutputSanity

using FMOD_SYSTEM_CALLBACK = FMOD_RESULT (*)(FMOD_SYSTEM*, unsigned int, void*, void*, void*);

// The C API's functions acs.exe's calls reach, as loaded from the user's
// libraries; every pointer null when they are not found.
struct Api {
    // Studio
    FMOD_RESULT (*Studio_System_Create)(FMOD_STUDIO_SYSTEM**, unsigned int) = nullptr;
    FMOD_RESULT (*Studio_System_GetLowLevelSystem)(FMOD_STUDIO_SYSTEM*, FMOD_SYSTEM**) = nullptr;
    FMOD_RESULT (*Studio_System_SetAdvancedSettings)(FMOD_STUDIO_SYSTEM*, FMOD_STUDIO_ADVANCEDSETTINGS*) = nullptr;
    FMOD_RESULT (*Studio_System_Initialize)(FMOD_STUDIO_SYSTEM*, int, unsigned int, unsigned int, void*) = nullptr;
    FMOD_RESULT (*Studio_System_RegisterPlugin)(FMOD_STUDIO_SYSTEM*, const FMOD_DSP_DESCRIPTION*) = nullptr;
    FMOD_RESULT (*Studio_System_Release)(FMOD_STUDIO_SYSTEM*) = nullptr;
    FMOD_RESULT (*Studio_System_Update)(FMOD_STUDIO_SYSTEM*) = nullptr;
    FMOD_RESULT (*Studio_System_FlushCommands)(FMOD_STUDIO_SYSTEM*) = nullptr;
    FMOD_RESULT (*Studio_System_GetListenerAttributes)(FMOD_STUDIO_SYSTEM*, int, FMOD_3D_ATTRIBUTES*) = nullptr;
    FMOD_RESULT (*Studio_System_SetListenerAttributes)(FMOD_STUDIO_SYSTEM*, int, const FMOD_3D_ATTRIBUTES*) = nullptr;
    FMOD_RESULT (*Studio_System_LoadBankFile)(FMOD_STUDIO_SYSTEM*, const char*, unsigned int, FMOD_STUDIO_BANK**) = nullptr;
    FMOD_RESULT (*Studio_System_GetEventByID)(FMOD_STUDIO_SYSTEM*, const FMOD_GUID*, FMOD_STUDIO_EVENTDESCRIPTION**) = nullptr;
    FMOD_RESULT (*Studio_Bank_Unload)(FMOD_STUDIO_BANK*) = nullptr;
    FMOD_RESULT (*Studio_EventDescription_LoadSampleData)(FMOD_STUDIO_EVENTDESCRIPTION*) = nullptr;
    FMOD_RESULT (*Studio_EventDescription_UnloadSampleData)(FMOD_STUDIO_EVENTDESCRIPTION*) = nullptr;
    FMOD_RESULT (*Studio_EventDescription_CreateInstance)(FMOD_STUDIO_EVENTDESCRIPTION*, FMOD_STUDIO_EVENTINSTANCE**) = nullptr;
    FMOD_RESULT (*Studio_EventDescription_GetMaximumDistance)(FMOD_STUDIO_EVENTDESCRIPTION*, float*) = nullptr;
    FMOD_RESULT (*Studio_EventInstance_Start)(FMOD_STUDIO_EVENTINSTANCE*) = nullptr;
    FMOD_RESULT (*Studio_EventInstance_Stop)(FMOD_STUDIO_EVENTINSTANCE*, int) = nullptr;
    FMOD_RESULT (*Studio_EventInstance_Release)(FMOD_STUDIO_EVENTINSTANCE*) = nullptr;
    FMOD_RESULT (*Studio_EventInstance_SetVolume)(FMOD_STUDIO_EVENTINSTANCE*, float) = nullptr;
    FMOD_RESULT (*Studio_EventInstance_SetPitch)(FMOD_STUDIO_EVENTINSTANCE*, float) = nullptr;
    FMOD_RESULT (*Studio_EventInstance_SetParameterValue)(FMOD_STUDIO_EVENTINSTANCE*, const char*, float) = nullptr;
    FMOD_RESULT (*Studio_EventInstance_Set3DAttributes)(FMOD_STUDIO_EVENTINSTANCE*, FMOD_3D_ATTRIBUTES*) = nullptr;
    FMOD_RESULT (*Studio_EventInstance_Get3DAttributes)(FMOD_STUDIO_EVENTINSTANCE*, FMOD_3D_ATTRIBUTES*) = nullptr;
    FMOD_RESULT (*Studio_EventInstance_GetPaused)(FMOD_STUDIO_EVENTINSTANCE*, FMOD_BOOL*) = nullptr;
    FMOD_RESULT (*Studio_EventInstance_SetPaused)(FMOD_STUDIO_EVENTINSTANCE*, FMOD_BOOL) = nullptr;
    FMOD_RESULT (*Studio_EventInstance_GetPlaybackState)(FMOD_STUDIO_EVENTINSTANCE*, int*) = nullptr;
    FMOD_RESULT (*Studio_EventInstance_SetTimelinePosition)(FMOD_STUDIO_EVENTINSTANCE*, int) = nullptr;
    FMOD_RESULT (*Studio_EventInstance_GetChannelGroup)(FMOD_STUDIO_EVENTINSTANCE*, FMOD_CHANNELGROUP**) = nullptr;
    // Low level
    FMOD_RESULT (*System_GetNumDrivers)(FMOD_SYSTEM*, int*) = nullptr;
    FMOD_RESULT (*System_GetDriverInfo)(FMOD_SYSTEM*, int, char*, int, FMOD_GUID*, int*, int*, int*) = nullptr;
    FMOD_RESULT (*System_SetDriver)(FMOD_SYSTEM*, int) = nullptr;
    FMOD_RESULT (*System_GetDriver)(FMOD_SYSTEM*, int*) = nullptr;
    FMOD_RESULT (*System_SetSoftwareFormat)(FMOD_SYSTEM*, int, int, int) = nullptr;
    FMOD_RESULT (*System_GetSoftwareFormat)(FMOD_SYSTEM*, int*, int*, int*) = nullptr;
    FMOD_RESULT (*System_SetAdvancedSettings)(FMOD_SYSTEM*, FMOD_ADVANCEDSETTINGS*) = nullptr;
    FMOD_RESULT (*System_SetSoftwareChannels)(FMOD_SYSTEM*, int) = nullptr;
    FMOD_RESULT (*System_SetGeometrySettings)(FMOD_SYSTEM*, float) = nullptr;
    FMOD_RESULT (*System_SetCallback)(FMOD_SYSTEM*, FMOD_SYSTEM_CALLBACK, unsigned int) = nullptr;
    FMOD_RESULT (*System_GetDSPBufferSize)(FMOD_SYSTEM*, unsigned int*, int*) = nullptr;
    FMOD_RESULT (*System_GetVersion)(FMOD_SYSTEM*, unsigned int*) = nullptr;
    FMOD_RESULT (*System_GetMasterChannelGroup)(FMOD_SYSTEM*, FMOD_CHANNELGROUP**) = nullptr;
    FMOD_RESULT (*System_Set3DSettings)(FMOD_SYSTEM*, float, float, float) = nullptr;
    FMOD_RESULT (*System_Get3DSettings)(FMOD_SYSTEM*, float*, float*, float*) = nullptr;
    FMOD_RESULT (*System_GetGeometryOcclusion)(FMOD_SYSTEM*, const FMOD_VECTOR*, const FMOD_VECTOR*, float*, float*) = nullptr;
    FMOD_RESULT (*System_GetOutput)(FMOD_SYSTEM*, int*) = nullptr;
    FMOD_RESULT (*System_CreateGeometry)(FMOD_SYSTEM*, int, int, FMOD_GEOMETRY**) = nullptr;
    FMOD_RESULT (*System_CreateReverb3D)(FMOD_SYSTEM*, FMOD_REVERB3D**) = nullptr;
    FMOD_RESULT (*ChannelGroup_SetVolume)(FMOD_CHANNELGROUP*, float) = nullptr;
    FMOD_RESULT (*ChannelGroup_SetReverbProperties)(FMOD_CHANNELGROUP*, int, float) = nullptr;
    FMOD_RESULT (*Geometry_Release)(FMOD_GEOMETRY*) = nullptr;
    FMOD_RESULT (*Geometry_AddPolygon)(FMOD_GEOMETRY*, float, float, FMOD_BOOL, int, const FMOD_VECTOR*, int*) = nullptr;
    FMOD_RESULT (*Geometry_SetActive)(FMOD_GEOMETRY*, FMOD_BOOL) = nullptr;
    FMOD_RESULT (*Geometry_GetNumPolygons)(FMOD_GEOMETRY*, int*) = nullptr;
    FMOD_RESULT (*Geometry_SetPolygonAttributes)(FMOD_GEOMETRY*, int, float, float, FMOD_BOOL) = nullptr;
    FMOD_RESULT (*Reverb3D_Release)(FMOD_REVERB3D*) = nullptr;
    FMOD_RESULT (*Reverb3D_SetProperties)(FMOD_REVERB3D*, const FMOD_REVERB_PROPERTIES*) = nullptr;
    FMOD_RESULT (*Reverb3D_Set3DAttributes)(FMOD_REVERB3D*, const FMOD_VECTOR*, float, float) = nullptr;
    FMOD_RESULT (*Reverb3D_Get3DAttributes)(FMOD_REVERB3D*, FMOD_VECTOR*, float*, float*) = nullptr;
    FMOD_RESULT (*Reverb3D_SetActive)(FMOD_REVERB3D*, FMOD_BOOL) = nullptr;

    bool loaded = false; // every function found
    std::string error;   // why not, when not
    // Ours: the runtime's major line — 1 (acs.exe's 1.08) or 2 (the 2.x
    // adapters, fmod_api.cpp). With 2, Studio_System_Create ignores the
    // header version it is given and passes the runtime's own (2.x checks
    // it against the library's FMOD_VERSION; ours is found by trying).
    int major = 0;
    std::string directory; // the folder the libraries were opened from
};

// The process's FMOD: loaded once from `directory` (libfmod.dylib and
// libfmodstudio.dylib, or the platform's names), the first call deciding;
// an empty directory: the loader's own search path.
const Api& api(const std::string& directory = {});

// FMOD's example DSP plugin `module` ("fmod_distance_filter", "fmod_gain"):
// acs.exe compiles both in and registers their FMODGetDSPDescription_*
// (AudioEngine::AudioEngine, 0x399 / 0x39a). They are FMOD's code, so ours
// are built from the user's SDK (CMake OAC_FMOD_SDK) as loadable modules
// and opened here from api's directory; the module's FMODGetDSPDescription,
// or null with the reason in `why`.
const FMOD_DSP_DESCRIPTION* exampleDspDescription(const char* module, std::string& why);

} // namespace oac::audio::fmod
