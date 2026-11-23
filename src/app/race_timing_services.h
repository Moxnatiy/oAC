#pragma once

// RaceTimingServices (acs.pdb 0xc0) and LapDB (0xb0) — the game thread's
// record of every car's laps and splits, fed by the transponder's events
// once CarAvatar::updateFromChannels (0x1400dd390) has moved them off the
// physics thread (docs/functions/acs.md, "Lap records"). The graphics
// page's completedLaps, currentSectorIndex and lastSectorTime come from
// here (SharedMemoryWriter::update, through RaceManager's getters).
//
// Not ported: shutdown (the results). The cars are given by index; what
// the services read of a CarAvatar comes through RaceCarInfo.

#include "physics/time_transponder.h"

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace oac::app {

// Lap (acs.pdb 0x48).
struct Lap {
    std::uint32_t time = 0;            // 0x0
    std::vector<std::uint32_t> splits; // 0x8
    std::uint32_t cuts = 0;            // 0x20
    bool isValid = false;              // 0x24
    std::string compound;              // 0x28: CarAvatar::getCurrentCompoundShortName
};

// What the lap records and RaceManager read of a car (CarAvatar fields and
// calls), filled by the app from its car objects.
struct RaceCarInfo {
    bool isBlackFlagged = false;     // CarAvatar::isBlackFlagged (+0x1000)
    int startSpawnIndex = 0;         // CarAvatar::getSpawnPositionIndex("START")
    bool isInPit = false;            // CarAvatar::isInPit (0x1400d8bd0)
    std::uint32_t physicsLapCount = 0; // physicsState.lapCount
    std::uint32_t physicsBestLap = 0;  // physicsState.bestLap
    std::uint32_t physicsLastLap = 0;  // physicsState.lastLap
    bool physicsIsRetired = false;     // physicsState.isRetired (CarAvatar +0xa0c)
    // isRaceOver's last test reads a float at CarAvatar +0x1278, where
    // acs.pdb has `bool isHeatChargingBatteries` and padding: what it holds
    // is not established; 0 here (the bool false, the padding 0).
    float raceOverField1278 = 0.0f;
    std::string compoundShortName;   // CarAvatar::getCurrentCompoundShortName
};

// LeaderboardEntry (acs.pdb 0x20).
struct LeaderboardEntry {
    int carIndex = -1;                // 0x0: CarAvatar*
    double totalTime = 0.0;           // 0x8
    double bestLap = 0.0;             // 0x10
    int laps = 0;                     // 0x18
    bool isRaceMode = false;          // 0x1c
    bool isBlackFlagged = false;      // 0x1d
    bool hasCompletedLastLap = false; // 0x1e
    int startSpawnIndex = 0;          // ours: the car's START index, for operator<
    // operator< (0x140144130): `other` black-flagged → false; not a race:
    // both best laps > 0 → this < other; else other's 0 → true, else false;
    // a race: more laps first; equal laps of 0 → the START spawn index;
    // else the smaller total time.
    bool operator<(const LeaderboardEntry& other) const;
};

// LapDB (acs.pdb 0xb0).
struct LapDB {
    // LapDB::LapDB(car) (0x140143bb0): empty, the car, lastLapStartTime =
    // (u32)(int64)ksGetTime(), totalTime 0, bestLapSplit 0.
    LapDB(int carIndex, double now);
    // LapDB::reset (0x140145bb0): lastLapStartTime = now, totalTime 0,
    // bestLapSplit 0, bestLap cleared, currentSplits, personalBestSplits and
    // laps emptied, hasCompletedLastLap false.
    void reset(double now);

    double totalTime = 0.0;                        // 0x0
    std::vector<Lap> laps;                         // 0x8
    Lap bestLap;                                   // 0x20
    int carIndex = 0;                              // 0x68: CarAvatar* — its index here
    std::uint32_t lastLapStartTime = 0;            // 0x70
    std::vector<std::uint32_t> currentSplits;      // 0x78
    std::vector<std::uint32_t> personalBestSplits; // 0x90
    int bestLapSplit = 0;                          // 0xa8
    bool hasCompletedLastLap = false;              // 0xac
};

class RaceTimingServices {
public:
    // The ctor (0x140143c60): GameObject "RACE_TIMING_SERVICE", a handler
    // on the Sim's evOnNewSession, a LapDB per car (getLapDB) with a
    // handler on its CarAvatar::evOnSectorSplit, updateLeaderboard (not
    // ported). `now` is ksGetTime().
    // `cars`: what is read of car i; `isRace`: RaceManager::
    // getCurrentSession().sessionType == Race (updateLeaderboard).
    RaceTimingServices(int carCount, double now, std::function<RaceCarInfo(int)> cars = {},
                       std::function<bool()> isRace = {});

    // getLapDB(car) (0x140144dc0): the car's LapDB, made on first use; an
    // invalid car → "RaceTimingServices CRITICAL ERROR! INVALID GUID CAR
    // REQUESTED" and ksGenerateCrash (here: the error printed, null).
    LapDB* getLapDB(int carIndex);

    // onLapCompleted(ev) (0x140145300), from RaceManager::onLapCompleted.
    // `compound` is the car's CarAvatar::getCurrentCompoundShortName,
    // `sectorCount` the track's sectorsNormalizedPositions count.
    void onLapCompleted(const physics::OnLapCompletedEvent& ev, const std::string& compound, int sectorCount);
    // onSectorSplit(ev) (0x140145940), the CarAvatar::evOnSectorSplit handler
    // (lambda f13f7862, 0x1401443f0).
    void onSectorSplit(const physics::OnSectorSplitEvent& ev);
    // onNewSession (0x140145870; the Sim's evOnNewSession handler, lambda
    // 1b680363): every LapDB reset, then the list emptied (the LapDBs are not
    // freed) and one made again per car; updateLeaderboard (not ported).
    void onNewSession(double now);
    // resetCurrentLaps (0x140145d30; RaceManager::resetCurrentLaps, from
    // initOffline's end and setCurrentSession): bestSplits = sectorCount
    // zeros, globalBestlap 0; per car personalBestSplits = sectorCount
    // zeros and currentSplits emptied.
    void resetCurrentLaps(int sectorCount);

    // The getters RaceManager's offline branch calls.
    std::vector<std::uint32_t> getCurrentLapSplits(int carIndex);   // 0x140144d10: currentSplits
    int getLapCount(int carIndex);                                  // 0x140144d80: laps.size()
    Lap getLastLap(int carIndex);                                   // 0x140144f50: the last, or an empty Lap
    Lap getBestLap(int carIndex);                                   // 0x140144bd0: bestLap
    bool getHasCompletedFlag(int carIndex);                         // 0x140144d30
    void setHasCompletedFlag(int carIndex, bool v);                 // 0x140145f30
    // getBestSplit(i, global, car) (0x140144c00): i below the track's sector
    // count — global → bestSplits[i], else the car's personalBestSplits[i]
    // (each when in range); otherwise 0.
    std::uint32_t getBestSplit(int i, bool global, int carIndex, int sectorCount);
    // getInstanceBestTime (0x140144d50): instanceBestTimes[car].time (the
    // map's operator[]: a missing car is inserted with an empty Lap).
    int getInstanceBestTime(int carIndex) { return static_cast<int>(instanceBestTimes[carIndex].time); }
    std::vector<Lap> getLaps(int carIndex);                         // 0x140144f20
    // getLastSplit(car, i) (0x140144fd0): the last lap's split i, 0 without
    // laps or out of range.
    std::uint32_t getLastSplit(int carIndex, int i);
    // getSplit(car, i) (0x140145210): currentSplits[i], 0 out of range;
    // getSplit(car) (0x140145250): bestLapSplit.
    std::uint32_t getSplit(int carIndex, int i);
    int getSplit(int carIndex);
    double getTotalTime(int carIndex);                              // 0x140145270
    // isBestSplit(i, t, global, car) (0x140145290): t 0 → false; else t ==
    // bestSplits[i] (global) or the car's personalBestSplits[i].
    bool isBestSplit(int i, int t, bool global, int carIndex);
    // update(dt) (0x140146650): the leaderboard emptied, then (falling into)
    // updateLeaderboard (0x140146660): an entry per LapDB appended — car,
    // totalTime, (double)bestLap.time, laps, the session a race, the car's
    // isBlackFlagged, hasCompletedLastLap — and the whole sorted
    // (std::_Sort, MSVC 2013's: unstable — ours is libc++'s std::sort; the
    // order of equal entries is not measured). updateLeaderboard alone
    // (the ctor, onLapCompleted, onNewSession) appends without emptying.
    void update();
    void updateLeaderboard();
    std::vector<LeaderboardEntry> getLeaderboard() const { return leaderboard_; } // 0x1401451e0
    // getCarLeaderboardPosition (0x140144ce0): 1-based place, −1 absent.
    int getCarLeaderboardPosition(int carIndex) const;

    std::uint32_t globalBestlap = 0;                // 0xb8
    std::vector<std::uint32_t> bestSplits;          // 0xa0
    std::map<int, Lap> instanceBestTimes;           // 0x90 (CarAvatar* → Lap)

private:
    int carCount_ = 0;
    double now_ = 0.0;
    std::function<RaceCarInfo(int)> cars_;
    std::function<bool()> isRace_;
    std::vector<LeaderboardEntry> leaderboard_;     // 0x70
    std::vector<LapDB*> lapDBs_;                    // 0x58 (owned below; the original leaks them on a new session)
    std::vector<std::unique_ptr<LapDB>> owned_;
};

// What SharedMemoryWriter::update (0x140186230) writes into the graphics
// page from the lap records, offline (RaceManager's getters with no
// ACClient): completedLaps (0x84) = getLapCount; currentSectorIndex (0xa4)
// = the current lap's split count; lastSectorTime (0xa8) = its last split,
// or — with none — the last lap's last split (0 without a last lap or
// splits). iCurrentTime, iLastTime, iBestTime come from the car's physics
// state (the transponder's t, lastLap, bestLap), not from here.
struct PageLapFields {
    int completedLaps = 0;
    int currentSectorIndex = 0;
    std::uint32_t lastSectorTime = 0;
};
PageLapFields pageLapFields(RaceTimingServices& rts, int carIndex);

} // namespace oac::app
