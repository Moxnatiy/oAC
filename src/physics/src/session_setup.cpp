#include "physics/session_setup.h"

#include "kscommon/speed.h"

#include <algorithm>
#include <cstdio>

namespace oac::physics {

namespace {

// Speed::fromKMH / Speed::kmh (ks::Speed).
float fromKMH(float kmh) { return ks::Speed::fromKMH(kmh).value; }
float toKMH(float ms) { return ks::Speed(ms).kmh(); }

} // namespace

OfflineSessionSettings applyRaceIni(const ks::INIReader& race, PhysicsEngine& engine, core::CrtRandom& mainRandom) {
    OfflineSessionSettings s;
    s.fixedSetup = race.getInt("RACE", "FIXED_SETUP") > 0;
    if (race.hasSection("TEMPERATURE")) {
        engine.ambientTemperature = race.getFloat("TEMPERATURE", "AMBIENT");
        engine.roadTemperature = race.getFloat("TEMPERATURE", "ROAD");
    }
    if (race.hasSection("WIND")) {
        s.wind.present = true;
        // clamp<float>(v, 0, 40.0f) for both (0x42200000).
        s.wind.speedMinKMH = std::clamp(race.getFloat("WIND", "SPEED_KMH_MIN"), 0.0f, 40.0f);
        s.wind.speedMaxKMH = std::clamp(race.getFloat("WIND", "SPEED_KMH_MAX"), 0.0f, 40.0f);
        const float speed = fromKMH(core::ksRand(mainRandom, s.wind.speedMinKMH, s.wind.speedMaxKMH));
        float dir = race.getFloat("WIND", "DIRECTION_DEG");
        if (dir < 0.0f) dir = core::ksRand(mainRandom, 0.0f, 360.0f);
        s.wind.baseDirection = dir;
        s.wind.baseSpeedKMH = toKMH(speed);
    }
    // initOffline (0x14013c109): ksRand() widened to double, · 1000.0
    // (0x141419700) + 5000.0 (0x1404abb48), into PhysicsEngine +0xc0.
    engine.lockGearboxAtStartTimeMS = static_cast<double>(core::ksRand(mainRandom)) * 1000.0 + 5000.0;
    s.penaltiesEnabled = race.getInt("RACE", "PENALTIES") >= 1;
    engine.allowedTyresOut = s.penaltiesEnabled ? 2 : -1;
    return s;
}

void generateWind(const WindSettings& w, PhysicsEngine& engine, core::CrtRandom& physicsRandom) {
    if (!(0.0f < w.baseSpeedKMH)) return;
    const float spread = w.baseSpeedKMH * 0.2f;
    const float lo = -spread;
    // (rand · k) · (spread − lo) + lo, then + baseSpeed (0x140133af9..0x140133b12).
    const float kmh = static_cast<float>(physicsRandom.rand()) * 3.0518509e-5f * (spread - lo) + lo + w.baseSpeedKMH;
    const float speed = fromKMH(kmh);
    // ((rand · k) · 40.0f − 20.0f), added to baseDirection (0x140133b1d..0x140133b3c).
    const float offset = static_cast<float>(physicsRandom.rand()) * 3.0518509e-5f * 40.0f - 20.0f;
    const float dir = w.baseDirection + offset;
    std::printf("Generating wind, base %f %f -> %f %f\n", static_cast<double>(w.baseSpeedKMH),
                static_cast<double>(w.baseDirection), static_cast<double>(speed * 3.6f), static_cast<double>(dir));
    engine.setWind(speed, dir);
}

void makeDynamicTempData(PhysicsEngine& engine, core::CrtRandom& mainRandom) {
    PhysicsEngine::DynamicTempData d;
    d.baseAir = engine.ambientTemperature;
    d.baseRoad = engine.roadTemperature;
    const int n = static_cast<int>(core::ksRand(mainRandom, 4.0f, 10.0f));
    const float step = 7.2e8f / static_cast<float>(n);
    d.temperatureCurve.addValue(0.0f, 0.0f);
    for (int i = 1; i <= n; ++i) d.temperatureCurve.addValue(static_cast<float>(i) * step, core::ksRand(mainRandom, -20.0f, 20.0f));
    engine.setDynamicTempData(d);
}

} // namespace oac::physics
