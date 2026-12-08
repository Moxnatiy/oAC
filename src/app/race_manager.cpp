#include "race_manager.h"

#include "ui/translate.h"

#include <algorithm>
#include <cstdio>
#include <limits>
#include <stdexcept>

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
    // The physics' penalty mode: a race CutGas (0), else InvalidateLap (1).
    if (setPhysicsPenaltyMode) setPhysicsPenaltyMode(currentSession.sessionType == SessionType::Race ? 0 : 1);
    // Every car: resetMandatoryPit's per-car work, inline.
    if (cars_)
        for (int i = 0; i < cars_->count(); ++i) cars_->resetMandatoryPit(i);
    pitWindowStartTime = 0.0f;
    pitWindowEndTime = 0.0f;
    timeRaceEnded = false;
    isTimedLastLap = false;
    currentSession.isOver = false;
    for (RealTimeCarDesc& d : carsRealTimePosition) {
        d.crossedForTheFirstTime = false;
        d.approxPos = -1.0f; // 0xbf800000
    }
    // The Sim's evOnNewSession with a copy of the session and its index.
    for (const auto& h : evOnNewSession) h(currentSession, currentSessionIndex);
    for (RaceStatusCarDesc& s : carsRaceStatus) {
        s.resetTimer = 5.0f; // 0x40a00000
        if (cars_) cars_->setControlsLock(s.car, false);
        s.retired = false;
    }
    // multiplayerStatus.completedFlags cleared (online), ACClient::
    // resetCurrentLaps (online); then the timing services and the pits.
    if (rts) rts->resetCurrentLaps(sectorCount_);
    resetMandatoryPit();
}

void RaceManager::attachCars(IRaceCars* cars, int sectorCount, double now) {
    cars_ = cars;
    sectorCount_ = sectorCount;
    rts = std::make_unique<RaceTimingServices>(
        cars->count(), now, [this](int i) { return cars_->info(i); },
        [this] { return currentSession.sessionType == SessionType::Race; });
    carsRaceStatus.clear();
    carsRealTimePosition.clear();
    for (int i = 0; i < cars->count(); ++i) {
        carsRaceStatus.push_back({i, 5.0f, false, 0.0f, 5.0f});
        carsRealTimePosition.push_back({i, false, -1.0f});
    }
    leaderboardHistory.resize(sessions.size());
    resetCurrentLaps();
}

void RaceManager::onLapCompleted(const physics::OnLapCompletedEvent& ev) {
    if (rts) rts->onLapCompleted(ev, cars_ ? cars_->info(static_cast<int>(ev.carIndex)).compoundShortName : "", sectorCount_);
    bool completed = false;
    if (currentSession.sessionType == SessionType::Qualify) {
        completed = currentSession.overtime_ms > 0.0f;
    } else if (currentSession.sessionType == SessionType::Race) {
        if (!currentSession.isTimedRace) {
            if (currentSession.leaderCompletedLaps < ev.lapCount) currentSession.leaderCompletedLaps = ev.lapCount;
            if (!currentSession.isOver && isRaceOver(static_cast<int>(ev.carIndex))) currentSession.isOver = true;
            completed = currentSession.isOver;
        } else if (timeRaceEnded) {
            if (hasAdditionalLap) { // RaceManager +0xae, not the session's
                // The extra lap: the flag on the lap after it.
                if (isTimedLastLap) setHasCompletedFlag(static_cast<int>(ev.carIndex), true);
                isTimedLastLap = true;
            } else {
                completed = true;
            }
        }
    }
    if (completed) setHasCompletedFlag(static_cast<int>(ev.carIndex), true);
    // RaceManager's own evOnLapCompleted handlers: none here.
}

bool RaceManager::isRaceOver(int car) {
    if (currentSession.sessionType != SessionType::Race || !cars_) return false;
    if (!currentSession.isTimedRace && static_cast<unsigned>(currentSession.laps) <= getLapCount(car)) return true;
    if (!currentSession.isOver) return false;
    const int c = carsRaceStatus[static_cast<std::size_t>(car)].car;
    if (getHasCompletedFlag(c)) return true;
    if (cars_->isInPit(c)) return true;
    // COMISS 1.0f, [CarAvatar +0x1278]; JA (0x14013eba1): see RaceCarInfo.
    return 1.0f > cars_->info(c).raceOverField1278;
}

