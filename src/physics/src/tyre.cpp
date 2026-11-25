#include "physics/tyre.h"

#include "core/crt.h"
#include "core/transform.h"

#include <cmath>
#include <cstdio>
#include <cstring>

namespace oac::physics {
namespace {

// vec3f::normalize (0x140024000).
void normalize(core::vec3f& v) {
    const float l = std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z);
    if (l != 0.0f) {
        v.x = v.x / l;
        v.y = v.y / l;
        v.z = v.z / l;
    }
}

float sign(float x) {
    if (x <= 0.0f) return 0.0f <= x ? 0.0f : -1.0f;
    return 1.0f;
}

float clampf(float x, float lo, float hi) {
    if (x > hi) return hi;
    if (x < lo) return lo;
    return x;
}

float getF(const config::Ini& ini, const std::string& s, const char* k) { return ini.getFloat(s, k).value_or(0.0f); }

// ksCalcSlipAngleRAD (0x1402cb080).
float slipAngleRAD(float vy, float vx) { return vx != 0.0f ? crt::atanf(-(vy / std::fabs(vx))) : 0.0f; }

// ksCalcCamberRAD (0x1402cafe0).
float camberRAD(const core::vec3f& n, const core::mat44f& m) {
    const float s = m.M12 * n.y + m.M11 * n.x + m.M13 * n.z;
    if (-1.0f < s && s < 1.0f) return -crt::asinf(s); // asinf, 0x1402cb01a
    return -1.5707964f;
}

// ksCalcContactPatchLength (0x1402cb040).
float contactPatchLength(float r, float depth) {
    const float a = r - depth;
    if (0.0f < a && a < r) return std::sqrt(r * r - a * a) * 2.0f;
    return 0.0f;
}

} // namespace

// --- SCTM (ksTyreModel) ---------------------------------------------------

float SCTM::getStaticDY(float load) const {
    if (dyLoadCurve.getCount() < 1) return load != 0.0f ? (crt::powf(load, lsExpY) * lsMultY) / load : 0.0f;
    return dyLoadCurve.getCubicSplineValue(load);
}

float SCTM::getStaticDX(float load) const {
    if (dxLoadCurve.getCount() < 1) return load != 0.0f ? (crt::powf(load, lsExpX) * lsMultX) / load : 0.0f;
    return dxLoadCurve.getCubicSplineValue(load);
}

float SCTM::getPureFY(float, float cf, float, float s) const {
    const float k = cf * 2.0f * 0.0064f;
    const float m = 1.0f / (k / 3.0f);
    if (s <= m) {
        // The products as the instructions group them (0x14044babc..
        // 0x14044bae7): (1−r)² · (k·s) + (3 − 2r) · (r·r). The decompiler
        // prints them left to right, which is not what runs.
        const float r = s / m;
        return ((1.0f - r) * (1.0f - r)) * (k * s) + (3.0f - r * 2.0f) * (r * r);
    }
    return (1.0f / ((s - m) * falloffSpeed + 1.0f)) * (1.0f - asy) + asy;
}

SCTM::Output SCTM::solve(const Input& in) {
    Output out;
    if (in.load <= 0.0f || (in.slipAngleRAD == 0.0f && in.slipRatio == 0.0f && in.camberRAD == 0.0f)) return out;
    const float asySaved = asy;
    if (in.useSimpleModel) asy = 1.0f;
    // sinf, tanf, sinf (0x14044bcf1, 0x14044bd05, 0x14044bd11).
    const float a = crt::sinf(in.camberRAD) * camberGain + in.slipAngleRAD;
    const float tanA = crt::tanf(a);
    const float sinSA = crt::sinf(in.slipAngleRAD);
    const float bl = clampf(in.blister * 0.01f, 0.0f, 1.0f) * 0.2f + 1.0f;
    out.Dy = getStaticDY(in.load) / bl;
    float Dx = getStaticDX(in.load) / bl;
    float dy = in.u * out.Dy;
    float dx = in.u * Dx;
    out.Dx = Dx;
    if (in.slipRatio <= 0.0f && in.slipRatio != 0.0f) dx = dx * brakeDXMod;
    float cam = std::fabs(in.camberRAD);
    if ((in.camberRAD < 0.0f || a < 0.0f) && (0.0f < in.camberRAD || 0.0f < a)) cam = -cam;
    cam = -cam;
    if (dCamberCurve.getCount() == 0) {
        float c = cam * dcamber0 - cam * cam * dcamber1;
        if (c <= -1.0f) c = -0.9f;
        dy = dy + (dy / (c + 1.0f) - dy) * dCamberBlend;
    } else if (!useSmoothDCamberCurve) {
        dy = dy * dCamberCurve.getValue(cam * 57.29578f);
    } else {
        dy = dy * dCamberCurve.getCubicSplineValue(cam * 57.29578f);
    }
    const float vy = in.speed * sinSA;
    // cosf (0x14044be80) · (speed · slipRatio) — grouped so by the
    // instructions (0x14044be88, 0x14044be98), not as decompiled.
    const float vx = crt::cosf(in.slipAngleRAD) * (in.speed * in.slipRatio);
    const float sp = std::sqrt(vy * vy + vx * vx) * speedSensitivity + 1.0f;
    dy = dy / sp;
    dx = dx / sp;
    const float sr = -0.99999f < in.slipRatio ? in.slipRatio : -0.99999f;
    const float cf = (((1.0f / ((((in.load - Fz0) / Fz0) * (maxSlip1 - maxSlip0) + maxSlip0) * ((in.u - 1.0f) * 0.75f + 1.0f))) * 3.0f *
                       78.125f) /
                      (in.grain * 0.01f + 1.0f)) *
                     (pressureCfGain * in.pressureRatio + 1.0f);
    const float x = in.slipRatio / (sr + 1.0f);
    const float y = tanA / (sr + 1.0f);
    float s;
    if (combinedFactor <= 0.0f || combinedFactor == 2.0f) {
        s = std::sqrt(y * y + x * x);
    } else {
        s = crt::powf(crt::powf(std::fabs(y), combinedFactor) + crt::powf(std::fabs(x), combinedFactor), 1.0f / combinedFactor);
    }
    const float fx = getPureFY(dx, cf * cfXmult, in.load, s);
    const float fy = getPureFY(dy, cf, in.load, s);
    out.Fy = fy * dy * (y / s) * in.load;
    out.Fx = (x / s) * (fx * dx) * in.load; // fx·dx first (0x14044c04a), then (x/s)·it (0x14044c079)
    out.ndSlip = s / (1.0f / ((cf * 2.0f * 0.0064f) / 3.0f));
    const float q = clampf(1.0f - out.ndSlip * 0.8f, 0.0f, 1.0f);
    // (3 − 2q) · (q·q) (0x14044c0fa, 0x14044c10f), then ·1.1 −0.1 ·cpLength ·0.12.
    float trail = ((3.0f - q * 2.0f) * (q * q) * 1.1f - 0.1f) * in.cpLength * 0.12f;
    trail = trail * clampf(in.speed, 0.0f, 1.0f);
    out.Dy = dy;
    out.Dx = dx;
    out.trail = trail;
    asy = asySaved;
    out.Mz = -(trail * out.Fy);
    return out;
}

// --- Tyre -------------------------------------------------------------------

