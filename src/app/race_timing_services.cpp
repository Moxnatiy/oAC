#include "race_timing_services.h"

#include <cstdio>

namespace oac::app {

LapDB::LapDB(int car, double now)
    : carIndex(car), lastLapStartTime(static_cast<std::uint32_t>(static_cast<std::int64_t>(now))) {}

void LapDB::reset(double now) {
    lastLapStartTime = static_cast<std::uint32_t>(static_cast<std::int64_t>(now));
    totalTime = 0.0;
    bestLapSplit = 0;
    bestLap = Lap{};
    currentSplits.clear();
    personalBestSplits.clear();
    laps.clear();
    hasCompletedLastLap = false;
}

RaceTimingServices::RaceTimingServices(int carCount, double now) : carCount_(carCount), now_(now) {
    for (int i = 0; i < carCount; ++i) getLapDB(i);
}

LapDB* RaceTimingServices::getLapDB(int carIndex) {
    if (carIndex < 0 || carIndex >= carCount_) {
        std::printf("Kunos Simulazioni: CRITICAL ERROR\nRaceTimingServices CRITICAL ERROR! INVALID GUID CAR REQUESTED\n");
        return nullptr;
    }
    for (LapDB* db : lapDBs_)
        if (db->carIndex == carIndex) return db;
    owned_.push_back(std::make_unique<LapDB>(carIndex, now_));
    lapDBs_.push_back(owned_.back().get());
    return lapDBs_.back();
}

// RaceTimingServices::onLapCompleted (0x140145300).
void RaceTimingServices::onLapCompleted(const physics::OnLapCompletedEvent& ev, const std::string& compound,
                                        int sectorCount) {
    if (!ev.isValid) return; // an invalid lap is not recorded at all
    LapDB* db = getLapDB(static_cast<int>(ev.carIndex));
    if (!db) return;
    if (db->hasCompletedLastLap) {
        std::printf("Ignoring lap %d from car %d because the session is over\n", static_cast<int>(db->laps.size()) + 1,
                    static_cast<int>(ev.carIndex));
        return;
    }
    Lap lap;
    lap.time = ev.lapTime;
    lap.cuts = static_cast<std::uint32_t>(ev.cuts);
    lap.isValid = ev.cuts == 0;
    lap.compound = compound;
    // The splits only while bestSplits is sized (resetCurrentLaps): the last
    // sector = lapTime − the sum of the ones before it (sectorCount − 1 of
    // them, as int sums into the pushed 0).
    if (!bestSplits.empty()) {
        db->currentSplits.push_back(0);
        for (int k = 0; k < sectorCount - 1; ++k)
            db->currentSplits.back() = db->currentSplits.back() + db->currentSplits[static_cast<std::size_t>(k)];
        db->currentSplits.back() = ev.lapTime - db->currentSplits.back();
        if (lap.isValid) {
            const std::uint32_t last = db->currentSplits.back();
            if (bestSplits.back() == 0 || last < bestSplits.back()) {
                bestSplits.back() = last;
                db->personalBestSplits.back() = last;
            } else if (db->personalBestSplits.back() == 0 || last < db->personalBestSplits.back()) {
                db->personalBestSplits.back() = last;
            }
        }
        lap.splits = db->currentSplits;
    }
    db->bestLapSplit = static_cast<int>(ev.lapTime - db->bestLap.time);
    db->laps.push_back(lap);
    db->totalTime = static_cast<double>(ev.lapTime) + db->totalTime;
    if (ev.cuts == 0) {
        if (db->bestLap.time == 0 || lap.time < db->bestLap.time) {
            db->bestLap.time = lap.time;
            db->bestLap.splits = lap.splits;
            db->bestLap.cuts = lap.cuts;
            db->bestLap.isValid = lap.isValid;
            db->bestLap.compound = lap.compound;
            if (globalBestlap == 0 || lap.time < globalBestlap) globalBestlap = lap.time;
        }
        // instanceBestTimes[car]: kept when it holds a time ≤ this one.
        Lap& inst = instanceBestTimes[static_cast<int>(ev.carIndex)];
        if (inst.time == 0 || lap.time < inst.time) {
            inst.time = lap.time;
            inst.splits = lap.splits;
            inst.cuts = lap.cuts;
            inst.isValid = lap.isValid;
            inst.compound = lap.compound;
        }
    }
    db->currentSplits.clear();
    db->lastLapStartTime = static_cast<std::uint32_t>(static_cast<std::int64_t>(ev.eventTime));
    // updateLeaderboard: not ported.
}

// RaceTimingServices::onSectorSplit (0x140145940).
void RaceTimingServices::onSectorSplit(const physics::OnSectorSplitEvent& ev) {
    LapDB* db = getLapDB(static_cast<int>(ev.carIndex));
    if (!db) return;
    auto& cur = db->currentSplits;
    const std::size_t i = ev.sectorIndex;
    if (i < cur.size()) {
        cur[i] = ev.sectorTime;
    } else {
        while (cur.size() != i) cur.push_back(0); // the missing sectors as 0
        cur.push_back(ev.sectorTime);
    }
    if (!bestSplits.empty() && ev.cuts == 0) {
        const std::uint32_t t = cur[i];
        if (bestSplits[i] == 0 || t < bestSplits[i]) {
            bestSplits[i] = t;
            db->personalBestSplits[i] = t;
        } else if (db->personalBestSplits[i] == 0 || t < db->personalBestSplits[i]) {
            db->personalBestSplits[i] = t;
        }
    }
}

void RaceTimingServices::onNewSession(double now) {
    now_ = now;
    for (LapDB* db : lapDBs_) db->reset(now);
    lapDBs_.clear();
    for (int i = 0; i < carCount_; ++i) getLapDB(i);
}

void RaceTimingServices::resetCurrentLaps(int sectorCount) {
    bestSplits.assign(static_cast<std::size_t>(sectorCount), 0);
    globalBestlap = 0;
    for (int i = 0; i < carCount_; ++i) {
        LapDB* db = getLapDB(i);
        db->personalBestSplits.assign(static_cast<std::size_t>(sectorCount), 0);
        db->currentSplits.clear();
    }
}

std::vector<std::uint32_t> RaceTimingServices::getCurrentLapSplits(int carIndex) {
    const LapDB* db = getLapDB(carIndex);
    return db ? db->currentSplits : std::vector<std::uint32_t>{};
}

int RaceTimingServices::getLapCount(int carIndex) {
    const LapDB* db = getLapDB(carIndex);
    return db ? static_cast<int>(db->laps.size()) : 0;
}

Lap RaceTimingServices::getLastLap(int carIndex) {
    const LapDB* db = getLapDB(carIndex);
    if (!db || db->laps.empty()) return Lap{};
    return db->laps.back();
}

Lap RaceTimingServices::getBestLap(int carIndex) {
    const LapDB* db = getLapDB(carIndex);
    return db ? db->bestLap : Lap{};
}

bool RaceTimingServices::getHasCompletedFlag(int carIndex) {
    const LapDB* db = getLapDB(carIndex);
    return db && db->hasCompletedLastLap;
}

void RaceTimingServices::setHasCompletedFlag(int carIndex, bool v) {
    if (LapDB* db = getLapDB(carIndex)) db->hasCompletedLastLap = v;
}

PageLapFields pageLapFields(RaceTimingServices& rts, int carIndex) {
    PageLapFields f;
    f.completedLaps = rts.getLapCount(carIndex);
    const auto cur = rts.getCurrentLapSplits(carIndex);
    if (cur.empty()) {
        const Lap last = rts.getLastLap(carIndex);
        f.lastSectorTime = (last.time == 0 || last.splits.empty()) ? 0u : last.splits.back();
    } else {
        f.lastSectorTime = cur.back();
    }
    f.currentSectorIndex = static_cast<int>(cur.size());
    return f;
}

} // namespace oac::app
