// RaceControlScreen (0x1400b2370, render 0x1400b29c0), RaceControlSessionInfo
// (render 0x1400b3f80), RaceControlSPSession (0x1400b7e90), race.ini's
// sessions (RaceManager::initOffline 0x14013a6c0) and timeToWString
// (0x1400b34c0) on synthetic input.

#include "check.h"
#include "race_control_screen.h"

#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;
using namespace oac;

namespace {

struct FakeTextures : ui::TextureStore {
    int next = 0;
    bool exists(const std::string&) override { return true; }
    ui::Texture get(const std::string& path) override { return {next++, 18, 16, path}; }
};

} // namespace

int main() {
    // timeToWString's branches.
    CHECK(app::timeToWString(0, true, false) == "0'00\"");
    CHECK(app::timeToWString(0, false, false) == "0:00");
    CHECK(app::timeToWString(65000, true, false) == "1'05\"");
    CHECK(app::timeToWString(65000, false, false) == "1:05");
    CHECK(app::timeToWString(3725000, true, true) == "1'02'05");
    CHECK(app::timeToWString(3725000, false, false) == "1h02m");

    // The sessions: a lap race, a timed race, a practice; missing TYPE = 0.
    const auto ini = ks::INIReader::fromText("[RACE]\nCARS=5\n"
                                        "[SESSION_0]\nNAME=Practice\nTYPE=1\nDURATION_MINUTES=10\n"
                                        "[SESSION_1]\nNAME=Race\nTYPE=3\nLAPS=5\n"
                                        "[SESSION_2]\nNAME=Race\nTYPE=3\nLAPS=0\nDURATION_MINUTES=20\nADDITITIONAL_LAP=1\n"
                                        "[SESSION_4]\nNAME=skipped\n");
    const auto sessions = app::readSessions(ini);
    CHECK(sessions.size() == 3);
    CHECK(sessions[0].sessionType == app::SessionType::Pratice && sessions[0].durationMinutes == 10.0f);
    CHECK(sessions[1].laps == 5 && !sessions[1].isTimedRace && sessions[1].durationMinutes == 0.0f && sessions[1].forcedPosition == 5);
    CHECK(sessions[2].isTimedRace && sessions[2].hasAdditionalLap && sessions[2].durationMinutes == 20.0f);

    const fs::path root = fs::temp_directory_path() / "oac_test_race_control";
    fs::create_directories(root / "content/gui");
    std::ofstream(root / "content/gui/skin.ini") << "[CONTROL]\nBACK=0,0,0,0\n";
    FakeTextures tex;
    ui::GUI gui(root, tex);

    app::RaceControlState st;
    st.sessions = sessions;
    st.currentSessionIndex = 1;
    st.timeToSessionStart = 1.0;
    st.sunAngle = -48.0f;
    auto* screen = new app::RaceControlScreen(&gui, tex, &st);
    gui.addControl(screen);
    screen->setPosition(100.0f, 0.0f);

    // The tabs' texts.
    CHECK(screen->tabText(0) == "PRACTICE 10'00\"");
    CHECK(screen->tabText(1) == "RACE 5L");
    CHECK(screen->tabText(2) == "RACE 20'00\"");

    // The layout: SESSION INFORMATION at (20, 55) 290 × 203, SESSION CONTROL
    // 15 below it, 290 × 100, its buttons at 45, 130, 215.
    const ui::Rect& info = screen->sessionInfo->rect();
    CHECK(info.left == 20.0f && info.top == 55.0f && info.right == 310.0f && info.bottom == 258.0f);
    const ui::Rect& sp = screen->spSession->rect();
    CHECK(sp.top == 273.0f && sp.bottom == 373.0f && sp.right == 310.0f);
    CHECK(screen->spSession->butRestart->rect().left == 45.0f && screen->spSession->butExit->rect().left == 215.0f);
    CHECK(screen->spSession->butSkip->textCoordY == 40.0f && screen->spSession->butSkip->activeButtonText == "Skip Session");

    // The rows' texts.
    CHECK(screen->sessionInfo->currentSessionText() == "RACE not started");
    CHECK(screen->sessionInfo->nextSessionText() == "next session: RACE - 20'00\"");
    st.timeToSessionStart = -1.0;
    st.leaderLapCount = 2;
    CHECK(screen->sessionInfo->currentSessionText() == "remaining: RACE - 3 L");
    st.currentSessionIndex = 2;
    CHECK(screen->sessionInfo->nextSessionText() == "last session");
    st.sessions.resize(1);
    st.currentSessionIndex = 0;
    st.sessionTimeLeft = 65000.0;
    CHECK(screen->sessionInfo->currentSessionText() == "remaining: PRACTICE - 1:05");
    CHECK(screen->sessionInfo->nextSessionText() == "single session");

    // The draw list: the tab at (100 + 20, 8), 290 × 32, current = title bar.
    st.sessions = sessions;
    st.currentSessionIndex = 1;
    st.timeToSessionStart = 1.0;
    // Control::render draws the children first: the tabs are the last six.
    ui::DrawList all;
    screen->render(0.0f, all);
    CHECK(all.size() >= 6);
    const ui::DrawList out(all.end() - 6, all.end());
    CHECK(out[0].x0 == 120.0f && out[0].y0 == 8.0f && out[0].x1 == 410.0f && out[0].y1 == 40.0f);
    CHECK(out[0].color.r == 0.209999993f && out[2].color.r == 0.74000001f);
    CHECK(out[3].kind == ui::DrawCmd::Kind::Text && out[3].text == "RACE 5L" && out[3].x0 == 428.0f + 145.0f);
    CHECK(out[3].font == ui::FontType::Monospaced && out[3].italic && out[3].bold && out[3].size == 25.0f);

    // SESSION INFORMATION's own commands: the title bar at the panel's
    // world position, then "time: 10:00" from SUN_ANGLE −48.
    ui::DrawList info2;
    screen->sessionInfo->render(0.0f, info2);
    CHECK(info2[0].x0 == 120.0f && info2[0].y0 == 55.0f && info2[0].y1 == 75.0f);
    bool time = false, air = false;
    for (const auto& d : info2) {
        if (d.text == "time: 10:00") time = d.x0 == 150.0f;
        if (d.text == "air: 26\xc2\xb0" "C ") air = true;
    }
    CHECK(time && air);
    // The wind indicator turned by direction · 0.0174529999 (0x3c8ef998),
    // centred at (155, 15) of its row.
    st.windDirectionDEG = 90.0f;
    ui::DrawList info3;
    screen->sessionInfo->render(0.0f, info3);
    bool wind = false;
    for (const auto& d : info3) {
        if (d.kind == ui::DrawCmd::Kind::Quad && d.angle != 0.0f) {
            wind = d.angle == 90.0f * 0.0174529999f && (d.x0 + d.x1) * 0.5f == 120.0f + 155.0f;
        }
    }
    CHECK(wind);
    fs::remove_all(root);
    return CHECK_RESULT();
}