namespace {

// One compound section of Tyre::initCompounds (0x140280800), with the parts
// of setCompound (0x1402834e0) that fill the SCTM.
TyreCompound readCompound(const config::Ini& ini, const std::string& s, int version) {
    TyreCompound c;
    SCTM& sctm = c.scTM;
    c.name = ini.getString(s, "NAME");
    // TyreCompoundDef::shortName (+0x28): SHORT_NAME, read when [HEADER]
    // VERSION > 3 (initCompounds 0x140280800); then the def's name becomes
    // "NAME (SHORT)" (the " (" + short + ")" append) and is printed as
    // "LOADING TYRE COMPOUND %S" — the name Car::Car lists ("TYRE
    // COMPOUND: %S") and CarAvatar::physicsInfo.tyreCompounds holds. Its
    // "TEST MAX, LOAD:…" and "cback:" lines are not printed
    // (docs/not-ported.md).
    if (3 < version) {
        c.shortName = ini.getString(s, "SHORT_NAME");
        c.name += " (" + c.shortName + ")";
    }
    std::printf("LOADING TYRE COMPOUND %s\n", c.name.c_str());
    c.width = getF(ini, s, "WIDTH");
    if (c.width <= 0.0f) c.width = 0.15f;
    c.radius = getF(ini, s, "RADIUS");
    c.rimRadius = version < 3 ? 0.13f : getF(ini, s, "RIM_RADIUS");
    float angle = getF(ini, s, "FRICTION_LIMIT_ANGLE");
    if (angle == 0.0f) angle = 7.5f;
    float brakeDX = 1.0f;
    float combined = 0.0f; // TyreModelData's default (0x14026de50)
    float cxMult = 1.0f;
    if (9 < version) {
        cxMult = getF(ini, s, "CX_MULT");
        c.radiusRaiseK = getF(ini, s, "RADIUS_ANGULAR_K") * 0.001f;
        if (ini.hasKey(s, "BRAKE_DX_MOD")) {
            brakeDX = getF(ini, s, "BRAKE_DX_MOD");
            brakeDX = brakeDX == 0.0f ? 1.0f : brakeDX + 1.0f;
        }
        if (ini.hasKey(s, "COMBINED_FACTOR")) combined = getF(ini, s, "COMBINED_FACTOR");
    }
    float asy = 0.85f;
    // The softness index (initCompounds, 0x140282e..): the D at 3000 N
    // (0x453b8000) minus 1.0f, at least 0 — VERSION < 5: loadSensLinearD
    // (0x140283280): (fz · 0.0005f (0x1404e9cd4)) · DY1 + DY0; else
    // loadSensExpD (0x140283240): fz == 0 (or NaN) → 0, else (powf(fz,
    // LS_EXPY) · lsMultY) / fz. Printed as "SOFTNESS INDEX: %f".
    float softD = 0.0f;
    if (version < 5) {
        const float dy0 = getF(ini, s, "DY0");
        const float dy1 = getF(ini, s, "DY1");
        softD = 3000.0f * 0.0005f * dy1 + dy0;
        c.dx0 = getF(ini, s, "DX0");
        c.dx1 = getF(ini, s, "DX1");
    }
    if (5 <= version) {
        c.Fz0 = getF(ini, s, "FZ0");
        const float lsExpX = getF(ini, s, "LS_EXPX");
        const float lsExpY = getF(ini, s, "LS_EXPY");
        const float dxRef = getF(ini, s, "DX_REF");
        const float dyRef = getF(ini, s, "DY_REF");
        // calcLoadSensMult (0x14027f770): (d · fz) / powf(fz, e).
        sctm.lsMultX = (dxRef * c.Fz0) / crt::powf(c.Fz0, lsExpX);
        sctm.lsMultY = (dyRef * c.Fz0) / crt::powf(c.Fz0, lsExpY);
        sctm.lsExpX = lsExpX;
        sctm.lsExpY = lsExpY;
        softD = (crt::powf(3000.0f, lsExpY) * sctm.lsMultY) / 3000.0f;
        asy = 0.92f;
        const float flexGain = getF(ini, s, "FLEX_GAIN");
        // tan in double, deg→rad with acs.exe's 0.017453f.
        sctm.maxSlip0 = static_cast<float>(crt::tan(static_cast<double>(angle * 0.017453f)));
        sctm.maxSlip1 = static_cast<float>(crt::tan(static_cast<double>((flexGain + 1.0f) * angle * 0.017453f)));
        // DY_CURVE / DX_CURVE (luts) are not read yet: no Lotus tyre has them.
    }
    {
        const float si = softD - 1.0f;
        c.softnessIndex = si < 0.0f ? 0.0f : si;
    }
    float falloff = 0.0f;
    if (6 < version) {
        asy = getF(ini, s, "FALLOFF_LEVEL");
        falloff = getF(ini, s, "FALLOFF_SPEED");
    }
    sctm.speedSensitivity = getF(ini, s, "SPEED_SENSITIVITY");
    c.relaxationLength = getF(ini, s, "RELAXATION_LENGTH");
    c.rr0 = getF(ini, s, "ROLLING_RESISTANCE_0");
    c.rr1 = getF(ini, s, "ROLLING_RESISTANCE_1");
    if (version == 1) {
        c.rrSA = getF(ini, s, "ROLLING_RESISTANCE_SA");
        c.rrSR = getF(ini, s, "ROLLING_RESISTANCE_SR");
    } else {
        c.rrSlip = getF(ini, s, "ROLLING_RESISTANCE_SLIP");
    }
    sctm.camberGain = getF(ini, s, "CAMBER_GAIN");
    float dc0 = getF(ini, s, "DCAMBER_0"), dc1 = getF(ini, s, "DCAMBER_1");
    if (dc0 == 0.0f || dc1 == 0.0f) {
        dc0 = 0.1f;
        dc1 = -0.8f;
    }
    c.angularInertia = getF(ini, s, "ANGULAR_INERTIA");
    c.d = getF(ini, s, "DAMP");
    c.k = getF(ini, s, "RATE");
    if (c.angularInertia == 0.0f) c.angularInertia = 1.2f;
    if (c.d == 0.0f) c.d = 400.0f;
    if (c.k == 0.0f) c.k = 220000.0f;
    float pStatic = getF(ini, s, "PRESSURE_STATIC");
    if (pStatic == 0.0f) pStatic = 26.0f;
    c.pressureSpringGain = getF(ini, s, "PRESSURE_SPRING_GAIN");
    if (c.pressureSpringGain == 0.0f) c.pressureSpringGain = 1000.0f;
    const float pressureFlexGain = getF(ini, s, "PRESSURE_FLEX_GAIN");
    c.pressureRRGain = getF(ini, s, "PRESSURE_RR_GAIN");
    c.pressureGainD = getF(ini, s, "PRESSURE_D_GAIN");
    c.idealPressure = getF(ini, s, "PRESSURE_IDEAL");
    if (c.idealPressure == 0.0f) c.idealPressure = 26.0f;
    c.pressureStatic = pStatic;

    // setCompound → SCTM.
    sctm.falloffSpeed = falloff;
    sctm.asy = asy;
    sctm.Fz0 = c.Fz0;
    sctm.dcamber0 = dc0;
    sctm.dcamber1 = dc1;
    sctm.pressureCfGain = pressureFlexGain;
    sctm.cfXmult = cxMult;
    sctm.brakeDXMod = brakeDX;
    sctm.combinedFactor = combined;
    return c;
}

} // namespace

