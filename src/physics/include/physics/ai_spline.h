#pragma once

// AISpline (acs.pdb 0xe0; docs/functions/ksPhysicsAC.md, "AISpline"): a
// track's AI line (data/*.ai) — the spline and a payload per point — and
// the payload at a normalised position. Ported: loadFast (version < 7 and
// version 7 with its grid), payloadAtPosition. Not ported: calculateRadius,
// initStraights, buildGrid, the sides, saving.

#include "core/math.h"
#include "core/spline.h"

#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <vector>

namespace oac::physics {

// AISplinePayload (0x54).
struct AISplinePayload {
    float speedMS = 0.0f;           // 0x0
    float radius = 0.0f;            // 0x4
    float sides[2] = {0.0f, 0.0f};  // 0x8
    float camber = 0.0f;            // 0x10
    float direction = 1.0f;         // 0x14
    core::vec3f normal;             // 0x18
    core::vec3f forwardVector;      // 0x24
    float length = 0.0f;            // 0x30
    float gas = 0.0f;               // 0x34
    float brake = 0.0f;             // 0x38
    float grade = 0.0f;             // 0x3c
    float grip = 1.0f;              // 0x40
    float distFromCorner = 0.0f;    // 0x44
    float distFromNextCorner = 0.0f; // 0x48
    bool isPitlane = false;         // 0x4c
    float compression = 0.0f;       // 0x50
};

class AISpline {
public:
    // loadFast (0x1402a83c0) over the file's bytes (`displayName`: the path
    // the log line prints). False when the data ends early.
    bool loadFast(std::span<const std::uint8_t> data, const std::string& displayName);
    bool loadFast(const std::filesystem::path& file, const std::string& displayName);
    // payloadAtPosition (0x1402a90a0).
    AISplinePayload payloadAtPosition(float t) const;

    std::uint32_t lapTime = 0;                // 0x8
    std::string filename;                     // 0x10
    int version = 0;                          // 0x30
    core::InterpolatingSpline spline;         // 0x50
    std::vector<AISplinePayload> payloads;    // 0xc0
    float straightFactor = 0.0f;              // 0xd8: not used yet
    std::size_t bytesRead = 0;                // ours: where loadFast's reader stopped (ai_spline_info)
};

} // namespace oac::physics
