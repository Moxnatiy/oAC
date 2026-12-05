// src/audio's FMOD 2.x adapters (fmod_api.cpp) against a stand-in runtime
// (tests/fake_fmod2: ours, no FMOD code) that accepts only its own header
// version and records what it is passed: the line is detected, the header
// version found, the 1.08 structures handed over in their 2.03 layouts, the
// listener's attenuation position null, setParameterByName's
// ignoreseekspeed false; then AudioEngine's constructor runs through them.

#include "check.h"

#include "audio/audio_engine.h"
#include "audio/fmod_api.h"

#include <cstring>
#include <filesystem>
#include <fstream>

#include <dlfcn.h>

using namespace oac;
using namespace oac::audio::fmod;
namespace fs = std::filesystem;

namespace {
// tests/fake_fmod2/fake_fmod2.c's FakeState.
struct FakeState {
    unsigned int createCalls;
    unsigned int acceptedVersion;
    int studioSettingsSize;
    unsigned int commandQueueSize;
    int coreSettingsSize;
    float vol0virtualvol;
    const void* attenuationSeen;
    int listenerSetCalls;
    char parameterName[64];
    float parameterValue;
    int ignoreSeekSpeed;
};

FakeState* stateOf(const char* library) {
    void* lib = dlopen((std::string(OAC_FAKE_FMOD2_DIR) + "/" + library).c_str(), RTLD_NOW | RTLD_NOLOAD);
    return lib != nullptr ? static_cast<FakeState*>(dlsym(lib, "fake_state")) : nullptr;
}
} // namespace

int main() {
    const Api& a = api(OAC_FAKE_FMOD2_DIR);
    CHECK(a.loaded);
    CHECK(a.major == 2);
    if (!a.loaded) return 1;
#if defined(__APPLE__)
    FakeState* studio = stateOf("libfmodstudio.dylib");
    FakeState* core = stateOf("libfmod.dylib");
#else
    FakeState* studio = stateOf("libfmodstudio.so");
    FakeState* core = stateOf("libfmod.so");
#endif
    CHECK(studio != nullptr && core != nullptr);
    if (studio == nullptr || core == nullptr) return 1;

    // Studio::System::create with acs.exe's 0x10812: the runtime's own
    // version is found by trying.
    FMOD_STUDIO_SYSTEM* system = nullptr;
    CHECK(a.Studio_System_Create(&system, 0x10812) == FMOD_OK);
    CHECK(system != nullptr);
    CHECK(studio->acceptedVersion == 0x00020312u);
    CHECK(studio->createCalls > 1);

    FMOD_STUDIO_ADVANCEDSETTINGS ss{};
    ss.cbSize = 0x14;
    ss.commandQueueSize = 0x80000;
    CHECK(a.Studio_System_SetAdvancedSettings(system, &ss) == FMOD_OK);
    CHECK(studio->studioSettingsSize == 0x20);
    CHECK(studio->commandQueueSize == 0x80000);

    FMOD_SYSTEM* low = nullptr;
    CHECK(a.Studio_System_GetLowLevelSystem(system, &low) == FMOD_OK && low != nullptr);
    FMOD_ADVANCEDSETTINGS cs{};
    cs.cbSize = 0x78;
    cs.vol0virtualvol = 0.000500000024f;
    CHECK(a.System_SetAdvancedSettings(low, &cs) == FMOD_OK);
    CHECK(core->coreSettingsSize == 0x68);
    CHECK(core->vol0virtualvol == 0.000500000024f);

    studio->attenuationSeen = &cs; // anything non-null
    FMOD_3D_ATTRIBUTES l{};
    CHECK(a.Studio_System_GetListenerAttributes(system, 0, &l) == FMOD_OK);
    CHECK(l.position.x == 1.0f && studio->attenuationSeen == nullptr);
    studio->attenuationSeen = &cs;
    CHECK(a.Studio_System_SetListenerAttributes(system, 0, &l) == FMOD_OK);
    CHECK(studio->listenerSetCalls == 1 && studio->attenuationSeen == nullptr);

    float maxDistance = 0.0f;
    CHECK(a.Studio_EventDescription_GetMaximumDistance(nullptr, &maxDistance) == FMOD_OK);
    CHECK(maxDistance == 250.0f);

    studio->ignoreSeekSpeed = -1;
    CHECK(a.Studio_EventInstance_SetParameterValue(nullptr, "rpms", 4500.0f) == FMOD_OK);
    CHECK(std::strcmp(studio->parameterName, "rpms") == 0);
    CHECK(studio->parameterValue == 4500.0f && studio->ignoreSeekSpeed == 0);

    unsigned int version = 0;
    CHECK(a.System_GetVersion(low, &version) == FMOD_OK && version == 0x00020312u);

    // AudioEngine's constructor through the adapters: a system, the common
    // bank's reference.
    const fs::path dir = fs::temp_directory_path() / "oac_test_fmod2";
    fs::remove_all(dir);
    fs::create_directories(dir / "system" / "cfg");
    fs::create_directories(dir / "content" / "sfx");
    std::ofstream(dir / "system" / "cfg" / "audio_engine.ini") << "[SETTINGS]\nMAX_CHANNELS=256\nLIVE_UPDATE=0\n";
    std::ofstream(dir / "content" / "sfx" / "GUIDs.txt") << "{0a1b2c3d-4e5f-6071-8293-a4b5c6d7e8f9} bank:/common\n";
    {
        audio::AudioEngine engine(dir, dir / "docs", OAC_FAKE_FMOD2_DIR);
        CHECK(engine.available());
        CHECK(core->coreSettingsSize == 0x68);
    }
    fs::remove_all(dir);
    return CHECK_RESULT();
}
