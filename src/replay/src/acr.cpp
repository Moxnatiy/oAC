#include "replay/acr.h"

#include "core/crt.h"

#include <cstring>

namespace oac::replay {

float halfToFloat(std::uint16_t h) {
    const std::uint32_t sign = static_cast<std::uint32_t>(h & 0x8000u) << 16;
    std::uint32_t exp = (h >> 10) & 0x1fu;
    std::uint32_t man = h & 0x3ffu;
    std::uint32_t bits;
    if (exp == 0x1f) {
        bits = sign | 0x7f800000u | (man << 13); // inf, NaN
    } else if (exp != 0) {
        bits = sign | ((exp + 112) << 23) | (man << 13);
    } else if (man == 0) {
        bits = sign; // ±0
    } else {
        // Subnormal: normalise.
        exp = 113;
        while (!(man & 0x400u)) {
            man <<= 1;
            --exp;
        }
        bits = sign | (exp << 23) | ((man & 0x3ffu) << 13);
    }
    float f;
    std::memcpy(&f, &bits, 4);
    return f;
}

namespace {

class Reader {
public:
    explicit Reader(std::span<const std::uint8_t> b) : b_(b) {}
    bool ok() const { return ok_; }
    std::size_t pos() const { return pos_; }
    bool atEnd() const { return pos_ == b_.size(); }

