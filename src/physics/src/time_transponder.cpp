#include "physics/time_transponder.h"

#include <cstdio>

namespace oac::physics {

namespace {

constexpr int kSessionRace = 3; // SessionType::Race (acs.pdb enum)

} // namespace

// TimeTransponder::init (0x1402907c0): the counters cleared, isOpenTrack =
// the track's isOpen; status resized to the track's timing lines
// (value-initialised: invalid, OutOfRange, 0), the three split vectors to
// the same count with 0. finishLinePassed and wasLastLapValid false;
// isFirstLapArmed, extInvalid, openTrackState left as Car::Car set them.
void TimeTransponder::init(const TrackTiming& track) {
    t = 0;
    lastLap = 0;
    bestLap = 0;
    lapCount = 0;
    cuts = 0;
    finishLinePassed = false;
    wasLastLapValid = false;
    isOpenTrack = track.isOpen;
    status.resize(track.timeLines.size());
    lastLapSplits.resize(status.size(), 0);
    bestLapSplits.resize(status.size(), 0);
    currentSplits.resize(status.size(), 0);
}

// TimeTransponder::step (0x1402911f0).
void TimeTransponder::step(const TrackTiming& track, const TimeTransponderInputs& in) {
    finishLinePassed = false;
    int i = 0;
    for (const TimeLine& line : track.timeLines) {
        const TimeLineCheck response = line.check(in.tyre0WorldPosition);
        TimeLineStatus& st = status.at(static_cast<std::size_t>(i)); // getStatus (0x1402906e0) crashes out of range
        if (response == TimeLineCheck::PositiveSide && st.lastResponse == TimeLineCheck::NegativeSide) {
            if (!isOpenTrack) {
                if (line.type == TimeLineType::Default) {
                    onTimeLinePassed(i, i == 0, in);
                    const bool valid = wasLastLapValid && isValid();
                    if (i == 0) lap(valid, in);
                    else split(i - 1, in);
                }
            } else if (line.type == TimeLineType::ABStart) {
                openTrackState = OpenTrackTimeState::Started;
                cuts = 0;
                t = 0;
                extInvalid = false;
            } else if (line.type == TimeLineType::ABFinish) {
                onTimeLinePassed(i, true, in);
                lap(true, in);
                openTrackState = OpenTrackTimeState::NotStarted;
            }
        }
        ++i;
        st.lastResponse = response; // after lap(), which cleared every status
    }
    // The clock runs 3 ms a step (the double 3.0 at 0x1404c80e8, added to t
    // and truncated through a 64-bit integer, 0x140291399) except in a race before
    // its start; an open track not started keeps it at 0.
    if (in.sessionType != kSessionRace || in.sessionStartTimeMS - in.physicsTime <= 0.0) {
        t = static_cast<std::uint32_t>(static_cast<std::int64_t>(static_cast<double>(t) + 3.0));
        if (isOpenTrack && openTrackState == OpenTrackTimeState::NotStarted) {
            cuts = 0;
            t = 0;
        }
    }
}

// TimeTransponder::onTimeLinePassed(index, isFinish) (0x140290c20).
void TimeTransponder::onTimeLinePassed(int index, bool isFinish, const TimeTransponderInputs& in) {
    const auto k = static_cast<std::size_t>(index);
    status[k].isValid = true;
    // PhysicsEngine::getOddTimeOffset (0x140263a90): (double)(stepCounter % 3).
    const double odd = static_cast<double>(in.stepCounter % 3u);
    const auto time = static_cast<std::uint32_t>(static_cast<std::int64_t>(odd + static_cast<double>(t)));
    status[k].lastTime = time;
    if (isFinish) {
        if (!(in.penaltyTime <= 0.0)) {
            // Car::setBlackFlag(true, eCut): not ported.
            invalidate();
            return;
        }
        // PenaltyManager::checkBlackFlag → setBlackFlag(true, eJumpStart),
        // invalidate: not ported (the penalty manager), taken as false.
        finishLinePassed = true;
        if (isValid()) {
            wasLastLapValid = true;
            // `t`, not the lap's time, is compared (CMP [t], bestLap; JC at 0x140290d00).
            if (t < bestLap || bestLap == 0) bestLap = time;
            lapCount = lapCount + 1;
            lastLap = time;
            // The splits: the first is line 1's time; each next the time
            // from its line to the following one, the last to the finish.
            const std::size_t n = lastLapSplits.size();
            for (std::size_t s = 0; s < n; ++s) {
                if (s == 0) {
                    // status[1].lastTime: past the end with a single line
                    // (the original reads the next 4 bytes; not measured).
                    lastLapSplits[0] = status.size() > 1 ? status[1].lastTime : 0u;
                } else {
                    const std::uint32_t to = s == n - 1 ? status[0].lastTime : status[s + 1].lastTime;
                    lastLapSplits[s] = to - status[s].lastTime;
                }
            }
            t = 0;
        } else {
            wasLastLapValid = false;
            if (lapCount == 0 && isFirstLapArmed) {
                t = 0;
                cuts = 0;
                // Kers::reset, ERS::reset when present: not ported.
            }
        }
        extInvalid = false;
        // PenaltyManager::decreasePitPenaltyLaps(lastLap != 0): not ported.
    } else if (index == 1) {
        currentSplits[0] = status[1].lastTime;
    } else {
        currentSplits[k - 1] = status[k].lastTime - status[k - 1].lastTime;
    }
}

// TimeTransponder::lap(valid) (0x140290a50): nothing before the first
// valid lap (lastLap 0); otherwise prints, fires evOnLapCompleted with the
// last valid lap's time and splits, clears every line's status and the cuts.
void TimeTransponder::lap(bool valid, const TimeTransponderInputs& in) {
    if (lastLap == 0) return;
    std::printf("LAP VALID: %d CUTS:%d, COUNT: %u\n", valid ? 1 : 0, cuts, lapCount);
    OnLapCompletedEvent ev;
    ev.carIndex = in.physicsGUID;
    ev.lapTime = lastLap;
    ev.lapCount = lapCount;
    ev.splits = lastLapSplits; // getLastLapSplits (0x1402906b0): a copy
    ev.eventTime = in.physicsTime;
    ev.isValid = valid;
    ev.cuts = cuts;
    for (const auto& h : evOnLapCompleted) h(ev);
    for (TimeLineStatus& st : status) st = TimeLineStatus{};
    cuts = 0;
}

// TimeTransponder::split(index) (0x140291150): evOnSectorSplit with the
// sector's time from currentSplits.
void TimeTransponder::split(int index, const TimeTransponderInputs& in) {
    OnSectorSplitEvent ev;
    ev.carIndex = in.physicsGUID;
    ev.sectorIndex = static_cast<std::uint32_t>(index);
    ev.sectorTime = currentSplits[static_cast<std::size_t>(index)];
    ev.cuts = static_cast<std::uint32_t>(cuts);
    for (const auto& h : evOnSectorSplit) h(ev);
}

// TimeTransponder::reset (0x140290e60): counters, cuts, extInvalid; every
// status invalid / OutOfRange / 0; bestLapSplits and lastLapSplits zeroed;
// openTrackState NotStarted. currentSplits, finishLinePassed,
// wasLastLapValid and isFirstLapArmed are kept.
void TimeTransponder::reset() {
    t = 0;
    lastLap = 0;
    bestLap = 0;
    lapCount = 0;
    cuts = 0;
    extInvalid = false;
    for (TimeLineStatus& st : status) st = TimeLineStatus{};
    for (auto& v : bestLapSplits) v = 0;
    for (auto& v : lastLapSplits) v = 0;
    openTrackState = OpenTrackTimeState::NotStarted;
}

// TimeTransponder::invalidate (0x1402908f0): every status invalid /
// OutOfRange / 0, currentSplits zeroed.
void TimeTransponder::invalidate() {
    for (TimeLineStatus& st : status) st = TimeLineStatus{};
    for (auto& v : currentSplits) v = 0;
}

// TimeTransponder::isValid (0x140290980): an open track is always valid;
// otherwise every line passed since the last clear, at least one line, and
// no external invalidation.
bool TimeTransponder::isValid() const {
    if (isOpenTrack) return true;
    for (const TimeLineStatus& st : status)
        if (!st.isValid) return false;
    return !status.empty() && !extInvalid;
}

} // namespace oac::physics