Tyre::Tyre(Suspension& hub, const TrackSurfaces& track, const config::Ini& ini, int index, bool driven,
           const PhysicsEngine& physics, const CurveReader& curves, const float* carSpeed, RigidBody* carBody)
    : hub_(hub), track_(track), index_(index), driven_(driven) {
    carBody_ = carBody;
    // Tyre::init: TyreThermalModel::init(&thermalModel, 0xc, 3, car) — 12
    // elements, 3 stripes (immediates).
    thermal_.init(12, 3, carSpeed ? &physics : nullptr, carSpeed);
    physics_ = &physics;
    carSpeed_ = carSpeed;
    // initCompounds: [ADDITIONAL1] (when present), then the wheel's section,
    // then <section>_1, _2, … while the section exists (the name built with a
    // stringstream, "_" and the index only for n > 0); the thermal section
    // THERMAL_FRONT / THERMAL_REAR the same way.
    version_ = ini.getInt("HEADER", "VERSION").value_or(0);
    // [VIRTUALKM] USE_LOAD ≠ 0 → useLoadForVKM (initCompounds, 0x140280c57..
    // 0x140280d04).
    if (ini.hasSection("VIRTUALKM")) useLoadForVKM_ = ini.getInt("VIRTUALKM", "USE_LOAD").value_or(0) != 0;
    if (ini.hasSection("ADDITIONAL1")) {
        blanketTemperature_ = getF(ini, "ADDITIONAL1", "BLANKETS_TEMP");
        pressureTemperatureGain_ = getF(ini, "ADDITIONAL1", "PRESSURE_TEMPERATURE_GAIN");
        if (ini.hasKey("ADDITIONAL1", "CAMBER_TEMP_SPREAD_K")) thermal_.camberSpreadK = getF(ini, "ADDITIONAL1", "CAMBER_TEMP_SPREAD_K");
    }
    const std::string base = index < 2 ? "FRONT" : "REAR";
    const std::string thermalBase = index < 2 ? "THERMAL_FRONT" : "THERMAL_REAR";
    for (int n = 0;; ++n) {
        const std::string suffix = n == 0 ? "" : "_" + std::to_string(n);
        const std::string s = base + suffix;
        if (!ini.hasSection(s)) break;
        TyreCompound c = readCompound(ini, s, version_);
        // WEAR_CURVE (initCompounds, 0x140282c..): loaded from the car's
        // data, scaled by 0.01f; then the curve's lowest value and its vKM
        // are printed ("MAX WEAR AT: %f vKM , mult %f", starting from 100).
        if (const std::string wear = ini.getString(s, "WEAR_CURVE"); !wear.empty()) {
            if (auto w = curves(wear)) {
                c.wearCurve = *w;
                c.wearCurve.scale(0.01f);
            } else {
                std::printf("WARNING: tyre wear curve %s not found\n", wear.c_str());
            }
        }
        {
            float mult = 100.0f, at = 0.0f;
            for (int k = 0; k < c.wearCurve.getCount(); ++k) {
                const auto p = c.wearCurve.getPairAtIndex(k);
                if (p.second < mult) {
                    mult = p.second;
                    at = p.first;
                }
            }
            std::printf("MAX WEAR AT: %f vKM , mult %f\n", static_cast<double>(at), static_cast<double>(mult));
            // Both are the compound's modelData (the loop's locals sit at
            // TyreModelData +0x1f0 maxWearKM and +0x1f4 maxWearMult of the
            // def under construction, whose wearCurve is at +0x58).
            c.maxWearKM = at;
            c.maxWearMult = mult;
        }
        const std::string ts = thermalBase + suffix;
        // VERSION > 2: BLISTER_GAMMA, BLISTER_GAIN, GRAIN_GAMMA, GRAIN_GAIN —
        // from the THERMAL section (initCompounds 0x140282dd4..: the section
        // name PERFORMANCE_CURVE is read from), outside its hasSection check,
        // after the MAX WEAR print. Measured against the original's Car
        // (tools/ac_car_dump): lotus_elise_sc's 1, 0.4, 1, 0.4.
        if (2 < version_) {
            c.blisterGamma = getF(ini, ts, "BLISTER_GAMMA");
            c.blisterGain = getF(ini, ts, "BLISTER_GAIN");
            c.grainGamma = getF(ini, ts, "GRAIN_GAMMA");
            c.grainGain = getF(ini, ts, "GRAIN_GAIN");
        }
        std::printf("SOFTNESS INDEX: %f\n", static_cast<double>(c.softnessIndex));
        if (ini.hasSection(ts)) {
            // initCompounds (0x140282934..0x140282ba0): SURFACE_TRANSFER,
            // PATCH_TRANSFER, CORE_TRANSFER, FRICTION_K, ROLLING_K; VERSION > 4:
            // INTERNAL_CORE_TRANSFER, and when the key exists
            // coolFactorGain = (COOL_FACTOR − 1.0f (0x1414196f0)) · 0.000324f
            // (0x1404f8d78; the original prints "COOL FACTOR FINAL:%f");
            // VERSION > 5: SURFACE_ROLLING_K.
            c.thermalPatchData.surfaceTransfer = getF(ini, ts, "SURFACE_TRANSFER");
            c.thermalPatchData.patchTransfer = getF(ini, ts, "PATCH_TRANSFER");
            c.thermalPatchData.patchCoreTransfer = getF(ini, ts, "CORE_TRANSFER");
            c.thermalFrictionK = getF(ini, ts, "FRICTION_K");
            c.thermalRollingK = getF(ini, ts, "ROLLING_K");
            if (4 < version_) {
                c.thermalPatchData.internalCoreTransfer = getF(ini, ts, "INTERNAL_CORE_TRANSFER");
                if (ini.hasKey(ts, "COOL_FACTOR")) {
                    c.thermalPatchData.coolFactorGain = (getF(ini, ts, "COOL_FACTOR") - 1.0f) * 0.000324f;
                    std::printf("COOL FACTOR FINAL:%f\n", static_cast<double>(c.thermalPatchData.coolFactorGain));
                }
            }
            if (5 < version_) c.thermalRollingSurfaceK = getF(ini, ts, "SURFACE_ROLLING_K");
            const std::string file = ini.getString(ts, "PERFORMANCE_CURVE");
            if (!file.empty()) {
                if (auto curve = curves(file)) {
                    c.performanceCurve = *curve;
                    // TyreData::grainThreshold (initCompounds, 0x140282d..): the
                    // x of the first point whose y ≥ 1.0f; none → the default 0.
                    for (int k = 0; k < c.performanceCurve.getCount(); ++k) {
                        const auto p = c.performanceCurve.getPairAtIndex(k);
                        if (1.0f <= p.second) {
                            c.grainThreshold = p.first;
                            break;
                        }
                    }
                    // TyreData::blisterThreshold and optimumTemp: the same
                    // point, found by the loop below (both locals take it).
                    // TyreData::optimumTemp (initCompounds 0x140282d60): from
                    // the curve's last point down to index 1, the x of the
                    // first point whose y ≥ 1.0f; none → the default 80.
                    for (int k = c.performanceCurve.getCount() - 1; k >= 1; --k) {
                        const auto p = c.performanceCurve.getPairAtIndex(k);
                        if (!(p.second < 1.0f)) { // the loop runs while y < 1.0f
                            c.optimumTemp = p.first;
                            c.blisterThreshold = p.first;
                            break;
                        }
                    }
                }
                else std::printf("WARNING: tyre performance curve %s not found\n", file.c_str());
            }
        }
        compounds_.push_back(std::move(c));
    }
    setCompound(0);
    reset();
}

void Tyre::reset() {
    // Tyre::reset (0x140283380).
    status_.isLocked = true;
    status_.inflation = 1.0f;
    status_.slipRatio = 0.0f;
    status_.angularVelocity = 0.0f;
    status_.slipAngleRAD = 0.0f;
    status_.Fy = status_.Fx = status_.Mz = 0.0f;
    // Tyre::reset (0x140283380): flatSpot, grain, blister = 0; lastGrain,
    // lastBlister = the cleared values as floats.
    status_.flatSpot = 0.0;
    status_.lastGrain = static_cast<float>(status_.grain);
    status_.lastBlister = static_cast<float>(status_.blister);
    status_.grain = 0.0;
    status_.blister = 0.0;
    // rSlidingVelocityX/Y (Tyre +0x618, +0x61c) = 0: fields of the older tyre
    // models, not ported. (They are not slidingVelocityX/Y, +0x608/+0x604,
    // which Tyre::step zeroes at its start.)
    worldRotation_ = hub_.getHubWorldMatrix();
    worldPosition_ = {worldRotation_.M41, worldRotation_.M42, worldRotation_.M43};
    worldRotation_.M41 = worldRotation_.M42 = worldRotation_.M43 = 0.0f;
    // virtualKM > 0.001: getIMO into lastTempIMO (not ported).
    status_.virtualKM = 0.0;
    status_.dirtyLevel = 0.0f;
    status_.feedbackTorque = 0.0f;
    absOverride_ = 1.0f;
    thermal_.reset();
    tyreBlanketsOn_ = true;
}

float Tyre::getCorrectedD(float d) const { return getCorrectedD(d, nullptr); }

float Tyre::getCorrectedD(float d, float* wearMult) const {
    // Tyre::getCorrectedD (0x140280190): the thermal factor
    // (TyreThermalModel::getCorrectedD, 0x1402adbc0: · thermalMultD when
    // active), the pressure term, then — when the compound has a wear curve —
    // · wearCurve((float)virtualKM), that value into *wearMult when given.
    float v = thermal_.getCorrectedD(d);
    v = v / (std::fabs(status_.pressureDynamic - idealPressure_) * pressureGainD_ + 1.0f);
    if (wearCurve_.getCount() != 0) {
        const float w = wearCurve_.getValue(static_cast<float>(status_.virtualKM));
        v = v * w;
        if (wearMult) *wearMult = w;
    }
    return v;
}

