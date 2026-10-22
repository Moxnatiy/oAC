#include "physics/session_setup.h"

#include <algorithm>
#include <cstdio>

namespace oac::physics {

OfflineSessionSettings applyRaceIni(const config::Ini& race, PhysicsEngine& engine) {
    OfflineSessionSettings s;
    s.fixedSetup = race.getInt("RACE", "FIXED_SETUP").value_or(0) > 0;
    if (race.hasSection("TEMPERATURE")) {
        engine.ambientTemperature = race.getFloat("TEMPERATURE", "AMBIENT").value_or(0.0f);
        engine.roadTemperature = race.getFloat("TEMPERATURE", "ROAD").value_or(0.0f);
    }
    if (race.hasSection("WIND")) {
        s.wind.present = true;
        // clamp<float>(v, 0, 40.0f) for both (0x42200000).
        s.wind.speedMinKMH = std::clamp(race.getFloat("WIND", "SPEED_KMH_MIN").value_or(0.0f), 0.0f, 40.0f);
        s.wind.speedMaxKMH = std::clamp(race.getFloat("WIND", "SPEED_KMH_MAX").value_or(0.0f), 0.0f, 40.0f);
        s.wind.directionDeg = race.getFloat("WIND", "DIRECTION_DEG").value_or(0.0f);
        if (s.wind.speedMinKMH > 0.0f || s.wind.speedMaxKMH > 0.0f) {
            std::printf("WARNING: race.ini [WIND] asks for wind; its random draw (ksRand) is not ported — no wind\n");
        }
    }
    s.penaltiesEnabled = race.getInt("RACE", "PENALTIES").value_or(0) >= 1;
    engine.allowedTyresOut = s.penaltiesEnabled ? 2 : -1;
    return s;
}

} // namespace oac::physics
