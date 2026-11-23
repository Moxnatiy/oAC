// physics/ai_spline.h and core/spline.h on synthetic files: both readers
// (version < 7, version 7), version 2's every-third point and derived
// gas/brake, the spline's length, payloadAtPosition's lerp
// (docs/functions/ksPhysicsAC.md "AISpline", docs/functions/kml.md).

#include "check.h"
#include "physics/ai_spline.h"

#include <cstring>
#include <vector>

using namespace oac;

namespace {

template <class T> void put(std::vector<std::uint8_t>& b, const T& v) {
    const auto* p = reinterpret_cast<const std::uint8_t*>(&v);
    b.insert(b.end(), p, p + sizeof(T));
}

} // namespace

int main() {
    // Version 2: 7 points along x, 10 m apart; speeds rising then falling.
    std::vector<std::uint8_t> v2;
    put(v2, std::int32_t{2});
    put(v2, std::uint32_t{7});
    put(v2, std::uint32_t{90000});
    const float speeds[7] = {10, 20, 30, 30, 20, 10, 10};
    for (int i = 0; i < 7; ++i) {
        put(v2, static_cast<float>(i * 10));
        put(v2, 0.0f);
        put(v2, 0.0f);
        put(v2, 0.0f);       // version < 5: skipped
        put(v2, speeds[i]);  // speedMS
        put(v2, 0.25f);      // gas
        put(v2, 0.0f);       // skipped
    }
    physics::AISpline a;
    CHECK(a.loadFast(v2, "v2.ai"));
    // Every third point kept: 0, 3, 6; tags 0, 1, 2.
    CHECK(a.spline.pointsCount() == 3 && a.payloads.size() == 3 && a.lapTime == 90000);
    CHECK(a.spline.points[1].point.x == 30.0f && a.spline.points[2].tag == 2);
    // No length in version 2: speed rising → gas 1 (point 0: 10 − 0 > 0);
    // equal speeds (point 3) → NaN → brake 0, the file's gas kept.
    CHECK(a.payloads[0].gas == 1.0f);
    CHECK(a.payloads[1].gas == 0.25f && a.payloads[1].brake == 0.0f);
    // The ends are 60 m apart, within 75 m: closed, so the length includes
    // the closing segment.
    CHECK(a.spline.isClosed());
    CHECK(a.spline.length() > 0.0f);

    // Version 7: two spline points far apart (open), two payloads.
    std::vector<std::uint8_t> v7;
    put(v7, std::int32_t{7});
    put(v7, std::uint32_t{2});
    put(v7, std::uint32_t{0});
    put(v7, std::uint32_t{0});
    for (int i = 0; i < 2; ++i) {
        put(v7, static_cast<float>(i * 100));
        put(v7, 0.0f);
        put(v7, 0.0f);
        put(v7, 0.0f); // pointLength
        put(v7, i);    // tag
    }
    put(v7, std::uint32_t{2});
    for (int i = 0; i < 2; ++i) {
        put(v7, 50.0f);                    // speedMS
        put(v7, i == 0 ? 0.0f : 1.0f);     // gas
        put(v7, 0.0f);                     // brake
        put(v7, 0.0f);                     // skipped
        for (int k = 0; k < 5; ++k) put(v7, 0.0f); // radius, sides, camber, direction
        put(v7, 0.0f);
        put(v7, 1.0f);
        put(v7, 0.0f);                     // normal
        put(v7, 0.0f);                     // length
        for (int k = 0; k < 3; ++k) put(v7, 9.0f); // forwardVector, replaced
        put(v7, 0.0f);                     // skipped
        put(v7, 0.0f);                     // grade
    }
    // loadGrid (0x1401f31a0): flag 1, max (110, 0, 10), min (−10, 0, −10),
    // 10 neighbours, 10 m cells; 2 columns of 1 cell: {0} and {1, 7}.
    put(v7, std::int32_t{1});
    for (float f : {110.0f, 0.0f, 10.0f, -10.0f, 0.0f, -10.0f}) put(v7, f);
    put(v7, std::uint32_t{10});
    put(v7, 10.0f);
    put(v7, std::int32_t{2});
    put(v7, std::int32_t{1});
    put(v7, std::int32_t{1});
    put(v7, std::uint32_t{0});
    put(v7, std::int32_t{1});
    put(v7, std::int32_t{2});
    put(v7, std::uint32_t{1});
    put(v7, std::uint32_t{7});
    physics::AISpline b;
    CHECK(b.loadFast(v7, "v7.ai"));
    CHECK(b.spline.pointsCount() == 2 && b.payloads.size() == 2 && !b.spline.isClosed());
    CHECK(b.spline.gridData && b.spline.gridData->minExtreme.x == -10.0f && b.spline.gridData->samplingDensity == 10.0f);
    CHECK(b.spline.grid.size() == 2 && b.spline.grid[1][0].size() == 2 && b.spline.grid[1][0][1] == 7);
    CHECK(b.bytesRead == v7.size());
    // The grid: (5, 0, 0) is cell (1, 1) — outside column 1's single cell →
    // the full search → point 0; (12, 0, 0) is cell (2, 1) → outside → full
    // search; (−5, 0, −5) is cell (0, 0) → {0}; (5, 0, −5) is cell (1, 0) →
    // {1, 7 clamped to 1} → point 1.
    CHECK(b.spline.closestPointIndex({-5.0f, 0.0f, -5.0f}, nullptr) == 0);
    CHECK(b.spline.closestPointIndex({5.0f, 0.0f, -5.0f}, nullptr) == 1);
    CHECK(b.spline.closestPointIndex({5.0f, 0.0f, 0.0f}, nullptr) == 0);
    // payloadAtPosition at 0: payload 0 exactly; the forward vectors
    // normalised (payload 1: (100, 0, 0) − (0, 0, 0)).
    const physics::AISplinePayload p0 = b.payloadAtPosition(0.0f);
    CHECK(p0.speedMS == 50.0f && p0.normal.y == 1.0f);
    CHECK(b.payloads[1].forwardVector.x == 1.0f && b.payloads[1].forwardVector.y == 0.0f);
    // Short data: an error.
    physics::AISpline c;
    CHECK(!c.loadFast(std::span(v7.data(), v7.size() - 3), "short.ai"));
    return CHECK_RESULT();
}
