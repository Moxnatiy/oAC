#include "audio/fmod_api.h"

#include <cstddef>
#include <type_traits>

#if defined(_WIN32)
#include <windows.h>
#else
#include <dlfcn.h>
#endif

namespace oac::audio::fmod {

namespace {

// The library, or null with the loader's reason appended to `why`.
void* openLibrary(const std::string& directory, const char* name, std::string& why) {
    const std::string path = directory.empty() ? name : directory + "/" + name;
#if defined(_WIN32)
    void* lib = reinterpret_cast<void*>(LoadLibraryA(path.c_str()));
    if (lib == nullptr) why += "; " + path + ": error " + std::to_string(GetLastError());
#else
    void* lib = dlopen(path.c_str(), RTLD_NOW | RTLD_GLOBAL);
    if (lib == nullptr) {
        const char* e = dlerror();
        why += "; " + std::string(e != nullptr ? e : path.c_str());
    }
#endif
    return lib;
}

void* symbol(void* lib, const char* name) {
    if (lib == nullptr) return nullptr;
#if defined(_WIN32)
    return reinterpret_cast<void*>(GetProcAddress(static_cast<HMODULE>(lib), name));
#else
    return dlsym(lib, name);
#endif
}

#if defined(_WIN32)
constexpr const char* kLowLevel = "fmod64.dll";
constexpr const char* kStudio = "fmodstudio64.dll";
#elif defined(__APPLE__)
constexpr const char* kLowLevel = "libfmod.dylib";
constexpr const char* kStudio = "libfmodstudio.dylib";
#else
constexpr const char* kLowLevel = "libfmod.so";
constexpr const char* kStudio = "libfmodstudio.so";
#endif

#if defined(_WIN32)
constexpr const char* kModuleSuffix = ".dll";
#elif defined(__APPLE__)
constexpr const char* kModuleSuffix = ".dylib";
#else
constexpr const char* kModuleSuffix = ".so";
#endif

// ---- FMOD 2.x ------------------------------------------------------------
// The 2.x C API as FMOD Engine 2.03's documentation declares it
// (fmod.com/docs/2.03/api: studio-api-system, studio-api-eventdescription,
// studio-api-eventinstance, core-api-system; read 2026-12-05). Only the
// calls whose signature or structure differs from 1.08 are adapted here.

// FMOD_STUDIO_ADVANCEDSETTINGS (2.03): 1.08's five fields, then
// streamingscheduledelay and encryptionkey.
struct StudioAdvancedSettings2 {
    int cbsize;
    unsigned int commandqueuesize;
    unsigned int handleinitialsize;
    int studioupdateperiod;
    int idlesampledatapoolsize;
    unsigned int streamingscheduledelay;
    const char* encryptionkey;
};
static_assert(sizeof(StudioAdvancedSettings2) == 0x20);

// FMOD_ADVANCEDSETTINGS (2.03): maxPCMCodecs, the HRTF angles and
// frequency, the stack sizes and commandQueueSize are gone; maxOpusCodecs,
// maxConvolutionThreads and maxSpatialObjects are new. FMOD checks cbSize
// against its own size, so this layout is 2.03's (another 2.x minor may
// refuse it with an error the engine logs and goes on past).
struct AdvancedSettings2 {
    int cbSize;
    int maxMPEGCodecs;
    int maxADPCMCodecs;
    int maxXMACodecs;
    int maxVorbisCodecs;
    int maxAT9Codecs;
    int maxFADPCMCodecs;
    int maxOpusCodecs;
    int ASIONumChannels;
    char** ASIOChannelList;
    int* ASIOSpeakerList;
    float vol0virtualvol;
    unsigned int defaultDecodeBufferSize;
    unsigned short profilePort;
    unsigned int geometryMaxFadeTime;
    float distanceFilterCenterFreq;
    int reverb3Dinstance;
    int DSPBufferPoolSize;
    int resamplerMethod;
    unsigned int randomSeed;
    int maxConvolutionThreads;
    int maxSpatialObjects;
};
static_assert(offsetof(AdvancedSettings2, ASIOChannelList) == 0x28);
static_assert(offsetof(AdvancedSettings2, vol0virtualvol) == 0x38);
static_assert(sizeof(AdvancedSettings2) == 0x68);

// The 2.x functions the adapters call.
struct V2 {
    FMOD_RESULT (*Studio_System_Create)(FMOD_STUDIO_SYSTEM**, unsigned int) = nullptr;
    FMOD_RESULT (*Studio_System_SetAdvancedSettings)(FMOD_STUDIO_SYSTEM*, StudioAdvancedSettings2*) = nullptr;
    FMOD_RESULT (*Studio_System_GetListenerAttributes)(FMOD_STUDIO_SYSTEM*, int, FMOD_3D_ATTRIBUTES*,
                                                       FMOD_VECTOR*) = nullptr;
    FMOD_RESULT (*Studio_System_SetListenerAttributes)(FMOD_STUDIO_SYSTEM*, int, const FMOD_3D_ATTRIBUTES*,
                                                       const FMOD_VECTOR*) = nullptr;
    FMOD_RESULT (*Studio_EventDescription_GetMinMaxDistance)(FMOD_STUDIO_EVENTDESCRIPTION*, float*, float*) = nullptr;
    FMOD_RESULT (*Studio_EventInstance_SetParameterByName)(FMOD_STUDIO_EVENTINSTANCE*, const char*, float,
                                                           FMOD_BOOL) = nullptr;
    FMOD_RESULT (*System_SetAdvancedSettings)(FMOD_SYSTEM*, AdvancedSettings2*) = nullptr;
    FMOD_RESULT (*System_GetVersion)(FMOD_SYSTEM*, unsigned int*, unsigned int*) = nullptr;
};
V2 v2;

// Studio::System::create: 2.x answers a header version other than its own
// with an error, and the 1.08 value acs.exe passes (0x10812) is never its
// own. FMOD_VERSION is 0x0002bbcc (2.bb.cc, each pair two decimal digits
// written in hex): every 2.00.00–2.09.99 is tried until one is accepted.
FMOD_RESULT studioSystemCreate2(FMOD_STUDIO_SYSTEM** system, unsigned int /*acs.exe's 0x10812*/) {
    FMOD_RESULT last = -1;
    for (unsigned int major = 0; major <= 9; ++major)
        for (unsigned int minor = 0; minor <= 99; ++minor) {
            const unsigned int version = 0x00020000u | (major << 8) | ((minor / 10) << 4) | (minor % 10);
            *system = nullptr;
            last = v2.Studio_System_Create(system, version);
            if (last == FMOD_OK && *system != nullptr) return last;
        }
    return last;
}

FMOD_RESULT studioSetAdvancedSettings2(FMOD_STUDIO_SYSTEM* system, FMOD_STUDIO_ADVANCEDSETTINGS* s) {
    StudioAdvancedSettings2 t{};
    t.cbsize = sizeof(t);
    t.commandqueuesize = s->commandQueueSize;
    t.handleinitialsize = s->handleInitialSize;
    t.studioupdateperiod = s->studioUpdatePeriod;
    t.idlesampledatapoolsize = s->idleSampleDataPoolSize;
    return v2.Studio_System_SetAdvancedSettings(system, &t);
}

FMOD_RESULT systemSetAdvancedSettings2(FMOD_SYSTEM* system, FMOD_ADVANCEDSETTINGS* s) {
    // The fields both versions have, by name; the 1.08-only ones (maxPCMCodecs,
    // the HRTF settings, the stack sizes, commandQueueSize) have no 2.x
    // counterpart and are dropped — acs.exe leaves them all 0 (FMOD's default).
    AdvancedSettings2 t{};
    t.cbSize = sizeof(t);
    t.maxMPEGCodecs = s->maxMPEGCodecs;
    t.maxADPCMCodecs = s->maxADPCMCodecs;
    t.maxXMACodecs = s->maxXMACodecs;
    t.maxVorbisCodecs = s->maxVorbisCodecs;
    t.maxAT9Codecs = s->maxAT9Codecs;
    t.maxFADPCMCodecs = s->maxFADPCMCodecs;
    t.ASIONumChannels = s->ASIONumChannels;
    t.ASIOChannelList = s->ASIOChannelList;
    t.ASIOSpeakerList = s->ASIOSpeakerList;
    t.vol0virtualvol = s->vol0virtualvol;
    t.defaultDecodeBufferSize = s->defaultDecodeBufferSize;
    t.profilePort = s->profilePort;
    t.geometryMaxFadeTime = s->geometryMaxFadeTime;
    t.distanceFilterCenterFreq = s->distanceFilterCenterFreq;
    t.reverb3Dinstance = s->reverb3Dinstance;
    t.DSPBufferPoolSize = s->DSPBufferPoolSize;
    t.resamplerMethod = s->resamplerMethod;
    t.randomSeed = s->randomSeed;
    return v2.System_SetAdvancedSettings(system, &t);
}

// The listener: 2.x adds an attenuation position (null: the listener's own).
FMOD_RESULT getListenerAttributes2(FMOD_STUDIO_SYSTEM* system, int listener, FMOD_3D_ATTRIBUTES* a) {
    return v2.Studio_System_GetListenerAttributes(system, listener, a, nullptr);
}
FMOD_RESULT setListenerAttributes2(FMOD_STUDIO_SYSTEM* system, int listener, const FMOD_3D_ATTRIBUTES* a) {
    return v2.Studio_System_SetListenerAttributes(system, listener, a, nullptr);
}

// EventDescription::getMaximumDistance became getMinMaxDistance.
FMOD_RESULT getMaximumDistance2(FMOD_STUDIO_EVENTDESCRIPTION* description, float* distance) {
    float minimum = 0.0f;
    return v2.Studio_EventDescription_GetMinMaxDistance(description, &minimum, distance);
}

// EventInstance::setParameterValue became setParameterByName, with
// ignoreseekspeed (false: the parameter's seek speed applies, as in 1.08,
// which had no seek speed to ignore).
FMOD_RESULT setParameterValue2(FMOD_STUDIO_EVENTINSTANCE* instance, const char* name, float value) {
    return v2.Studio_EventInstance_SetParameterByName(instance, name, value, 0);
}

// System::getVersion gained the build number.
FMOD_RESULT getVersion2(FMOD_SYSTEM* system, unsigned int* version) {
    unsigned int build = 0;
    return v2.System_GetVersion(system, version, &build);
}

Api load(const std::string& directory) {
    Api a;
    std::string why;
    void* low = openLibrary(directory, kLowLevel, why);
    void* studio = openLibrary(directory, kStudio, why);
    if (low == nullptr || studio == nullptr) {
        a.error = std::string("FMOD libraries not loaded (") + kLowLevel + ", " + kStudio +
                  (directory.empty() ? std::string(")") : " in " + directory + ")") + why;
        return a;
    }
    std::string missing;
    auto bind = [&](void* lib, auto& fn, const char* name) {
        fn = reinterpret_cast<std::remove_reference_t<decltype(fn)>>(symbol(lib, name));
        if (fn == nullptr) missing += std::string(missing.empty() ? "" : ", ") + name;
    };
    // 2.x renamed getLowLevelSystem to getCoreSystem: its presence is the line.
    a.major = symbol(studio, "FMOD_Studio_System_GetCoreSystem") != nullptr ? 2 : 1;
    if (a.major == 2) {
        bind(studio, v2.Studio_System_Create, "FMOD_Studio_System_Create");
        bind(studio, a.Studio_System_GetLowLevelSystem, "FMOD_Studio_System_GetCoreSystem");
        bind(studio, v2.Studio_System_SetAdvancedSettings, "FMOD_Studio_System_SetAdvancedSettings");
        bind(studio, v2.Studio_System_GetListenerAttributes, "FMOD_Studio_System_GetListenerAttributes");
        bind(studio, v2.Studio_System_SetListenerAttributes, "FMOD_Studio_System_SetListenerAttributes");
        bind(studio, v2.Studio_EventDescription_GetMinMaxDistance, "FMOD_Studio_EventDescription_GetMinMaxDistance");
        bind(studio, v2.Studio_EventInstance_SetParameterByName, "FMOD_Studio_EventInstance_SetParameterByName");
        bind(low, v2.System_SetAdvancedSettings, "FMOD_System_SetAdvancedSettings");
        bind(low, v2.System_GetVersion, "FMOD_System_GetVersion");
        a.Studio_System_Create = studioSystemCreate2;
        a.Studio_System_SetAdvancedSettings = studioSetAdvancedSettings2;
        a.Studio_System_GetListenerAttributes = getListenerAttributes2;
        a.Studio_System_SetListenerAttributes = setListenerAttributes2;
        a.Studio_EventDescription_GetMaximumDistance = getMaximumDistance2;
        a.Studio_EventInstance_SetParameterValue = setParameterValue2;
        a.System_SetAdvancedSettings = systemSetAdvancedSettings2;
        a.System_GetVersion = getVersion2;
    } else {
        bind(studio, a.Studio_System_Create, "FMOD_Studio_System_Create");
        bind(studio, a.Studio_System_GetLowLevelSystem, "FMOD_Studio_System_GetLowLevelSystem");
        bind(studio, a.Studio_System_SetAdvancedSettings, "FMOD_Studio_System_SetAdvancedSettings");
        bind(studio, a.Studio_System_GetListenerAttributes, "FMOD_Studio_System_GetListenerAttributes");
        bind(studio, a.Studio_System_SetListenerAttributes, "FMOD_Studio_System_SetListenerAttributes");
        bind(studio, a.Studio_EventDescription_GetMaximumDistance, "FMOD_Studio_EventDescription_GetMaximumDistance");
        bind(studio, a.Studio_EventInstance_SetParameterValue, "FMOD_Studio_EventInstance_SetParameterValue");
        bind(low, a.System_SetAdvancedSettings, "FMOD_System_SetAdvancedSettings");
        bind(low, a.System_GetVersion, "FMOD_System_GetVersion");
    }
    bind(studio, a.Studio_System_Initialize, "FMOD_Studio_System_Initialize");
    bind(studio, a.Studio_System_RegisterPlugin, "FMOD_Studio_System_RegisterPlugin");
    bind(studio, a.Studio_System_Release, "FMOD_Studio_System_Release");
    bind(studio, a.Studio_System_Update, "FMOD_Studio_System_Update");
    bind(studio, a.Studio_System_FlushCommands, "FMOD_Studio_System_FlushCommands");
    bind(studio, a.Studio_System_LoadBankFile, "FMOD_Studio_System_LoadBankFile");
    bind(studio, a.Studio_System_GetEventByID, "FMOD_Studio_System_GetEventByID");
    bind(studio, a.Studio_Bank_Unload, "FMOD_Studio_Bank_Unload");
    bind(studio, a.Studio_EventDescription_LoadSampleData, "FMOD_Studio_EventDescription_LoadSampleData");
    bind(studio, a.Studio_EventDescription_UnloadSampleData, "FMOD_Studio_EventDescription_UnloadSampleData");
    bind(studio, a.Studio_EventDescription_CreateInstance, "FMOD_Studio_EventDescription_CreateInstance");
    bind(studio, a.Studio_EventInstance_Start, "FMOD_Studio_EventInstance_Start");
    bind(studio, a.Studio_EventInstance_Stop, "FMOD_Studio_EventInstance_Stop");
    bind(studio, a.Studio_EventInstance_Release, "FMOD_Studio_EventInstance_Release");
    bind(studio, a.Studio_EventInstance_SetVolume, "FMOD_Studio_EventInstance_SetVolume");
    bind(studio, a.Studio_EventInstance_SetPitch, "FMOD_Studio_EventInstance_SetPitch");
    bind(studio, a.Studio_EventInstance_Set3DAttributes, "FMOD_Studio_EventInstance_Set3DAttributes");
    bind(studio, a.Studio_EventInstance_Get3DAttributes, "FMOD_Studio_EventInstance_Get3DAttributes");
    bind(studio, a.Studio_EventInstance_GetPaused, "FMOD_Studio_EventInstance_GetPaused");
    bind(studio, a.Studio_EventInstance_SetPaused, "FMOD_Studio_EventInstance_SetPaused");
    bind(studio, a.Studio_EventInstance_GetPlaybackState, "FMOD_Studio_EventInstance_GetPlaybackState");
    bind(studio, a.Studio_EventInstance_SetTimelinePosition, "FMOD_Studio_EventInstance_SetTimelinePosition");
    bind(studio, a.Studio_EventInstance_GetChannelGroup, "FMOD_Studio_EventInstance_GetChannelGroup");
    bind(low, a.System_GetNumDrivers, "FMOD_System_GetNumDrivers");
    bind(low, a.System_GetDriverInfo, "FMOD_System_GetDriverInfo");
    bind(low, a.System_SetDriver, "FMOD_System_SetDriver");
    bind(low, a.System_GetDriver, "FMOD_System_GetDriver");
    bind(low, a.System_SetSoftwareFormat, "FMOD_System_SetSoftwareFormat");
    bind(low, a.System_GetSoftwareFormat, "FMOD_System_GetSoftwareFormat");
    bind(low, a.System_SetSoftwareChannels, "FMOD_System_SetSoftwareChannels");
    bind(low, a.System_SetGeometrySettings, "FMOD_System_SetGeometrySettings");
    bind(low, a.System_SetCallback, "FMOD_System_SetCallback");
    bind(low, a.System_GetDSPBufferSize, "FMOD_System_GetDSPBufferSize");
    bind(low, a.System_GetMasterChannelGroup, "FMOD_System_GetMasterChannelGroup");
    bind(low, a.System_Set3DSettings, "FMOD_System_Set3DSettings");
    bind(low, a.System_Get3DSettings, "FMOD_System_Get3DSettings");
    bind(low, a.System_GetGeometryOcclusion, "FMOD_System_GetGeometryOcclusion");
    bind(low, a.System_GetOutput, "FMOD_System_GetOutput");
    bind(low, a.System_CreateGeometry, "FMOD_System_CreateGeometry");
    bind(low, a.System_CreateReverb3D, "FMOD_System_CreateReverb3D");
    bind(low, a.ChannelGroup_SetVolume, "FMOD_ChannelGroup_SetVolume");
    bind(low, a.ChannelGroup_SetReverbProperties, "FMOD_ChannelGroup_SetReverbProperties");
    bind(low, a.Geometry_Release, "FMOD_Geometry_Release");
    bind(low, a.Geometry_AddPolygon, "FMOD_Geometry_AddPolygon");
    bind(low, a.Geometry_SetActive, "FMOD_Geometry_SetActive");
    bind(low, a.Geometry_GetNumPolygons, "FMOD_Geometry_GetNumPolygons");
    bind(low, a.Geometry_SetPolygonAttributes, "FMOD_Geometry_SetPolygonAttributes");
    bind(low, a.Reverb3D_Release, "FMOD_Reverb3D_Release");
    bind(low, a.Reverb3D_SetProperties, "FMOD_Reverb3D_SetProperties");
    bind(low, a.Reverb3D_Set3DAttributes, "FMOD_Reverb3D_Set3DAttributes");
    bind(low, a.Reverb3D_Get3DAttributes, "FMOD_Reverb3D_Get3DAttributes");
    bind(low, a.Reverb3D_SetActive, "FMOD_Reverb3D_SetActive");
    if (!missing.empty()) {
        Api none; // all or nothing
        none.error = "FMOD libraries lack: " + missing;
        return none;
    }
    a.loaded = true;
    a.directory = directory;
    return a;
}

} // namespace

const Api& api(const std::string& directory) {
    static const Api a = load(directory);
    return a;
}

const FMOD_DSP_DESCRIPTION* exampleDspDescription(const char* module, std::string& why) {
    using GetDescription = FMOD_DSP_DESCRIPTION* (*)();
    void* lib = openLibrary(api().directory, (std::string(module) + kModuleSuffix).c_str(), why);
    auto get = reinterpret_cast<GetDescription>(symbol(lib, "FMODGetDSPDescription"));
    if (lib != nullptr && get == nullptr) why += std::string("; ") + module + " has no FMODGetDSPDescription";
    return get != nullptr ? get() : nullptr;
}

} // namespace oac::audio::fmod
