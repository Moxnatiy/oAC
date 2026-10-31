#pragma once

// RaceControlSessionInfo (acs.pdb, 0x2b8 bytes): the SESSION INFORMATION
// panel of the race control screen — the title bar and six rows (the
// current session, track grip, time of day, air and wind, asphalt, the
// next session). docs/functions/acs.md, "The race control screen".

#include "race_control_state.h"
#include "ui/gui.h"

namespace oac::app {

class RaceControlSessionInfo : public ui::Control {
public:
    // RaceControlSessionInfo::RaceControlSessionInfo (0x1400b3660).
    RaceControlSessionInfo(ui::GUI* gui, ui::TextureStore& textures, const RaceControlState* state);
    // render (0x1400b3f80).
    void render(float dt, ui::DrawList& out) override;

    // The rows' texts, as render builds them (public for the tests).
    std::string currentSessionText() const;
    std::string nextSessionText() const;

    ui::Font titleFont{ui::FontType::Monospaced, 14.0f, true, true}; // 0x180: Font(eFontMonospaced, 14 (0x41600000), italic, bold)
    ui::Font dataFont{ui::FontType::Proportional, 14.0f, false, true}; // 0x190: Font(eFontProportional, 14, bold)
    ui::Texture txRemainingTime;      // 0x1a0 content/gui/raceControl/remaining.png
    ui::Texture txTrackConditions;    // 0x1c8 …/conditions.png
    ui::Texture txTimeOfTheDay;       // 0x1f0 …/time_of_day.png
    ui::Texture txAirTemperature;     // 0x218 …/air_temp.png
    ui::Texture txAsphaltTemperature; // 0x240 …/asphalt_temp.png
    ui::Texture txNextSession;        // 0x268 …/next_session.png
    ui::Texture txWindIndicator;      // 0x290 content/gui/wind_indicator.png

private:
    const RaceControlState* state_; // 0x178 sim
};

} // namespace oac::app
