// TimeLine (0x1402cadb0, check 0x1402caef0) and TimeTransponder (step
// 0x1402911f0, onTimeLinePassed 0x140290c20, lap 0x140290a50, split
// 0x140291150) on a synthetic two-line track: the side test, the 3 ms clock,
// stepCounter % 3 on the crossing time, the splits, the lap event, the
// first (invalid) crossing, and a race's frozen clock before its start.

#include "check.h"
#include "physics/time_transponder.h"

#include <vector>

using namespace oac::physics;

int main() {
    // A line from (0, 5, −5) to (0, 7, 5): y dropped, squared length 100,
    // normal = (0,0,−1)·… → (dy·0 − dz, …) = (1, 0, 0) for direction (0, 0, −1).
    TimeLine line({0.0f, 5.0f, -5.0f}, {0.0f, 7.0f, 5.0f}, 0, TimeLineType::Default);
    CHECK(line.points[0].y == 0.0f && line.points[1].y == 0.0f);
    CHECK(line.length == 100.0f);
    CHECK(line.planeNormal.x == 1.0f && line.planeNormal.z == 0.0f);
    CHECK(line.check({1.0f, 50.0f, 0.0f}) == TimeLineCheck::PositiveSide); // y is not read
    CHECK(line.check({-1.0f, 0.0f, 0.0f}) == TimeLineCheck::NegativeSide);
    CHECK(line.check({0.0f, 0.0f, 0.0f}) == TimeLineCheck::NegativeSide); // 0 is not > 0
    CHECK(line.check({20.0f, 0.0f, 0.0f}) == TimeLineCheck::OutOfRange);

    // Finish at z = 0 (line 0), a split at x = 100 (line 1); both crossed
    // by moving along +x.
    TrackTiming track;
    const AISpline noSpline; // no points: each sector position 0
    track.addTimeLine({0.0f, 0.0f, -5.0f}, {0.0f, 0.0f, 5.0f}, TimeLineType::Default, noSpline);
    track.addTimeLine({100.0f, 0.0f, -5.0f}, {100.0f, 0.0f, 5.0f}, TimeLineType::Default, noSpline);
    CHECK(track.sectorsNormalizedPositions.size() == 2);
    CHECK(track.timeLines.size() == 2 && track.timeLines[1].id == 1 && !track.isOpen);

    TimeTransponder tt;
    tt.init(track);
    CHECK(tt.status.size() == 2 && tt.lastLapSplits.size() == 2 && tt.currentSplits.size() == 2);
    std::vector<OnLapCompletedEvent> laps;
    std::vector<OnSectorSplitEvent> splits;
    tt.evOnLapCompleted.push_back([&](const OnLapCompletedEvent& e) { laps.push_back(e); });
    tt.evOnSectorSplit.push_back([&](const OnSectorSplitEvent& e) { splits.push_back(e); });

    TimeTransponderInputs in;
    std::uint32_t step = 0;
    auto at = [&](float x) {
        in.tyre0WorldPosition = {x, 0.0f, 0.0f};
        in.stepCounter = ++step;
        tt.step(track, in);
    };
    at(-1.0f);
    CHECK(tt.t == 3); // 3 ms a step outside a race
    // First crossing of the finish: not valid (line 1 never passed), no event,
    // the clock keeps running (no armed first lap).
    at(1.0f);
    CHECK(tt.finishLinePassed && !tt.wasLastLapValid && laps.empty() && tt.t == 6);
    // The split line (step 4: 4 % 3 = 1 ms on top of t = 9).
    at(99.0f);
    at(101.0f);
    CHECK(splits.size() == 1 && splits[0].sectorIndex == 0 && splits[0].sectorTime == 10);
    // Round again: back to the negative side of the finish, then across.
    tt.t = 1000;
    at(-1.0f); // step 5, t 1003
    at(1.0f);  // step 6: 6 % 3 = 0 → lap time 1003
    CHECK(tt.lastLap == 1003 && tt.lapCount == 1 && tt.bestLap == 1003);
    CHECK(tt.lastLapSplits[0] == 10 && tt.lastLapSplits[1] == 1003 - 10);
    CHECK(laps.size() == 1 && laps[0].lapTime == 1003 && laps[0].isValid && laps[0].splits.size() == 2);
    CHECK(tt.t == 3); // reset to 0 on the valid lap, then this step's 3 ms

    // A race before its start: the clock stands.
    TimeTransponder race;
    race.init(track);
    in.sessionType = 3;
    in.sessionStartTimeMS = 5000.0;
    in.physicsTime = 4000.0;
    race.step(track, in);
    CHECK(race.t == 0);
    in.physicsTime = 5000.0;
    race.step(track, in);
    CHECK(race.t == 3);

    // invalidate clears the lines and the current splits, reset the counters.
    tt.invalidate();
    CHECK(!tt.status[0].isValid && tt.currentSplits[0] == 0 && tt.lastLap == 1003);
    tt.reset();
    CHECK(tt.lastLap == 0 && tt.t == 0 && tt.lastLapSplits[1] == 0);
    return CHECK_RESULT();
}
