#include "camera_on_board.h"

#include "core/crt.h"
#include "gfx/camera.h"

#include <cmath>

namespace oac::app {

namespace {

// The sign the head rotation takes: x ≤ 0 → (0 ≤ x → 0, else −1), else 1.
float signOf(float x) { return x <= 0.0f ? (0.0f <= x ? 0.0f : -1.0f) : 1.0f; }

} // namespace

float SinSignalGenerator::getValue() const { return oac::crt::sinf(static_cast<float>(value) * 0.00100000005f); }

SignalGenerator3D::SignalGenerator3D() {
    sins[0].step(0.5f); // 0x3f000000
    sins[1].step(1.5f); // 0x3fc00000
}

void SignalGenerator3D::step(float dt, core::CrtRandom& rng) {
    for (SinSignalGenerator& s : sins) {
        const float r = static_cast<float>(rng.rand());
        s.step((r * 3.05185094e-5f * dt - dt) * randomBlend + dt); // 0x38000100
    }
}

core::vec3f SignalGenerator3D::getValue() {
    sins[0].freqScale = freqScale.x;
    sins[1].freqScale = freqScale.y;
    sins[2].freqScale = freqScale.z;
    const float z = sins[2].getValue();
    const float y = sins[1].getValue();
    const float x = sins[0].getValue();
    return {x * scale.x, y * scale.y, z * scale.z};
}

CameraOnBoard::CameraOnBoard(const config::Ini* onboard, const config::Ini* manager, const config::Ini* car,
                             const config::Ini* view, const ModelBoundariesCoordinates& mb) {
    // The ctor's immediates: gForceMix (−0.002, −0.002, −0.0025)
    // (0xbb03126f, 0xbb03126f, 0xbb23d70a), shakeScale (0.001, 0.0002,
    // 0.00015) (0x3a83126f, 0x3951b717, 0x391d4952), gForceLagMix 0.8,
    // head rotation speed 5, degrees 60, shakeFreq 100.05 (0x42c8199a) on
    // all three, the generator's randomBlend 0.5, shakeMul 1,
    // isWorldAligned true, fov 54, farPlane 15000.
    gForceMix = {-0.00200000009f, -0.00200000009f, -0.00249999994f};
    shakeScale = {0.00100000005f, 0.000199999995f, 0.000150000007f};
    shakeFreq = {100.050003f, 100.050003f, 100.050003f};
    shakeGenerator.randomBlend = 0.5f;
    if (onboard) {
        // camera_onboard.ini: [GFORCES] LAG, [ROTATION] HEAD_MAX_DEGREES,
        // SPEED, [SHAKE] FREQ (getFloat3), RANDOM, [MODE] IS_WORLD_ALIGNED,
        // FOV (0 → 54).
        gForceLagMix = onboard->getFloat("GFORCES", "LAG").value_or(0.0f);
        headRotationDegrees = onboard->getFloat("ROTATION", "HEAD_MAX_DEGREES").value_or(0.0f);
        headRotationSpeed = onboard->getFloat("ROTATION", "SPEED").value_or(0.0f);
        shakeFreq = onboard->getVector3("SHAKE", "FREQ").value_or(core::vec3f{});
        shakeGenerator.randomBlend = onboard->getFloat("SHAKE", "RANDOM").value_or(0.0f);
        isWorldAligned = onboard->getInt("MODE", "IS_WORLD_ALIGNED").value_or(0) != 0;
        onBoardFov = onboard->getFloat("MODE", "FOV").value_or(0.0f);
        if (onBoardFov == 0.0f) onBoardFov = 54.0f;
    }
    if (manager) {
        // camera_manager.ini [SHAKE] GFORCEX/Y/Z scale gForceMix,
        // SHAKEMULT the shake's scale.
        const float gz = manager->getFloat("SHAKE", "GFORCEZ").value_or(0.0f);
        const float gy = manager->getFloat("SHAKE", "GFORCEY").value_or(0.0f);
        const float gx = manager->getFloat("SHAKE", "GFORCEX").value_or(0.0f);
        gForceMix = {gx * gForceMix.x, gy * gForceMix.y, gz * gForceMix.z};
        const float m = manager->getFloat("SHAKE", "SHAKEMULT").value_or(0.0f);
        shakeScale = {m * shakeScale.x, m * shakeScale.y, m * shakeScale.z};
    }
    // Per car (car 0 here): car.ini [GRAPHICS] ON_BOARD_PITCH_ANGLE ·
    // 0.017453f (0x3c8ef998), SHAKE_MUL (0 → 1), ON_BOARD_LOOKBACK_OFFSET
    // (the look-back point — with modelBoundaries, not ported); Documents'
    // cfg/cars/<car>/view.ini [CAMERA] ON_BOARD_PITCH_ANGLE, when the file
    // exists, replaces the pitch as it is (no conversion).
    core::vec3f off{};
    if (car) {
        customPitch = car->getFloat("GRAPHICS", "ON_BOARD_PITCH_ANGLE").value_or(0.0f) * 0.0174530004f;
        shakeMul = car->getFloat("GRAPHICS", "SHAKE_MUL").value_or(0.0f);
        if (shakeMul == 0.0f) shakeMul = 1.0f;
        if (car->hasKey("GRAPHICS", "ON_BOARD_LOOKBACK_OFFSET"))
            off = car->getVector3("GRAPHICS", "ON_BOARD_LOOKBACK_OFFSET").value_or(core::vec3f{});
    }
    // The look-back point: ((right + left) · 0.5f + off.x, off.y + top,
    // off.z + rear) of CarAvatar::modelBoundaries.
    lookBackPoint = {(mb.right + mb.left) * 0.5f + off.x, off.y + mb.top, off.z + mb.rear};
    if (view) customPitch = view->getFloat("CAMERA", "ON_BOARD_PITCH_ANGLE").value_or(0.0f);
}

void CameraOnBoard::update(float dt, const OnBoardCar& car, render::Camera& camera, core::CrtRandom& rng) {
    // (A replay's timeMult, the triple screen, the radial blur's speed: not ported.)
    const core::mat44f& b = car.bodyMatrix;
    // heading = −body row 3 · −1.0f (0x1404abb9c), up = body row 2, each
    // normalised: √((y² + x²) + z²), × 1/length.
    core::vec3f h{-b.M31 * -1.0f, -b.M32 * -1.0f, -b.M33 * -1.0f};
    float l = std::sqrt(h.y * h.y + h.x * h.x + h.z * h.z);
    if (l != 0.0f) {
        const float inv = 1.0f / l;
        h = {h.x * inv, inv * h.y, inv * h.z};
    }
    core::vec3f u{b.M21, b.M22, b.M23};
    l = std::sqrt(u.y * u.y + u.x * u.x + u.z * u.z);
    if (l != 0.0f) {
        const float inv = 1.0f / l;
        u = {u.x * inv, inv * u.y, inv * u.z};
    }
    if (isWorldAligned) {
        // The heading flattened (y 0, √(z² + x²)), up (0, 1, 0).
        h.y = 0.0f;
        l = std::sqrt(h.z * h.z + h.x * h.x);
        if (l != 0.0f) {
            const float inv = 1.0f / l;
            h = {h.x * inv, inv * 0.0f, h.z * inv};
        }
        u = {0.0f, 1.0f, 0.0f};
    }
    gfx::setFromHeadingUp(camera.matrix, h, u);
    camera.fov = onBoardFov;
    camera.farPlane = farPlane;
    camera.nearPlane = 0.0500000007f; // 0x3d4ccccd
    // ("ON_BOARD" as the camera's name, chromatic aberration and lens
    // flare off, setShadowMapsSplits(1.3, 80, 250, 500), the exposure
    // CarAvatar::onBoardExposure and Sim::hdrLevels: the caller's.)
    // The eyes: driverEyesPosition through bodyMatrix.
    const core::vec3f& e = car.driverEyesPosition;
    const float ex = e.y * b.M21 + e.x * b.M11 + e.z * b.M31 + b.M41;
    const float ey = e.x * b.M12 + e.y * b.M22 + e.z * b.M32 + b.M42;
    const float ez = e.x * b.M13 + e.y * b.M23 + e.z * b.M33 + b.M43;
    // Not in VR (or assetto_corsa.ini [VR] ENABLE_CAMERA_SHAKE): the
    // g-force offset and the shake.
    const float gz = gForceMix.z * car.accG.z;
    const float gy = gForceMix.y * car.accG.y;
    const float gx = gForceMix.x * car.accG.x;
    const float wx = gy * b.M21 + gx * b.M11 + gz * b.M31;
    const float wy = gy * b.M22 + gx * b.M12 + gz * b.M32;
    const float wz = gy * b.M23 + gx * b.M13 + gz * b.M33;
    gForceMixCurrentOffset.x = wx + (gForceMixCurrentOffset.x - wx) * gForceLagMix;
    gForceMixCurrentOffset.y = (gForceMixCurrentOffset.y - wy) * gForceLagMix + wy;
    gForceMixCurrentOffset.z = (gForceMixCurrentOffset.z - wz) * gForceLagMix + wz;
    // k = clamp(speed · 0.01f (0x3c23d70a), 0, 1), 0 while still.
    float k = car.speed * 0.00999999978f;
    k = (k <= 1.0f) ? (k < 0.0f ? 0.0f : k) : 1.0f;
    if (stillCamera) k = 0.0f;
    shakeGenerator.freqScale = {k * shakeFreq.x, k * shakeFreq.y, k * shakeFreq.z};
    shakeGenerator.scale = {k * shakeScale.x, k * shakeScale.y, k * shakeScale.z};
    shakeGenerator.step(dt, rng);
    const core::vec3f s = shakeGenerator.getValue();
    // m = clamp(speed · 0.3f (0x3e99999a), 0, 1).
    float m = car.speed * 0.300000012f;
    m = (m <= 1.0f) ? (m < 0.0f ? 0.0f : m) : 1.0f;
    camera.matrix.M41 = (shakeMul * gForceMixCurrentOffset.x + s.y * b.M21 + s.x * b.M11 + s.z * b.M31) * m + ex;
    camera.matrix.M42 = (shakeMul * gForceMixCurrentOffset.y + s.x * b.M12 + s.y * b.M22 + s.z * b.M32) * m + ey;
    camera.matrix.M43 = (shakeMul * gForceMixCurrentOffset.z + s.x * b.M13 + s.y * b.M23 + s.z * b.M33) * m + ez;
    // TrackIR: not ported. Glancing back (bit 9, or left and right
    // together): lookBack; otherwise lookLeftRight.
    if (!car.lookingBack && (!car.lookingLeft || !car.lookingRight)) lookLeftRight(dt, car, camera);
    else lookBack(car, camera);
    // (AudioEngine::setListener: not ported.)
}

void CameraOnBoard::lookBack(const OnBoardCar& car, render::Camera& camera) {
    const core::mat44f& b = car.bodyMatrix;
    const core::vec3f& p = lookBackPoint;
    camera.matrix.M41 = p.y * b.M21 + p.x * b.M11 + p.z * b.M31 + b.M41;
    camera.matrix.M42 = p.y * b.M22 + p.x * b.M12 + p.z * b.M32 + b.M42;
    camera.matrix.M43 = p.y * b.M23 + p.x * b.M13 + p.z * b.M33 + b.M43;
    camera.rotateHeading(3.14154005f); // 0x40490efe, the binary's "π" (not 0x40490fdb)
}

void CameraOnBoard::lookLeftRight(float dt, const OnBoardCar& car, render::Camera& camera) {
    // lookLeftRight (0x1400c9b80): s = 1 (left), −1 (right), else 0.
    float s = 0.0f;
    if (car.lookingLeft) s = 1.0f;
    if (car.lookingRight) s = -1.0f;
    const float cur = headRotationAnimation;
    const float step = dt * headRotationSpeed;
    // target = |s · degrees| · 0.017453f (0x3c8ef998).
    const float target = std::fabs(s * headRotationDegrees) * 0.0174530004f;
    bool done = false;
    if (step < target - std::fabs(cur)) {
        headRotationAnimation = step * s + cur;
        done = true;
    } else if (target != 0.0f && signOf(s) == signOf(cur)) {
        headRotationAnimation = target * s;
        done = true;
    }
    if (!done) {
        // Back towards 0: (|cur| − step) · sign(cur); 0 when within a step.
        const float r = (std::fabs(cur) - step) * signOf(cur);
        headRotationAnimation = r;
        if (std::fabs(r) - step < step) headRotationAnimation = 0.0f;
    }
    camera.rotateHeading(customYaw + headRotationAnimation);
    camera.rotatePitch(customPitch);
}

} // namespace oac::app
