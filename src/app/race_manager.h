#pragma once

// RaceManager (acs.pdb, 0x218 bytes), the session part: the sessions from
// race.ini, the current one, its clock, the race start, the time-driven
// session flow, restart and skip. docs/functions/acs.md, "The race
// control screen's clicks" and "The race session". The cars (laps, pits,
// retirements, the end of a lap race), the leaderboard, the timing
// services, the online client and the physics' share are not ported: the
// window has no cars yet.

#include "camera_fade.h"
#include "core/random.h"
#include "race_session.h"

#include <functional>
#include <vector>

namespace oac::app {

class RaceManager {
public:
    // `ksGetTime`: the engine's clock in ms; `gameNow`: game->gameTime.now
    // (the frame's ksGetTime); `cameraManager`: the fade, null when there is
    // none; `rng`: the main thread's CRT rand.
    RaceManager(std::vector<Session> sessions, std::function<double()> ksGetTime, std::function<double()> gameNow,
                CameraFade* cameraManager, core::CrtRandom* rng);

    // setCurrentSession (0x140140df0): when `index` is a session — it
    // becomes the current one; an offline race starts at DBL_MAX (not
    // started until startRace sets it), anything else at ksGetTime(); the
    // pit window, timeRaceEnded, isTimedLastLap and isOver cleared. Not
    // ported: the physics' penalty mode, each car's reset, evOnNewSession,
    // the cars' race status, the timing services' laps, resetMandatoryPit.
    void setCurrentSession(unsigned index);
    // restartCurrentSession (0x140140d00): with a camera manager and no fade
    // pending — a 1 s fade (0x3f800000) whose dark point (lambda 51a6899a)
    // hides the end-session display (not ported) and sets the current
    // session again; without a camera manager, at once.
    void restartCurrentSession();
    // skipCurrentSession (0x140141350): when a session follows, with a camera
    // manager and no fade pending — a 2.5 s fade (0x40200000) to
    // nextSessionAtFade. Always true.
    bool skipCurrentSession();

    // startRace(delayMS) (0x140141470): an offline race not started yet
    // starts `delayMS` + rand · 3.0518509e-5 · 2000 − 1000 ms from the game
    // clock (0x38000100, 0x44fa0000, 0x447a0000), and lambda 8ad8d2e7 hands
    // the time to the physics (PhysicsEngine::setCurrentSessionStartTime —
    // not ported); leaderLastLap cleared either way.
    void startRace(float delayMS);
    // update(dt) (0x140141550), the offline part that needs no car: pause
    // shifts the start; a timed race ends when its time is up; past its
    // duration a session gets its overtime (qualify: the best lap ·
    // overTimeMult, at least 10 s; others 0); past the overtime the next
    // session comes through a 2.5 s fade. docs/functions/acs.md, "The race
    // session".
    void update(float dt);

    // hasSessionStarted (0x14013a170): startTime < the game clock.
    bool hasSessionStarted() const { return currentSession.startTime < gameNow_(); }
    // getTimeToSessionStart (0x14013a0a0): startTime − the game clock.
    double getTimeToSessionStart() const { return currentSession.startTime - gameNow_(); }
    // getSessionTimeLeft (0x140139e60): durationMinutes · 60 · 1000 +
    // startTime − the game clock (doubles: 0x404e000000000000,
    // 0x408f400000000000). The replay's −1 is not ported.
    double getSessionTimeLeft() const {
        return static_cast<double>(currentSession.durationMinutes) * 60.0 * 1000.0 + currentSession.startTime - gameNow_();
    }
    unsigned getSessionCount() const { return static_cast<unsigned>(sessions.size()); }

    std::vector<Session> sessions;   // 0x188
    Session currentSession;          // 0xe8
    bool pauseMode = false;          // 0xa3 — set by the pause menu (not ported)
    int currentSessionIndex = 0;     // 0xa4
    // 0xa8: 1.5 (0x3fc00000) from the ctor; system/cfg/assetto_corsa.ini
    // [RACE] OVER_TIME_MULT when that section exists (the ctor, 0x140132db0).
    float overTimeMult = 1.5f;
    bool timeRaceEnded = false;      // 0xac
    bool isTimedLastLap = false;     // 0xad
    float pitWindowStartTime = 0.0f; // 0xb0
    float pitWindowEndTime = 0.0f;   // 0xb4
    bool leaderLastLap = false;      // 0xe0

private:
    // Lambdas 8b00771a (skip) and 1facb2a9 (update's overtime): finalize
    // the session (finalizeCurrentSession, not ported), set the next one,
    // queue a new wind on the physics thread (lambda 10990f4e, not ported).
    void nextSessionAtFade();

    std::function<double()> ksGetTime_;
    std::function<double()> gameNow_;
    CameraFade* cameraManager_; // sim->cameraManager
    core::CrtRandom* rng_;
};

} // namespace oac::app
