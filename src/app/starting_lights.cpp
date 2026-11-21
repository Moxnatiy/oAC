#include "starting_lights.h"

#include <cmath>
#include <cstdio>

namespace oac::app {

StartingLights::StartingLights(ui::TextureStore& textures, core::CrtRandom& rng) {
    texOFF = textures.get("content/texture/off.png");
    lights.assign(6, StartLightColour::Off); // six push_backs of 0 (0x1401a1b9a..0x1401a1ec9)
    // Off (0.5, 0.5, 0.5) (0x1414196ec); red (3, 0, 0) (0x1414196f8); green
    // (0, 1, 0) (0x1414196f0).
    colours[0][0] = colours[0][1] = colours[0][2] = 0.5f;
    colours[1][0] = 3.0f;
    colours[2][1] = 1.0f;
    randomTimeOffsetStart = static_cast<float>(rng.rand()) * 3.0518509e-5f * 1000.0f - 500.0f;
    randomTimeOffsetRedWait = static_cast<float>(rng.rand()) * 3.0518509e-5f * 1000.0f - 500.0f;
    // The track lights from data/startinglights.ini and the
    // KS_START_LIGHT_ materials, and the replay / pause handlers: not ported.
}

void StartingLights::renderHUD(const Session& s, float screenWidth, bool pauseMenuVisible, ui::DrawList& out) {
    if (pauseMenuVisible) return;
    // Offline: shown while a race has not started; tts = (float) the time
    // to the start.
    const bool show = !s.hasStarted && s.type == SessionType::Race;
    const float tts = static_cast<float>(s.timeToSessionStart);
    if (!show) {
        // The track lights switched off once (not ported).
        lightsON = false;
        return;
    }
    if (debugCounter_ < 11) {
        ++debugCounter_;
    } else {
        debugCounter_ = 0;
        // Before the drive the start is DBL_MAX away: tts is +inf, which
        // MSVCR120's printf writes as 1.#INF00 (the original's log.txt,
        // captures/menu_orig).
        if (std::isinf(tts)) std::printf("Starting light should show. TTS: %s\n", tts > 0.0f ? "1.#INF00" : "-1.#INF00");
        else std::printf("Starting light should show. TTS: %f\n", static_cast<double>(tts));
    }
    const float start = randomTimeOffsetStart;
    const float span = start + 4000.0f;                            // 0x1404d9d8c
    const float redAt = start + 3000.0f + randomTimeOffsetRedWait; // 0x1404d9d88
    if (!(tts < start + 15000.0f)) return;                         // 0x1404d9d90
    // Light k of n lit when tts − redAt ≤ (span / n) · (n − k): the first
    // (leftmost) first.
    float remaining = static_cast<float>(lights.size());
    const float step = span / remaining;
    for (StartLightColour& l : lights) {
        if (tts - redAt <= step * remaining) {
            lightsON = true;
            l = StartLightColour::Red;
        } else {
            l = StartLightColour::Off;
        }
        remaining += -1.0f; // 0x1404abb9c
    }
    // The row centred: x = width · 0.5 − texture width · n · 0.5
    // (0x3f000000), y 225 (0x43610000); each light renderLight (0x1401a3420):
    // the off texture at its own size in the light's colour — drawn twice:
    // begin(eQuads), then quad (which draws its six vertices), then end,
    // which draws the same six again (useTexture still set by quad).
    const float w = static_cast<float>(texOFF.width);
    float x = screenWidth * 0.5f - w * static_cast<float>(lights.size()) * 0.5f;
    for (StartLightColour l : lights) {
        const float* c = colours[static_cast<int>(l)];
        const ui::DrawCmd q = ui::quadCmd(x, 225.0f, w, static_cast<float>(texOFF.height), ui::Color{c[0], c[1], c[2], 1.0f}, texOFF.id);
        out.push_back(q);
        out.push_back(q);
        x = w + x;
    }
}

} // namespace oac::app
