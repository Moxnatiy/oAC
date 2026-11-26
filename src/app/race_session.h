#pragma once

// Session (acs.pdb, 0x70 bytes): one session of the race weekend, as
// RaceManager::initOffline (0x14013a6c0) reads it from race.ini's
// [SESSION_n] sections (docs/functions/acs.md, "The race control screen").
// And timeToWString (0x1400b34c0), the minutes-and-seconds text the race
// control screen prints.

#include "kscommon/ini_reader.h"

#include <string>
#include <vector>

namespace oac::app {

// SessionType (acs.pdb; `Pratice` sic).
enum class SessionType { Undefined, Pratice, Qualify, Race, Hotlap, TimeAttack, Drift, Drag };

// Every field of the layout; Session::Session() (0x140094f70) gives the
// defaults.
struct Session {
    SessionType sessionType = SessionType::Pratice; // 0x0
    bool isTimedRace = false;                       // 0x4
    bool hasAdditionalLap = false;                  // 0x5 — not used yet
    int laps = 0;                                   // 0x8
    float durationMinutes = 30.0f;                  // 0xc
    float overtime_ms = -1.0f;                      // 0x10 — not used yet
    std::string spawSet;                            // 0x18 (sic) — not used yet
    std::string name = "UNNAMED";                   // 0x38
    double startTime = 0.0;                         // 0x58 — not used yet
    int forcedPosition = -1;                        // 0x60 — not used yet
    bool isOver = false;                            // 0x64 — not used yet
    unsigned leaderCompletedLaps = 0;               // 0x68 — not used yet
};

// The [SESSION_0], [SESSION_1] … sections until the first missing one,
// with initOffline's keys and branches.
std::vector<Session> readSessions(const ks::INIReader& raceIni);

// timeToWString(ms, ticks, hours): ms ≤ 0 → 0'00" (ticks) or 0:00; under
// an hour %i'%02i" or %i:%02i (minutes, seconds); else, with `hours`,
// %i'%02i'%02i or %i:%02i:%02i, without it %ih%02im.
std::string timeToWString(int ms, bool ticks, bool hours);

// toupper over a session name, as RaceControlScreen::render and
// RaceControlSessionInfo::render do (the CRT's toupper per character:
// ASCII only in the "C" locale).
std::string toUpperC(std::string s);

} // namespace oac::app