void RaceManager::updateCarsRealTimePositions(float dt) {
    for (RealTimeCarDesc& d : carsRealTimePosition)
        if (cars_->normalizedSplinePosition(d.car) < 0.5f && getTimeToSessionStart() < 0.0) d.crossedForTheFirstTime = true;
    // MSVC 2013's std::_Sort: insertion below 33 elements — stable.
    std::stable_sort(carsRealTimePosition.begin(), carsRealTimePosition.end(),
                     [this](const RealTimeCarDesc& a, const RealTimeCarDesc& b) {
                         const bool ra = cars_->isRetired(a.car), rb = cars_->isRetired(b.car);
                         if (!ra && rb) return true;
                         if (ra && !rb) return false;
                         const bool ca = cars_->isConnected(a.car), cb = cars_->isConnected(b.car);
                         if (ca && !cb) return true;
                         if (!ca && cb) return false;
                         const unsigned la = getLapCount(a.car), lb = getLapCount(b.car);
                         if (la != lb) return lb < la;
                         if (la == 0 && a.crossedForTheFirstTime != b.crossedForTheFirstTime)
                             return b.crossedForTheFirstTime < a.crossedForTheFirstTime;
                         return cars_->normalizedSplinePosition(b.car) < cars_->normalizedSplinePosition(a.car);
                     });
    for (std::size_t i = 0; i < carsRealTimePosition.size(); ++i) {
        RealTimeCarDesc& d = carsRealTimePosition[i];
        if (d.approxPos == -1.0f) d.approxPos = static_cast<float>(i);
        d.approxPos = (static_cast<float>(i) - d.approxPos) * dt + d.approxPos;
    }
    std::stable_sort(carsRealTimePosition.begin(), carsRealTimePosition.end(),
                     [](const RealTimeCarDesc& a, const RealTimeCarDesc& b) { return a.approxPos < b.approxPos; });
}

void RaceManager::updateCarsEndRace(float dt) {
    bool allOver = true;
    for (RaceStatusCarDesc& s : carsRaceStatus) {
        if (!isRaceOver(s.car)) {
            allOver = false;
            continue;
        }
        if (cars_->isInPit(s.car)) continue;
        s.resetTimer = s.resetTimer - dt;
        if (s.resetTimer < 0.0f && s.car == 0 && cameraManager_ && !fadePending()) {
            // Lambda 254d89be (0x140133c00).
            const int c = s.car;
            cameraManager_->registerToFadeInEvent([this, c](bool) {
                cars_->goToSpawnPosition(c, "PIT");
                cars_->setControlsLock(c, true);
            }, this);
            cameraManager_->fadeIn({FadeMode::Color, 0.0f, 2.5f, this});
        }
    }
    if (!allOver) return;
    const bool displayerActive = endSessionDisplayerActive && endSessionDisplayerActive();
    if (!displayerActive && cameraManager_ && !fadePending()) {
        // Lambda 76cc1ff4 (0x140133c90); the session leaderboard's hiding is
        // the app's (displayResults).
        cameraManager_->registerToFadeInEvent([this](bool) {
            for (int i = 0; i < cars_->count(); ++i) {
                if (!cars_->isInPit(i)) cars_->goToSpawnPosition(i, "PIT");
                cars_->setControlsLock(i, true);
            }
            if (displayResults) displayResults();
        }, this);
        cameraManager_->fadeIn({FadeMode::Color, 0.0f, 2.5f, this});
    }
}