float Tyre::getDX(float load) const {
    // Tyre::getDX (0x140280240). The blister factor in double: b =
    // status.blister · 0.01 (0x1404f8da8), above 1.0 (0x1404abb20) → 1,
    // otherwise below 0 (or NaN) → 0; the divisor b · 0.20000000298023224
    // (0x1404f8db0, the float 0.2 widened) + 1.0.
    double b = status_.blister * 0.01;
    b = b > 1.0 ? 1.0 : (b >= 0.0 ? b : 0.0);
    const double div = b * 0.20000000298023224 + 1.0;
    // modelData.dxLoadCurve (TyreModelData +0x160) with points: its cubic
    // spline value; else with lsExpX (+0x1ec) ≠ 0: (powf(load, lsExpX) ·
    // lsMultX) / load, 0 at load 0; else the linear (load · 0.0005f
    // (0x1404e9cd4)) · Dx1 + Dx0. The quotient is rounded to float.
    float d;
    if (scTM_.dxLoadCurve.getCount() > 0) d = scTM_.dxLoadCurve.getCubicSplineValue(load);
    else if (scTM_.lsExpX != 0.0f) d = load != 0.0f ? (crt::powf(load, scTM_.lsExpX) * scTM_.lsMultX) / load : 0.0f;
    else d = (load * 0.0005f) * dx1_ + dx0_;
    return static_cast<float>(static_cast<double>(d) / div);
}

void Tyre::stepDirtyLevel(float dt, float speed, const SurfaceDef* surface) {
    // Tyre::stepDirtyLevel (0x1402843d0). The original reads surfaceDef
    // without a check (it is set on this path); null here is a caller's bug.
    const float dirtK = surface ? surface->dirtAdditiveK : 0.0f;
    // Below 5.0f (0x141419708): dirt += speed · DIRT_ADDITIVE · 0.03f
    // (0x1404f8d80) · dt.
    if (status_.dirtyLevel < 5.0f) status_.dirtyLevel = speed * dirtK * 0.03f * dt + status_.dirtyLevel;
    // On a clean surface: dirt −= speed · 0.015f (0x1404f8d7c) · dt, floored at 0.
    if (dirtK == 0.0f) {
        if (0.0f < status_.dirtyLevel) status_.dirtyLevel = status_.dirtyLevel - speed * 0.015f * dt;
        if (status_.dirtyLevel < 0.0f) status_.dirtyLevel = 0.0f;
    }
    // The grip loss: x = dirt · 0.05f (0x1404abaec), m = 1 − clamp(x, 0, 1),
    // not below 0.8f (0x1404abaf8); applied to Mz, Fx, Fy when aiMult == 1.
    const float x = status_.dirtyLevel * 0.05f;
    const float c = x > 1.0f ? 1.0f : (!(x >= 0.0f) ? 0.0f : x);
    float m = 0.8f;
    if (0.8f < 1.0f - c) m = 1.0f - c;
    if (1.0f == aiMult_) {
        status_.Mz = m * status_.Mz;
        status_.Fx = m * status_.Fx;
        status_.Fy = m * status_.Fy;
    }
}

void Tyre::stepThermalModel(float dt) {
    // Tyre::stepThermalModel (0x140284ca0). Groupings from the disassembly.
    // The friction heat: (sqrt(svX² + svY²) · ((D · load) · thermalFrictionK))
    // · dynamicGripLevel, then · the surface's gripMod when there is one.
    // dynamicGripLevel: exactly 1.0f in the measured sessions (see
    // addTyreForcesV10); Track::step is not ported.
    const float dynamicGrip = 1.0f;
    const float slide = std::sqrt(slidingVelocityX_ * slidingVelocityX_ + slidingVelocityY_ * slidingVelocityY_);
    thermalInput_ = slide * (status_.D * status_.load * thermalFrictionK_) * dynamicGrip;
    if (surfaceDef_) thermalInput_ = thermalInput_ * surfaceDef_->gripMod;
    // _fdtest(thermalInput) > 0 (NaN or infinite): no heat flows this step;
    // the blankets below still run.
    if (std::isfinite(thermalInput_)) stepThermalFlows(dt);
    // Tyre::stepTyreBlankets (0x140284f10), with a car and
    // ksPhysics->allowTyreBlankets: while tyreBlanketsOn (set by reset),
    // switched off once Car::getSpeed · 3.6f (0x40666666) > 10.0f
    // (0x41200000); every call (that one too) sets every patch and the core
    // to min(optimumTemp, blanketTemperature).
    if (carSpeed_ && physics_->allowTyreBlankets && tyreBlanketsOn_) {
        if (10.0f < *carSpeed_ * 3.6f) tyreBlanketsOn_ = false;
        thermal_.setTemperature(optimumTemp_ <= blanketTemperature_ ? optimumTemp_ : blanketTemperature_);
    }
}

void Tyre::stepThermalFlows(float dt) {
    // The rolling heat: rollingK, times (ideal / pDyn − 1) · pressureRRGain + 1
    // when pressureDynamic ≥ 0; · angularVelocity · load · 0.001f (0x1404abae0).
    const float pDyn = status_.pressureDynamic;
    const float pressureK = (idealPressure_ / pDyn - 1.0f) * pressureRRGain_ + 1.0f;
    float rolling = thermalRollingK_;
    if (0.0f <= pDyn) rolling = rolling * pressureK;
    if (version_ < 5) thermalInput_ = rolling * status_.angularVelocity * status_.load * 0.001f + thermalInput_;
    // VERSION ≥ 6: the surface's share, with pressureK whatever pDyn's sign.
    if (5 < version_) {
        thermalInput_ = pressureK * thermalRollingSurfaceK_ * status_.angularVelocity * status_.load * 0.001f + thermalInput_;
    }
    thermal_.addThermalInput(status_.camberRAD, pDyn / idealPressure_ - 1.0f, thermalInput_);
    // VERSION > 4: the rolling heat goes to the core.
    if (4 < version_) thermal_.addThermalCoreInput(rolling * status_.angularVelocity * status_.load * 0.001f);
    thermal_.step(dt, status_.angularVelocity, status_.camberRAD);
}

void Tyre::setCompound(int index) {
    if (index < 0 || static_cast<std::size_t>(index) >= compounds_.size()) return;
    const TyreCompound& c = compounds_[static_cast<std::size_t>(index)];
    compound_ = index;
    width_ = c.width;
    radius_ = c.radius;
    k_ = c.k;
    d_ = c.d;
    angularInertia_ = c.angularInertia;
    rimRadius_ = c.rimRadius;
    radiusRaiseK_ = c.radiusRaiseK;
    grainThreshold_ = c.grainThreshold;
    blisterThreshold_ = c.blisterThreshold;
    grainGamma_ = c.grainGamma;
    blisterGamma_ = c.blisterGamma;
    grainGain_ = c.grainGain;
    blisterGain_ = c.blisterGain;
    softnessIndex_ = c.softnessIndex;
    Fz0_ = c.modelFz0; // TyreModelData::Fz0, not the tyre model's FZ0
    dx0_ = c.dx0;
    dx1_ = c.dx1;
    relaxationLength_ = c.relaxationLength;
    rr0_ = c.rr0;
    rr1_ = c.rr1;
    rrSA_ = c.rrSA;
    rrSR_ = c.rrSR;
    rrSlip_ = c.rrSlip;
    pressureSpringGain_ = c.pressureSpringGain;
    pressureRRGain_ = c.pressureRRGain;
    pressureGainD_ = c.pressureGainD;
    idealPressure_ = c.idealPressure;
    pressureRef_ = c.pressureStatic;
    wearCurve_ = c.wearCurve;
    maxWearKM_ = c.maxWearKM; // TyreModelData::operator= (modelData +0x1f0)
    scTM_ = c.scTM;
    status_.pressureStatic = c.pressureStatic;
    status_.pressureDynamic = c.pressureStatic;
    // The thermal keys of TyreData, the patch data and the performance
    // curve (Tyre::setCompound, 0x1402834e0: data, then
    // thermalModel.patchData and performanceCurve), then
    // TyreThermalModel::reset.
    thermalFrictionK_ = c.thermalFrictionK;
    thermalRollingK_ = c.thermalRollingK;
    thermalRollingSurfaceK_ = c.thermalRollingSurfaceK;
    thermal_.patchData = c.thermalPatchData;
    optimumTemp_ = c.optimumTemp;
    thermal_.performanceCurve = c.performanceCurve;
    // Then (0x1402834e0, after currentCompoundIndex): status.dirtyLevel 0,
    // status.virtualKM 0, TyreThermalModel::reset, Tyre::reset, and the car's
    // evOnTyreCompoundChanged({index, compound}).
    status_.dirtyLevel = 0.0f;
    status_.virtualKM = 0.0;
    thermal_.reset();
    reset();
    if (onCompoundChanged) onCompoundChanged(index_, index);
}

