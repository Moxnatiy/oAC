#pragma once

// What RaceManager::initOffline (acs.exe 0x14013a6c0) writes from race.ini
// into the physics engine (docs/functions/acs.md, "The session's entry").
// The random draws come from the two CRT rand states the original has: the
// main thread's (initOffline, the cars' suspensions) and the physics
// thread's (the queued generateWind lambda). Tests seed both.

#include "kscommon/ini_reader.h"
#include "core/random.h"
#include "physics/engine.h"

namespace oac::physics {

// RaceManager::windSettings (+0xb8) as initOffline reads [WIND].
struct WindSettings {
    bool present = false;         // [WIND] exists
    float speedMinKMH = 0.0f;     // SPEED_KMH_MIN, clamped to [0, 40] (0x42200000)
    float speedMaxKMH = 0.0f;     // SPEED_KMH_MAX, clamped to [0, 40]
    float baseSpeedKMH = 0.0f;    // windSettings.baseSpeed: ksRand(min, max) through Speed
    float baseDirection = 0.0f;   // windSettings.baseDirection: DIRECTION_DEG; < 0 → ksRand(0, 360)
};

struct OfflineSessionSettings {
    bool fixedSetup = false;      // [RACE] FIXED_SETUP > 0 (RaceManager::fixedSetup)
    bool penaltiesEnabled = false; // [RACE] PENALTIES ≥ 1
    WindSettings wind;
};

// The engine-side part of initOffline, in its order, up to the cars:
// * [RACE] FIXED_SETUP;
// * [TEMPERATURE] (when the section exists): AMBIENT → engine
//   ambientTemperature, ROAD → roadTemperature;
// * [WIND]: speed = ksRand(min, max) km/h (Speed::fromKMH, Speed::kmh),
//   DIRECTION_DEG (< 0 → ksRand(0, 360), 0x43b40000) — drawn from
//   `mainRandom`; then generateWind queues its lambda (see below);
// * the engine's lockGearboxAtStartTimeMS = (double)ksRand() · 1000.0 +
//   5000.0 (0x14013c109: CVTSS2SD, MULSD 0x141419700, ADDSD 0x1404abb48),
//   drawn from `mainRandom` after the wind, before the cars;
// * [RACE] PENALTIES < 1 → setAllowedTyresOut(−1), else 2.
// The skin's random choice (a per-car draw for a missing skin, between
// this and Car::Car) is the caller's (app/skin_choice.h).
OfflineSessionSettings applyRaceIni(const ks::INIReader& raceIni, PhysicsEngine& engine, core::CrtRandom& mainRandom);

// RaceManager::generateWind's physics-thread lambda (0x140133ac0): only for
// baseSpeed > 0: spread = baseSpeed · 0.2f (0x1404ada48); speed =
// (ksRand() · (spread − (−spread)) + (−spread)) + baseSpeed km/h →
// Speed::fromKMH; direction = baseDirection + (ksRand() · 40.0f − 20.0f);
// prints "Generating wind, base %f %f -> %f %f" and setWind. Drawn from the
// physics thread's rand.
void generateWind(const WindSettings& wind, PhysicsEngine& engine, core::CrtRandom& physicsRandom);

// initOffline's DynamicTempData, after the cars: baseAir / baseRoad = the
// engine's temperatures, n = (int)ksRand(4, 10), the curve's points (0, 0)
// and (i · (7.2e8f / n), ksRand(−20, 20)) for i = 1..n (0x4e2ba950), then
// PhysicsEngine::setDynamicTempData (0x140141210). Drawn from `mainRandom`.
void makeDynamicTempData(PhysicsEngine& engine, core::CrtRandom& mainRandom);

} // namespace oac::physics
