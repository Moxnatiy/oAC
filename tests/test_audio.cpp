// ksAudioFMOD (src/audio) without FMOD's libraries: the GUID table read as
// parseGUIDs reads it, lookupGUID / hasEvent's lowering, the bank
// reference counts, the start-up volume ramp and the reverb presets'
// names. Synthetic files in a temporary folder; nothing from the install.

#include "check.h"

#include "audio/audio_engine.h"

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>

using namespace oac;
namespace fs = std::filesystem;

int main() {
    const fs::path dir = fs::temp_directory_path() / "oac_test_audio";
    fs::remove_all(dir);
    fs::create_directories(dir / "system" / "cfg");
    fs::create_directories(dir / "content" / "sfx");
    fs::create_directories(dir / "docs" / "cfg");
    {
        std::ofstream(dir / "system" / "cfg" / "audio_engine.ini") << "[SETTINGS]\nMAX_CHANNELS=256\nLIVE_UPDATE=0\n";
        std::ofstream g(dir / "content" / "sfx" / "GUIDs.txt");
        g << "{0a1b2c3d-4e5f-6071-8293-a4b5c6d7e8f9} bank:/common\n";
        g << "\n";
        g << "  {00000001-0002-0003-0405-060708090a0b} event:/Cars/Engine_Ext  \n";
        g << "{ffffffff-0000-0000-0000-000000000000} bank:/mycar\n";
    }

    // No FMOD in a folder that does not exist: the engine is silent.
    audio::AudioEngine engine(dir, dir / "docs", (dir / "no_fmod").string());
    CHECK(!engine.available());
    CHECK(engine.startUpTime == 0.899999976f);
    CHECK(engine.masterVolume == 0.0f && engine.targetVolume == 1.0f);

    engine.parseGUIDs(u"content/sfx/GUIDs.txt");
    CHECK(engine.registeredGuids.size() == 3);
    // Data1, Data2, Data3 as numbers; Data4 the text's byte order.
    const audio::AudioEngine::GUID c = engine.lookupGUID(u"bank:/common");
    CHECK(c.Data1 == 0x0a1b2c3du && c.Data2 == 0x4e5f && c.Data3 == 0x6071);
    const std::uint8_t d4[8] = {0x82, 0x93, 0xa4, 0xb5, 0xc6, 0xd7, 0xe8, 0xf9};
    CHECK(std::memcmp(c.Data4, d4, 8) == 0);
    // The name is lowered when read and when looked up; the line trimmed.
    CHECK(engine.hasEvent(u"event:/cars/engine_ext"));
    CHECK(engine.hasEvent(u"EVENT:/Cars/ENGINE_EXT"));
    CHECK(!engine.hasEvent(u"event:/cars/engine_int"));
    CHECK(engine.lookupGUID(u"Event:/Cars/Engine_Ext").Data4[7] == 0x0b);
    // lookupGUID inserts an unknown name (operator[]) with a zero GUID.
    CHECK(engine.lookupGUID(u"event:/missing").Data1 == 0);
    CHECK(engine.registeredGuids.size() == 4);

    // A bank's references: the same GUID counts up; the entry goes at zero.
    engine.addBankRef(u"content/cars/mycar/sfx/mycar.bank");
    engine.addBankRef(u"content/cars/mycar/sfx/mycar.bank");
    CHECK(engine.loadedBanks.size() == 1 && engine.loadedBanks.front().refCount == 2);
    engine.removeBankRef(u"content/cars/mycar/sfx/mycar.bank");
    CHECK(engine.loadedBanks.size() == 1 && engine.loadedBanks.front().refCount == 1);
    engine.removeBankRef(u"content/cars/mycar/sfx/mycar.bank");
    CHECK(engine.loadedBanks.empty());

    // setVolume with a start-up time: the target set, the master at 0; the
    // ramp brings it up over 0.9 s, clamped at the target.
    engine.setVolume(0.5f);
    CHECK(engine.targetVolume == 0.5f && engine.masterVolume == 0.0f && engine.timeFromStart == 0.0f);
    engine.update(0.3f); // ramp: (0 · 0.5) / 0.9 = 0, then t = 0.3
    CHECK(engine.masterVolume == 0.0f && engine.timeFromStart == 0.3f);
    engine.update(0.3f); // (0.3 · 0.5) / 0.9
    CHECK(engine.masterVolume == (0.3f * 0.5f) / 0.899999976f);
    for (int i = 0; i < 4; ++i) engine.update(0.3f);
    CHECK(engine.masterVolume == 0.5f);
    // Not playing: no ramp.
    engine.stop();
    engine.setVolume(1.0f);
    engine.update(1.0f);
    CHECK(engine.masterVolume == 0.0f);
    engine.start();
    CHECK(engine.playing);

    // The presets by name; WetLevel of preset 0 (Off) is −80.
    CHECK(audio::AudioReverb::getPresetFromName(u"HANGAR") == audio::AudioReverbPreset::Hangar);
    CHECK(audio::AudioReverb::getPresetFromName(u"UNDERWATER") == audio::AudioReverbPreset::UnderWater);
    CHECK(audio::presetProperties[0].WetLevel == -80.0f);
    CHECK(audio::presetProperties[23].WetLevel == 7.0f);

    fs::remove_all(dir);
    return CHECK_RESULT();
}
