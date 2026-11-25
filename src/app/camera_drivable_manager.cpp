#include "camera_drivable_manager.h"

#include "core/transform.h"
#include "gfx/camera.h"

#include <cmath>

namespace oac::app {

namespace {

constexpr float kDeg = 0.0174530004f; // 0x1414196dc
constexpr float kPi = 3.14154005f;    // 0x40490efe — the binary's "π" (not 0x40490fdb)

float signOf(float x) { return x <= 0.0f ? (0.0f <= x ? 0.0f : -1.0f) : 1.0f; }

// p through a row-vector matrix, the sums as the functions add them.
core::vec3f throughBody(const core::vec3f& p, const core::mat44f& m) {
    return {p.y * m.M21 + p.x * m.M11 + p.z * m.M31 + m.M41, p.x * m.M12 + p.y * m.M22 + p.z * m.M32 + m.M42,
            p.x * m.M13 + p.y * m.M23 + p.z * m.M33 + m.M43};
}

} // namespace

CameraDrivableManager::CameraDrivableManager(const config::Ini* drivable, const config::Ini* manager, const config::Ini* onboard,
                                             const config::Ini* car, const config::Ini* dashCam, const config::Ini* chaseCam,
                                             const ModelBoundariesCoordinates& mb) {
    // The ctor's defaults (0x1400c4a80): chase 4.5 / 1.9 / 0 twice,
    // isWorldAligned false, accGXMul 0.4, accGZMul −0.2, chaseCamFilter 3,
    // rotationDegrees 60, rotationSpeed 1; cameraMatrix the identity with
    // (0, 1.9, −4.5); eChase.
    cameraMatrix.M41 = 0.0f;
    cameraMatrix.M42 = 1.89999998f;
    cameraMatrix.M43 = -4.5f;
    // system/cfg/camera_drivable.ini [ROTATION] MAX_DEGREES, SPEED.
    if (drivable) {
        rotationDegrees = drivable->getFloat("ROTATION", "MAX_DEGREES").value_or(0.0f);
        rotationSpeed = drivable->getFloat("ROTATION", "SPEED").value_or(0.0f);
    }
    // Documents' cfg/camera_manager.ini [SHAKE] GFORCEX, GFORCEZ scale the
    // accG multipliers.
    if (manager) {
        accGXMul = manager->getFloat("SHAKE", "GFORCEX").value_or(0.0f) * accGXMul;
        accGZMul = manager->getFloat("SHAKE", "GFORCEZ").value_or(0.0f) * accGZMul;
    }
    // Documents' cfg/camera_onboard.ini [MODE] IS_WORLD_ALIGNED and
    // [ROTATION] SPEED (it replaces camera_drivable.ini's speed).
    if (onboard) {
        isWorldAligned = onboard->getInt("MODE", "IS_WORLD_ALIGNED").value_or(0) != 0;
        rotationSpeed = onboard->getFloat("ROTATION", "SPEED").value_or(0.0f);
    }
    // Per car: data/car.ini [GRAPHICS] BUMPER_CAMERA_POS, BONNET_CAMERA_POS,
    // BUMPER_CAMERA_PITCH and BONNET_CAMERA_PITCH · 0.017453f,
    // DRIVABLE_LOOKBACK_OFFSET (hasKey); data/dash_cam.ini [DASH_CAM] POS
    // (and EXP → CarAvatar::dashBoardExposure, not used here);
    // camera_manager.ini [AUDIO] BONNET_EXTERNAL, BUMPER_EXTERNAL.
    core::vec3f off{};
    if (car) {
        def.bumperCameraPos = car->getVector3("GRAPHICS", "BUMPER_CAMERA_POS").value_or(core::vec3f{});
        def.bonnetCameraPos = car->getVector3("GRAPHICS", "BONNET_CAMERA_POS").value_or(core::vec3f{});
        def.bumperCameraPitch = car->getFloat("GRAPHICS", "BUMPER_CAMERA_PITCH").value_or(0.0f) * kDeg;
        def.bonnetCameraPitch = car->getFloat("GRAPHICS", "BONNET_CAMERA_PITCH").value_or(0.0f) * kDeg;
        if (car->hasKey("GRAPHICS", "DRIVABLE_LOOKBACK_OFFSET"))
            off = car->getVector3("GRAPHICS", "DRIVABLE_LOOKBACK_OFFSET").value_or(core::vec3f{});
    }
    if (dashCam) def.dashCameraPos = dashCam->getVector3("DASH_CAM", "POS").value_or(core::vec3f{});
    if (manager) {
        if (manager->hasKey("AUDIO", "BONNET_EXTERNAL")) def.bonnetExternalSound = manager->getInt("AUDIO", "BONNET_EXTERNAL").value_or(0) != 0;
        if (manager->hasKey("AUDIO", "BUMPER_EXTERNAL")) def.bumperExternalSound = manager->getInt("AUDIO", "BUMPER_EXTERNAL").value_or(0) != 0;
    }
    lookBackPoint = {(mb.right + mb.left) * 0.5f + off.x, off.y + mb.top, off.z + mb.rear};
    // initChaseCamFromINI (0x1400c61c0): system/cfg/chase_cam.ini [CHASE_0],
    // [CHASE_1] DISTANCE, PITCH (as it is), HEIGHT.
    if (chaseCam) {
        for (int i = 0; i < 2; ++i) {
            const std::string s = "CHASE_" + std::to_string(i);
            chaseCamData[i].distance = chaseCam->getFloat(s, "DISTANCE").value_or(0.0f);
            chaseCamData[i].pitchRAD = chaseCam->getFloat(s, "PITCH").value_or(0.0f);
            chaseCamData[i].height = chaseCam->getFloat(s, "HEIGHT").value_or(0.0f);
        }
    }
}

bool CameraDrivableManager::nextMode() {
    currentMode = static_cast<DrivableCamera>(static_cast<int>(currentMode) + 1);
    if (4 < static_cast<int>(currentMode)) {
        currentMode = DrivableCamera::Chase;
        return true;
    }
    return false;
}

DrivableCameraOut CameraDrivableManager::update(float dt, const DrivableCar& car, render::Camera& camera, float onboardFov,
                                                float onboardFar) {
    // update (0x1400c6a30): nearPlane 0.1f (0x3dcccccd), farPlane 15000
    // (0x466a6000), then the mode; the exposure (onBoard/dashBoard/
    // outBoard) and the HDR levels: the caller's; then updateLook.
    DrivableCameraOut out;
    out.nearPlane = 0.100000001f;
    out.farPlane = 15000.0f;
    switch (currentMode) {
    case DrivableCamera::Chase:
        chaseIndex = 0;
        updateChase(dt, car, camera, out);
        break;
    case DrivableCamera::Chase2:
        chaseIndex = 1;
        updateChase(dt, car, camera, out);
        break;
    case DrivableCamera::Bonnet: updateBonnet(car, camera, out); break;
    case DrivableCamera::Bumper: updateBumper(car, camera, out); break;
    case DrivableCamera::Dash: updateDash(car, camera, out, onboardFov, onboardFar); break;
    }
    updateLook(dt, car, camera);
    camera.fov = out.fov;
    camera.nearPlane = out.nearPlane;
    camera.farPlane = out.farPlane;
    return out;
}

void CameraDrivableManager::updateChase(float dt, const DrivableCar& car, render::Camera& camera, DrivableCameraOut& out) {
    // updateChase (0x1400c7120). cameraMatrix: the identity with (0, ±height,
    // −distance) — the height negated when the car is upside down
    // (worldMatrix.M22 ≤ 0).
    const ChaseCamData& c = chaseCamData[chaseIndex];
    cameraMatrix = core::mat44f{};
    cameraMatrix.M43 = -c.distance;
    cameraMatrix.M42 = 0.0f < car.world.M22 ? c.height : -c.height;
    cameraMatrix.M41 = 0.0f;
    // k = clamp((speed · 3.6f) · 0.1f, 0, 1).
    float k = car.speed * 3.5999999f * 0.100000001f;
    k = (k <= 1.0f) ? (k < 0.0f ? 0.0f : k) : 1.0f;
    const float s[4] = {10.0f, 50.0f, 150.0f, 500.0f}; // 0x41200000, 0x42480000, 0x43160000, 0x43fa0000
    for (int i = 0; i < 4; ++i) out.splits[i] = s[i];
    // The target offset: x + clamp(accG.x · accGXMul, ±0.5) · k, z +
    // clamp(accG.z · accGZMul, ±0.5) · k (NaN → 0.5).
    const float y = cameraMatrix.M42;
    const float ax = car.accG.x * accGXMul;
    const float cx = (ax <= 0.5f) ? (ax < -0.5f ? -0.5f : ax) : 0.5f;
    const float az = car.accG.z * accGZMul;
    const float cz = (az <= 0.5f) ? (-0.5f <= az ? az : -0.5f) : 0.5f;
    const float tx = cameraMatrix.M41 + cx * k;
    const float tz = cameraMatrix.M43 + cz * k;
    // Further than √2 from the current offset (dy² + dx² + dz² ≥ 2) it
    // jumps; else filtered by clamp(dt · chaseCamFilter, 0, 1); under 2 km/h
    // it jumps too.
    const float dy = currentOffset.y - y, dx = currentOffset.x - tx, dz = currentOffset.z - tz;
    if (2.0f <= dy * dy + dx * dx + dz * dz) {
        currentOffset = {tx, y, tz};
    } else {
        const float fk = dt * chaseCamFilter;
        const float f = (fk <= 1.0f) ? (fk < 0.0f ? 0.0f : fk) : 1.0f;
        currentOffset = {(tx - currentOffset.x) * f + currentOffset.x, (y - currentOffset.y) * f + currentOffset.y,
                         (tz - currentOffset.z) * f + currentOffset.z};
    }
    if (car.speed * 3.5999999f < 2.0f) currentOffset = {tx, y, tz};
    // The eye: the offset through the body's rotation from the rear axle's
    // middle ((suspension 2 + suspension 3) · 0.5); the target 4 m ahead of
    // it along the body (−row 3 · −4.0f).
    const core::mat44f& b = car.bodyMatrix;
    const core::mat44f& r2 = car.rearSuspension[0];
    const core::mat44f& r3 = car.rearSuspension[1];
    const core::vec3f rear{(r2.M41 + r3.M41) * 0.5f, (r2.M42 + r3.M42) * 0.5f, (r2.M43 + r3.M43) * 0.5f};
    const core::vec3f& o = currentOffset;
    const core::vec3f eye{b.M11 * o.x + b.M21 * o.y + b.M31 * o.z + rear.x, b.M12 * o.x + b.M22 * o.y + b.M32 * o.z + rear.y,
                          b.M13 * o.x + b.M23 * o.y + b.M33 * o.z + rear.z};
    const core::vec3f target{rear.x + -b.M31 * -4.0f, rear.y + -b.M32 * -4.0f, rear.z + -b.M33 * -4.0f};
    camera.matrix = gfx::createTarget(eye, target);
    out.fov = 60.0f; // 0x42700000
    camera.rotatePitch(c.pitchRAD);
    // The glances (actionsState): not back and not both sides → turn the
    // view about the car by rotationChase (± degrees, by rotationSpeed); no
    // glance and rotationChase 0: nothing more.
    float rot;
    float z = cameraMatrix.M43;
    if (!car.lookingBack && (!car.lookingLeft || !car.lookingRight)) {
        const float step = dt * rotationSpeed;
        const float sdir = car.lookingLeft ? 1.0f : (car.lookingRight ? -1.0f : 0.0f);
        const float r = rotationChase;
        if (r == 0.0f && sdir == 0.0f) return;
        if (sdir != 0.0f) {
            const float n = sdir * step + r;
            if (std::fabs(n) < rotationDegrees * kDeg) rotationChase = n;
        } else if (std::fabs(r) <= step * 2.0f * kDeg) {
            rotationChase = 0.0f;
        } else {
            const float before = signOf(r);
            rotationChase = -(signOf(r) * step) + r;
            if (signOf(before) != signOf(rotationChase)) rotationChase = 0.0f;
        }
        rot = rotationChase;
    } else {
        // Looking back: π, 2 m further back.
        rot = kPi;
        z = cameraMatrix.M43 - 2.0f;
    }
    const core::mat44f R = core::createFromAxisAngle({0.0f, 1.0f, 0.0f}, rot);
    const float px = cameraMatrix.M41, py = cameraMatrix.M42;
    const core::vec3f p{R.M21 * py + R.M11 * px + R.M31 * z + R.M41, R.M22 * py + R.M12 * px + R.M32 * z + R.M42,
                        R.M23 * py + R.M13 * px + R.M33 * z + R.M43};
    const core::vec3f v{-b.M31 * -4.0f, -b.M32 * -4.0f, -b.M33 * -4.0f};
    const core::vec3f q{R.M21 * v.y + R.M11 * v.x + R.M31 * v.z + R.M41, R.M22 * v.y + R.M12 * v.x + R.M32 * v.z + R.M42,
                        R.M23 * v.y + R.M13 * v.x + R.M33 * v.z + R.M43};
    const core::vec3f pos{p.y * b.M21 + p.x * b.M11 + p.z * b.M31 + b.M41, p.y * b.M22 + p.x * b.M12 + p.z * b.M32 + b.M42,
                          p.y * b.M23 + p.x * b.M13 + p.z * b.M33 + b.M43};
    camera.matrix = gfx::createTarget(pos, {b.M41 + q.x, b.M42 + q.y, b.M43 + q.z});
}

void CameraDrivableManager::updateBonnet(const DrivableCar& car, render::Camera& camera, DrivableCameraOut& out) {
    // updateBonnet (0x1400c6ba0): splits (2, 30, 150, 500), fov 60; heading
    // (−world row 3) · −1, up world row 2 (not normalised); pitch; the
    // bonnet point through the world matrix; nearPlane 0.05f.
    const float s[4] = {2.0f, 30.0f, 150.0f, 500.0f};
    for (int i = 0; i < 4; ++i) out.splits[i] = s[i];
    out.fov = 60.0f;
    const core::mat44f& w = car.world;
    gfx::setFromHeadingUp(camera.matrix, {-w.M31 * -1.0f, -w.M32 * -1.0f, -w.M33 * -1.0f}, {w.M21, w.M22, w.M23});
    camera.rotatePitch(def.bonnetCameraPitch);
    const core::vec3f& p = def.bonnetCameraPos;
    camera.matrix.M43 = p.x * w.M13 + p.y * w.M23 + p.z * w.M33 + w.M43;
    camera.matrix.M41 = p.y * w.M21 + p.x * w.M11 + p.z * w.M31 + w.M41;
    camera.matrix.M42 = p.x * w.M12 + p.y * w.M22 + p.z * w.M32 + w.M42;
    out.nearPlane = 0.0500000007f;
}

void CameraDrivableManager::updateBumper(const DrivableCar& car, render::Camera& camera, DrivableCameraOut& out) {
    // updateBumper (0x1400c6df0): splits (10, 50, 150, 500), fov 60, near
    // 0.05f; heading (−body row 3) · −1 and up body row 2, each normalised
    // (√((y² + x²) + z²), × 1/length); pitch; the bumper point through the
    // physics world matrix.
    const float s[4] = {10.0f, 50.0f, 150.0f, 500.0f};
    for (int i = 0; i < 4; ++i) out.splits[i] = s[i];
    out.fov = 60.0f;
    out.nearPlane = 0.0500000007f;
    const core::mat44f& b = car.bodyMatrix;
    core::vec3f h{-b.M31 * -1.0f, -b.M32 * -1.0f, -b.M33 * -1.0f};
    core::vec3f u{b.M21, b.M22, b.M23};
    float l = std::sqrt(h.y * h.y + h.x * h.x + h.z * h.z);
    if (l != 0.0f) {
        const float inv = 1.0f / l;
        h = {h.x * inv, h.y * inv, h.z * inv};
    }
    l = std::sqrt(u.y * u.y + u.x * u.x + u.z * u.z);
    if (l != 0.0f) {
        const float inv = 1.0f / l;
        u = {u.x * inv, u.y * inv, u.z * inv};
    }
    gfx::setFromHeadingUp(camera.matrix, h, u);
    camera.rotatePitch(def.bumperCameraPitch);
    const core::mat44f& w = car.world;
    const core::vec3f& p = def.bumperCameraPos;
    camera.matrix.M41 = p.y * w.M21 + p.x * w.M11 + p.z * w.M31 + w.M41;
    camera.matrix.M42 = p.x * w.M12 + p.y * w.M22 + p.z * w.M32 + w.M42;
    camera.matrix.M43 = p.x * w.M13 + p.y * w.M23 + p.z * w.M33 + w.M43;
}

void CameraDrivableManager::updateDash(const DrivableCar& car, render::Camera& camera, DrivableCameraOut& out, float fov,
                                       float far) {
    // updateDash (0x1400c7b50): splits (1.3, 80, 250, 500), farPlane and fov
    // the cockpit camera's, near 0.05f, "DASH_CAMERA", no lens flare;
    // heading and up from the physics world matrix (not normalised); the
    // dash point through bodyMatrix.
    const float s[4] = {1.29999995f, 80.0f, 250.0f, 500.0f};
    for (int i = 0; i < 4; ++i) out.splits[i] = s[i];
    out.farPlane = far;
    out.nearPlane = 0.0500000007f;
    out.fov = fov;
    const core::mat44f& w = car.world;
    gfx::setFromHeadingUp(camera.matrix, {-w.M31 * -1.0f, -w.M32 * -1.0f, -w.M33 * -1.0f}, {w.M21, w.M22, w.M23});
    const core::mat44f& b = car.bodyMatrix;
    const core::vec3f& p = def.dashCameraPos;
    camera.matrix.M42 = p.x * b.M12 + p.y * b.M22 + p.z * b.M32 + b.M42;
    camera.matrix.M41 = p.y * b.M21 + p.x * b.M11 + p.z * b.M31 + b.M41;
    camera.matrix.M43 = p.x * b.M13 + p.y * b.M23 + p.z * b.M33 + b.M43;
}

void CameraDrivableManager::updateLook(float dt, const DrivableCar& car, render::Camera& camera) {
    // updateLook (0x1400c7de0): only eBonnet, eBumper, eDash. Back (bit 9,
    // or both sides) → lookBack; else the head-turn animation of
    // CameraOnBoard::lookLeftRight with rotationDegrees / rotationSpeed,
    // then rotateHeading(rotationOffset + rotationAnimation).
    const int m = static_cast<int>(currentMode) - static_cast<int>(DrivableCamera::Bonnet);
    if (m < 0 || 2 < m) return;
    if (car.lookingBack || (car.lookingLeft && car.lookingRight)) {
        lookBack(car, camera);
        return;
    }
    float s = 0.0f;
    if (car.lookingLeft) s = 1.0f;
    if (car.lookingRight) s = -1.0f;
    const float step = dt * rotationSpeed;
    const float target = std::fabs(s * rotationDegrees) * kDeg;
    const float cur = rotationAnimation;
    bool done = false;
    if (step < target - std::fabs(cur)) {
        rotationAnimation = s * step + cur;
        done = true;
    } else if (target != 0.0f && signOf(s) == signOf(cur)) {
        rotationAnimation = target * s;
        done = true;
    }
    if (!done) {
        const float r = (std::fabs(cur) - step) * signOf(cur);
        rotationAnimation = r;
        if (std::fabs(r) - step < step) rotationAnimation = 0.0f;
    }
    camera.rotateHeading(def.rotationOffset + rotationAnimation);
}

void CameraDrivableManager::lookBack(const DrivableCar& car, render::Camera& camera) {
    // lookBack (0x1400c6660): the look-back point through bodyMatrix,
    // rotateHeading(π).
    const core::vec3f p = throughBody(lookBackPoint, car.bodyMatrix);
    camera.matrix.M41 = p.x;
    camera.matrix.M42 = p.y;
    camera.matrix.M43 = p.z;
    camera.rotateHeading(kPi);
}

} // namespace oac::app
