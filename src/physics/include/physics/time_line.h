#pragma once

// The track's timing lines: TimeLine (acs.pdb class, 0x38) and the part of
// Track (acs.pdb 0x148) that holds them — timeLines (+0x28), isOpen (+0x88),
// sectorsNormalizedPositions (+0x130) — filled by TrackAvatar::initTimeLines
// through Track::addTimeLine (docs/functions/ksPhysicsAC.md, "Lap timing").

#include "core/math.h"
#include "physics/ai_spline.h"

#include <vector>

namespace oac::physics {

// TimeLineType (acs.pdb enum).
enum class TimeLineType : int { Default = 0, ABStart = 1, ABFinish = 2 };
// eTimeLineCheckResponse (acs.pdb enum).
enum class TimeLineCheck : int { OutOfRange = 0, NegativeSide = 1, PositiveSide = 2 };

class TimeLine {
public:
    // TimeLine::TimeLine(p0, p1, id, type) (0x1402cadb0): both points with
    // y = 0; length = the squared distance between them; planeNormal = the
    // normalised direction crossed with the up axis.
    TimeLine(const core::vec3f& p0, const core::vec3f& p1, int id, TimeLineType type);

    // TimeLine::check(p) (0x1402caef0).
    TimeLineCheck check(const core::vec3f& p) const;

    TimeLineType type = TimeLineType::Default; // 0x8
    core::vec3f points[2]{};                   // 0xc
    int id = 0;                                // 0x24
    float length = 0.0f;                       // 0x28: the squared length
    core::vec3f planeNormal{};                 // 0x2c
};

struct TrackTiming {
    // Track::addTimeLine(p0, p1, type) (0x140278040): a TimeLine with id =
    // the count so far, appended; ABStart and ABFinish set isOpen; any
    // other type also records the line's midpoint ((p1 + p0) · 0.5f per
    // axis) on the best-lap spline (worldToSpline(mid, −1)) in
    // sectorsNormalizedPositions.
    void addTimeLine(const core::vec3f& p0, const core::vec3f& p1, TimeLineType type, const AISpline& bestLapSpline);
    // Track::getSector(npos) (0x140278220).
    int getSector(float npos) const;

    std::vector<TimeLine> timeLines;               // Track +0x28
    bool isOpen = false;                           // Track +0x88
    std::vector<float> sectorsNormalizedPositions; // Track +0x130
};

} // namespace oac::physics
