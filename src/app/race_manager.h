#pragma once

// RaceManager (acs.pdb, 0x218 bytes): the sessions from race.ini, the
// current one, its clock, the race start, the session flow, restart and
// skip; with cars attached (IRaceCars) the laps, positions, retirements,
// the end of a race, the timing services. docs/functions/acs.md, "The race
// control screen's clicks", "The race session", "RaceManager whole". The
// online client and the replay branches are not ported.

#include "camera_fade.h"
#include "core/random.h"
#include "race_cars.h"
#include "race_session.h"
#include "race_timing_services.h"
#include "session_result_processor.h"
#include "ui/draw_list.h"

#include <cstdint>
#include <memory>
#include <string>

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

    // --- The cars (docs/functions/acs.md, "RaceManager whole") ---
    // initOffline's RaceTimingServices (made at its end, before
    // resetCurrentLaps) and loadSessions' per-car lists: a race-status entry
    // {car, resetTimer 5.0 (0x40a00000), retired false, invalidStateTimer 0,
    // maxInvalidStateTimer 5.0} and a real-time entry {car, false, −1} per
    // car; leaderboardHistory sized to the session count; lambda 12a6a1fd on
    // every car's evOnLapCompleted (the app calls onLapCompleted). Then
    // resetCurrentLaps (initOffline's end). `sectorCount` is the track's.
    void attachCars(IRaceCars* cars, int sectorCount, double now);
    // onLapCompleted (0x14013f380).
    void onLapCompleted(const physics::OnLapCompletedEvent& ev);
    bool isRaceOver(int car);                    // 0x14013eae0
    void updateCarsRealTimePositions(float dt);  // 0x1401428b0
    void updateCarsEndRace(float dt);            // 0x140142650
    void resetInvalidStateCarsToPits(float dt);  // 0x140140340
    void resetMandatoryPit();                    // 0x140140600
    void resetCurrentLaps();                     // 0x140140300
    int getCarRealTimePosition(int car);         // 0x140137f90
    int getCarLeaderboardPosition(int car);      // 0x140137ee0
    // The getters' offline branches (RaceTimingServices, else the car's
    // physics state); online and replay branches not ported.
    unsigned getBestLap() const { return rts ? rts->globalBestlap : 0u; } // 0x140137e80
    Lap getBestLap(int car);                     // 0x140137c00
    Lap getLastLap(int car);                     // 0x1401387c0
    unsigned getLapCount(int car);               // 0x140138570
    int getInstanceBestLap(int car);             // 0x140138400
    bool getHasCompletedFlag(int car) { return rts && rts->getHasCompletedFlag(car); } // 0x140138390
    void setHasCompletedFlag(int car, bool v) { if (rts) rts->setHasCompletedFlag(car, v); } // 0x140141270
    unsigned getLeaderLapCount() const { return currentSession.leaderCompletedLaps; } // 0x140138a00
    int getSessionTotalTime(int car) { return rts ? static_cast<int>(rts->getTotalTime(car)) : 0; } // 0x140139ee0
    std::vector<Lap> getLaps(int car) { return rts ? rts->getLaps(car) : std::vector<Lap>{}; } // 0x1401386b0
    // getCurrentLap (0x1401380b0): physicsState.lapTime, the current splits.
    Lap getCurrentLap(int car);
    std::vector<LeaderboardEntry> getLeaderboard() const { return rts ? rts->getLeaderboard() : std::vector<LeaderboardEntry>{}; } // 0x140138ab0
    // getLeaderboardFromSession(i) (0x140138b90): i ≥ the current index →
    // getLeaderboard, else leaderboardHistory[i].
    std::vector<LeaderboardEntry> getLeaderboardFromSession(int i) const;
    // --- The session getters, offline (the `sim->client` branches —
    // ACClient's RemoteSession through convertRemoteSession 0x140136a50 —
    // are not ported) ---
    // getCurrentSession (0x140138220): a copy of currentSession.
    Session getCurrentSession() const { return currentSession; }
    // getCurrentSessionType (0x140138300), getCurrentSessionIndex (0x1401382d0).
    SessionType getCurrentSessionType() const { return currentSession.sessionType; }
    int getCurrentSessionIndex() const { return currentSessionIndex; }
    // getSessionInfo(i) (0x140139d70): sessions[i] for 0 ≤ i < count, else
    // a default Session.
    Session getSessionInfo(int i) const;
    // getInvertedGridPositions (0x140138550), getPitWindowStart / End
    // (0x140138d60 / 0x140138d40), getTimetoWait (0x14013a130), hasExtraLap
    // (0x14013a150): the client's fields; offline 0, 0, 0, 0.0, false.
    int getInvertedGridPositions() const { return 0; }
    unsigned short getPitWindowStart() const { return 0; }
    unsigned short getPitWindowEnd() const { return 0; }
    double getTimetoWait() const { return 0.0; }
    bool hasExtraLap() const { return false; }
    // The split getters: RaceTimingServices' when there is one; without it
    // (and without a client) getSplit(car) −1, the others 0 / false.
    // getSplit(car) (0x14013a010), getSplit(car, i) (0x14013a070),
    // getBestSplit(i, global, car) (0x140137eb0), getLastSplit(car, i)
    // (0x1401389d0), isBestSplit(i, t, global, car) (0x14013eaa0: t 0 →
    // false before anything else).
    int getSplit(int car) { return rts ? rts->getSplit(car) : -1; }
    std::uint32_t getSplit(int car, int i) { return rts ? rts->getSplit(car, i) : 0u; }
    std::uint32_t getBestSplit(int i, bool global, int car) {
        return rts ? rts->getBestSplit(i, global, car, sectorCount_) : 0u;
    }
    std::uint32_t getLastSplit(int car, int i) { return rts ? rts->getLastSplit(car, i) : 0u; }
    bool isBestSplit(int i, int t, bool global, int car) {
        return t != 0 && rts && rts->isBestSplit(i, t, global, car);
    }

    // --- The texts (docs/functions/acs.md, "RaceManager's texts") ---
    // getPracticeQualifyText (0x140138d80), getRaceText (0x140139150):
    // SessionStatusSystemMessage::update's line (that caller is not ported).
    std::string getPracticeQualifyText();
    std::string getRaceText();
    // renderHUD (0x14013f960): the qualify "waiting for" line and the race
    // result, centred at (width / 2, 90) in `font`. What it reads of the
    // Sim, passed in.
    struct HudState {
        bool pauseMenuVisible = false;      // sim->pauseMenu->visible
        bool escMenuVisible = false;        // sim->escMenu->visible
        bool inReplay = false;              // ReplayManager::isInReplaymode
        bool endSessionDisplayerVisible = false; // sim->endSessionDisplayer->visible (null: false)
        int screenWidth = 0;                // game->graphics' width (+0x14), an int
    };
    void renderHUD(const HudState& st, ui::DrawList& out);
    // font (+0x178): Font(eFontProportional, 24 (0x41c00000), false, false)
    // from the ctor (RaceManager::RaceManager 0x140132db0); white
    // (Font::Font 0x140200bb0: color 0xffffffff).
    ui::Font font{ui::FontType::Proportional, 24.0f, false, false};

    // finalizeCurrentSession (0x140136b30), offline.
    void finalizeCurrentSession();
    // shutdown (0x140141320; the RACE_MANAGER node's, from Game::run's
    // shutdown walk): sim->replayManager (Sim +0x1b0) set and its
    // hasLoadedReplay (+0xb8) false → finalizeCurrentSession (a tail
    // jump). ReplayManager is not ported (docs/not-ported.md): the caller
    // passes hasLoadedReplay — false in an offline session.
    void shutdown(bool replayLoaded) {
        if (!replayLoaded) finalizeCurrentSession();
    }
    // OnSessionEndEvent (0xe8) and the history; getSessionHistory(i)
    // (0x140139cf0): the entry, or an empty one.
    struct OnSessionEndEvent {
        Session currentSession;
        SessionResult result;
    };
    OnSessionEndEvent getSessionHistory(int i) const;
    std::vector<OnSessionEndEvent> sessionHistoryList;                  // 0x200
    std::vector<std::function<void(const OnSessionEndEvent&)>> evOnSessionEnd; // 0x70

    std::unique_ptr<RaceTimingServices> rts;              // 0x170
    std::vector<RealTimeCarDesc> carsRealTimePosition;    // 0x1a0
    std::vector<RaceStatusCarDesc> carsRaceStatus;        // 0x1b8
    std::vector<std::vector<LeaderboardEntry>> leaderboardHistory; // 0x1e8
    bool officialSpecialEvent = false;                    // 0xa1 (isOfficialSpecialEvent 0x14019a450)
    // The physics' share: setCurrentSession sets PhysicsEngine::penaltyMode
    // (a race CutGas 0, else InvalidateLap 1); startRace's and update's
    // lambdas (8ad8d2e7, 0abb9387) set PhysicsEngine::sessionInfo.
    // startTimeMS on the physics thread.
    std::function<void(int)> setPhysicsPenaltyMode;
    std::function<void(double)> setPhysicsSessionStartTime;
    // The Sim's evOnNewSession (setCurrentSession fires it with the new
    // session and its index).
    std::vector<std::function<void(const Session&, int)>> evOnNewSession;
    // SystemMessage::addMessage(text, title, eDefault).
    std::function<void(const std::string&, const std::string&)> systemMessage;
    // The driver names (CarAvatar::driverInfo.name), for the retirement message.
    std::function<std::string(int)> driverName;
    // AUTOFLIP_RECOVERY from the options (sim->optionsManager.options;
    // a missing key is inserted as 0).
    float autoflipRecovery = 0.0f;
    // The end-session displayer and the session leaderboard
    // (updateCarsEndRace's lambda 76cc1ff4): null when absent.
    std::function<bool()> endSessionDisplayerActive;
    std::function<void()> displayResults;

    std::vector<Session> sessions;   // 0x188
    Session currentSession;          // 0xe8
    bool pauseMode = false;          // 0xa3 — set by the pause menu (not ported)
    int currentSessionIndex = 0;     // 0xa4
    // 0xa8: 1.5 (0x3fc00000) from the ctor; system/cfg/assetto_corsa.ini
    // [RACE] OVER_TIME_MULT when that section exists (the ctor, 0x140132db0).
    float overTimeMult = 1.5f;
    bool timeRaceEnded = false;      // 0xac
    bool isTimedLastLap = false;     // 0xad
    bool hasAdditionalLap = false;   // 0xae: who sets it offline is not read (0 from the ctor's zeroing)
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
    IRaceCars* cars_ = nullptr;
    int sectorCount_ = 0;
    bool fadePending() const { return cameraManager_ && cameraManager_->onFadeInFinishedListenersCount() != 0; }
};

} // namespace oac::app
