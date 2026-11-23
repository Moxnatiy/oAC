#include "camera_mode_start.h"

#include "config/ini.h"

#include <cmath>

namespace oac::app {

namespace {

constexpr float kInvRandMax = 3.05185094e-05f; // 0x38000100

float jitter(core::CrtRandom& rng, float scale, float offset) {
    return static_cast<float>(rng.rand()) * kInvRandMax * scale - offset;
}

} // namespace

bool isInPit(const core::mat44f& w, const core::mat44f& p) {
    const float dy = w.M42 - p.M42, dx = w.M41 - p.M41, dz = w.M43 - p.M43;
    const float s = dy * dy + dx * dx + dz * dz;
    const float d = s != 0.0f ? std::sqrt(s) : 0.0f;
    return d < 1.5f;
}

CameraModeStart::CameraModeStart(const std::filesystem::path& root, const std::string& track, const std::string& layout) {
    const std::string dir = layout.empty() ? "content/tracks/" + track : "content/tracks/" + track + "/" + layout;
    if (const auto ini = config::Ini::load((root / dir / "data" / "crew.ini").string())) {
        crewSide_ = -ini->getFloat("HEADER", "SIDE").value_or(0.0f);
    }
}

StartCameraOut CameraModeStart::updateCar(float dt, const StartCameraCar& car, core::CrtRandom& rng) {
    // The contact points' mean x and z, the first one's y (0x140060550..).
    float sx = 0.0f, sz = 0.0f;
    for (const core::vec3f& c : car.contact) {
        sx = sx + c.x;
        sz = sz + c.z;
    }
    const core::mat44f& m = car.worldMatrix;
    const core::vec3f carPos{m.M41, m.M42, m.M43};
    const float cx = sx * 0.25f, cz = sz * 0.25f; // 0x1404ada50
    // The driver's side (COMISS 0, eyes.x / JBE): −1 when eyes.x < 0; in
    // the pit the crew's side.
    float side = car.driverEyesPosition.x < 0.0f ? -1.0f : 1.0f;
    if (isInPit(m, car.pitPosition)) side = crewSide_;
    // e = (−row3)·2 + (((row1·3)·side) + c) per x and z (0x14006063f..);
    // y = contact[0].y + 1.75 (0x1404ada5c).
    const float ex = -m.M31 * 2.0f + (m.M11 * 3.0f * side + cx);
    const float ez = -m.M33 * 2.0f + (m.M13 * 3.0f * side + cz);
    const float ey = car.contact[0].y + 1.75f;
    if (dt > 0.5f) dt = 0.5f;
    if (posBlend_ < 0.0f) {
        posBlend_ = 2.0f;
        targetPos_ = {ex, ey, ez};
        targetCarPos_ = carPos;
    }
    if (1.0f < targetCarPosBlend_ || isFirstFrameCounter_ < 100) {
        currentTarget_ = targetCarPos_;
        const float jz = jitter(rng, 0.200000003f, 0.100000001f);
        const float jy = static_cast<float>(rng.rand()) * kInvRandMax * 0.0f - 0.100000001f;
        const float jx = jitter(rng, 0.200000003f, 0.100000001f);
        targetCarPos_ = {jx + carPos.x, jy + carPos.y, jz + carPos.z};
        if (isFirstFrameCounter_ < 100) {
            targetCarPos_ = carPos;
            currentTarget_ = carPos;
            ++isFirstFrameCounter_;
        }
        targetCarPosBlend_ = 0.0f;
        panVel_ = static_cast<float>(rng.rand()) * kInvRandMax * 0.200000018f + 0.100000001f; // 0x3e4cccce
    }
    if (1.0f < posBlend_) {
        posBlend_ = 0.0f;
        currentPos_ = targetPos_;
        const float jz = jitter(rng, 0.600000024f, 0.300000012f);
        const float jx = jitter(rng, 0.600000024f, 0.300000012f);
        targetPos_ = {jx + ex, ey, jz + ez};
    }
    const float b = targetCarPosBlend_;
    // s = (3 − b·2)·(b·b): b·b is its own MULSS (0x140060933), then the
    // product (0x140060960).
    const float s = (3.0f - b * 2.0f) * (b * b);
    const core::vec3f look{(targetCarPos_.x - currentTarget_.x) * s + currentTarget_.x,
                           (targetCarPos_.y - currentTarget_.y) * s + currentTarget_.y,
                           (targetCarPos_.z - currentTarget_.z) * s + currentTarget_.z};
    if (dt < 0.5f) targetCarPosBlend_ = dt * panVel_ + b;
    posBlend_ = dt * 0.0399999991f + posBlend_; // 0x3d23d70a
    StartCameraOut out;
    out.matrix = gfx::createTarget({ex, ey, ez}, look);
    if (dt < 1.0f) phase_ = dt + phase_;
    return out;
}

} // namespace oac::app
