// CarAudioFMOD (src/app/car_audio_fmod) without FMOD's libraries: audio.ini's
// mix volumes and skid parameters, SmoothValue, the drivable camera's
// internal-sound camera rules, the ctor's optional events from a synthetic GUID
// table, engine.ini's turbo sum, sounds.ini's engine position, and the gear
// trigger through CarAvatar::updateEventTriggers. Synthetic files only.

#include "car_audio_fmod.h"
#include "check.h"

#include "audio/audio_engine.h"

#include <cmath>
#include <filesystem>
#include <fstream>
#include <limits>

using namespace oac;
namespace fs = std::filesystem;

int main() {
    // MixVolumes: no file → the defaults, transmission −1 (the −1 → engine
    // rule runs only with the file).
    {
        const app::MixVolumes m(nullptr);
        CHECK(m.windVolume == 1.0f && m.engineVolume == 1.0f && m.transmissionVolume == -1.0f);
        CHECK(m.tyresMult == 1.5f && m.engineMult == 1.5f);
    }
    {
        const auto ini = ks::INIReader::fromText(
            std::string_view("[LEVELS]\nWIND=2\nTYRES=-1\nSURFACES=0.5\nDIRT_BOTTOM=0.25\nENGINE=0.75\nOPPONENTS=0.1\n"));
        const app::MixVolumes m(&ini);
        CHECK(m.windVolume == 1.0f && m.tyresVolume == 0.0f && m.surfacesVolume == 0.5f && m.dirtVolume == 0.25f);
        CHECK(m.engineVolume == 0.75f && m.opponentsVolume == 0.1f);
        CHECK(m.transmissionVolume == 0.75f); // no TRANSMISSION key: −1 → ENGINE
    }
    {
        const auto ini = ks::INIReader::fromText(std::string_view("[LEVELS]\nENGINE=0.5\nTRANSMISSION=0.25\n"));
        CHECK(app::MixVolumes(&ini).transmissionVolume == 0.75f); // · 3
        const auto low = ks::INIReader::fromText(std::string_view("[LEVELS]\nTRANSMISSION=-5\n"));
        CHECK(app::MixVolumes(&low).transmissionVolume == 0.0f); // clamped to −1 → ENGINE (missing: 0)
    }
    // SkidParams: [SKIDS] ENTRY_POINT · 0.5 · 0.01.
    {
        CHECK(app::SkidParams(nullptr).entryPoint == 0.5f);
        const auto ini = ks::INIReader::fromText(std::string_view("[SKIDS]\nENTRY_POINT=80\n"));
        CHECK(app::SkidParams(&ini).entryPoint == (80.0f * 0.5f) * 0.00999999978f);
    }
    // SmoothValue.
    {
        app::SmoothValue s{10.0f, 0.0f};
        s.update(1.0f, 0.01f);
        CHECK(s.value == ((1.0f - 0.0f) * 10.0f) * 0.01f + 0.0f);
        s.update(std::numeric_limits<float>::quiet_NaN(), 0.01f);
        CHECK(!std::isnan(s.value));
        s.update(2.0f, 1.0f); // alpha · dt ≥ 1 → the target
        CHECK(s.value == 2.0f);
        app::SmoothValue z{0.0f, 5.0f};
        z.update(3.0f, 0.01f);
        CHECK(z.value == 3.0f);
    }

    const fs::path dir = fs::temp_directory_path() / "oac_test_car_audio_fmod";
    fs::remove_all(dir);
    fs::create_directories(dir / "system" / "cfg");
    fs::create_directories(dir / "content" / "sfx");
    {
        std::ofstream(dir / "system" / "cfg" / "audio_engine.ini") << "[SETTINGS]\nMAX_CHANNELS=256\n";
        std::ofstream g(dir / "content" / "sfx" / "GUIDs.txt");
        g << "{00000001-0000-0000-0000-000000000000} event:/cars/mycar/horn\n";
        g << "{00000002-0000-0000-0000-000000000000} event:/cars/mycar/backfire_ext\n";
        g << "{00000003-0000-0000-0000-000000000000} event:/cars/mycar/turbo\n";
        g << "{00000004-0000-0000-0000-000000000000} event:/collisions/track/hit\n";
    }
    audio::AudioEngine engine(dir, dir / "docs", (dir / "no_fmod").string());
    engine.parseGUIDs(u"content/sfx/GUIDs.txt");

    app::CarAvatar avatar;
    app::CameraMode mode = app::CameraMode::Cockpit;
    app::CarAudioHost host;
    host.focusedCarIndex = [] { return 0; };
    host.cameraMode = &mode;
    host.openCarIni = [](const std::string& name) -> std::optional<ks::INIReader> {
        if (name == "engine.ini")
            return ks::INIReader::fromText(std::string_view("[TURBO_0]\nMAX_BOOST=0.5\n[TURBO_1]\nMAX_BOOST=0.25\n[TURBO_3]\nMAX_BOOST=9\n"));
        if (name == "sounds.ini") return ks::INIReader::fromText(std::string_view("[ENGINE]\nPOSITION=Rear\n"));
        return std::nullopt;
    };
    app::CarAudioFMOD audio(&avatar, nullptr, &engine, u"mycar", nullptr, host);
    CHECK(audio.hornEvent != nullptr);
    CHECK(audio.backfireExtEvent == nullptr && audio.backfireIntEvent == nullptr); // only one of the pair
    CHECK(audio.hitEvents[app::CarAudioFMOD::TRACK] != nullptr && audio.hitEvents[app::CarAudioFMOD::CAR] == nullptr);
    CHECK(audio.maxTurboBoost == 0.75f && audio.turboEvent != nullptr); // TURBO_2 missing: the sum stops
    CHECK(audio.enginePosition == app::CarAudioFMOD::REAR);
    CHECK(audio.wheelEvents.size() == 4 && audio.skidExtEvents.size() == 4 && audio.skidIntEvents.size() == 4);
    CHECK(audio.skidExtEvents[3].reverbResponse == audio::EventReverbResponse::On);
    CHECK(audio.engineExtEvent.reverbResponse == audio::EventReverbResponse::On);
    CHECK(audio.limiterDecay == 0.0f && audio.gas.alpha == 0.0f && audio.bodyworkVolume.alpha == 3.20000005f);
    CHECK(audio.skidVolumes[2].alpha == audio.skidParams.smoothAlhpa);
    CHECK(audio.shouldUseInternalSounds() && !audio.isExternalCamera());
    mode = app::CameraMode::Free;
    CHECK(!audio.shouldUseInternalSounds() && audio.isExternalCamera());

    // The gear trigger: 2 → 3 (up), 3 → 1 (neutral: no call, lastGear 1).
    avatar.evOnGearChanged.push_back([&](const app::OnValueChanged& v) { audio.onGearChangedEvent(v); });
    avatar.physicsState.gear = 3;
    avatar.updateEventTriggers();
    CHECK(audio.lastGear == 3 && avatar.evOnGearChangedOld == 3);
    avatar.physicsState.gear = 1;
    avatar.updateEventTriggers();
    CHECK(audio.lastGear == 1);
    avatar.updateEventTriggers(); // unchanged: no handler call
    CHECK(audio.lastGear == 1);

    // A frame without FMOD runs through every event's (silent) call.
    audio.renderAudio(0.016f);
    CHECK(audio.tractionControlDecay == 0.016f);

    fs::remove_all(dir);
    return CHECK_RESULT();
}
