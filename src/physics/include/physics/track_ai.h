#pragma once

// The AI side of Track (acs.pdb 0x148) the physics reads: the best-lap
// spline (Track::aiSplineRecorder → AISplineRecorder::bestLapSpline +0xf0,
// `getBestLapSpline` 0x1402951a0) and startingBounds (+0x98). Track::
// initAISpline (0x1402782a0, from TrackAvatar::initPhysics at 0x1401ca5d4)
// makes the recorder — its ctor (0x140293bf0) calls AISplineRecorder::load
// (content/tracks/<track>[/<layout>]/ai/fast_lane.ai into bestLapSpline;
// the pit lane, the side splines and the hints are not ported) — then
// initStartingBounds.

#include "kscommon/ini_reader.h"
#include "core/spline.h"
#include "physics/ai_spline.h"

#include <vector>

namespace oac::physics {

struct TrackAI {
    AISpline bestLapSpline;                            // AISplineRecorder +0xf0
    std::vector<core::SplineIndexBound> startingBounds; // Track +0x98
};

// Track::initStartingBounds (0x140278790): cleared; `<dataFolder>/data/
// starting_bounds.ini` when it opens — "Loading bounds, pcount: %d" with the
// best-lap spline's point count n — for k = 0, 1, … while [BOUND_k] exists:
// {(u32)(int64)(MIN · (float)n), (u32)(int64)(MAX · (float)n)}. In the
// install only ks_monza66/full has the file.
void initStartingBounds(TrackAI& ai, const ks::INIReader* startingBoundsIni);

} // namespace oac::physics
