// The replay reader (docs/research/04-benchmark.md, "The replay file"): a
// synthetic version-15 file with one frame of track objects, one car with
// two frames and one wing, one lap and one leaderboard entry, read to its
// exact end; half floats; the euler composition of mat44f::createFromEuler.

#include "check.h"
#include "replay/acr.h"

#include <cmath>
#include <cstring>
#include <vector>

using namespace oac;

namespace {

struct Writer {
    std::vector<std::uint8_t> b;
    template <typename T> void put(T v) {
        const auto* p = reinterpret_cast<const std::uint8_t*>(&v);
        b.insert(b.end(), p, p + sizeof(T));
    }
    void str(const char* s) {
        put<std::uint32_t>(static_cast<std::uint32_t>(std::strlen(s)));
        b.insert(b.end(), s, s + std::strlen(s));
    }
};

} // namespace

int main() {
    CHECK(replay::halfToFloat(0x3c00) == 1.0f);
    CHECK(replay::halfToFloat(0x4800) == 8.0f);
    CHECK(replay::halfToFloat(0xc000) == -2.0f);
    CHECK(replay::halfToFloat(0x0001) == std::ldexp(1.0f, -24)); // smallest subnormal
    CHECK(std::isinf(replay::halfToFloat(0x7c00)));

    Writer w;
    w.put<std::int32_t>(15);
    w.put<double>(30.0);
    w.str("3_clear");
    w.str("spa");
    w.str("");
    w.put<std::uint32_t>(1);  // cars
    w.put<std::uint32_t>(1);  // recording index
    w.put<std::uint32_t>(1);  // frames
    w.put<std::uint32_t>(2);  // objects per frame
    w.put<std::uint16_t>(0x4800);
    w.put<std::int16_t>(0);
    for (int i = 0; i < 24; ++i) w.put<std::uint8_t>(static_cast<std::uint8_t>(i));
    w.str("mercedes_sls_gt3");
    w.str("si3v");
    w.str("ITALY");
    w.str("");
    w.str("0_amg");
    w.put<std::uint32_t>(2); // frames
    w.put<std::uint32_t>(1); // wings
    for (int k = 0; k < 2; ++k) {
        std::uint8_t f[0x110] = {};
        const float x = 10.0f + static_cast<float>(k);
        std::memcpy(f + 0x14, &x, 4); // worldTranslation.x
        f[0xfe] = 3;                  // gear
        w.b.insert(w.b.end(), f, f + sizeof f);
        w.put<std::uint32_t>(0x01020304);
        w.put<std::uint32_t>(7);
    }
    w.put<std::uint32_t>(1); // laps
    w.put<std::uint32_t>(123456);
    w.put<std::uint32_t>(1);
    w.put<std::uint32_t>(1); // leaderboard entries
    w.put<std::uint32_t>(0);
    w.put<float>(1.5f);
    w.put<std::int32_t>(1);
    w.put<std::uint32_t>(2);
    w.put<float>(0.0f);

    const auto r = replay::parseAcr(w.b);
    CHECK(r.replay.has_value());
    if (r.replay) {
        const auto& rp = *r.replay;
        CHECK(rp.version == 15 && rp.recordIntervalMS == 30.0 && rp.weather == "3_clear" && rp.track == "spa");
        CHECK(rp.frameInfo.size() == 1 && rp.frameInfo[0].trackObjects.size() == 2);
        CHECK(rp.frameInfo[0].trackObjects[1].translation[2] == (23 << 8 | 22));
        CHECK(rp.cars.size() == 1);
        const auto& c = rp.cars[0];
        CHECK(c.model == "mercedes_sls_gt3" && c.driverName == "si3v" && c.skin == "0_amg");
        CHECK(c.nationCode == "AC"); // longer than three characters
        CHECK(c.frames.size() == 2 && c.frames[1].worldTranslation.x == 11.0f && c.frames[0].gear == 3);
        CHECK(c.additionalInfo[0].carDirt == 4 && c.wingStatus[1] == 7);
        CHECK(c.laps.size() == 1 && c.laps[0].time == 123456 && c.laps[0].isValid);
        CHECK(rp.leaderboard.size() == 1 && rp.leaderboard[0][0].laps == 2);
    }
    // One byte too many is an error: the reader takes the file to its end.
    w.put<std::uint8_t>(0);
    CHECK(!replay::parseAcr(w.b).replay);

    // Ry(−e.x): a yaw of +π/2 sends the x axis to +z (row vectors).
    const core::mat44f m = replay::fromEuler({1.5707964f, 0, 0}, {1, 2, 3});
    const core::vec3f p = core::transformPoint({1, 0, 0}, m);
    CHECK(std::fabs(p.x - 1.0f) < 1e-6f && std::fabs(p.y - 2.0f) < 1e-6f && std::fabs(p.z - 4.0f) < 1e-6f);
    // The round trip with ReplayRecorder::recordFrame's encoding (0x1401609d0):
    // x = atan2(−M31, M33), y = asin(M32), z = atan2(−M12, M22).
    const core::vec3f e{-1.2f, 0.4f, -0.5f};
    const core::mat44f q = replay::fromEuler(e, {});
    CHECK(std::fabs(std::atan2(-q.M31, q.M33) - e.x) < 1e-5f);
    CHECK(std::fabs(std::asin(q.M32) - e.y) < 1e-5f);
    CHECK(std::fabs(std::atan2(-q.M12, q.M22) - e.z) < 1e-5f);
    return CHECK_RESULT();
}
