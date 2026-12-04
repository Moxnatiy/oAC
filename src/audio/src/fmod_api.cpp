#include "audio/fmod_api.h"

#include <type_traits>

#if defined(_WIN32)
#include <windows.h>
#else
#include <dlfcn.h>
#endif

namespace oac::audio::fmod {

namespace {

void* openLibrary(const std::string& directory, const char* name) {
    const std::string path = directory.empty() ? name : directory + "/" + name;
#if defined(_WIN32)
    return reinterpret_cast<void*>(LoadLibraryA(path.c_str()));
#else
    return dlopen(path.c_str(), RTLD_NOW | RTLD_GLOBAL);
#endif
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

Api load(const std::string& directory) {
    Api a;
    void* low = openLibrary(directory, kLowLevel);
    void* studio = openLibrary(directory, kStudio);
    if (low == nullptr || studio == nullptr) {
        a.error = std::string("FMOD libraries not found (") + kLowLevel + ", " + kStudio +
                  (directory.empty() ? std::string(")") : " in " + directory + ")");
        return a;
    }
    std::string missing;
    auto bind = [&](void* lib, auto& fn, const char* name) {
        fn = reinterpret_cast<std::remove_reference_t<decltype(fn)>>(symbol(lib, name));
        if (fn == nullptr) missing += std::string(missing.empty() ? "" : ", ") + name;
    };
    bind(studio, a.Studio_System_Create, "FMOD_Studio_System_Create");
    bind(studio, a.Studio_System_GetLowLevelSystem, "FMOD_Studio_System_GetLowLevelSystem");
    bind(studio, a.Studio_System_SetAdvancedSettings, "FMOD_Studio_System_SetAdvancedSettings");
    bind(studio, a.Studio_System_Initialize, "FMOD_Studio_System_Initialize");
    bind(studio, a.Studio_System_RegisterPlugin, "FMOD_Studio_System_RegisterPlugin");
    bind(studio, a.Studio_System_Release, "FMOD_Studio_System_Release");
    bind(studio, a.Studio_System_Update, "FMOD_Studio_System_Update");
    bind(studio, a.Studio_System_FlushCommands, "FMOD_Studio_System_FlushCommands");
    bind(studio, a.Studio_System_GetListenerAttributes, "FMOD_Studio_System_GetListenerAttributes");
    bind(studio, a.Studio_System_SetListenerAttributes, "FMOD_Studio_System_SetListenerAttributes");
    bind(studio, a.Studio_System_LoadBankFile, "FMOD_Studio_System_LoadBankFile");
    bind(studio, a.Studio_System_GetEventByID, "FMOD_Studio_System_GetEventByID");
    bind(studio, a.Studio_Bank_Unload, "FMOD_Studio_Bank_Unload");
    bind(studio, a.Studio_EventDescription_LoadSampleData, "FMOD_Studio_EventDescription_LoadSampleData");
    bind(studio, a.Studio_EventDescription_UnloadSampleData, "FMOD_Studio_EventDescription_UnloadSampleData");
    bind(studio, a.Studio_EventDescription_CreateInstance, "FMOD_Studio_EventDescription_CreateInstance");
    bind(studio, a.Studio_EventDescription_GetMaximumDistance, "FMOD_Studio_EventDescription_GetMaximumDistance");
    bind(studio, a.Studio_EventInstance_Start, "FMOD_Studio_EventInstance_Start");
    bind(studio, a.Studio_EventInstance_Stop, "FMOD_Studio_EventInstance_Stop");
    bind(studio, a.Studio_EventInstance_Release, "FMOD_Studio_EventInstance_Release");
    bind(studio, a.Studio_EventInstance_SetVolume, "FMOD_Studio_EventInstance_SetVolume");
    bind(studio, a.Studio_EventInstance_SetPitch, "FMOD_Studio_EventInstance_SetPitch");
    bind(studio, a.Studio_EventInstance_SetParameterValue, "FMOD_Studio_EventInstance_SetParameterValue");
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
    bind(low, a.System_SetAdvancedSettings, "FMOD_System_SetAdvancedSettings");
    bind(low, a.System_SetSoftwareChannels, "FMOD_System_SetSoftwareChannels");
    bind(low, a.System_SetGeometrySettings, "FMOD_System_SetGeometrySettings");
    bind(low, a.System_SetCallback, "FMOD_System_SetCallback");
    bind(low, a.System_GetDSPBufferSize, "FMOD_System_GetDSPBufferSize");
    bind(low, a.System_GetVersion, "FMOD_System_GetVersion");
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
    return a;
}

} // namespace

const Api& api(const std::string& directory) {
    static const Api a = load(directory);
    return a;
}

} // namespace oac::audio::fmod