float Tyre::getDynamicK() const {
    const float k = (status_.pressureDynamic - pressureRef_) * pressureSpringGain_ + k_;
    return k < 0.0f ? 0.0f : k;
}

void Tyre::addGroundContact(const core::vec3f& c, const core::vec3f& n) {
    const float dy = worldPosition_.y - c.y, dx = worldPosition_.x - c.x, dz = worldPosition_.z - c.z;
    const float sq = dy * dy + dx * dx + dz * dz;
    status_.distToGround = sq == 0.0f ? 0.0f : std::sqrt(sq);
    const core::vec3f v = hub_.getPointVelocity(c);
    float r = radiusRaiseK_ == 0.0f ? radius_ : std::fabs(status_.angularVelocity) * radiusRaiseK_ + radius_;
    if (status_.inflation < 1.0f) r = (r - rimRadius_) * status_.inflation + rimRadius_;
    status_.liveRadius = r;
    status_.effectiveRadius = r;
    if (r < status_.distToGround) {
        status_.loadedRadius = r;
        status_.depth = status_.load = status_.Fx = status_.Mz = status_.Fy = 0.0f;
        status_.ndSlip = 0.0f;
        return;
    }
    const float depth = r - status_.distToGround;
    status_.depth = depth;
    status_.loadedRadius = r - depth;
    float K = 200000.0f;
    if (rimRadius_ <= status_.loadedRadius && status_.loadedRadius != rimRadius_) K = getDynamicK();
    const float load = -((v.x * n.x + v.y * n.y + v.z * n.z) * d_) + depth * K;
    status_.load = load;
    hub_.addForceAtPos({load * n.x, load * n.y, load * n.z}, c);
    if (status_.load < 0.0f) status_.load = 0.0f;
    // externalInputs (Tyre +0x578): when active its load replaces the
    // computed one (0x14027dbc8). Who activates it is not read; off here.
    if (externalInputs.isActive) status_.load = externalInputs.load;
}

void Tyre::addTyreForcesV10(const core::vec3f& contact, const core::vec3f& n, const SurfaceDef* surface, float dt) {
    const core::vec3f fwd{-worldRotation_.M31, -worldRotation_.M32, -worldRotation_.M33};
    const core::vec3f right{worldRotation_.M11, worldRotation_.M12, worldRotation_.M13};
    const float fn = fwd.x * n.x + fwd.y * n.y + fwd.z * n.z;
    roadHeading_ = {fwd.x - fn * n.x, fwd.y - fn * n.y, fwd.z - fn * n.z};
    const float rn = right.x * n.x + right.y * n.y + right.z * n.z;
    roadRight_ = {right.x - rn * n.x, right.y - rn * n.y, right.z - rn * n.z};
    normalize(roadRight_);
    normalize(roadHeading_);
    const core::vec3f hubW = hub_.getHubAngularVelocity();
    const core::vec3f v = hub_.getPointVelocity(contact);
    slidingVelocityY_ = v.y * roadRight_.y + v.x * roadRight_.x + v.z * roadRight_.z;
    roadVelocityX_ = -(v.y * roadHeading_.y + v.x * roadHeading_.x + v.z * roadHeading_.z);
    float slipAngle = slipAngleRAD(slidingVelocityY_, roadVelocityX_);
    slidingVelocityX_ =
        (hubW.y * worldRotation_.M12 + hubW.x * worldRotation_.M11 + hubW.z * worldRotation_.M13 + status_.angularVelocity) * status_.effectiveRadius -
        roadVelocityX_;
    const float absVx = std::fabs(roadVelocityX_);
    float slipRatio = absVx == 0.0f ? 0.0f : slidingVelocityX_ / absVx;
    // externalInputs active: its slip ratio and angle (0x14027f052).
    if (externalInputs.isActive) {
        slipRatio = externalInputs.slipRatio;
        slipAngle = externalInputs.slipAngle;
    }
    status_.camberRAD = camberRAD(contactNormal_, worldRotation_);
    const float load = status_.load;
    totalHubVelocity_ = std::sqrt(roadVelocityX_ * roadVelocityX_ + slidingVelocityY_ * slidingVelocityY_);
    const float R = relaxationLength_;
    float nd = status_.ndSlip;
    if (nd > 1.0f) nd = 1.0f;
    else if (nd < 0.0f) nd = 0.0f;
    float L = (((load / Fz0_) * R - R) * 0.3f + R) * 2.0f;
    L = (R - L) * nd + L;
    if (totalHubVelocity_ < 1.0f) {
        slipRatio = clampf(slidingVelocityX_ * 0.5f, -1.0f, 1.0f);
        slipAngle = clampf(slidingVelocityY_ * -5.5f, -1.0f, 1.0f);
    }
    auto smooth = [&](float x, float prev) {
        if (L != 0.0f) {
            const float t = (totalHubVelocity_ * dt) / L;
            if (t <= 1.0f) {
                if (t < 0.04f) return 0.04f * (x - prev) + prev;
                if (t < 1.0f) return t * (x - prev) + prev;
            }
        }
        return x;
    };
    status_.slipRatio = smooth(slipRatio, status_.slipRatio);
    status_.slipAngleRAD = smooth(slipAngle, status_.slipAngleRAD);
    if (load <= 0.0f) {
        status_.slipAngleRAD = 0.0f;
        status_.slipRatio = 0.0f;
    }
    // grip = getCorrectedD(1, &status.wearMult) · surface.gripMod ·
    // dynamicGripLevel (the out parameter at tyre.c's 0x14027ed60 call).
    const float pressureCorr = getCorrectedD(1.0f, &status_.wearMult);
    // car->ksPhysics->track->dynamicGripLevel (0x14027f23a; 1.0 without a
    // car). Track::step (0x140278d20) sets it each step: with race.ini
    // [DYNAMIC_TRACK] it is laps · gripPerLap + baseGrip clamped to
    // [0.85, 1]; Track::initDynamicTrack (0x140278300) makes baseGrip
    // (rand·2⁻¹⁵·2 − 1)·RANDOMNESS·0.01 + SESSION_START·0.01. The measured
    // sessions: SESSION_START=100, RANDOMNESS=0, no laps → exactly 1.0f.
    // Track::step itself is not ported.
    const float dynamicGrip = 1.0f;
    SCTM::Input in{load, status_.slipAngleRAD, status_.slipRatio, status_.camberRAD, totalHubVelocity_,
                   pressureCorr * (surface ? surface->gripMod : 1.0f) * dynamicGrip,
                   index_, contactPatchLength(status_.liveRadius, status_.depth),
                   // (float)status.grain, (float)status.blister (addTyreForcesV10, 0x14027ed60).
                   static_cast<float>(status_.grain), static_cast<float>(status_.blister),
                   status_.pressureDynamic / idealPressure_ - 1.0f, 1.0f < aiMult_};
    if (SCTM::solveHook) SCTM::solveHook(scTM_, in, nullptr);
    const SCTM::Output out = scTM_.solve(in);
    if (SCTM::solveHook) SCTM::solveHook(scTM_, in, &out);
    status_.Dy = out.Dy;
    status_.Dx = out.Dx;
    status_.Fy = out.Fy * aiMult_;
    status_.Fx = -out.Fx;
    // stepDirtyLevel(dt, |effectiveRadius · angularVelocity|) between Fx and
    // Mz (0x14027ed60's call at 0x1402843d0): it scales the Mz still left
    // from Tyre::step's clearing, which out.Mz then overwrites.
    stepDirtyLevel(dt, std::fabs(status_.effectiveRadius * status_.angularVelocity), surface);
    // stepPuncture (0x1402849b0): not ported.
    status_.Mz = out.Mz;
    const core::vec3f F{status_.Fy * roadRight_.x + status_.Fx * roadHeading_.x, status_.Fy * roadRight_.y + status_.Fx * roadHeading_.y,
                        status_.Fy * roadRight_.z + status_.Fx * roadHeading_.z};
    if (std::isnan(F.x) || std::isnan(F.y) || std::isnan(F.z)) std::printf("TYRE GENERATED NAN FORCE\n");
    hub_.addForceAtPos(F, contact);
    localMX_ = -(status_.loadedRadius * status_.Fx);
    hub_.addTorque({out.Mz * n.x, out.Mz * n.y, out.Mz * n.z});
    const float w = std::fabs(status_.angularVelocity);
    if (1.0f < w) {
        const float er = status_.effectiveRadius;
        const float vel = er * status_.angularVelocity;
        const float p = status_.pressureDynamic <= 0.0f ? 0.0f : (idealPressure_ / status_.pressureDynamic - 1.0f) * pressureRRGain_ + 1.0f;
        float rr = (vel * vel * rr1_ + rr0_) * sign(vel) * p;
        if (20.0f < w) {
            float slipTerm;
            if (version_ < 2) {
                const float sr = clampf(std::fabs(status_.slipRatio), 0.0f, 1.0f);
                slipTerm = sr * p * rrSR_ + std::fabs(status_.slipAngleRAD * 57.29578f) * p * rrSA_;
            } else {
                slipTerm = clampf(status_.ndSlip, 0.0f, 1.0f) * rrSlip_ * p;
            }
            rr = rr * (slipTerm * 0.001f + 1.0f);
        }
        status_.rollingResistence = -(status_.load * 0.001f * rr * er);
    }
    // The wear (0x14027f67a..0x14027f6ca), with a car: virtualKM +=
    // (double)(((sliding · dt) · tyreConsumptionRate) · m) · 0.001 (double,
    // 0x1404abb00); sliding = sqrt(slidingVelocityX² + slidingVelocityY²)
    // (0x14027f2a1), m = load / Fz0 when useLoadForVKM, else 1.
    if (carSpeed_) {
        const float sliding = std::sqrt(slidingVelocityX_ * slidingVelocityX_ + slidingVelocityY_ * slidingVelocityY_);
        const float m = useLoadForVKM_ ? status_.load / Fz0_ : 1.0f;
        status_.virtualKM = static_cast<double>(sliding * dt * physics_->tyreConsumptionRate * m) * 0.001 + status_.virtualKM;
    }
    status_.D = scTM_.getStaticDY(status_.load);
    status_.ndSlip = out.ndSlip;
}

