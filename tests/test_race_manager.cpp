// RaceManager's sessions and clock (setCurrentSession 0x140140df0,
// restartCurrentSession 0x140140d00, skipCurrentSession 0x140141350,
// startRace 0x140141470, update 0x140141550, getTimeToSessionStart
// 0x14013a0a0, getSessionTimeLeft 0x140139e60), ACCameraManager's fade
// (lambda 9999b7b5, 0x140032770) and StartingLights::renderHUD
// (0x1401a2e80).

#include "check.h"
#include "race_manager.h"
#include "starting_lights.h"

#include <limits>

using namespace oac;

namespace {

struct FakeTextures : ui::TextureStore {
    bool exists(const std::string&) override { return true; }
    ui::Texture get(const std::string& path) override { return {7, 32, 32, path}; }
};

} // namespace

int main() {
    // The fade from the camera manager's ctor: 4 / 4 — black, clearing
    // over 4 s, nothing after 8.
    app::CameraFade fade;
    ui::DrawList out;
    fade.onPostGui(0.5f, 100.0f, 50.0f, out);
    CHECK(out.size() == 1 && out[0].color.a == 1.0f && out[0].x1 == 100.0f && out[0].y1 == 50.0f);
    CHECK(fade.fadeMode.fadeTime == 4.5f);
    out.clear();
    fade.onPostGui(0.5f, 100.0f, 50.0f, out);
    CHECK(out[0].color.a == 2.0f - 4.5f / 4.0f);
    fade.fadeMode.fadeTime = 8.0f;
    out.clear();
    fade.onPostGui(0.5f, 100.0f, 50.0f, out);
    CHECK(out.empty() && fade.fadeMode.fadeTime == 8.0f);

    double clock = 1000.0;
    core::CrtRandom rng;
    std::vector<app::Session> sessions(2);
    sessions[0].name = "Practice";
    sessions[0].durationMinutes = 10.0f;
    sessions[1].name = "Race";
    sessions[1].sessionType = app::SessionType::Race;
    sessions[1].laps = 5;
    app::RaceManager rm(sessions, [&] { return clock; }, [&] { return clock; }, &fade, &rng);
    rm.setCurrentSession(0);
    // A practice starts at ksGetTime; ten minutes left.
    clock = 1500.0;
    CHECK(rm.currentSession.startTime == 1000.0 && rm.getTimeToSessionStart() == -500.0);
    CHECK(rm.getSessionTimeLeft() == 600000.0 + 1000.0 - 1500.0);
    CHECK(rm.hasSessionStarted());

    // Restart: a 1 s fade; at its dark point the session is set again.
    clock = 5000.0;
    rm.restartCurrentSession();
    CHECK(fade.fadeMode.fadeTotalTime == 1.0f && fade.fadeMode.fadeTime == 0.0f && fade.onFadeInFinishedListenersCount() == 1);
    out.clear();
    fade.onPostGui(0.5f, 100.0f, 50.0f, out);
    CHECK(out[0].color.a == 0.0f && rm.currentSession.startTime == 1000.0);
    rm.restartCurrentSession(); // a fade pending: ignored
    CHECK(fade.onFadeInFinishedListenersCount() == 1);
    out.clear();
    fade.onPostGui(0.5f, 100.0f, 50.0f, out);
    CHECK(out[0].color.a == 0.5f);
    out.clear();
    fade.onPostGui(0.5f, 100.0f, 50.0f, out); // t = 1: the dark point
    CHECK(rm.currentSession.startTime == 5000.0 && fade.onFadeInFinishedListenersCount() == 0 && out[0].color.a == 1.0f);

    // update: within the duration nothing; past it the practice's overtime
    // is 0 and the next session comes through a 2.5 s fade.
    fade.fadeMode.fadeTime = 10.0f;
    clock = 5000.0 + 599000.0;
    rm.update(0.016f);
    CHECK(rm.currentSession.overtime_ms == -1.0f && fade.onFadeInFinishedListenersCount() == 0);
    clock = 5000.0 + 600001.0;
    rm.update(0.016f);
    CHECK(rm.currentSession.overtime_ms == 0.0f && fade.onFadeInFinishedListenersCount() == 1 && fade.fadeMode.fadeTotalTime == 2.5f);
    fade.fadeMode.fadeTime = 2.5f;
    out.clear();
    fade.onPostGui(0.1f, 100.0f, 50.0f, out);
    // The race: not started (DBL_MAX); update leaves it.
    CHECK(rm.currentSessionIndex == 1 && rm.currentSession.startTime == std::numeric_limits<double>::max());
    CHECK(rm.getTimeToSessionStart() > 0.0 && !rm.hasSessionStarted());
    rm.update(0.016f);
    CHECK(!rm.currentSession.isOver && rm.currentSession.overtime_ms == -1.0f);

    // startRace(10000): the clock + 10000 + rand · 3.0518509e-5 · 2000 − 1000.
    core::CrtRandom probe;
    const float offset = static_cast<float>(probe.rand()) * 3.0518509e-5f * 2000.0f - 1000.0f;
    rm.startRace(10000.0f);
    CHECK(rm.currentSession.startTime == 10000.0 + clock + static_cast<double>(offset));
    const double start = rm.currentSession.startTime;
    // Called again while the start is still ahead: a new start (a new rand).
    rm.startRace(10000.0f);
    CHECK(rm.currentSession.startTime != start);
    // The pause moves the start with the clock.
    rm.pauseMode = true;
    const double before = rm.currentSession.startTime;
    rm.update(0.5f);
    CHECK(rm.currentSession.startTime == before + 500.0);
    rm.pauseMode = false;

    // The start lights: none before 15 s (plus the offset) to the start;
    // lit from the left as the start nears; nothing once it has started.
    FakeTextures tex;
    core::CrtRandom lrng;
    app::StartingLights lights(tex, lrng);
    CHECK(lights.lights.size() == 6 && lights.colours[1][0] == 3.0f && lights.colours[2][1] == 1.0f);
    out.clear();
    lights.renderHUD({false, app::SessionType::Race, 20000.0}, 1512.0f, false, out);
    CHECK(out.empty());
    out.clear();
    lights.renderHUD({false, app::SessionType::Race, 10000.0}, 1512.0f, false, out);
    // Each light twice (renderLight: quad, then end again).
    CHECK(out.size() == 12 && out[0].x0 == 1512.0f * 0.5f - 32.0f * 6.0f * 0.5f && out[0].y0 == 225.0f && out[0].color.r == 0.5f);
    CHECK(out[1].x0 == out[0].x0 && out[2].x0 == out[0].x0 + 32.0f);
    out.clear();
    lights.renderHUD({false, app::SessionType::Race, -2000.0 + lights.randomTimeOffsetRedWait + lights.randomTimeOffsetStart}, 1512.0f, false, out);
    CHECK(out.size() == 12 && out[0].color.r == 3.0f && out[11].color.r == 3.0f && lights.lightsON);
    out.clear();
    lights.renderHUD({true, app::SessionType::Race, -1.0}, 1512.0f, false, out);
    CHECK(out.empty() && !lights.lightsON);
    lights.renderHUD({false, app::SessionType::Pratice, 5000.0}, 1512.0f, false, out);
    CHECK(out.empty());

    // Without a camera manager the restart is immediate.
    app::RaceManager bare(sessions, [&] { return clock; }, [&] { return clock; }, nullptr, &rng);
    bare.setCurrentSession(0);
    clock = 9000.0;
    bare.restartCurrentSession();
    CHECK(bare.currentSession.startTime == 9000.0);
    return CHECK_RESULT();
}