void RaceManager::resetInvalidStateCarsToPits(float dt) {
    if (autoflipRecovery == 0.0f || !cars_) return;
    if (0.5f < dt) dt = 0.5f; // 0x3f000000
    for (RaceStatusCarDesc& s : carsRaceStatus) {
        const int onGround = cars_->tyresWithLoad(s.car);
        if (onGround >= 0) {
            if (onGround < 2) s.invalidStateTimer = dt + s.invalidStateTimer;
            else s.invalidStateTimer = 0.0f;
        }
        if (s.maxInvalidStateTimer <= s.invalidStateTimer) {
            std::printf("INVALID STATE RESET\n");
            cars_->goToSpawnPosition(s.car, "PIT");
            s.invalidStateTimer = 0.0f;
        }
    }
}

void RaceManager::resetMandatoryPit() {
    if (cars_)
        for (int i = 0; i < cars_->count(); ++i) cars_->resetMandatoryPit(i);
    pitWindowStartTime = 0.0f;
    pitWindowEndTime = 0.0f;
}

void RaceManager::resetCurrentLaps() {
    if (rts) rts->resetCurrentLaps(sectorCount_);
}

int RaceManager::getCarRealTimePosition(int car) {
    if (currentSession.sessionType == SessionType::Race && !hasSessionStarted()) return cars_->spawnPositionIndex(car, "START");
    for (std::size_t i = 0; i < carsRealTimePosition.size(); ++i)
        if (carsRealTimePosition[i].car == car) return static_cast<int>(i);
    throw std::logic_error("guid not found in getCarRealTimePosition");
}

int RaceManager::getCarLeaderboardPosition(int car) {
    if (!rts) return -1;
    const int p = rts->getCarLeaderboardPosition(car);
    return p == -1 ? getCarRealTimePosition(car) : p;
}

Lap RaceManager::getBestLap(int car) {
    if (rts) return rts->getBestLap(car);
    Lap l;
    l.time = cars_->info(car).physicsBestLap;
    return l;
}

Lap RaceManager::getLastLap(int car) {
    if (rts) return rts->getLastLap(car);
    Lap l;
    l.time = cars_->info(car).physicsLastLap;
    return l;
}

unsigned RaceManager::getLapCount(int car) {
    if (rts) return static_cast<unsigned>(rts->getLapCount(car));
    return cars_->info(car).physicsLapCount;
}

Lap RaceManager::getCurrentLap(int car) {
    Lap l;
    l.time = cars_->physicsLapTime(car);
    if (rts) l.splits = rts->getCurrentLapSplits(car);
    return l;
}

std::vector<LeaderboardEntry> RaceManager::getLeaderboardFromSession(int i) const {
    if (currentSessionIndex <= i) return getLeaderboard();
    return leaderboardHistory[static_cast<std::size_t>(i)];
}

RaceManager::OnSessionEndEvent RaceManager::getSessionHistory(int i) const {
    if (static_cast<std::size_t>(i) < sessionHistoryList.size()) return sessionHistoryList[static_cast<std::size_t>(i)];
    return {};
}

void RaceManager::finalizeCurrentSession() {
    if (!cars_) return;
    OnSessionEndEvent ev;
    ev.currentSession = currentSession;
    if (currentSession.sessionType == SessionType::Race && !isRaceOver(0)) {
        std::printf("RETIRING PLAYER FOR QUITTING THE RACE BEFORE THE END\n");
        cars_->retire(0);
    }
    SessionResultProcessor srp(*this, *cars_, *rng_);
    ev.result = srp.getCompleteAIResults();
    ev.result.total.assign(static_cast<std::size_t>(cars_->count()), 0.0f);
    for (int g : ev.result.positions) {
        if (g < 0 || static_cast<std::size_t>(g) >= ev.result.laps.size()) continue;
        for (const Lap& l : ev.result.laps[static_cast<std::size_t>(g)])
            ev.result.total[static_cast<std::size_t>(g)] =
                static_cast<float>(l.time) + ev.result.total[static_cast<std::size_t>(g)];
    }
    auto& history = leaderboardHistory[static_cast<std::size_t>(currentSessionIndex)];
    for (int g : ev.result.positions) {
        if (g < 0 || g >= cars_->count()) continue;
        LeaderboardEntry e;
        e.carIndex = g;
        e.totalTime = static_cast<std::size_t>(g) < ev.result.total.size() ? ev.result.total[static_cast<std::size_t>(g)] : 0.0f;
        e.bestLap = static_cast<std::size_t>(g) < ev.result.bestLaps.size()
                        ? static_cast<double>(ev.result.bestLaps[static_cast<std::size_t>(g)].time)
                        : 0.0;
        e.laps = static_cast<std::size_t>(g) < ev.result.lapCount.size() ? ev.result.lapCount[static_cast<std::size_t>(g)] : 0;
        e.isRaceMode = currentSession.sessionType == SessionType::Race;
        e.isBlackFlagged = cars_->info(g).isBlackFlagged;
        e.hasCompletedLastLap = true;
        history.push_back(e);
    }
    if (sessionHistoryList.size() <= static_cast<std::size_t>(currentSessionIndex))
        sessionHistoryList.resize(static_cast<std::size_t>(currentSessionIndex) + 1);
    sessionHistoryList[static_cast<std::size_t>(currentSessionIndex)] = ev;
    for (const auto& h : evOnSessionEnd) h(ev);
}

