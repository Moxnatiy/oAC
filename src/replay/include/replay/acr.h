#pragma once

// The replay file (.acr): ReplayManager::load (acs.exe 0x140157680) and
// ReplayRecorder::load (0x140160220). docs/research/04-benchmark.md, "The
// replay file". Every field the readers read is kept, the ones not used yet
// included. Car blocks older than version 15 are refused, as the original
// does ("Loading replay with version <15 is no longer supported").

#include "core/math.h"

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace oac::replay {

// half_float::half → float, IEEE binary16 (the original converts with
// half2float_impl's tables, which are exact).
float halfToFloat(std::uint16_t h);

// CompressedTransform (acs.pdb, 0xc).
struct CompressedTransform {
    std::array<std::uint16_t, 3> euler{};       // half
    std::array<std::uint16_t, 3> translation{}; // half
};

// FrameInformation (acs.pdb, 0x20): one per replay frame.
struct FrameInformation {
    std::uint16_t sunAngle = 0; // half (version < 9: a float converted to half)
    std::int16_t lbIndex = 0;   // version ≥ 10; the leaderboard entry in force
    std::vector<CompressedTransform> trackObjects;
};

// ReplayFrameV15 (acs.pdb, 0x110), as stored. Halves kept as their bits.
struct ReplayFrameV15 {
    core::vec3f bodyTranslation{};
    std::array<std::uint16_t, 3> bodyOrientation{};
    core::vec3f worldTranslation{};
    std::array<std::uint16_t, 3> worldOrientation{};
    std::array<core::vec3f, 4> susTranslation{};
    std::array<std::array<std::uint16_t, 3>, 4> susOrientation{};
    std::array<core::vec3f, 4> tyreTranslation{};
    std::array<std::array<std::uint16_t, 3>, 4> tyreOrientation{};
    std::array<std::uint16_t, 3> velocity{};
    std::uint16_t engineRPM = 0;
    std::array<std::uint16_t, 4> wheelAngularSpeed{}, tyreSlipAngle{}, slipRatio{}, ndSlip{}, load{};
    std::uint16_t steer = 0, bodyworkVolume = 0, transmissionLoad = 0, drivetrainSpeed = 0;
    std::uint32_t lapTime = 0, lastLap = 0, bestLap = 0;
    std::uint8_t fuel = 0, fuelLaps = 0, gear = 0;
    std::array<std::uint8_t, 4> tyreDirtyLevel{};
    std::array<std::uint8_t, 5> damageZoneLevel{};
    std::uint8_t gas = 0, brake = 0, lapCount = 0, boh = 0;
    std::uint32_t status = 0; // std::bitset<12>; bit 11 marks a lap start (lapFrameIndexCache)
};

// ReplayFrameAdditionalInfo (acs.pdb, 0x4).
struct ReplayFrameAdditionalInfo {
    std::uint8_t carDirt = 0, engineLife = 0, turboBoost = 0, connected = 0;
};

// ReplayLap (acs.pdb, 0x8 as stored: u32 time, bool isValid + padding).
struct ReplayLap {
    std::uint32_t time = 0;
    bool isValid = false;
};

struct Car {
    // The five strings before the frames: Sim::addCar(model, "", skin);
    // DriverInfo.name, .nationCode ("AC" when longer than 3 characters),
    // .team.
    std::string model, driverName, nationCode, team, skin;
    std::uint32_t numberOfWings = 0;       // ReplayRecorderMetaData
    std::vector<ReplayFrameV15> frames;
    std::vector<ReplayFrameAdditionalInfo> additionalInfo;
    std::vector<std::uint32_t> wingStatus; // frames × numberOfWings, ReplayFrameWingStatus
    std::vector<ReplayLap> laps;
};

// One leaderboard row (version ≥ 10): five u32 read per car.
struct LeaderboardRow {
    std::uint32_t carIndex = 0;
    float time = 0.0f;        // read as 4 bytes into a float (local_348)
    std::int32_t isValid = 0; // `> 0` taken as a bool
    std::uint32_t laps = 0;
    float gap = 0.0f;         // purpose not established
};

struct Replay {
    std::int32_t version = 0;
    double recordIntervalMS = 30.0; // version ≥ 13; else 30.0 (0x4040000000000000)
    std::string weather;            // version ≥ 13
    std::string track;
    std::string trackLayout;        // version > 13
    std::uint32_t recordingIndex = 0; // version > 1; the original overwrites it with 0
    std::vector<FrameInformation> frameInfo; // version > 7
    std::vector<Car> cars;
    std::vector<std::vector<LeaderboardRow>> leaderboard; // version > 9: entries × cars
};

struct ParseResult {
    std::optional<Replay> replay;
    std::string error;
};

ParseResult parseAcr(std::span<const std::uint8_t> bytes);

// mat44f::createFromEuler (0x140118ef0): rotation = Rz(e.z) · Rx(e.y) ·
// Ry(−e.x) (matrices as stored, row vectors) with M12, M21, M23, M32
// negated afterwards, the translation in M41..M43; each rotation
// mat44f::createFromAxisAngle (0x1400571a0). It inverts recordFrame's
// encoding (x = atan2f(−M31, M33), y = asinf(M32), z = atan2f(−M12, M22)). The replay calls
// createFromEulerSafe (0x140155c30), which first clamps each angle to
// [−π, π] (0xc0490fdb / 0x40490fdb) and zeroes a NaN or infinite one — that
// wrapper is not ported; groupings not checked in the disassembly (a
// rendering input, not a bit-exact one yet).
core::mat44f fromEuler(const core::vec3f& euler, const core::vec3f& translation);

} // namespace oac::replay
