// RaceTimingServices (onSectorSplit 0x140145940, onLapCompleted
// 0x140145300, resetCurrentLaps 0x140145d30) and the graphics page's lap
// fields (SharedMemoryWriter::update 0x140186230) on lap3's events — the
// original's page over that lap (docs/research/06-driven-case.md, "Lap
// timing"): before the sector line completedLaps 0, currentSectorIndex 0,
// lastSectorTime 0; after it 0, 1, 119209; after the lap 1, 0, 60034.

#include "check.h"
#include "race_timing_services.h"

using namespace oac;

int main() {
    app::RaceTimingServices rts(1, 0.0);
    rts.resetCurrentLaps(2); // magione: two sector positions
    auto f = app::pageLapFields(rts, 0);
    CHECK(f.completedLaps == 0 && f.currentSectorIndex == 0 && f.lastSectorTime == 0);

    physics::OnSectorSplitEvent s;
    s.carIndex = 0;
    s.sectorIndex = 0;
    s.sectorTime = 119209;
    rts.onSectorSplit(s);
    f = app::pageLapFields(rts, 0);
    CHECK(f.completedLaps == 0 && f.currentSectorIndex == 1 && f.lastSectorTime == 119209);
    CHECK(rts.bestSplits[0] == 119209);

    physics::OnLapCompletedEvent lap;
    lap.carIndex = 0;
    lap.lapTime = 179243;
    lap.lapCount = 1;
    lap.splits = {119209, 60034};
    lap.isValid = true;
    rts.onLapCompleted(lap, "SM", 2);
    f = app::pageLapFields(rts, 0);
    CHECK(f.completedLaps == 1 && f.currentSectorIndex == 0 && f.lastSectorTime == 60034);
    const app::Lap last = rts.getLastLap(0);
    CHECK(last.time == 179243 && last.splits.size() == 2 && last.splits[1] == 60034 && last.isValid);
    CHECK(rts.getBestLap(0).time == 179243 && rts.globalBestlap == 179243 && rts.bestSplits[1] == 60034);

    // An invalid lap (the transponder's valid flag false) is not recorded.
    lap.isValid = false;
    lap.lapTime = 170000;
    rts.onLapCompleted(lap, "SM", 2);
    CHECK(rts.getLapCount(0) == 1);

    // Without resetCurrentLaps (bestSplits empty) a lap has no splits.
    app::RaceTimingServices bare(1, 0.0);
    lap.isValid = true;
    bare.onLapCompleted(lap, "SM", 2);
    CHECK(bare.getLapCount(0) == 1 && bare.getLastLap(0).splits.empty());
    // The session over for this car: the lap is ignored.
    bare.setHasCompletedFlag(0, true);
    bare.onLapCompleted(lap, "SM", 2);
    CHECK(bare.getLapCount(0) == 1);
    return CHECK_RESULT();
}