int RaceManager::getInstanceBestLap(int car) {
    if (rts) return rts->getInstanceBestTime(car);
    return static_cast<int>(cars_->info(car).physicsBestLap);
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
    finalizeCurrentSession();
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
        // Lambda 8ad8d2e7 on the physics thread: setCurrentSessionStartTime.
        if (setPhysicsSessionStartTime) setPhysicsSessionStartTime(currentSession.startTime);
    }
    leaderLastLap = false;
}

void RaceManager::update(float dt) {
    // A replay (not ported) or the pause: the start moves with the clock,
    // dt · 1000 (0x447a0000), and the physics is told (lambda 0abb9387).
    if (pauseMode) {
        currentSession.startTime = static_cast<double>(dt * 1000.0f) + currentSession.startTime;
        if (setPhysicsSessionStartTime) setPhysicsSessionStartTime(currentSession.startTime);
        return;
    }
    if (getTimeToSessionStart() < 0.0) resetInvalidStateCarsToPits(dt);
    // The duration and the time since the start, floats: durationMinutes ·
    // 60 (0x42700000) · 1000 (0x447a0000); (float)(now − startTime).
    const float duration = currentSession.durationMinutes * 60.0f * 1000.0f;
    const float elapsed = static_cast<float>(gameNow_() - currentSession.startTime);
    if (currentSession.sessionType == SessionType::Race) {
        if (cars_ && !isRaceOver(0)) updateCarsRealTimePositions(dt);
        if (currentSession.isTimedRace && !timeRaceEnded && duration < elapsed) {
            timeRaceEnded = true;
            currentSession.isOver = true;
        }
        if (!currentSession.isOver) {
            // A car retired in its physics state (CarAvatar +0xa0c) and not
            // yet announced: "Driver <guid> : <name>" / "Retired".
            for (RaceStatusCarDesc& s : carsRaceStatus) {
                if (s.retired || !cars_->info(s.car).physicsIsRetired) continue;
                if (systemMessage)
                    systemMessage("Driver " + std::to_string(s.car) + " : " + (driverName ? driverName(s.car) : ""), "Retired");
                s.retired = true;
            }
        } else if (cars_) {
            updateCarsEndRace(dt);
        }
    }
    // Past the duration, once (overtime_ms still −1 (0xbf800000)): the
    // smallest non-zero best lap of the race-status cars (getBestLap) ·
    // overTimeMult, at least 10000 (0x461c4000); a session other than
    // qualify gets 0.
    if (currentSession.startTime != 0.0 && 0.0f < currentSession.durationMinutes && duration < elapsed &&
        currentSession.overtime_ms == -1.0f) {
        float best = 0.0f;
        for (const RaceStatusCarDesc& s : carsRaceStatus) {
            if (best == 0.0f) best = static_cast<float>(getBestLap(s.car).time);
            const unsigned t = getBestLap(s.car).time;
            if (t != 0 && static_cast<float>(t) < best) best = static_cast<float>(t);
        }
        float overtime = best * overTimeMult;
        if (overtime < 10000.0f) overtime = 10000.0f;
        currentSession.overtime_ms = overtime;
        if (currentSession.sessionType != SessionType::Qualify) currentSession.overtime_ms = 0.0f;
    }
    // An offline qualify in its overtime (≥ 0): every car in the pits gets
    // the completed flag; allCompleted while every car has it; car 0
    // completed and on track, the camera idle → lambda 8a29b852
    // (0x140133ef0: car 0 to "PIT", controls locked) on a 2.5 s fade.
    bool allCompleted = true;
    if (currentSession.sessionType == SessionType::Qualify && currentSession.overtime_ms >= 0.0f && cars_ &&
        !carsRaceStatus.empty()) {
        for (const RaceStatusCarDesc& s : carsRaceStatus) {
            if (cars_->isInPit(s.car)) setHasCompletedFlag(s.car, true);
            if (allCompleted && !getHasCompletedFlag(s.car)) allCompleted = false;
        }
        const int c0 = carsRaceStatus.front().car;
        if (getHasCompletedFlag(c0) && !cars_->isInPit(c0) && cameraManager_ && !fadePending()) {
            cameraManager_->registerToFadeInEvent([this, c0](bool) {
                cars_->goToSpawnPosition(c0, "PIT");
                cars_->setControlsLock(c0, true);
            }, this);
            cameraManager_->fadeIn({FadeMode::Color, 0.0f, 2.5f, this});
        }
    }
    const float overtime = currentSession.overtime_ms;
    if (overtime != -1.0f && (overtime < elapsed - duration || allCompleted) &&
        currentSessionIndex < static_cast<int>(sessions.size()) - 1 && cameraManager_ != nullptr &&
        cameraManager_->onFadeInFinishedListenersCount() == 0) {
        cameraManager_->registerToFadeInEvent([this](bool) { nextSessionAtFade(); }, this);
        cameraManager_->fadeIn({FadeMode::Color, 0.0f, 2.5f, this});
    }
    // The online part (results, the pit window, the black flag) is not ported.
}

