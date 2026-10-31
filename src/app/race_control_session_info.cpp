#include "race_control_session_info.h"

#include "race_control_colors.h"
#include "ui/translate.h"

#include <cmath>
#include <cstdio>

namespace oac::app {

RaceControlSessionInfo::RaceControlSessionInfo(ui::GUI* gui, ui::TextureStore& textures, const RaceControlState* state)
    : ui::Control("RACE_CONTROL_SESSION_INFO", gui), state_(state) {
    // RaceControlSessionInfo::RaceControlSessionInfo (0x1400b3660): the two
    // fonts, the seven textures, then the word at +0x110 cleared (no
    // border, no background; 0x1400b3d58).
    txRemainingTime = textures.get("content/gui/raceControl/remaining.png");
    txTrackConditions = textures.get("content/gui/raceControl/conditions.png");
    txTimeOfTheDay = textures.get("content/gui/raceControl/time_of_day.png");
    txAirTemperature = textures.get("content/gui/raceControl/air_temp.png");
    txAsphaltTemperature = textures.get("content/gui/raceControl/asphalt_temp.png");
    txNextSession = textures.get("content/gui/raceControl/next_session.png");
    txWindIndicator = textures.get("content/gui/wind_indicator.png");
    drawBorder = false;
    drawBackground = false;
}

std::string RaceControlSessionInfo::currentSessionText() const {
    // render's first row (0x1400b40a0 on): the current session's name in
    // capitals; before the start "<NAME> not started", after it
    // "remaining: <NAME> - " and the laps left (a lap race) or the time left.
    const Session current = state_->currentSessionIndex >= 0 &&
                                    state_->currentSessionIndex < static_cast<int>(state_->sessions.size())
                                ? state_->sessions[static_cast<std::size_t>(state_->currentSessionIndex)]
                                : Session{};
    const std::string name = toUpperC(current.name);
    if (state_->timeToSessionStart > 0.0) return name + " " + ui::acTranslate("not started");
    std::string s = ui::acTranslate("remaining") + ": " + name + " - ";
    if (current.sessionType == SessionType::Race && !current.isTimedRace) {
        // laps − the leader's lap count, at most 9999, at least 0.
        const int left = current.laps - static_cast<int>(state_->leaderLapCount);
        s += std::to_string(left < 10000 ? (left < 0 ? 0 : left) : 9999) + " L";
    } else if (state_->sessionTimeLeft > 0.0) {
        s += timeToWString(static_cast<int>(state_->sessionTimeLeft), false, false);
    }
    return s;
}

std::string RaceControlSessionInfo::nextSessionText() const {
    // The last row: "single session" / "last session" when the current one
    // is the last, else "next session: <NAME> - " and its laps or duration.
    const int count = static_cast<int>(state_->sessions.size());
    if (static_cast<unsigned>(count) <= static_cast<unsigned>(state_->currentSessionIndex + 1)) {
        return ui::acTranslate(count == 1 ? "single session" : "last session");
    }
    const Session& next = state_->sessions[static_cast<std::size_t>(state_->currentSessionIndex + 1)];
    std::string s = ui::acTranslate("next session") + ": " + toUpperC(next.name) + " - ";
    if (next.sessionType == SessionType::Race && !next.isTimedRace) return s + std::to_string(next.laps) + " L";
    // durationMinutes · 60000 (0x476a6000) as a float, truncated.
    return s + timeToWString(static_cast<int>(next.durationMinutes * 60000.0f), true, false);
}

void RaceControlSessionInfo::render(float dt, ui::DrawList& out) {
    // render (0x1400b3f80).
    ui::Control::render(dt, out);
    ui::Rect r{0.0f, 1.0f, 0.0f, 1.0f};
    getWorldRect(r);
    const float x = r.left + rect_.left;
    float y = r.top + rect_.top;
    const float width = rect_.right - rect_.left;
    const ui::Color white{1.0f, 1.0f, 1.0f, 1.0f};

    // The title bar, 20 high (0x41a00000), its text at (10, 1).
    out.push_back(ui::quadCmd(x, y, width, 20.0f, colTitleBar));
    out.push_back(ui::blitString(titleFont, x + 10.0f, y + 1.0f, ui::acTranslate("SESSION INFORMATION"), 1.0f, ui::Align::Left, white));
    y += 20.0f;

    // A row: the bar, 30.5 high (0x41f40000); the icon at (5, 8) at its own
    // size (0x40a00000, 0x41000000); the text at (30, 6.1) (0x41f00000,
    // 0x40c33333).
    auto row = [&](const ui::Color& bar, const ui::Texture& icon, const std::string& text) {
        out.push_back(ui::quadCmd(x, y, width, 30.5f, bar));
        out.push_back(ui::quadCmd(x + 5.0f, y + 8.0f, static_cast<float>(icon.width), static_cast<float>(icon.height), white, icon.id));
        out.push_back(ui::blitString(dataFont, x + 30.0f, y + 6.0999999f, text, 1.0f, ui::Align::Left, white));
    };

    row(colDarkBar, txRemainingTime, currentSessionText());
    y += 30.5f;

    // Track grip: dynamicGripLevel · 100 (0x42c80000) truncated, " %".
    row(colDarkTransp, txTrackConditions,
        ui::acTranslate("track grip") + ": " + std::to_string(static_cast<int>(state_->dynamicGripLevel * 100.0f)) + " %");
    y += 30.5f;

    // The time of day from the sun's angle: (angle + 80) · 0.0625 + 8
    // (0x42a00000, 0x3d800000, 0x41000000) hours; floor, then the fraction
    // · 60 (0x42700000) minutes, two digits with '0' fill.
    const float hours = (state_->sunAngle + 80.0f) * 0.0625f + 8.0f;
    const float whole = std::floor(hours);
    char minutes[16];
    std::snprintf(minutes, sizeof minutes, "%02d", static_cast<int>((hours - whole) * 60.0f));
    row(colDarkBar, txTimeOfTheDay, ui::acTranslate("time") + ": " + std::to_string(static_cast<int>(whole)) + ":" + minutes);
    y += 30.5f;

    // Air ("°C " with the space) and, on the same row, the wind: speed ·
    // 3.6 (0x40666666) km/h at x 170 (0x432a0000), the indicator centred at
    // (155, 15) (0x431b0000, 0x41700000), turned by the direction ·
    // 0.0174529999 (0x3c8ef998, Kunos's degrees to radians).
    row(colDarkTransp, txAirTemperature, ui::acTranslate("air") + ": " + std::to_string(static_cast<int>(state_->ambientTemperature)) + "\xc2\xb0" "C ");
    out.push_back(ui::blitString(dataFont, x + 170.0f, y + 6.0999999f,
                                 ui::acTranslate("wind") + ": " + std::to_string(static_cast<int>(state_->windSpeed * 3.5999999f)) + " km/h",
                                 1.0f, ui::Align::Left, white));
    {
        const float w = static_cast<float>(txWindIndicator.width), h = static_cast<float>(txWindIndicator.height);
        ui::DrawCmd q = ui::quadCmd(x + 155.0f - w * 0.5f, y + 15.0f - h * 0.5f, w, h, white, txWindIndicator.id);
        q.angle = state_->windDirectionDEG * 0.0174529999f;
        out.push_back(q);
    }
    y += 30.5f;

    row(colDarkBar, txAsphaltTemperature, ui::acTranslate("asphalt") + ": " + std::to_string(static_cast<int>(state_->roadTemperature)) + "\xc2\xb0" "C");
    y += 30.5f;

    row(colDarkTransp, txNextSession, nextSessionText());
}

} // namespace oac::app
