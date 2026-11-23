#pragma once

// SessionResultProcessor (acs.pdb: `sim`; the static `res`) — a finished
// session's results, the AI cars' laps simulated to the end when the
// session is cut short (docs/functions/acs.md, "loadSessions,
// finalizeCurrentSession, SessionResultProcessor"). Every rand() is the
// main thread's.

#include "core/random.h"
#include "race_timing_services.h"

#include <vector>

namespace oac::app {

class RaceManager;
class IRaceCars;

// SessionResult (acs.pdb 0x78).
struct SessionResult {
    std::vector<std::vector<Lap>> laps; // 0x0: per car
    std::vector<Lap> bestLaps;          // 0x18
    std::vector<int> positions;         // 0x30: guids in order
    std::vector<int> lapCount;          // 0x48
    std::vector<float> total;           // 0x60
};

class SessionResultProcessor {
public:
    SessionResultProcessor(RaceManager& rm, IRaceCars& cars, core::CrtRandom& rng) : rm_(rm), cars_(cars), rng_(rng) {}
    // getCompleteAIResults (0x140166c70): by the session type — practice
    // and qualify processQualifyResults, race processRaceResults, drag
    // processDragResults (not ported: DragMode), others fetchBasicResults.
    SessionResult getCompleteAIResults();
    void fetchBasicResults();     // 0x140166230
    void processQualifyResults(); // 0x140167110
    void processRaceResults();    // 0x140167f30

    // The static `res`: shared by every processor and kept between
    // sessions — fields a path does not empty keep the last session's
    // values, as in the original.
    static inline SessionResult res;

private:
    // getAverageLap (0x140166730) and disqualifyCar (0x140166100).
    Lap getAverageLap(int car);
    void disqualifyCar(int car, std::vector<int>& positions);
    RaceManager& rm_;
    IRaceCars& cars_;
    core::CrtRandom& rng_;
};

// The global `delta` (0x1415197e0): 500.0 in the image.
inline float g_resultDelta = 500.0f;

} // namespace oac::app
