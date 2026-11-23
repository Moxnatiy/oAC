#include "physics/ai_spline.h"

#include "core/file.h"

#include <cmath>
#include <cstdio>
#include <cstring>

namespace oac::physics {

namespace {

// The bytes as istream::read takes them; a short read fails the load.
struct Reader {
    std::span<const std::uint8_t> d;
    std::size_t at = 0;
    bool ok = true;
    template <class T> T get() {
        T v{};
        if (at + sizeof(T) > d.size()) {
            ok = false;
            at = d.size();
            return v;
        }
        std::memcpy(&v, d.data() + at, sizeof(T));
        at += sizeof(T);
        return v;
    }
    void skip(std::size_t n) {
        if (at + n > d.size()) {
            ok = false;
            at = d.size();
            return;
        }
        at += n;
    }
};

// The normalisation loadVersion6/7 and payloadAtPosition share: len =
// SQRTSS((y² + x²) + z²); 0 or NaN (UCOMISS JZ) → unchanged; else
// inv = 1/len (1.0 0x1414196f0) and each coordinate times inv.
core::vec3f normalize(const core::vec3f& d) {
    const float len = std::sqrt((d.y * d.y + d.x * d.x) + d.z * d.z);
    if (len == 0.0f || std::isnan(len)) return d;
    const float inv = 1.0f / len;
    return {inv * d.x, d.y * inv, d.z * inv};
}

core::vec3f sub(const core::vec3f& a, const core::vec3f& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }

} // namespace

bool AISpline::loadFast(const std::filesystem::path& file, const std::string& displayName) {
    const auto bytes = core::readFile(file);
    if (!bytes) {
        filename = displayName;
        spline = core::InterpolatingSpline{};
        payloads.clear();
        return false;
    }
    return loadFast(*bytes, displayName);
}

bool AISpline::loadFast(std::span<const std::uint8_t> data, const std::string& displayName) {
    filename = displayName;
    spline = core::InterpolatingSpline{};
    payloads.clear();
    Reader r{data};
    version = r.get<std::int32_t>();
    std::printf("Loading AI Spline: %s\n", displayName.c_str());
    std::printf("AI SPLINE VERSION %d\n", version);
    if (version < 7) {
        // loadVersion6 (0x1402a85b0).
        const std::uint32_t count = r.get<std::uint32_t>();
        std::printf("LOADING AI POINTS %u\n", count);
        lapTime = r.get<std::uint32_t>();
        std::printf("LAPTIME %u", lapTime);
        const std::uint32_t step = version <= 2 ? 3u : 0u;
        core::vec3f prev{};
        float prevSpeed = 0.0f;
        for (std::uint32_t i = 0; i < count && r.ok; ++i) {
            core::vec3f p;
            p.x = r.get<float>();
            p.y = r.get<float>();
            p.z = r.get<float>();
            AISplinePayload pl;
            if (version < 5) r.skip(4);
            pl.speedMS = r.get<float>();
            pl.gas = r.get<float>();
            if (version >= 6) pl.brake = r.get<float>();
            r.skip(4);
            if (version >= 3) {
                pl.radius = r.get<float>();
                pl.sides[0] = r.get<float>();
                pl.sides[1] = r.get<float>();
                pl.camber = r.get<float>();
                pl.direction = r.get<float>();
                pl.normal.x = r.get<float>();
                pl.normal.y = r.get<float>();
                pl.normal.z = r.get<float>();
                pl.length = r.get<float>();
            }
            if (version < 6) {
                // f = (speed − prev) / (length / speed) (0x1402a8803).
                float f = (pl.speedMS - prevSpeed) / (pl.length / pl.speedMS);
                if (f >= 0.0f) {
                    pl.gas = 1.0f;
                } else {
                    f = -f; // XORPS with the sign mask 0x1414197a0
                    if (f > 1.0f) pl.brake = 1.0f;
                    else if (f >= 0.0f) pl.brake = f;
                    else pl.brake = 0.0f;
                }
                prevSpeed = pl.speedMS;
            }
            pl.forwardVector = normalize(sub(p, prev));
            if (step == 0 || i % step == 0) {
                spline.addPoint(p, static_cast<int>(spline.pointsCount()));
                payloads.push_back(pl);
            }
            prev = p;
        }
    } else {
        // loadVersion7 (0x1402a8b80).
        std::printf("LOADING VERSION 7\n");
        std::printf("Points count: %d\n", static_cast<int>(spline.pointsCount()));
        const std::uint32_t count = r.get<std::uint32_t>();
        lapTime = r.get<std::uint32_t>();
        r.skip(4);
        for (std::uint32_t i = 0; i < count && r.ok; ++i) {
            core::SplinePoint sp;
            sp.point.x = r.get<float>();
            sp.point.y = r.get<float>();
            sp.point.z = r.get<float>();
            sp.pointLength = r.get<float>();
            sp.tag = r.get<std::int32_t>();
            spline.addSplinePoint(sp);
        }
        const std::uint32_t payloadCount = r.get<std::uint32_t>();
        core::vec3f prev{};
        for (std::uint32_t i = 0; i < payloadCount && r.ok; ++i) {
            AISplinePayload pl;
            pl.speedMS = r.get<float>();
            pl.gas = r.get<float>();
            pl.brake = r.get<float>();
            r.skip(4);
            pl.radius = r.get<float>();
            pl.sides[0] = r.get<float>();
            pl.sides[1] = r.get<float>();
            pl.camber = r.get<float>();
            pl.direction = r.get<float>();
            pl.normal.x = r.get<float>();
            pl.normal.y = r.get<float>();
            pl.normal.z = r.get<float>();
            pl.length = r.get<float>();
            r.skip(12); // forwardVector, replaced below
            r.skip(4);
            pl.grade = r.get<float>();
            const core::vec3f p = spline.pointAt(i);
            pl.forwardVector = normalize(sub(p, prev));
            payloads.push_back(pl);
            prev = p;
        }
        // InterpolatingSpline::loadGrid (0x1401f31a0): an int; below 1 →
        // buildGrid (0x1401ef980: "BUILDING GRID FOR PERFORMANCE", the grid
        // made from the points — read, not ported: no fast lane of the
        // install lacks a grid, only pit lanes and old versions); else
        // "LOADING GRID DATA", a GridData with the ctor's values, then
        // maxExtreme, minExtreme (12 bytes each), neighborsConsideredNumber,
        // samplingDensity; an int x count, per x an int z count, per cell an
        // int count and that many u32 point indices.
        const std::int32_t gridFlag = r.get<std::int32_t>();
        if (gridFlag < 1) {
            std::printf("BUILDING GRID FOR PERFORMANCE\n");
            std::printf("WARNING: InterpolatingSpline::buildGrid is not ported; no grid\n");
        } else {
            std::printf("LOADING GRID DATA\n");
            core::GridData g;
            g.maxExtreme.x = r.get<float>();
            g.maxExtreme.y = r.get<float>();
            g.maxExtreme.z = r.get<float>();
            g.minExtreme.x = r.get<float>();
            g.minExtreme.y = r.get<float>();
            g.minExtreme.z = r.get<float>();
            g.neighborsConsideredNumber = r.get<std::uint32_t>();
            g.samplingDensity = r.get<float>();
            spline.gridData = g;
            const std::int32_t nx = r.get<std::int32_t>();
            for (std::int32_t x = 0; x < nx && r.ok; ++x) {
                auto& column = spline.grid.emplace_back();
                const std::int32_t nz = r.get<std::int32_t>();
                for (std::int32_t z = 0; z < nz && r.ok; ++z) {
                    auto& cell = column.emplace_back();
                    const std::int32_t k = r.get<std::int32_t>();
                    if (k > 0) cell.resize(static_cast<std::size_t>(k));
                    for (std::int32_t i = 0; i < k && r.ok; ++i) cell[static_cast<std::size_t>(i)] = r.get<std::uint32_t>();
                }
            }
        }
    }
    if (payloads.size() > 1)
        payloads[0].forwardVector = normalize(sub(spline.pointAt(0), spline.pointAt(spline.pointsCount() - 1)));
    spline.computeSplineLength();
    bytesRead = r.at;
    return r.ok;
}

AISplinePayload AISpline::payloadAtPosition(float t) const {
    AISplinePayload out;
    if (spline.pointsCount() == 0) return out;
    // wrapPosition (0x1401f41e0).
    if (!spline.isClosed()) {
        t = spline.boundInsideSpline(t);
    } else {
        if (!(t >= 0.0f)) t = t + 1.0f;
        if (t > 1.0f) t = t + -1.0f; // 0x1404abb9c
    }
    float frac = 0.0f;
    const std::uint32_t i = spline.getLastIndexFromNorm(t, &frac);
    // tagAt (0x1401eea90): 0 out of range.
    const int tag = i < spline.points.size() ? spline.points[i].tag : 0;
    double ip = static_cast<double>((static_cast<float>(tag + 1) - static_cast<float>(tag)) * frac + static_cast<float>(tag));
    const float f = static_cast<float>(std::modf(ip, &ip));
    const auto n = static_cast<std::uint64_t>(payloads.size());
    const auto ai = static_cast<std::size_t>(static_cast<std::uint64_t>(static_cast<std::int64_t>(static_cast<int>(ip))) % n);
    const auto bi = static_cast<std::size_t>(static_cast<std::uint64_t>(static_cast<std::int64_t>(static_cast<int>(ai) + 1)) % n);
    const AISplinePayload& a = payloads[ai];
    const AISplinePayload& b = payloads[bi];
    auto lerp = [f](float x, float y) { return (y - x) * f + x; };
    out.camber = lerp(a.camber, b.camber);
    out.direction = lerp(a.direction, b.direction);
    out.gas = lerp(a.gas, b.gas);
    out.length = lerp(a.length, b.length);
    out.normal = normalize({lerp(a.normal.x, b.normal.x), lerp(a.normal.y, b.normal.y), lerp(a.normal.z, b.normal.z)});
    out.radius = lerp(a.radius, b.radius);
    out.sides[0] = lerp(a.sides[0], b.sides[0]);
    out.sides[1] = lerp(a.sides[1], b.sides[1]);
    out.speedMS = lerp(a.speedMS, b.speedMS);
    out.brake = lerp(a.brake, b.brake);
    out.forwardVector = normalize({lerp(a.forwardVector.x, b.forwardVector.x), lerp(a.forwardVector.y, b.forwardVector.y),
                                   lerp(a.forwardVector.z, b.forwardVector.z)});
    out.grade = lerp(a.grade, b.grade);
    out.grip = lerp(a.grip, b.grip);
    out.distFromCorner = lerp(a.distFromCorner, b.distFromCorner);
    out.distFromNextCorner = lerp(a.distFromNextCorner, b.distFromNextCorner);
    out.isPitlane = a.isPitlane || b.isPitlane;
    return out;
}

} // namespace oac::physics