void Tyre::updateLockedState(float) {
    if (!status_.isLocked) return;
    const float brake = std::fmax(absOverride_ * brakeTorque_, handBrakeTorque_);
    status_.isLocked = std::fabs(status_.loadedRadius * status_.Fx) <= std::fabs(brake) && std::fabs(status_.angularVelocity) < 1.0f && !driven_;
}

void Tyre::updateAngularSpeed(float dt) {
    updateLockedState(dt);
    const float w = (status_.feedbackTorque / angularInertia_) * dt + status_.angularVelocity;
    status_.angularVelocity = w;
    if (sign(oldAngularVelocity_) != sign(w)) status_.isLocked = true;
    oldAngularVelocity_ = w;
    if (status_.isLocked) status_.angularVelocity = 0.0f;
    if (std::fabs(status_.angularVelocity) < 1.0f) status_.angularVelocity = status_.angularVelocity * 0.9f;
}

void Tyre::stepRotationMatrix(float dt) {
    if (carSleepingFrames_ == nullptr) return; // no car (+0x640 null)
    if (!(std::fabs(status_.angularVelocity) > 0.100000001f)) return; // 0x1414196e0, COMISS/JBE
    if (*carFramesToSleep_ < *carSleepingFrames_) return;            // Car::isSleeping
    // createFromAxisAngle((1, 0, 0) (1.0 at 0x1414196f0), dt · ω (MULSS
    // XMM6 = dt by [+0x2fc])), the left operand of XMMatrixMultiply.
    localWheelRotation_ = core::mulXM(core::createFromAxisAngle({1.0f, 0.0f, 0.0f}, dt * status_.angularVelocity),
                                      localWheelRotation_);
    localWheelRotation_.M41 = localWheelRotation_.M42 = localWheelRotation_.M43 = 0.0f; // 0x140284c7e
}

// XMM0–3 = localWheelRotation (+0x5b8), RDX = a copy of worldRotation
// (+0x3a8): XMMatrixMultiply(local, world).
core::mat44f Tyre::getFinalTyreRotation() const { return core::mulXM(localWheelRotation_, worldRotation_); }

void Tyre::step(float dt) {
    status_.feedbackTorque = status_.Fx = status_.Mz = status_.slipFactor = status_.rollingResistence = 0.0f;
    slidingVelocityY_ = slidingVelocityX_ = totalHubVelocity_ = 0.0f;
    surfaceDef_ = nullptr;
    worldRotation_ = hub_.getHubWorldMatrix();
    worldPosition_ = {worldRotation_.M41, worldRotation_.M42, worldRotation_.M43};
    worldRotation_.M41 = worldRotation_.M42 = worldRotation_.M43 = 0.0f;
    if (std::isnan(status_.angularVelocity)) {
        std::printf("TYRE ANG VELOCITY IS NAN!\n");
        status_.angularVelocity = 0.0f;
    }
    bool contact = false;
    const RayHit hit = track_.rayCast({worldPosition_.x, worldPosition_.y + 2.0f, worldPosition_.z}, {0.0f, -1.0f, 0.0f}, 3.0f);
    if (hit.hasContact && 0.35f < worldRotation_.M22) {
        contact = true;
        unmodifiedContactPoint_ = hit.pos; // Tyre::step (0x140283800): the hit point as it comes
        core::vec3f n = hit.normal;
        const core::vec3f up{worldRotation_.M21, worldRotation_.M22, worldRotation_.M23};
        const float cosA = n.y * up.y + n.x * up.x + n.z * up.z;
        if (cosA <= 0.96f) {
            // The normal is turned towards the hub's up axis (Tyre::step lines 138–177).
            const float angle = ((cosA <= -1.0f || 1.0f <= cosA) ? 0.0f : crt::acosf(cosA)) - crt::acosf(0.96f);
            core::vec3f axis{up.z * n.y - up.y * n.z, up.x * n.z - up.z * n.x, up.y * n.x - up.x * n.y};
            const float l = std::sqrt(axis.y * axis.y + axis.x * axis.x + axis.z * axis.z);
            if (l != 0.0f) axis = {axis.x * (1.0f / l), axis.y * (1.0f / l), axis.z * (1.0f / l)};
            // n as a row vector through createFromAxisAngle(axis, angle)
            // (0x140283d63), translation row included (0x140283d6f..0x140283df4:
            // ((M11·x + M21·y) + M31·z) + M41, …); the contact point is the hit
            // point (0x140283de8).
            const core::mat44f r = core::createFromAxisAngle(axis, angle);
            n = {((r.M11 * n.x + r.M21 * n.y) + r.M31 * n.z) + r.M41, ((r.M12 * n.x + r.M22 * n.y) + r.M32 * n.z) + r.M42,
                 ((r.M13 * n.x + r.M23 * n.y) + r.M33 * n.z) + r.M43};
            contactPoint_ = hit.pos;
        } else {
            const float t = n.y * (hit.pos.y - worldPosition_.y) + n.x * (hit.pos.x - worldPosition_.x) + n.z * (hit.pos.z - worldPosition_.z);
            contactPoint_ = {n.x * t + worldPosition_.x, n.y * t + worldPosition_.y, n.z * t + worldPosition_.z};
        }
        const SurfaceDef* sd = hit.surface;
        surfaceDef_ = sd;
        if (sd && sd->sinHeight != 0.0f) {
            contactPoint_.y = contactPoint_.y - (crt::sinf(sd->sinLength * contactPoint_.x) * crt::cosf(sd->sinLength * contactPoint_.z) + 1.0f) * sd->sinHeight;
        }
        contactNormal_ = n;
        if (callHook) callHook(*this, "addGroundContact", false, contactPoint_, n, sd, dt);
        addGroundContact(contactPoint_, n);
        if (callHook) callHook(*this, "addGroundContact", true, contactPoint_, n, sd, dt);
        if (callHook) callHook(*this, "addTyreForcesV10", false, contactPoint_, n, sd, dt);
        addTyreForcesV10(contactPoint_, n, sd, dt);
        if (callHook) callHook(*this, "addTyreForcesV10", true, contactPoint_, n, sd, dt);
        // The surface's damping (0x140283fa0..0x140284059): with damping > 0,
        // the car body gets addForceAtLocalPos(((−damping) · velocity) ·
        // mass, (0, 0, 0)) — IRigidBody's getVelocity (+0x78), getMass
        // (+0x28), addForceAtLocalPos (+0xf8); the negation is an XORPS.
        if (sd && 0.0f < sd->damping && carBody_) {
            const float k = -sd->damping;
            const core::vec3f v = carBody_->getVelocity();
            const float m = carBody_->getMass();
            carBody_->addForceAtLocalPos({(k * v.x) * m, (k * v.y) * m, (k * v.z) * m}, {0.0f, 0.0f, 0.0f});
        }
    }
    if (!contact) {
        status_.ndSlip = 0.0f;
        status_.Fy = 0.0f;
    }
    const float brake = std::fmax(brakeTorque_ * absOverride_, handBrakeTorque_);
    const float s = sign(status_.angularVelocity);
    float t = status_.rollingResistence - (s * brake + localMX_); // version >= 10
    t = t + electricTorque_;
    status_.feedbackTorque = t;
    // The diagnostic hook (callHook) around each call below; the vec3f
    // arguments are unused by these and passed as the contact's.
    auto hooked = [&](const char* fn, auto&& call) {
        if (callHook) callHook(*this, fn, false, contactPoint_, contactNormal_, surfaceDef_, dt);
        call();
        if (callHook) callHook(*this, fn, true, contactPoint_, contactNormal_, surfaceDef_, dt);
    };
    if (!driven_) {
        hooked("updateAngularSpeed", [&] { updateAngularSpeed(dt); });
        stepRotationMatrix(dt);
    } else {
        // The drivetrain integrates a driven wheel (Drivetrain::step — not reversed yet).
        hooked("updateLockedState", [&] { updateLockedState(dt); });
        if (sign(oldAngularVelocity_) != sign(status_.angularVelocity) && totalHubVelocity_ < 1.0f) status_.isLocked = true;
        oldAngularVelocity_ = status_.angularVelocity;
    }
    if (totalHubVelocity_ < 10.0f) status_.slipFactor = std::fabs(totalHubVelocity_ * 0.1f) * status_.slipFactor;
    hooked("stepThermalModel", [&] { stepThermalModel(dt); });
    // (coreTemp − 26.0f (0x41d00000)) · pressureTemperatureGain + pressureStatic.
    status_.pressureDynamic = (thermal_.coreTemp - 26.0f) * pressureTemperatureGain_ + status_.pressureStatic;
    // Tyre::step (0x140283800): stepGrainBlister, stepFlatSpot, both with
    // totalHubVelocity; onStepCompleted (an event): not ported.
    hooked("stepGrainBlister", [&] { stepGrainBlister(dt, totalHubVelocity_); });
    hooked("stepFlatSpot", [&] { stepFlatSpot(dt, totalHubVelocity_); });
}

