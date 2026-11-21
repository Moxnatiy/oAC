#pragma once

// What the race control screen reads from the Sim, gathered: each field
// names the getter or field the original reads (docs/functions/acs.md, "The
// race control screen"). The panels read only this, so a test can give
// them any state; the program fills it from what is ported.

#include "race_session.h"

#include <functional>
#include <vector>

namespace oac::app {

struct RaceControlState {
    // RaceManager::getSessionCount / getSessionInfo (offline: `sessions`).
    std::vector<Session> sessions;
    // RaceManager::getCurrentSessionIndex (offline: currentSessionIndex).
    int currentSessionIndex = 0;
    // RaceManager::getTimeToSessionStart (0x14013a0a0): the current
    // session's startTime minus the session clock, in ms; > 0 before the
    // start.
    double timeToSessionStart = 0.0;
    // RaceManager::getSessionTimeLeft (0x140139e60): durationMinutes · 60 ·
    // 1000 + startTime − the clock (−1 in a replay).
    double sessionTimeLeft = 0.0;
    // RaceManager::getLapCount of the leaderboard's first car.
    unsigned leaderLapCount = 0;
    // GraphicsManager::lightingSettings.angle (graphics +0xd4), written by
    // RaceManager::initLighting (0x14013a3d0) from race.ini [LIGHTING]
    // SUN_ANGLE; the SunAnimator that moves it later is not ported.
    float sunAngle = 0.0f;
    // track.dynamicGripLevel (Track::step, ksPhysicsAC.md).
    float dynamicGripLevel = 1.0f;
    // PhysicsAvatar::temperatureInfo (PhysicsAvatar +0x408): {26, 32} from
    // the constructor; who writes it later is not read.
    float ambientTemperature = 26.0f;
    float roadTemperature = 32.0f;
    // PhysicsAvatar::windData (+0x310): speed in m/s, direction in degrees.
    float windSpeed = 0.0f;
    float windDirectionDEG = 0.0f;
    // sim->client: online. The online panels are not ported.
    bool online = false;

    // What the SESSION CONTROL buttons call (lambdas 2800876d, 209ecef5,
    // 1b9330ea): RaceManager::restartCurrentSession, skipCurrentSession,
    // and the game's shutdown (Game::shutdown, vtable +0x8: isClosing).
    std::function<void()> restartCurrentSession;
    std::function<void()> skipCurrentSession;
    std::function<void()> shutdown;
};

} // namespace oac::app