Session RaceManager::getSessionInfo(int i) const {
    if (-1 < i && static_cast<std::size_t>(i) < sessions.size()) return sessions[static_cast<std::size_t>(i)];
    return Session{};
}

std::string RaceManager::getPracticeQualifyText() {
    // (int)getSessionTimeLeft(): CVTTSD2SI (0x140138dd0).
    const int left = static_cast<int>(getSessionTimeLeft());
    if (-1 < left) return timeToWString(left, false, false);
    const Session s = getCurrentSession();
    if (s.sessionType == SessionType::Pratice) {
        // durationMinutes (+0xc) == 0: UCOMISS 0x140138f93.
        if (s.durationMinutes == 0.0f) return "";
        return ui::acTranslate("PRACTICE OVER");
    }
    // Sim::getCar(0)'s completed flag, then the session type again.
    if (getHasCompletedFlag(0) && s.sessionType == SessionType::Qualify) return ui::acTranslate("QUALIFY OVER");
    return ui::acTranslate("OVERTIME");
}

std::string RaceManager::getRaceText() {
    const Session s = getCurrentSession();
    // The pit window is open: pitWindowStartTime (+0xb0) > 0 (COMISS),
    // pitWindowEndTime (+0xb4) == 0 (UCOMISS), car 0's wasInPitlane
    // (+0x1295) false. Offline the window's end lap is 0 (MOVZX of R12W).
    const auto pitOpen = [this] {
        return 0.0f < pitWindowStartTime && pitWindowEndTime == 0.0f && !(cars_ && cars_->wasInPitlane(0));
    };
    const unsigned pitWindowEnd = getPitWindowEnd();
    // getTimeToSessionStart as a float (CVTSD2SS) against 10000
    // (0x1404c5f30 = 0x461c4000); its int is CVTTSS2SI of that float.
    const float toStart = static_cast<float>(getTimeToSessionStart());
    if (!s.isTimedRace) {
        // The lap race (0x14013970f).
        const unsigned leader = getLeaderLapCount();
        const unsigned mine = getLapCount(0);
        std::string text;
        if (toStart < 10000.0f) {
            // operator<<(unsigned) leader + 1, L" / " (0x1404cbbb8),
            // operator<<(int) laps, " " (0x1404b9854, a narrow string).
            text = std::to_string(leader + 1) + " / " + std::to_string(s.laps) + " ";
        } else {
            text = timeToWString(static_cast<int>(toStart), false, false);
        }
        if (static_cast<int>(leader) == s.laps - 1) {
            text = ui::acTranslate("LEADER IS ON FINAL LAP");
        } else if (static_cast<unsigned>(s.laps) <= leader) {
            // Offline: car 0's laps below the session's → FINAL LAP.
            text = ui::acTranslate(mine < static_cast<unsigned>(s.laps) ? "FINAL LAP" : "RACE OVER");
        }
        if (pitOpen()) {
            // std::to_wstring(unsigned) (0x14005c8f0) of end − leader − 2:
            // wraps when the end lap is below (offline it is 0).
            text += "  -  PIT OPEN (" + std::to_string(pitWindowEnd - leader - 2u) + "L)";
        }
        return text;
    }
    // The timed race.
    if (!(toStart < 10000.0f)) return timeToWString(static_cast<int>(toStart), false, false);
    // (int)getSessionTimeLeft(): CVTTSD2SI (0x140139394); ≤ 0 offline → "".
    const int left = static_cast<int>(getSessionTimeLeft());
    if (left < 1) return "";
    // startTime < game->gameTime.now (COMISD 0x1401393b3), else "".
    const double now = gameNow_();
    if (!(s.startTime < now)) return "";
    if (pitOpen()) {
        // (double)(int)(end · 60000) − (now − startTime) (IMUL 0xea60,
        // CVTDQ2PD, SUBSD, SUBSD), truncated (CVTTSD2SI).
        const double sinceStart = now - s.startTime;
        const int pit = static_cast<int>(static_cast<double>(static_cast<int>(pitWindowEnd * 60000u)) - sinceStart);
        return timeToWString(left, false, false) + "  -  PIT OPEN (" + timeToWString(pit, false, false) + ")";
    }
    return timeToWString(left, false, false);
}