void Tyre::stepGrainBlister(float dt, float hv) {
    // Tyre::stepGrainBlister (0x140284600), groupings from the disassembly.
    // No car, or 0 >= engine.tyreConsumptionRate (COMISS/JNC; NaN goes on):
    // grain = blister = 0. 0 >= load: nothing.
    if (!carSpeed_ || 0.0f >= physics_->tyreConsumptionRate) {
        status_.grain = 0.0;
        status_.blister = 0.0;
        return;
    }
    if (0.0f >= status_.load) return;
    const double rate = static_cast<double>(physics_->tyreConsumptionRate);
    // ndSlip, at most 2.5f (0x1404ae800; COMISS/JC keeps a NaN).
    const float nd = !(status_.ndSlip >= 2.5f) ? status_.ndSlip : 2.5f;
    const float core = thermal_.coreTemp;
    const float g = crt::powf(nd, grainGamma_);
    // The cold grain: grainGain > 0, !(core >= grainThreshold), a surface,
    // hv > 2.0f (0x1404a6864), gripMod >= 0.95f (0x1404b5a28, float):
    // d = (double)((gripMod · hv) · grainGain) · ((double)(threshold − core)
    // · 0.0001 (0x1404f5ed0)); finite → grain += ((g · dt) · d) · rate.
    if (grainGain_ > 0.0f && !(core >= grainThreshold_) && surfaceDef_ && hv > 2.0f && surfaceDef_->gripMod >= 0.95f) {
        const double d = static_cast<double>(surfaceDef_->gripMod * hv * grainGain_) *
                         (static_cast<double>(grainThreshold_ - core) * 0.0001);
        if (std::isfinite(d))
            status_.grain = static_cast<double>(g) * static_cast<double>(dt) * d * rate + status_.grain;
    }
    // The grain wearing off, with a surface: d = (double)((hv · gripMod) ·
    // grainGain) · 0.00005 (0x1404f8d90); finite and > 0 → grain −= ((g ·
    // dt) · d) · rate.
    if (surfaceDef_) {
        const double d = static_cast<double>(hv * surfaceDef_->gripMod * grainGain_) * 0.00005;
        if (std::isfinite(d) && d > 0.0)
            status_.grain = status_.grain - static_cast<double>(g) * static_cast<double>(dt) * d * rate;
    }
    // The blister: blisterGain > 0, core > blisterThreshold, a surface, hv >
    // 2.0f, (double)gripMod >= 0.95 (0x1404f8db8, double): b =
    // (double)((gripMod · totalHubVelocity) · blisterGain) · ((double)(core −
    // threshold) · 0.0001); finite → blister += ((powf(nd, blisterGamma) ·
    // dt) · b) · rate.
    if (blisterGain_ > 0.0f && core > blisterThreshold_ && surfaceDef_ && hv > 2.0f &&
        static_cast<double>(surfaceDef_->gripMod) >= 0.95) {
        const double b = static_cast<double>(surfaceDef_->gripMod * totalHubVelocity_ * blisterGain_) *
                         (static_cast<double>(core - blisterThreshold_) * 0.0001);
        if (std::isfinite(b)) {
            const float p = crt::powf(nd, blisterGamma_);
            status_.blister = static_cast<double>(p) * static_cast<double>(dt) * b * rate + status_.blister;
        }
    }
    // Both clamped to [0, 100] (0x1404ad318): above 100 → 100, else not
    // >= 0 (or NaN) → 0.
    const auto clamp100 = [](double v) { return v > 100.0 ? 100.0 : (v >= 0.0 ? v : 0.0); };
    status_.grain = clamp100(status_.grain);
    status_.blister = clamp100(status_.blister);
}

void Tyre::stepFlatSpot(float dt, float hv) {
    // Tyre::stepFlatSpot (0x140284500): with |angularVelocity| <= 0.3f
    // (0x1404ada54; NaN too) or slipRatio < −0.98f (0x1404f8dd4), a surface,
    // hv > 3.0f (0x1414196f8), a car, engine.mechanicalDamageRate ≠ 0 and
    // (double)gripMod >= 0.95 (0x1404f8db8): flatSpot += (((((double)(((hv ·
    // flatSpotK) · load) · gripMod) · 1e-5 (0x1404f8d88)) · dt) · rate) ·
    // softnessIndex), at most 1.0.
    if (!(!(std::fabs(status_.angularVelocity) > 0.3f) || status_.slipRatio < -0.98f)) return;
    if (!surfaceDef_ || !(hv > 3.0f) || !carSpeed_) return;
    const float rate = physics_->mechanicalDamageRate;
    if (rate == 0.0f || rate != rate) return;
    if (static_cast<double>(surfaceDef_->gripMod) < 0.95 || surfaceDef_->gripMod != surfaceDef_->gripMod) return;
    const float f = hv * flatSpotK_ * status_.load * surfaceDef_->gripMod;
    const double x = static_cast<double>(f) * 1e-05 * static_cast<double>(dt) * static_cast<double>(rate) *
                     static_cast<double>(softnessIndex_);
    status_.flatSpot = x + status_.flatSpot;
    if (status_.flatSpot > 1.0) status_.flatSpot = 1.0;
}

