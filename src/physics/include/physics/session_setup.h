#pragma once

// What RaceManager::initOffline (acs.exe 0x14013a6c0) writes from race.ini
// into the physics engine (docs/functions/acs.md, "The session's entry").

#include "config/ini.h"
#include "physics/engine.h"

namespace oac::physics {

// RaceManager::windSettings (+0xb8) as initOffline reads [WIND].
struct WindSettings {
    bool present = false;         // [WIND] exists
    float speedMinKMH = 0.0f;     // SPEED_KMH_MIN, clamped to [0, 40] (0x42200000)
    float speedMaxKMH = 0.0f;     // SPEED_KMH_MAX, clamped to [0, 40]
    float directionDeg = 0.0f;    // DIRECTION_DEG; < 0 → ksRand(0, 360) (0x43b40000)
};

struct OfflineSessionSettings {
    bool fixedSetup = false;      // [RACE] FIXED_SETUP > 0 (RaceManager::fixedSetup)
    bool penaltiesEnabled = false; // [RACE] PENALTIES ≥ 1
    WindSettings wind;
};

// The engine-side part of initOffline, in its order:
// * [RACE] FIXED_SETUP;
// * [TEMPERATURE] (when the section exists): AMBIENT → engine
//   ambientTemperature, ROAD → roadTemperature (written directly into
//   sim->physicsAvatar->engine);
// * [WIND] read; the speed is ksRand(min, max) and the direction
//   ksRand-ed when negative — then generateWind (0x140137ba0) queues
//   PhysicsEngine::setWind. The draws need the session's rand state, so the
//   wind itself is not applied here: a [WIND] with a non-zero speed is
//   reported and left out;
// * [RACE] PENALTIES < 1 → PhysicsAvatar::setAllowedTyresOut(−1), else 2.
// Not here (not physics, or later links of the chain): the sessions, the
// track, the cars, JUMP_START_PENALTY, the weather, DynamicTempData (no
// reader of PhysicsEngine::dynamicTemp found in PhysicsEngine).
OfflineSessionSettings applyRaceIni(const config::Ini& raceIni, PhysicsEngine& engine);

} // namespace oac::physics
