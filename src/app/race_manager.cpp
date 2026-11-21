#include "race_manager.h"

#include <limits>

namespace oac::app {

RaceManager::RaceManager(std::vector<Session> s, std::function<double()> ksGetTime, std::function<double()> gameNow,
                         CameraFade* cameraManager, core::CrtRandom* rng)
    : sessions(std::move(s)), ksGetTime_(std::move(ksGetTime)), gameNow_(std::move(gameNow)), cameraManager_(cameraManager), rng_(rng) {}

void RaceManager::setCurrentSession(unsigned index) {
    if (index >= sessions.size()) return;
    currentSession = sessions[index];
    currentSessionIndex = static_cast<int>(index);
    // An offline race: 1.7976931348623157e+308 (DBL_MAX) until started.
    if (currentSession.sessionType == SessionType::Race) currentSession.startTime = std::numeric_limits<double>::max();
    else currentSession.startTime = ksGetTime_();
    pitWindowStartTime = 0.0f;
    pitWindowEndTime = 0.0f;
    timeRaceEnded = false;
    isTimedLastLap = false;
    currentSession.isOver = false;
}

void RaceManager::restartCurrentSession() {
    if (cameraManager_ == nullptr) {
        setCurrentSession(static_cast<unsigned>(currentSessionIndex));
        return;
    }
    if (cameraManager_->onFadeInFinishedListenersCount() != 0) return;
    cameraManager_->registerToFadeInEvent([this](bool) { setCurrentSession(static_cast<unsigned>(currentSessionIndex)); }, this);
    cameraManager_->fadeIn({FadeMode::Color, 0.0f, 1.0f, this});
}

void RaceManager::nextSessionAtFade() {
    setCurrentSession(static_cast<unsigned>(currentSessionIndex + 1));
}

bool RaceManager::skipCurrentSession() {
    if (currentSessionIndex < static_cast<int>(sessions.size()) - 1 && cameraManager_ != nullptr &&
        cameraManager_->onFadeInFinishedListenersCount() == 0) {
        cameraManager_->registerToFadeInEvent([this](bool) { nextSessionAtFade(); }, this);
        cameraManager_->fadeIn({FadeMode::Color, 0.0f, 2.5f, this});
    }
    return true;
}

void RaceManager::startRace(float delayMS) {
    if (currentSession.sessionType == SessionType::Race && getTimeToSessionStart() > 0.0) {
        const float offset = static_cast<float>(rng_->rand()) * 3.0518509e-5f * 2000.0f - 1000.0f;
        currentSession.startTime = static_cast<double>(delayMS) + gameNow_() + static_cast<double>(offset);
    }
    leaderLastLap = false;
}

void RaceManager::update(float dt) {
    // A replay (not ported) or the pause: the start moves with the clock,
    // dt · 1000 (0x447a0000), and the physics is told (lambda 0abb9387).
    if (pauseMode) {
        currentSession.startTime = static_cast<double>(dt * 1000.0f) + currentSession.startTime;
        return;
    }
    // getTimeToSessionStart() < 0 → resetInvalidStateCarsToPits (cars).
    // The duration and the time since the start, floats: durationMinutes ·
    // 60 (0x42700000) · 1000 (0x447a0000); (float)(now − startTime).
    const float duration = currentSession.durationMinutes * 60.0f * 1000.0f;
    const float elapsed = static_cast<float>(gameNow_() - currentSession.startTime);
    if (currentSession.sessionType == SessionType::Race) {
        // isRaceOver / updateCarsRealTimePositions, the retirements and
        // updateCarsEndRace: cars. A timed race ends with its time.
        if (currentSession.isTimedRace && !timeRaceEnded && duration < elapsed) {
            timeRaceEnded = true;
            currentSession.isOver = true;
        }
    }
    // Past the duration, once (overtime_ms still −1 (0xbf800000)): the
    // fastest best lap among the cars · overTimeMult, at least 10000
    // (0x461c4000); a session other than qualify gets 0. No cars here: the
    // best lap is 0.
    if (currentSession.startTime != 0.0 && 0.0f < currentSession.durationMinutes && duration < elapsed &&
        currentSession.overtime_ms == -1.0f) {
        float overtime = 0.0f * overTimeMult;
        if (overtime < 10000.0f) overtime = 10000.0f;
        currentSession.overtime_ms = overtime;
        if (currentSession.sessionType != SessionType::Qualify) currentSession.overtime_ms = 0.0f;
    }
    // Every car has completed: true unless an offline qualify in its
    // overtime finds a car that has not (cars in the pits completed). No
    // cars here: true. (The qualify's fade when car 0 completes on track,
    // lambda 8a29b852, needs the cars too.)
    const bool allCompleted = true;
    const float overtime = currentSession.overtime_ms;
    if (overtime != -1.0f && (overtime < elapsed - duration || allCompleted) &&
        currentSessionIndex < static_cast<int>(sessions.size()) - 1 && cameraManager_ != nullptr &&
        cameraManager_->onFadeInFinishedListenersCount() == 0) {
        cameraManager_->registerToFadeInEvent([this](bool) { nextSessionAtFade(); }, this);
        cameraManager_->fadeIn({FadeMode::Color, 0.0f, 2.5f, this});
    }
    // The online part (results, the pit window, the black flag) is not ported.
}

} // namespace oac::app