std::vector<std::uint8_t> Tyre::acsImage() const {
    // acs.pdb: Tyre 0x858 — inputs 0x0 (TyreInputs: brakeTorque,
    // handBrakeTorque, electricTorque), data 0xc (TyreData 0x48), modelData
    // 0x58 (TyreModelData 0x290), status 0x2e8 (TyreStatus 0xb8), hub 0x3a0,
    // worldRotation 0x3a8, unmodifiedContactPoint 0x3e8, contactPoint 0x3f4,
    // contactNormal 0x400, surfaceDef 0x410, absOverride 0x41c,
    // thermalModel 0x420 (TyreThermalModel 0xe0), aiMult 0x538,
    // externalInputs 0x578, roadRight 0x588, roadHeading 0x594,
    // useLoadForVKM 0x5a0, driven 0x5a1, oldAngularVelocity 0x5b0,
    // worldPosition 0x5f8, slidingVelocityY 0x604, slidingVelocityX 0x608,
    // roadVelocityX 0x60c, totalHubVelocity 0x614, index 0x628, car 0x640,
    // currentCompoundIndex 0x648, tyreBlanketsOn 0x64c, flatSpotK 0x650,
    // tyreModel 0x658, scTM 0x660 (SCTM 0x1e8), blanketTemperature 0x84c,
    // pressureTemperatureGain 0x850, localMX 0x854.
    std::vector<std::uint8_t> img(0x858, 0);
    auto put = [&img](std::size_t off, const void* p, std::size_t n) { std::memcpy(img.data() + off, p, n); };
    auto f = [&put](std::size_t off, float v) { put(off, &v, 4); };
    f(0x0, brakeTorque_);
    f(0x4, handBrakeTorque_);
    f(0x8, electricTorque_);
    // TyreData.
    const float data[] = {width_, radius_, k_, d_, angularInertia_, thermalFrictionK_, thermalRollingK_, thermalRollingSurfaceK_,
                          grainThreshold_, blisterThreshold_, grainGamma_, blisterGamma_, grainGain_, blisterGain_, rimRadius_,
                          optimumTemp_, softnessIndex_, radiusRaiseK_};
    put(0xc, data, sizeof data);
    // TyreModelData (version 0x0, Fz0 0x14, relaxationLength 0x20, rr0..rr_slip
    // 0x24..0x34, pressureSpringGain 0x3c, pressureRRGain 0x44, pressureGainD
    // 0x48, idealPressure 0x4c, pressureRef 0x50; Dy0/Dy1/Dx0/Dx1, flexK,
    // speedSensitivity, camberGain, pressureFlexGain are not held by ours).
    const std::int32_t version = version_;
    put(0x58, &version, 4);
    f(0x58 + 0x14, Fz0_);
    // Dx0 0xc, Dx1 0x10, lsMultX 0x1e8, lsExpX 0x1ec (Tyre::getDX; the
    // dxLoadCurve at 0x160 is left empty — no lotus tyre has one).
    f(0x58 + 0xc, dx0_);
    f(0x58 + 0x10, dx1_);
    f(0x58 + 0x1e8, scTM_.lsMultX);
    f(0x58 + 0x1ec, scTM_.lsExpX);
    const float rr[] = {relaxationLength_, rr0_, rr1_, rrSA_, rrSR_, rrSlip_};
    put(0x58 + 0x20, rr, sizeof rr);
    f(0x58 + 0x3c, pressureSpringGain_);
    f(0x58 + 0x44, pressureRRGain_);
    f(0x58 + 0x48, pressureGainD_);
    f(0x58 + 0x4c, idealPressure_);
    f(0x58 + 0x50, pressureRef_);
    f(0x58 + 0xd8, scTM_.dcamber0);
    f(0x58 + 0xdc, scTM_.dcamber1);
    // TyreStatus.
    const std::size_t s = 0x2e8;
    const float st0[] = {status_.depth, status_.load, status_.camberRAD, status_.slipAngleRAD, status_.slipRatio,
                         status_.angularVelocity, status_.Fy, status_.Fx, status_.Mz};
    put(s, st0, sizeof st0);
    img[s + 0x24] = status_.isLocked ? 1 : 0;
    const float st1[] = {status_.slipFactor, status_.ndSlip, status_.distToGround, status_.Dy, status_.Dx, status_.D,
                         status_.dirtyLevel, status_.rollingResistence, thermalInput_, status_.feedbackTorque,
                         status_.loadedRadius, status_.effectiveRadius, status_.liveRadius, status_.pressureStatic,
                         status_.pressureDynamic};
    put(s + 0x28, st1, sizeof st1);
    put(s + 0x68, &status_.virtualKM, 8);
    put(s + 0x80, &status_.grain, 8);
    put(s + 0x88, &status_.blister, 8);
    f(s + 0x90, status_.inflation);
    put(s + 0x98, &status_.flatSpot, 8);
    f(s + 0xa0, status_.lastGrain);
    f(s + 0xa4, status_.lastBlister);
    // The rest of Tyre.
    put(0x3a8, &worldRotation_, 0x40);
    put(0x3e8, &unmodifiedContactPoint_, 12);
    put(0x3f4, &contactPoint_, 12);
    put(0x400, &contactNormal_, 12);
    f(0x41c, absOverride_);
    // TyreThermalModel at 0x420: elements, stripes, phase 0x20, patchData
    // 0x28, coreTemp 0x3c, isActive 0xc0, thermalMultD 0xc4, practicalTemp
    // 0xc8, camberSpreadK 0xcc, coreTInput 0xd8 (patches, performanceCurve,
    // car: pointers, left 0).
    const std::size_t t = 0x420;
    const std::int32_t es[2] = {thermal_.elements, thermal_.stripes};
    put(t, es, 8);
    put(t + 0x20, &thermal_.phase, 8);
    put(t + 0x28, &thermal_.patchData, 0x14);
    f(t + 0x3c, thermal_.coreTemp);
    img[t + 0xc0] = thermal_.isActive ? 1 : 0;
    f(t + 0xc4, thermal_.thermalMultD);
    f(t + 0xc8, thermal_.practicalTemp);
    f(t + 0xcc, thermal_.camberSpreadK);
    f(t + 0xd8, thermal_.coreTInput);
    f(0x538, aiMult_);
    img[0x578] = externalInputs.isActive ? 1 : 0;
    f(0x57c, externalInputs.load);
    f(0x580, externalInputs.slipAngle);
    f(0x584, externalInputs.slipRatio);
    put(0x588, &roadRight_, 12);
    put(0x594, &roadHeading_, 12);
    img[0x5a0] = useLoadForVKM_ ? 1 : 0;
    img[0x5a1] = driven_ ? 1 : 0;
    f(0x5b0, oldAngularVelocity_);
    put(0x5f8, &worldPosition_, 12);
    f(0x604, slidingVelocityY_);
    f(0x608, slidingVelocityX_);
    f(0x60c, roadVelocityX_);
    f(0x614, totalHubVelocity_);
    const std::int32_t idx = index_, cc = compound_;
    put(0x628, &idx, 4);
    put(0x648, &cc, 4);
    img[0x64c] = tyreBlanketsOn_ ? 1 : 0;
    f(0x650, flatSpotK_);
    // SCTM at 0x660 (op 7's layout): the floats 0x8..0x3c, pressureCfGain
    // 0x140, brakeDXMod 0x144, useSmoothDCamberCurve 0x1c8, dCamberBlend
    // 0x1cc, combinedFactor 0x1d0.
    const std::size_t m = 0x660;
    const float sc[] = {scTM_.lsMultY, scTM_.lsExpY, scTM_.lsMultX, scTM_.lsExpX, scTM_.Fz0, scTM_.maxSlip0, scTM_.maxSlip1,
                        scTM_.asy, scTM_.falloffSpeed, scTM_.speedSensitivity, scTM_.camberGain, scTM_.dcamber0, scTM_.dcamber1,
                        scTM_.cfXmult};
    put(m + 0x8, sc, sizeof sc);
    f(m + 0x140, scTM_.pressureCfGain);
    f(m + 0x144, scTM_.brakeDXMod);
    img[m + 0x1c8] = scTM_.useSmoothDCamberCurve ? 1 : 0;
    f(m + 0x1cc, scTM_.dCamberBlend);
    f(m + 0x1d0, scTM_.combinedFactor);
    f(0x84c, blanketTemperature_);
    f(0x850, pressureTemperatureGain_);
    f(0x854, localMX_);
    return img;
}

} // namespace oac::physics
