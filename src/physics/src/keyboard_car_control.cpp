#include "physics/keyboard_car_control.h"

#include "physics/ai_spline.h"
#include "physics/car.h"

#include <cmath>
#include <sstream>

#include "core/crt.h"

namespace oac::physics {

int iniGetHex(const config::Ini& ini, const std::string& section, const std::string& key) {
    const std::string s = ini.getString(section, key);
    if (s.empty()) return -1;
    std::istringstream is(s);
    int v = 0;
    is >> std::hex >> v;
    return v;
}

KeyboardCarControl::KeyboardCarControl(Car& car, const AISpline& aiSpline, const config::Ini* controlsIni, KeyDown kd)
    : car_(car), aiSpline_(aiSpline), keyDown(std::move(kd)) {
    // The ctor (0x14010f0e0): the base's fields (car_controls.h), the
    // mouse off, mouseSpeed 1000, validated = false then validate():
    // ksSecurity::validate("base", 2) (0x140111920) — not read; the
    // original drives with the keyboard on the install (06-driven-case.md),
    // so it passes there: true here. The aiSpline (car->ksPhysics->track->
    // aiSplineRecorder), the car's Autoclutch useAutoOnStart and
    // useAutoOnChange true, the members' defaults (the header; keyChangeCamera
    // and keyFlashHeadlights are not written by the ctor — operator new's
    // memory; 0 here), readFromIni, GetCursorPos (the mouse).
    car_.autoClutch().useAutoOnStart = true;
    car_.autoClutch().useAutoOnChange = true;
    if (controlsIni) readFromIni(*controlsIni);
}

void KeyboardCarControl::readFromIni(const config::Ini& ini) {
    // readFromIni (0x14010ff60) on INIReaderDocuments("cfg/controls.ini"),
    // only when it opened (`ready`). getFloat / getInt: a missing key
    // throws in the original (std::stof("")); here the field is kept.
    auto f = [&](const char* k, float& out) {
        if (const auto v = ini.getFloat("KEYBOARD", k)) out = *v;
    };
    f("STEERING_SPEED", steerSpeed);
    f("STEERING_OPPOSITE_DIRECTION_SPEED", steerOppositeDirectionFactor);
    f("STEER_GAIN", steerGain);
    f("STEER_RESET_SPEED", steerResetFactor);
    f("LOOKAHEAD_POINTS", lookAhead);
    if (const auto v = ini.getInt("KEYBOARD", "MOUSE_STEER")) mouseSteering = 0 < *v;
    // MOUSE_SPEED · 10000 (0x461c4000); 0 → 1000.
    if (const auto v = ini.getFloat("KEYBOARD", "MOUSE_SPEED")) {
        mouseSpeed = *v * 10000.0f;
        if (mouseSpeed == 0.0f) mouseSpeed = 1000.0f;
    }
    if (const auto v = ini.getInt("KEYBOARD", "MOUSE_ACCELERATOR_BRAKE")) mouseAcceleratorBrake = 0 < *v;
    keyGas = iniGetHex(ini, "KEYBOARD", "GAS");
    keyBrake = iniGetHex(ini, "KEYBOARD", "BRAKE");
    keyLeft = iniGetHex(ini, "KEYBOARD", "LEFT");
    keyRight = iniGetHex(ini, "KEYBOARD", "RIGHT");
    // [GEARUP] and [GEARDN] KEY unconditionally; [HANDBRAKE] KEY when ≥ 0;
    // every other action when ≠ −1.
    keyGearUp = iniGetHex(ini, "GEARUP", "KEY");
    keyGearDown = iniGetHex(ini, "GEARDN", "KEY");
    if (const int v = iniGetHex(ini, "HANDBRAKE", "KEY"); -1 < v) keyHandbrake = v;
    auto k = [&](const char* section, int& out) {
        if (const int v = iniGetHex(ini, section, "KEY"); v != -1) out = v;
    };
    k("KERS", keyKers);
    k("DRS", keyDrs);
    k("GLANCELEFT", keyGlanceLeft);
    k("GLANCERIGHT", keyGlanceRight);
    k("GLANCEBACK", keyGlanceBack);
    k("ACTION_HEADLIGHTS", keyTurnOnHeadlights);
    k("ACTION_HEADLIGHTS_FLASH", keyFlashHeadlights);
    k("ACTION_HORN", keyHorn);
    k("BALANCEUP", keyBrakeBalanceUp);
    k("BALANCEDN", keyBrakeBalanceDn);
    k("ACTION_CHANGE_CAMERA", keyChangeCamera);
    k("ABSUP", keyAbsUp);
    k("ABSDN", keyAbsDn);
    k("TCUP", keyTcUp);
    k("TCDN", keyTcDn);
    k("TURBOUP", keyTurboUp);
    k("TURBODN", keyTurboDn);
    k("ENGINE_BRAKE_UP", keyEngineBrakeUp);
    k("ENGINE_BRAKE_DN", keyEngineBrakeDn);
    k("MGUK_DELIVERY_UP", keyMGUKDeliveryUp);
    k("MGUK_DELIVERY_DN", keyMGUKDeliveryDn);
    k("MGUK_RECOVERY_UP", keyMGUKRecoveryUp);
    k("MGUK_RECOVERY_DN", keyMGUKRecoveryDn);
    k("MGUH_MODE", keyMGUHMode);
}

void KeyboardCarControl::acquireControls(CarControls& c, float dt, const CarControlsInput& in) {
    // acquireControls (0x14010f2e0): nothing unless validated.
    if (!validated) return;
    oldSteer = c.steer;
    // Mouse steering: not ported (getMouseSteering); the keyboard's.
    const float s = getKeyboardSteering(dt, in);
    // steer: s ≤ 1 and −1 ≤ s → s; above 1 (or NaN) 1; below −1 −1.
    c.steer = (s <= 1.0f) ? ((-1.0f <= s) ? s : -1.0f) : 1.0f;
    // gas: the key (or the left mouse button with mouse steering and
    // MOUSE_ACCELERATOR_BRAKE — not ported) → computeGasCoefficient, ≤ 1
    // (or NaN → 1) and < 0 → 0; else gas 0 and intGas 0.
    if (key(keyGas)) {
        const float g = computeGasCoefficient(dt);
        c.gas = (g <= 1.0f) ? (g < 0.0f ? 0.0f : g) : 1.0f;
    } else {
        c.gas = 0.0f;
        intGas = 0.0f;
    }
    // brake: the key → RaceEngineer::getOptimalBrake: above 1 → 1, ≥ 0 →
    // itself, else (or NaN) 0.
    if (key(keyBrake)) {
        const float b = car_.getOptimalBrake();
        c.brake = (1.0f < b) ? 1.0f : (0.0f <= b ? b : 0.0f);
    } else {
        c.brake = 0.0f;
    }
    c.kers = key(keyKers);
    c.drs = key(keyDrs);
    c.handBrake = key(keyHandbrake) ? 1.0f : 0.0f;
    c.gearUp = key(keyGearUp);
    c.gearDn = key(keyGearDown);
    c.brakeBalanceUp = key(keyBrakeBalanceUp);
    c.brakeBalanceDn = key(keyBrakeBalanceDn);
    c.absDn = key(keyAbsDn);
    c.absUp = key(keyAbsUp);
    c.tcDn = key(keyTcDn);
    c.tcUp = key(keyTcUp);
    c.turboDn = key(keyTurboDn);
    c.turboUp = key(keyTurboUp);
    c.engineBrakeDn = key(keyEngineBrakeDn);
    c.engineBrakeUp = key(keyEngineBrakeUp);
    c.MGUKRecoveryDn = key(keyMGUKRecoveryDn);
    c.MGUKRecoveryUp = key(keyMGUKRecoveryUp);
    c.MGUKDeliveryDn = key(keyMGUKDeliveryDn);
    c.MGUKDeliveryUp = key(keyMGUKDeliveryUp);
    c.MGUHMode = key(keyMGUHMode);
}

bool KeyboardCarControl::getAction(DriverActions a) {
    // getAction (0x14010f820); any other action false.
    int vk = 0;
    switch (a) {
    case DriverActions::LookingLeft: vk = keyGlanceLeft; break;
    case DriverActions::LookingRight: vk = keyGlanceRight; break;
    case DriverActions::HeadlightsSwitch: vk = keyTurnOnHeadlights; break;
    case DriverActions::ChangingCamera: vk = keyChangeCamera; break;
    case DriverActions::Horn: vk = keyHorn; break;
    case DriverActions::LookingBack: vk = keyGlanceBack; break;
    case DriverActions::HeadlightsFlash: vk = keyFlashHeadlights; break;
    default: return false;
    }
    return key(vk);
}

float KeyboardCarControl::computeGasCoefficient(float dt) {
    // computeGasCoefficient (0x14010f6f0): k = dt · gasPedalSpeed; s = the
    // driven tyres' larger ndSlip (RaceEngineer::getLeftDrivenTyre
    // 0x14027c1c0, getRightDrivenTyre 0x14027ca30: FWD → tyres 0, 1, else
    // 2, 3; the right one when left < right).
    const float k = dt * gasPedalSpeed;
    const bool fwd = car_.drivetrain().tractionType == TractionType::FWD;
    const float right = car_.tyre(fwd ? 1 : 3).status().ndSlip;
    const float left = car_.tyre(fwd ? 0 : 2).status().ndSlip;
    const float s = left < right ? right : left;
    // Above 100 km/h (speed · 3.6f (0x40666666) ≥ 100 (0x42c80000)) the
    // limit is 2.0f; else (double)s against 0.99 (0x3fefae147ae147ae).
    bool within;
    if (100.0f <= car_.getSpeed() * 3.6f) within = s <= 2.0f;
    else within = static_cast<double>(s) <= 0.98999999999999999;
    if (within) {
        // k + intGas, ≤ 1 (or NaN → 1), < 0 → 0.
        const float g = k + intGas;
        intGas = (g <= 1.0f) ? (g < 0.0f ? 0.0f : g) : 1.0f;
    } else {
        // intGas − k: ≤ 1 → max(0.65f (0x3f266666), it); else 1.
        const float g = intGas - k;
        intGas = (g <= 1.0f) ? (0.65f <= g ? g : 0.65f) : 1.0f;
    }
    const float g = intGas;
    return (g <= 1.0f) ? (g < 0.0f ? 0.0f : g) : 1.0f;
}

float KeyboardCarControl::getKeyboardSteering(float dt, const CarControlsInput& in) {
    // getKeyboardSteering (0x14010faa0): minSteering = (1.0f / (speed ·
    // 0.5f + 1.0f)) · π (0x40490fdb, at 0x1414196fc).
    minSteering = (1.0f / (in.speed * 0.5f + 1.0f)) * 3.14159274f;
    // v = |stepSteer(dt)|, raised to minSteering when below it (COMISS +
    // JNC: NaN takes minSteering too).
    float v = std::fabs(stepSteer(dt));
    if (!(v >= minSteering)) v = minSteering;
    // LEFT → v · −1 (0x1404abb9c); else RIGHT → v; else 0.
    float target;
    if (key(keyLeft)) target = v * -1.0f;
    else if (key(keyRight)) target = v;
    else target = 0.0f;
    return steeringMovement(target, dt);
}

namespace {
// The sign the steering functions take: (x ≤ 0 && 0 ≤ x) → 0, x ≤ 0 → −1,
// else 1 — NaN gives 1 (the first COMISS fails).
float signA(float x) { return x <= 0.0f ? (0.0f <= x ? 0.0f : -1.0f) : 1.0f; }
// The other form: x ≤ 0 → (x < 0 → −1, else 0); else 1 — the same values.
float signB(float x) { return x <= 0.0f ? (x < 0.0f ? -1.0f : 0.0f) : 1.0f; }
} // namespace

float KeyboardCarControl::steeringMovement(float target, float dt) {
    // steeringMovement (0x140111360). k = dt · steerSpeed.
    const float cur = intSteer;
    const float diff = target - cur;
    const float k = dt * steerSpeed;
    if (std::fabs(diff) < k) {
        intSteer = target;
    } else if (target == 0.0f) {
        // Back to the centre: ((sign(diff) · k) · steerResetFactor) + cur;
        // a sign change across 0 stops at 0.
        intSteer = signA(diff) * k * steerResetFactor + cur;
        if (signA(cur) != signB(intSteer)) intSteer = 0.0f;
    } else if (signA(cur) == signA(target) || cur == 0.0f) {
        // Towards the target on its side: speedDeceleringFactor =
        // clamp(1 − max(0, 2.0f / (expf(speed · −0.05f) + 1) − 1), 0.1f, 1);
        // expf: the import thunk at 0x140399a84 (MSVCR120's).
        const float e = oac::crt::expf(car_.getSpeed() * -0.0500000007f);
        const float t = 2.0f / (e + 1.0f) - 1.0f;
        const float m = 1.0f - (0.0f <= t ? t : 0.0f);
        speedDeceleringFactor = (m <= 1.0f) ? (m < 0.100000001f ? 0.100000001f : m) : 1.0f;
        // At or below 100 km/h (speed · 3.6f): turnDeceleringFactor =
        // clamp(|target| · 0.636619747f (0x3f22f983, 2/π), 0.1f, 1),
        // steerDecelerator = (turn + speed factor) · 0.5f; above,
        // steerDecelerator = speedDeceleringFactor.
        if (car_.getSpeed() * 3.6f <= 100.0f) {
            const float a = std::fabs(target) * 0.636619747f;
            turnDeceleringFactor = (a <= 1.0f) ? (0.100000001f <= a ? a : 0.100000001f) : 1.0f;
            steerDecelerator = (turnDeceleringFactor + speedDeceleringFactor) * 0.5f;
        } else {
            steerDecelerator = speedDeceleringFactor;
        }
        intSteer = signB(target - intSteer) * k * steerDecelerator + intSteer;
    } else {
        // Across the centre: ((sign(diff) · k) · steerOppositeDirectionFactor) + cur.
        intSteer = signB(diff) * k * steerOppositeDirectionFactor + cur;
    }
    // Clamped to [−1, 1] (NaN → 1).
    const float s = intSteer;
    intSteer = (s <= 1.0f) ? (-1.0f <= s ? s : -1.0f) : 1.0f;
    return intSteer;
}

float KeyboardCarControl::stepSteer(float /*dt*/) {
    // stepSteer (0x140111650). The body's world position (getWorldMatrix
    // row 4, vtable +0x48 with 0); currentSplinePos = closestPointIndex
    // only when the spline has NO points (TEST EAX,EAX / JNZ at
    // 0x1401116cd — with points it is never written and stays −1).
    const core::mat44f w = car_.body().getWorldMatrix();
    const core::vec3f pos{w.M41, w.M42, w.M43};
    const auto& spline = aiSpline_.spline;
    if (spline.pointsCount() == 0) currentSplinePos = static_cast<int>(spline.closestPointIndex(pos, nullptr));
    // Tyres 0 and 1's −worldRotation row 3 into the body's frame
    // (worldToLocalNormal), y zeroed and normalised: computed, never read
    // after — not ported.
    int index = 0;
    const core::vec3f target = getPointAtDistance(lookAhead, index);
    const core::vec3f local = car_.body().worldToLocal(target);
    // −(local.x · steerGain); not finite → 0; clamp ±0.9f (0x3f666666).
    const float s = -(local.x * steerGain);
    float v;
    if (!std::isfinite(static_cast<double>(s))) v = 0.0f;
    else v = (s <= 0.899999976f) ? (s < -0.899999976f ? -0.899999976f : s) : 0.899999976f;
    // understeerSteerCorrection > 0: v = (v − oldSteer) · 0.1f + oldSteer,
    // the correction − 1.
    if (0.0f < understeerSteerCorrection) {
        v = (v - oldSteer) * 0.100000001f + oldSteer;
        understeerSteerCorrection = understeerSteerCorrection - 1.0f;
    }
    // Clamp ±0.9f again (NaN → 0.9f).
    return (v <= 0.899999976f) ? (-0.899999976f <= v ? v : -0.899999976f) : 0.899999976f;
}

core::vec3f KeyboardCarControl::getCarPositionOnSpline() const {
    // getCarPositionOnSpline (0x14010f8e0): no points → (0, 0, 0). a =
    // point(wrap(currentSplinePos − 1)), b = point(wrap(currentSplinePos));
    // d = (b − a) in x, z, normalised (sqrt(dz² + dx²), 1.0f / it, d.y =
    // that · 0 — 0 when the length is 0, UCOMISS + JZ); the body's position
    // (vtable +0xa0 with 0) projected on the line: t = ((c.x − a.x) · d.x +
    // d.y · 0) + (c.z − a.z) · d.z; the point a + d · t.
    const auto& spline = aiSpline_.spline;
    if (spline.pointsCount() == 0) return {};
    const int ia = spline.wrapIndex(currentSplinePos - 1);
    const int ib = spline.wrapIndex(currentSplinePos);
    const core::vec3f c = car_.body().getPosition();
    const core::vec3f a = spline.pointAt(static_cast<std::uint32_t>(ia));
    const core::vec3f b = spline.pointAt(static_cast<std::uint32_t>(ib));
    float dx = b.x - a.x;
    float dz = b.z - a.z;
    float dy = 0.0f;
    const float len = std::sqrt(dz * dz + dx * dx);
    if (len != 0.0f) {
        const float inv = 1.0f / len;
        dx = dx * inv;
        dz = dz * inv;
        dy = inv * 0.0f;
    }
    const float t = ((c.x - a.x) * dx + dy * 0.0f) + (c.z - a.z) * dz;
    return {dx * t + a.x, t * dy + a.y, dz * t + a.z};
}

core::vec3f KeyboardCarControl::getPointAtDistance(float distance, int& index) const {
    // getPointAtDistance (0x14010fc50): no points → (0, 0, 0). From
    // i = wrap(currentSplinePos + 1), the xz distance from the car's
    // position on the spline (sqrt((dz² + dx²)), 0 when that is 0) until
    // it is not below `distance` (COMISS + JC: NaN keeps walking); then
    // the point on segment (i − 1, i) at that distance back from i.
    const auto& spline = aiSpline_.spline;
    if (spline.pointsCount() == 0) return {};
    int i = spline.wrapIndex(currentSplinePos + 1);
    const core::vec3f c = getCarPositionOnSpline();
    auto distTo = [&](const core::vec3f& p) {
        const float dz = c.z - p.z;
        const float dx = c.x - p.x;
        const float d2 = dz * dz + dx * dx;
        return d2 == 0.0f ? 0.0f : std::sqrt(d2);
    };
    float d = distTo(spline.pointAt(static_cast<std::uint32_t>(i)));
    while (!(d >= distance)) {
        i = spline.wrapIndex(i + 1);
        d = distTo(spline.pointAt(static_cast<std::uint32_t>(i)));
    }
    const core::vec3f p0 = spline.pointAt(static_cast<std::uint32_t>(spline.wrapIndex(i - 1)));
    const core::vec3f p1 = spline.pointAt(static_cast<std::uint32_t>(i));
    index = i;
    const core::vec3f s{p0.x - p1.x, p0.y - p1.y, p0.z - p1.z};
    // |s| as (s.y² + s.x²) + s.z², 0 when that is 0 (then a division by 0).
    const float l2 = s.y * s.y + s.x * s.x + s.z * s.z;
    const float len = l2 != 0.0f ? std::sqrt(l2) : 0.0f;
    const float f = (d - distance) / len;
    // A last pointAt(wrap(i − 1)) is read and dropped.
    return {s.x * f + p1.x, s.y * f + p1.y, s.z * f + p1.z};
}

} // namespace oac::physics
