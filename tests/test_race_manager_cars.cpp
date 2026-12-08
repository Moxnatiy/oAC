// RaceManager with cars attached (docs/functions/acs.md, "RaceManager
// whole"): a one-lap race of two cars — the lap's flags (onLapCompleted
// 0x14013f380, isRaceOver 0x14013eae0), the real-time order
// (updateCarsRealTimePositions 0x1401428b0), the leaderboard, a retirement
// message (update 0x140141550), the invalid-state reset
// (resetInvalidStateCarsToPits 0x140140340), setCurrentSession's resets.

#include "check.h"
#include "race_manager.h"

#include <string>
#include <vector>

using namespace oac;

namespace {

struct FakeCars : app::IRaceCars {
    std::vector<app::RaceCarInfo> infos{2};
    std::vector<float> npos{0.6f, 0.7f};
    std::vector<bool> inPit{false, false};
    std::vector<int> load{4, 4};
    std::vector<std::string> spawned{"", ""};
    std::vector<bool> locked{true, true};
    int mandatoryResets = 0;
    int count() const override { return 2; }
    app::RaceCarInfo info(int c) const override { return infos[static_cast<std::size_t>(c)]; }
    bool isInPit(int c) const override { return inPit[static_cast<std::size_t>(c)]; }
    bool isConnected(int) const override { return true; }
    float normalizedSplinePosition(int c) const override { return npos[static_cast<std::size_t>(c)]; }
    int spawnPositionIndex(int c, const std::string&) const override { return c; }
    void goToSpawnPosition(int c, const std::string& set) override { spawned[static_cast<std::size_t>(c)] = set; }
    void setControlsLock(int c, bool l) override { locked[static_cast<std::size_t>(c)] = l; }
    void resetMandatoryPit(int) override { ++mandatoryResets; }
    int tyresWithLoad(int c) const override { return load[static_cast<std::size_t>(c)]; }
    std::string guiName(int) const override { return "Car"; }
    std::uint32_t physicsLapTime(int) const override { return 0; }
    std::vector<bool> retired{false, false};
    void retire(int c) override { retired[static_cast<std::size_t>(c)] = true; }
    bool isRetired(int c) const override { return retired[static_cast<std::size_t>(c)]; }
    bool wasInPitlaneValue = false;
    bool blackFlagged = false;
    bool wasInPitlane(int) const override { return wasInPitlaneValue; }
    bool isBlackFlagged(int) const override { return blackFlagged; }
};

} // namespace

