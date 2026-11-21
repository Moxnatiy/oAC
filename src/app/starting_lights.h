#pragma once

// StartingLights (acs.pdb, 0xf0 bytes): the row of start lights drawn over
// the screen while an offline race waits for its start, lit one by one.
// docs/functions/acs.md, "The race session". The track's own lights
// (KS_START_LIGHT_ materials, data/startinglights.ini) are not ported: the
// track is drawn by the debug view.

#include "core/random.h"
#include "race_session.h"
#include "ui/control.h"
#include "ui/gui.h"

#include <vector>

namespace oac::app {

// eStartLightColour: the index into `colours`.
enum class StartLightColour { Off = 0, Red = 1, Green = 2 };

class StartingLights {
public:
    // StartingLights::StartingLights (0x1401a1a20): content/texture/off.png;
    // six lights, off; the colours; the two random offsets (rand ·
    // 3.0518509e-5 · 1000 − 500 ms each, 0x1404a6860, 0x141419720,
    // 0x1404ada68), in that order.
    StartingLights(ui::TextureStore& textures, core::CrtRandom& rng);

    // What renderHUD reads from the race manager.
    struct Session {
        bool hasStarted = false;
        SessionType type = SessionType::Undefined;
        double timeToSessionStart = 0.0;
    };
    // renderHUD (0x1401a2e80). `pauseMenuVisible`: the pause menu's
    // visibility (not ported: false).
    void renderHUD(const Session& s, float screenWidth, bool pauseMenuVisible, ui::DrawList& out);

    ui::Texture texOFF;                    // 0x58
    std::vector<StartLightColour> lights;  // 0x88
    float colours[3][3] = {};              // 0xa0
    float randomTimeOffsetStart = 0.0f;    // 0xc4
    float randomTimeOffsetRedWait = 0.0f;  // 0xc8
    bool lightsON = false;                 // 0xe8
    // 0xd0 trackLights — not ported.

private:
    int debugCounter_ = 0; // the global debug_counter
};

} // namespace oac::app
