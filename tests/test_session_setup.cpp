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
        // MSVCR120 rand after srand(1): 41, 18467, 6334; ksRand's scaling.
        core::CrtRandom r;
        r.srand(1);
        CHECK(r.rand() == 41 && r.rand() == 18467 && r.rand() == 6334);
        core::CrtRandom a, b;
        a.srand(7);
        b.srand(7);
        CHECK(core::ksRand(a, 4.0f, 10.0f) == core::ksRand(b, 4.0f, 10.0f));
        core::CrtRandom c;
        c.srand(1);
        CHECK(core::ksRand(c) == 41.0f * 3.0518509e-5f);
    }
    {
        // The same seeds give the same wind and the same temperature curve.
        const auto race = config::Ini::parse("[WIND]\nSPEED_KMH_MIN=5\nSPEED_KMH_MAX=15\nDIRECTION_DEG=-1\n", "race.ini");
        float vx[2] = {}, dir[2] = {};
        int points[2] = {};
        for (int k = 0; k < 2; ++k) {
            PhysicsCore core;
            PhysicsEngine engine(core);
            core::CrtRandom mainR, physR;
            mainR.srand(1234);
            physR.srand(99);
            const auto s = applyRaceIni(race, engine, mainR);
            CHECK(s.wind.baseSpeedKMH >= 5.0f && s.wind.baseSpeedKMH <= 15.0f);
            CHECK(s.wind.baseDirection >= 0.0f && s.wind.baseDirection < 360.0f);
            generateWind(s.wind, engine, physR);
            makeDynamicTempData(engine, mainR);
            vx[k] = engine.wind.vector.x;
            dir[k] = engine.wind.directionDeg;
            points[k] = engine.dynamicTemp.temperatureCurve.getCount();
        }
        CHECK(vx[0] == vx[1] && dir[0] == dir[1] && points[0] == points[1]);
        CHECK(points[0] >= 5 && points[0] <= 11);
    }
    {
        PhysicsCore core;
        PhysicsEngine engine(core);
        // PhysicsEngine::PhysicsEngine's final values: 26 / 30.
        CHECK(engine.ambientTemperature == 26.0f);
        CHECK(engine.roadTemperature == 30.0f);
        CHECK(engine.allowTyreBlankets);
        const auto race = config::Ini::parse("[RACE]\nPENALTIES=0\nFIXED_SETUP=0\n", "race.ini");
        core::CrtRandom rnd;
        const auto s = applyRaceIni(race, engine, rnd);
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
        core::CrtRandom rnd;
        const auto s = applyRaceIni(race, engine, rnd);
        CHECK(engine.ambientTemperature == 18.0f);
        CHECK(engine.roadTemperature == 24.0f);
        CHECK(engine.allowedTyresOut == 2);
        CHECK(s.penaltiesEnabled && s.fixedSetup);
        CHECK(s.wind.present && s.wind.speedMinKMH == 0.0f && s.wind.speedMaxKMH == 40.0f && s.wind.baseDirection == 90.0f);
    }
    return CHECK_RESULT();
}
