// applyRaceIni (RaceManager::initOffline's engine-side part) on synthetic
// race.ini text: the constructor's temperatures, [TEMPERATURE], PENALTIES,
// [WIND]'s clamps.

#include "check.h"
#include "physics/core.h"
#include "physics/engine.h"
#include "physics/session_setup.h"

using namespace oac;
using namespace oac::physics;

int main() {
    {
        PhysicsCore core;
        PhysicsEngine engine(core);
        // PhysicsEngine::PhysicsEngine's final values: 26 / 30.
        CHECK(engine.ambientTemperature == 26.0f);
        CHECK(engine.roadTemperature == 30.0f);
        CHECK(engine.allowTyreBlankets);
        const auto race = config::Ini::parse("[RACE]\nPENALTIES=0\nFIXED_SETUP=0\n", "race.ini");
        const auto s = applyRaceIni(race, engine);
        // No [TEMPERATURE]: the engine keeps its own.
        CHECK(engine.ambientTemperature == 26.0f);
        CHECK(engine.roadTemperature == 30.0f);
        CHECK(engine.allowedTyresOut == -1);
        CHECK(!s.penaltiesEnabled && !s.fixedSetup && !s.wind.present);
    }
    {
        PhysicsCore core;
        PhysicsEngine engine(core);
        const auto race = config::Ini::parse(
            "[RACE]\nPENALTIES=1\nFIXED_SETUP=1\n[TEMPERATURE]\nAMBIENT=18\nROAD=24\n"
            "[WIND]\nSPEED_KMH_MIN=-5\nSPEED_KMH_MAX=55\nDIRECTION_DEG=90\n",
            "race.ini");
        const auto s = applyRaceIni(race, engine);
        CHECK(engine.ambientTemperature == 18.0f);
        CHECK(engine.roadTemperature == 24.0f);
        CHECK(engine.allowedTyresOut == 2);
        CHECK(s.penaltiesEnabled && s.fixedSetup);
        CHECK(s.wind.present && s.wind.speedMinKMH == 0.0f && s.wind.speedMaxKMH == 40.0f && s.wind.directionDeg == 90.0f);
    }
    return CHECK_RESULT();
}