    template <typename T> T get() {
        T v{};
        if (pos_ + sizeof(T) > b_.size()) {
            ok_ = false;
            return v;
        }
        std::memcpy(&v, b_.data() + pos_, sizeof(T));
        pos_ += sizeof(T);
        return v;
    }
    void raw(void* dst, std::size_t n) {
        if (pos_ + n > b_.size()) {
            ok_ = false;
            return;
        }
        std::memcpy(dst, b_.data() + pos_, n);
        pos_ += n;
    }
    // ksLoadString: u32 length, then the bytes.
    std::string str() {
        const std::uint32_t n = get<std::uint32_t>();
        if (!ok_ || pos_ + n > b_.size()) {
            ok_ = false;
            return {};
        }
        std::string s(reinterpret_cast<const char*>(b_.data() + pos_), n);
        pos_ += n;
        return s;
    }

private:
    std::span<const std::uint8_t> b_;
    std::size_t pos_ = 0;
    bool ok_ = true;
};

// ReplayFrameV15 as 0x110 bytes (acs.pdb offsets).
ReplayFrameV15 decodeFrame(const std::uint8_t* p) {
    ReplayFrameV15 f;
    auto at = [p](std::size_t off, void* dst, std::size_t n) { std::memcpy(dst, p + off, n); };
    at(0x0, &f.bodyTranslation, 12);
    at(0xc, f.bodyOrientation.data(), 6);
    at(0x14, &f.worldTranslation, 12);
    at(0x20, f.worldOrientation.data(), 6);
    at(0x28, f.susTranslation.data(), 48);
    at(0x58, f.susOrientation.data(), 24);
    at(0x70, f.tyreTranslation.data(), 48);
    at(0xa0, f.tyreOrientation.data(), 24);
    at(0xb8, f.velocity.data(), 6);
    at(0xbe, &f.engineRPM, 2);
    at(0xc0, f.wheelAngularSpeed.data(), 8);
    at(0xc8, f.tyreSlipAngle.data(), 8);
    at(0xd0, f.slipRatio.data(), 8);
    at(0xd8, f.ndSlip.data(), 8);
    at(0xe0, f.load.data(), 8);
    at(0xe8, &f.steer, 2);
    at(0xea, &f.bodyworkVolume, 2);
    at(0xec, &f.transmissionLoad, 2);
    at(0xee, &f.drivetrainSpeed, 2);
    at(0xf0, &f.lapTime, 4);
    at(0xf4, &f.lastLap, 4);
    at(0xf8, &f.bestLap, 4);
    at(0xfc, &f.fuel, 1);
    at(0xfd, &f.fuelLaps, 1);
    at(0xfe, &f.gear, 1);
    at(0xff, f.tyreDirtyLevel.data(), 4);
    at(0x103, f.damageZoneLevel.data(), 5);
    at(0x108, &f.gas, 1);
    at(0x109, &f.brake, 1);
    at(0x10a, &f.lapCount, 1);
    at(0x10b, &f.boh, 1);
    at(0x10c, &f.status, 4);
    return f;
}

} // namespace

ParseResult parseAcr(std::span<const std::uint8_t> bytes) {
    ParseResult out;
    Reader r(bytes);
    Replay rp;
    rp.version = r.get<std::int32_t>();
    const int v = rp.version;
    if (v >= 13) {
        rp.recordIntervalMS = r.get<double>();
        rp.weather = r.str();
    }
    rp.track = r.str();
    if (v > 13) rp.trackLayout = r.str();
    const std::uint32_t carCount = r.get<std::uint32_t>();
    if (v > 1) rp.recordingIndex = r.get<std::uint32_t>();
    if (v > 7) {
        const std::uint32_t frames = r.get<std::uint32_t>();
        std::uint32_t objects = 0;
        if (v > 10) objects = r.get<std::uint32_t>();
        if (!r.ok()) {
            out.error = "truncated header";
            return out;
        }
        rp.frameInfo.resize(frames);
        for (auto& fi : rp.frameInfo) {
            if (v < 9) {
                // A float converted to half (float2half_impl): not ported —
                // no such replay is at hand.
                out.error = "frame information before version 9 is not supported";
                return out;
            }
            fi.sunAngle = r.get<std::uint16_t>();
            if (v >= 10) fi.lbIndex = r.get<std::int16_t>();
            if (v > 10) {
                fi.trackObjects.resize(objects);
                for (auto& t : fi.trackObjects) {
                    r.raw(t.euler.data(), 6);
                    r.raw(t.translation.data(), 6);
                }
            }
        }
    }
    if (carCount > 0 && v < 15) {
        out.error = "Loading replay with version <15 is no longer supported";
        return out;
    }
    rp.cars.resize(carCount);
    for (auto& c : rp.cars) {
        c.model = r.str();
        c.driverName = r.str();
        c.nationCode = r.str();
        if (c.nationCode.size() > 3) c.nationCode = "AC";
        c.team = r.str();
        c.skin = r.str();
        // ReplayRecorder::load: ReplayRecorderMetaData {frameCount,
        // numberOfWings}, then per frame the frame (version 15:
        // ReplayFrameV15, converted by convertReplayFormat 0x14015d4b0 — the
        // conversion is not ported; the stored frame is kept), 4 bytes of
        // ReplayFrameAdditionalInfo (version ≥ 6), numberOfWings × 4 bytes.
        const std::uint32_t frames = r.get<std::uint32_t>();
        c.numberOfWings = r.get<std::uint32_t>();
        if (!r.ok()) break;
        c.frames.reserve(frames);
        c.additionalInfo.resize(frames);
        c.wingStatus.resize(static_cast<std::size_t>(frames) * c.numberOfWings);
        std::uint8_t buf[0x110];
        for (std::uint32_t k = 0; k < frames && r.ok(); ++k) {
            r.raw(buf, sizeof buf);
            c.frames.push_back(decodeFrame(buf));
            r.raw(&c.additionalInfo[k], 4);
            for (std::uint32_t w = 0; w < c.numberOfWings; ++w) c.wingStatus[k * c.numberOfWings + w] = r.get<std::uint32_t>();
        }
        // Laps: a count (above 9999 the original stops loading), then 8 bytes each.
        const std::uint32_t laps = r.get<std::uint32_t>();
        if (laps > 9999) {
            out.error = "lap count above 9999";
            return out;
        }
        c.laps.resize(laps);
        for (auto& l : c.laps) {
            l.time = r.get<std::uint32_t>();
            const std::uint32_t valid = r.get<std::uint32_t>();
            l.isValid = (valid & 0xffu) != 0;
        }
    }
    if (v > 9 && r.ok()) {
        const std::uint32_t entries = r.get<std::uint32_t>();
        rp.leaderboard.resize(entries);
        for (auto& e : rp.leaderboard) {
            e.resize(carCount);
            for (auto& row : e) {
                row.carIndex = r.get<std::uint32_t>();
                row.time = r.get<float>();
                row.isValid = r.get<std::int32_t>();
                row.laps = r.get<std::uint32_t>();
                row.gap = r.get<float>();
            }
        }
    }
    if (!r.ok()) {
        out.error = "truncated file";
        return out;
    }
    if (!r.atEnd()) {
        out.error = "bytes left after the leaderboard";
        return out;
    }
    out.replay = std::move(rp);
    return out;
}

core::mat44f fromEuler(const core::vec3f& e, const core::vec3f& t) {
    // mat44f::createFromAxisAngle (0x1400571a0): c = cosf(a), s = sinf(a),
    // k = 1 − c; M11 = x·x·k + c, M22 = y·y·k + c, M33 = z·z·k + c,
    // M12 = z·s + y·x·k, M21 = y·x·k − z·s, M13 = z·x·k − y·s,
    // M31 = y·s + z·x·k, M32 = z·y·k − x·s, M23 = x·s + z·y·k.
    auto axisAngle = [](float x, float y, float z, float a) {
        const float c = crt::cosf(a), s = crt::sinf(a), k = 1.0f - c;
        core::mat44f m;
        const float yx = y * x * k, zy = z * y * k, zx = z * x * k;
        m.M11 = x * x * k + c;
        m.M22 = y * y * k + c;
        m.M33 = z * z * k + c;
        m.M12 = z * s + yx;
        m.M21 = yx - z * s;
        m.M13 = zx - y * s;
        m.M31 = y * s + zx;
        m.M32 = zy - x * s;
        m.M23 = x * s + zy;
        return m;
    };
    // createFromEuler (0x140118ef0): M = R·M for Ry(−e.x), Rx(e.y), Rz(e.z)
    // in that order (XMMatrixMultiply 0x140056cf0 takes the new rotation in
    // XMM0–3 as its left operand, the matrix so far through RDX).
    core::mat44f m;
    m = core::mul(axisAngle(0, 1, 0, -e.x), m);
    m = core::mul(axisAngle(1, 0, 0, e.y), m);
    m = core::mul(axisAngle(0, 0, 1, e.z), m);
    // Then the signs of M12, M21, M23, M32 are flipped (XORPS with the sign
    // mask after the last multiply, 0x140118fe0..). With them the matrix is
    // what ReplayRecorder::recordFrame encoded: x = atan2f(−M31, M33),
    // y = asinf(M32), z = atan2f(−M12, M22) (0x1401609d0).
    m.M12 = -m.M12;
    m.M21 = -m.M21;
    m.M23 = -m.M23;
    m.M32 = -m.M32;
    m.M41 = t.x;
    m.M42 = t.y;
    m.M43 = t.z;
    return m;
}

} // namespace oac::replay