int main() {
    double now = 1000.0;
    app::Session race;
    race.sessionType = app::SessionType::Race;
    race.laps = 1;
    app::RaceManager rm({race}, [&] { return now; }, [&] { return now; }, nullptr, nullptr);
    int penaltyMode = -1;
    rm.setPhysicsPenaltyMode = [&](int m) { penaltyMode = m; };
    std::vector<std::string> messages;
    rm.systemMessage = [&](const std::string& text, const std::string& title) { messages.push_back(title + ": " + text); };
    rm.driverName = [](int c) { return c == 0 ? std::string("Ann") : std::string("Bob"); };
    FakeCars cars;
    rm.attachCars(&cars, 2, now);
    CHECK(rm.carsRaceStatus.size() == 2 && rm.carsRaceStatus[1].maxInvalidStateTimer == 5.0f);
    CHECK(rm.carsRealTimePosition[0].approxPos == -1.0f && rm.leaderboardHistory.size() == 1);

    rm.setCurrentSession(0);
    CHECK(penaltyMode == 0);                          // a race: CutGas
    CHECK(!cars.locked[0] && !cars.locked[1]);        // the new session unlocks
    CHECK(cars.mandatoryResets == 4);                 // inline and resetMandatoryPit
    CHECK(rm.getCarRealTimePosition(1) == 1);         // not started: the START index

    // Started; car 1 ahead on the spline.
    rm.currentSession.startTime = 0.0;
    rm.updateCarsRealTimePositions(1.0f);
    CHECK(rm.getCarRealTimePosition(1) == 0 && rm.getCarRealTimePosition(0) == 1);

    // Car 1 completes the only lap: the race is over, car 1 has the flag.
    physics::OnLapCompletedEvent lap;
    lap.carIndex = 1;
    lap.lapTime = 90000;
    lap.lapCount = 1;
    lap.isValid = true;
    rm.onLapCompleted(lap);
    CHECK(rm.currentSession.isOver && rm.currentSession.leaderCompletedLaps == 1);
    CHECK(rm.getHasCompletedFlag(1) && !rm.getHasCompletedFlag(0));
    CHECK(rm.isRaceOver(1) && rm.getLapCount(1) == 1);
    CHECK(rm.getCarLeaderboardPosition(1) == 1 && rm.getCarLeaderboardPosition(0) == 2);
    CHECK(rm.getBestLap() == 90000 && rm.getBestLap(1).time == 90000);

    // finalizeCurrentSession: car 0 had not finished → retired; the race
    // results (processRaceResults): car 1 first, its lap; the history.
    core::CrtRandom rng;
    app::RaceManager rm3({race}, [&] { return now; }, [&] { return now; }, nullptr, &rng);
    FakeCars cars3;
    // isRaceOver's last test (1.0f > the float at CarAvatar +0x1278, not
    // established): ≥ 1 here, so car 0 still runs once the race isOver.
    cars3.infos[0].raceOverField1278 = 2.0f;
    rm3.attachCars(&cars3, 2, now);
    rm3.setCurrentSession(0);
    rm3.currentSession.startTime = 0.0;
    rm3.onLapCompleted(lap);
    rm3.updateCarsRealTimePositions(1.0f); // a frame: car 1 (a lap) ahead
    int ended = 0;
    rm3.evOnSessionEnd.push_back([&](const app::RaceManager::OnSessionEndEvent&) { ++ended; });
    rm3.finalizeCurrentSession();
    CHECK(cars3.retired[0] && ended == 1);
    const auto ev = rm3.getSessionHistory(0);
    CHECK(!ev.result.positions.empty() && ev.result.positions[0] == 1);
    CHECK(rm3.leaderboardHistory[0].size() == ev.result.positions.size());

    // A retirement is announced once (before the race is over).
    app::RaceManager rm2({race}, [&] { return now; }, [&] { return now; }, nullptr, nullptr);
    rm2.systemMessage = rm.systemMessage;
    rm2.driverName = rm.driverName;
    FakeCars cars2;
    rm2.attachCars(&cars2, 2, now);
    rm2.setCurrentSession(0);
    rm2.currentSession.startTime = now + 1.0; // not started: no invalid-state check
    cars2.infos[0].physicsIsRetired = true;
    rm2.update(0.01f);
    rm2.update(0.01f);
    CHECK(messages.size() == 1 && messages[0] == "Retired: Driver 0 : Ann");

    // AUTOFLIP_RECOVERY on: a car on fewer than two loaded tyres for 5 s
    // goes to the pits; dt is clamped to 0.5.
    rm2.autoflipRecovery = 1.0f;
    cars2.load[1] = 1;
    for (int i = 0; i < 9; ++i) rm2.resetInvalidStateCarsToPits(1.0f);
    CHECK(cars2.spawned[1].empty() && rm2.carsRaceStatus[1].invalidStateTimer == 4.5f);
    rm2.resetInvalidStateCarsToPits(1.0f);
    CHECK(cars2.spawned[1] == "PIT" && rm2.carsRaceStatus[1].invalidStateTimer == 0.0f);

    // getRaceText, a lap race (no translations loaded: acTranslate gives the key).
    {
        app::Session lapRace;
        lapRace.sessionType = app::SessionType::Race;
        lapRace.laps = 5;
        app::RaceManager r({lapRace}, [&] { return now; }, [&] { return now; }, nullptr, nullptr);
        FakeCars c;
        r.attachCars(&c, 2, now);
        r.setCurrentSession(0);
        r.currentSession.startTime = now + 20000.0; // 20 s to the start: the countdown
        CHECK(r.getRaceText() == "0:20");
        r.currentSession.startTime = now - 1.0;
        CHECK(r.getRaceText() == "1 / 5 ");
        r.currentSession.leaderCompletedLaps = 4;
        CHECK(r.getRaceText() == "LEADER IS ON FINAL LAP");
        r.currentSession.leaderCompletedLaps = 5;
        CHECK(r.getRaceText() == "FINAL LAP"); // car 0 has 0 laps
        // The pit window open offline: the end lap 0 − leader − 2, unsigned.
        r.currentSession.leaderCompletedLaps = 0;
        r.pitWindowStartTime = 1.0f;
        CHECK(r.getRaceText() == "1 / 5   -  PIT OPEN (4294967294L)");
        c.wasInPitlaneValue = true;
        CHECK(r.getRaceText() == "1 / 5 ");
    }
    // getRaceText, a timed race.
    {
        app::Session timed;
        timed.sessionType = app::SessionType::Race;
        timed.isTimedRace = true;
        timed.durationMinutes = 1.0f;
        app::RaceManager r({timed}, [&] { return now; }, [&] { return now; }, nullptr, nullptr);
        r.setCurrentSession(0);
        r.currentSession.startTime = now - 5000.0;
        CHECK(r.getRaceText() == "0:55");
        r.currentSession.startTime = now; // not before the clock: ""
        CHECK(r.getRaceText().empty());
        r.currentSession.startTime = now - 61000.0; // the time is up
        CHECK(r.getRaceText().empty());
    }
    // getPracticeQualifyText.
    {
        app::Session practice;
        practice.durationMinutes = 1.0f;
        app::RaceManager r({practice}, [&] { return now; }, [&] { return now; }, nullptr, nullptr);
        r.setCurrentSession(0);
        r.currentSession.startTime = now - 30000.0;
        CHECK(r.getPracticeQualifyText() == "0:30");
        r.currentSession.startTime = now - 70000.0;
        CHECK(r.getPracticeQualifyText() == "PRACTICE OVER");
        r.currentSession.durationMinutes = 0.0f; // an endless practice
        CHECK(r.getPracticeQualifyText().empty());
        r.currentSession.sessionType = app::SessionType::Qualify;
        CHECK(r.getPracticeQualifyText() == "OVERTIME"); // car 0 not finished
    }
    // renderHUD: a finished qualify in the pit waits for the others.
    {
        app::Session q;
        q.sessionType = app::SessionType::Qualify;
        app::RaceManager r({q}, [&] { return now; }, [&] { return now; }, nullptr, nullptr);
        FakeCars c;
        r.attachCars(&c, 2, now);
        r.setCurrentSession(0);
        c.inPit[0] = true;
        r.setHasCompletedFlag(0, true);
        app::RaceManager::HudState st;
        st.screenWidth = 1921; // (float)(1921 / 2) = 960
        ui::DrawList out;
        r.renderHUD(st, out);
        CHECK(out.size() == 1 && out[0].text == "Qualify finished waiting for 1 cars" && out[0].x0 == 960.0f &&
              out[0].y0 == 90.0f && out[0].size == 24.0f && out[0].align == ui::Align::Center);
        st.escMenuVisible = true;
        out.clear();
        r.renderHUD(st, out);
        CHECK(out.empty());
    }
    return CHECK_RESULT();
}