void RaceManager::renderHUD(const HudState& st, ui::DrawList& out) {
    if (st.pauseMenuVisible || st.escMenuVisible || st.inReplay) return;
    const ui::Color white{1.0f, 1.0f, 1.0f, 1.0f}; // the font's colour
    // (float)(width / 2): an int division, then CVTSI2SS; y 90 (0x42b40000).
    const float x = static_cast<float>(st.screenWidth / 2);
    const float y = 90.0f;
    const int car0 = carsRaceStatus.empty() ? 0 : carsRaceStatus.front().car;
    if (currentSession.sessionType == SessionType::Qualify && cars_ && cars_->isInPit(car0) && getHasCompletedFlag(car0)) {
        std::string text = ui::acTranslate("Qualify finished waiting for") + " ";
        int waiting = 0;
        for (const RaceStatusCarDesc& d : carsRaceStatus)
            if (!getHasCompletedFlag(d.car)) ++waiting;
        text += std::to_string(waiting) + " " + ui::acTranslate("cars");
        out.push_back(ui::blitString(font, x, y, text, 1.0f, ui::Align::Center, white));
    }
    if (currentSession.sessionType != SessionType::Race) return;
    if (!isRaceOver(0)) return;
    if (st.endSessionDisplayerVisible) return;
    if (cars_ && cars_->isBlackFlagged(0)) return;
    const int pos = getCarLeaderboardPosition(0);
    // A wstringstream: "Race" " : " pos, the suffix, " " "place" endl,
    // "Session Over" endl — every word through acTranslate.
    std::string text = ui::acTranslate("Race") + " : " + std::to_string(pos);
    text += ui::acTranslate(pos == 1 ? "st" : pos == 2 ? "nd" : pos == 3 ? "rd" : "th");
    text += " " + ui::acTranslate("place") + "\n";
    text += ui::acTranslate("Session Over") + "\n";
    out.push_back(ui::blitString(font, x, y, text, 1.0f, ui::Align::Center, white));
}

} // namespace oac::app
