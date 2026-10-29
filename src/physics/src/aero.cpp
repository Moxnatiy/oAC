#include "physics/aero.h"

#include "core/crt.h"

#include "physics/engine.h"
#include "physics/rigid_body.h"
#include "physics/suspension.h"
#include "physics/tyre.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace oac::physics {

namespace {

// 0.5f (0x3f000000), 1/g 0.101978384f (0x3dd0da0b, 1 / 9.806; the literal
// 0.10197838f would round to 0x3dd0da0a), rad→deg 57.29578f (0x42652ee1),
// deg→rad 0.017453f (0x3c8ef998).
constexpr float kHalf = 0.5f;
constexpr float kToKG = 0.101978384f;
constexpr float kRadToDeg = 57.29578f;
constexpr float kDegToRad = 0.017453f;

float getF(const config::Ini& ini, const std::string& s, const char* k) { return ini.getFloat(s, k).value_or(0.0f); }

// Curve::load of "content/cars/<car>/data/" + name: an empty curve (and a
// report) when the file is missing.
config::Curve loadCurve(const CurveReader& curves, const std::string& name) {
    if (auto c = curves(name)) return std::move(*c);
    std::fprintf(stderr, "aero: cannot load the curve '%s'\n", name.c_str());
    return {};
}

} // namespace

Plane4f::Plane4f(const core::vec3f& p1, const core::vec3f& p2, const core::vec3f& p3) {
    // 0x140117ed0: n = (p3 − p1) × (p2 − p1), normalised by one reciprocal.
    const float az = p3.z - p1.z, ay = p3.y - p1.y, ax = p3.x - p1.x;
    const float bx = p2.x - p1.x, by = p2.y - p1.y, bz = p2.z - p1.z;
    const float nx = az * by - ay * bz;
    const float ny = ax * bz - az * bx;
    const float nz = ay * bx - ax * by;
    const float l2 = ny * ny + nx * nx + nz * nz;
    if (l2 <= 0.0f) {
        d = 0.0f;
    } else {
        const float r = 1.0f / std::sqrt(l2);
        normal.z = r * nz;
        normal.y = r * ny;
        normal.x = r * nx;
        d = -(r * ny * p1.y + r * nx * p1.x + r * nz * p1.z);
    }
}

core::vec3f groundWindVector(const AeroCar& car) {
    // Car::getGroundWindVector (0x140270c00).
    const Plane4f p(car.tyres[0]->unmodifiedContactPoint(), car.tyres[1]->unmodifiedContactPoint(),
                    car.tyres[2]->unmodifiedContactPoint());
    const core::vec3f w = car.engine->wind.vector;
    const float dot = w.x * p.normal.x + w.y * p.normal.y + w.z * p.normal.z;
    // 0.44f (0x3ee147ae).
    return {(w.x - dot * p.normal.x) * 0.44f, (w.y - dot * p.normal.y) * 0.44f, (w.z - p.normal.z * dot) * 0.44f};
}

float pointGroundHeight(const AeroCar& car, const core::vec3f& p) {
    // RaceEngineer::getPointGroundHeight (0x14027c550): each plane's height
    // under p along −y (0 where the plane is vertical), averaged.
    const Plane4f a(car.tyres[0]->contactPoint(), car.tyres[1]->contactPoint(), car.tyres[2]->contactPoint());
    const Plane4f b(car.tyres[0]->contactPoint(), car.tyres[1]->contactPoint(), car.tyres[3]->contactPoint());
    float hb = 0.0f;
    float ha = a.normal.x * 0.0f + a.normal.y * -1.0f + a.normal.z * 0.0f;
    if (ha == 0.0f) {
        ha = 0.0f;
    } else {
        ha = -((p.y * a.normal.y + a.normal.x * p.x + a.normal.z * p.z + a.d) / ha) * -1.0f + p.y;
    }
    const float db = b.normal.x * 0.0f + b.normal.y * -1.0f + b.normal.z * 0.0f;
    if (db != 0.0f) {
        hb = -((p.y * b.normal.y + b.normal.x * p.x + b.normal.z * p.z + b.d) / db) * -1.0f + p.y;
    }
    return ((p.y - hb) + (p.y - ha)) * kHalf;
}

float pointFrontShare(const AeroCar& car, const core::vec3f& p) {
    // RaceEngineer::getPointFrontShare (0x14027c4d0): ISuspension +0x50
    // (getBasePosition) of suspensions[0] and suspensions[2].
    const float f = car.suspensions[0]->getBasePosition().z;
    const float r = car.suspensions[2]->getBasePosition().z;
    return 1.0f - (p.z - f) / (r - f);
}

Wing::Wing(const AeroCar& car, const AeroMap& map, const config::Ini& ini, int index, bool vertical,
           const CurveReader& curves)
    : car_(&car), map_(&map) {
    const std::string s = (vertical ? "FIN_" : "WING_") + std::to_string(index);
    data.isVertical = vertical;
    data.name = ini.getString(s, "NAME");
    data.chord = getF(ini, s, "CHORD");
    data.span = getF(ini, s, "SPAN");
    data.area = data.chord * data.span;
    data.position = ini.getVector3(s, "POSITION").value_or(core::vec3f{});
    data.lutAOA_CL = loadCurve(curves, ini.getString(s, "LUT_AOA_CL"));
    data.lutAOA_CD = loadCurve(curves, ini.getString(s, "LUT_AOA_CD"));
    // The ground-height tables are loaded only when Path::fileExists
    // (0x1402305e0) finds them: an entry of data.acd with exactly that name
    // (FolderEncrypter::fileExists 0x14023c390, case-sensitive), else a file
    // on disk. An empty key names the data folder itself and loads nothing.
    if (auto c = curves(ini.getString(s, "LUT_GH_CL"))) data.lutGH_CL = std::move(*c);
    if (auto c = curves(ini.getString(s, "LUT_GH_CD"))) data.lutGH_CD = std::move(*c);
    data.cdGain = getF(ini, s, "CD_GAIN");
    data.clGain = getF(ini, s, "CL_GAIN");
    status.angle = getF(ini, s, "ANGLE");
    status.inputAngle = status.angle;
    status.frontShare = pointFrontShare(car, data.position);
    const int version = ini.getInt("HEADER", "VERSION").value_or(0);
    if (version > 1) {
        // ZONE_<zone>_CD into damageCD, _CL into damageCL, for FRONT REAR
        // LEFT RIGHT — four of the five (the loop runs 4 times, 0x1402b1340).
        static const char* const kZone[4] = {"FRONT", "REAR", "LEFT", "RIGHT"};
        for (int i = 0; i < 4; ++i) {
            damageCD[i] = getF(ini, s, ("ZONE_" + std::string(kZone[i]) + "_CD").c_str());
            damageCL[i] = getF(ini, s, ("ZONE_" + std::string(kZone[i]) + "_CL").c_str());
        }
        hasDamage = true;
    }
    if (version > 2) data.yawGain = getF(ini, s, "YAW_CL_GAIN");
}

float Wing::damageLevel(const float* zone) const {
    // The loop shared by addDrag and addLift: the largest of
    // SURFACE_DAMAGE_COEFF · zone[i] · (damageZoneLevel[i] / SPEED_DAMAGE_COEFF)²
    // over the four zones; the square by the CRT's integer-power loop
    // (1 · (s·s)).
    float m = 0.0f;
    for (int i = 0; i < 4; ++i) {
        const float sp = (1.0f / SPEED_DAMAGE_COEFF) * car_->damageZoneLevel[i];
        const float sq = 1.0f * (sp * sp);
        const float d = SURFACE_DAMAGE_COEFF * zone[i];
        if (m <= d * sq) m = d * sq;
    }
    return m;
}

void Wing::step(float dt) {
    // 0x1402b2bc0.
    if (!overrideStatus.isActive) stepDynamicControllers(dt);
    core::vec3f v = car_->body->getLocalPointVelocity(data.position);
    const core::vec3f w = groundWindVector(*car_);
    v = {v.x + w.x, v.y + w.y, v.z + w.z};
    v = car_->body->worldToLocalNormal(v);
    status.groundHeight = pointGroundHeight(*car_, car_->body->localToWorld(data.position));
    const float angle = status.angle;
    if (overrideStatus.isActive) status.angle = overrideStatus.overrideAngle;
    if (v.z == 0.0f) {
        status.aoa = status.cd = status.yawAngle = status.cl = 0.0f;
    } else {
        const float r = 1.0f / v.z;
        status.aoa = crt::atanf(r * v.y) * kRadToDeg;
        status.yawAngle = crt::atanf(r * v.x) * kRadToDeg;
        addDrag(v);
        addLift(v);
    }
    if (overrideStatus.isActive) status.angle = angle;
}

void Wing::stepDynamicControllers(float) {
    // 0x1402b2dd0: nothing for an empty vector.
    if (dynamicControllers.empty()) return;
    float a = status.inputAngle;
    for (auto& c : dynamicControllers) {
        c.step();
        if (c.combinatorMode == DynamicWingController::Combinator::Add) a = a + c.outputAngle;
        else if (c.combinatorMode == DynamicWingController::Combinator::Mult) a = a * c.outputAngle;
        float v = c.upLimit;
        if (a <= v) {
            v = a;
            if (a < c.downLimit) v = c.downLimit;
        }
        a = v;
    }
    status.angle = a;
}

DynamicWingController::DynamicWingController(const AeroCar& c, const config::Ini& ini, const std::string& s,
                                             const CurveReader& curves)
    : car(&c) {
    const std::string in = ini.getString(s, "INPUT");
    if (in == "BRAKE") inputVar = Input::Brake;
    else if (in == "GAS") inputVar = Input::Gas;
    else if (in == "STEER") inputVar = Input::Steer;
    else if (in == "LATG") inputVar = Input::LatG;
    else if (in == "LONG") inputVar = Input::LonG;
    else if (in == "SPEED_KMH") inputVar = Input::SpeedKMH;
    else if (in == "SUS_TRAVEL_LR") inputVar = Input::SusTravelLR;
    else if (in == "SUS_TRAVEL_RR") inputVar = Input::SusTravelRR;
    if (inputVar == Input::Undefined) {
        std::printf("ERROR: INPUT UNDEFINED (%s) FOR DYNAMIC WING CONTROLLER STAGE %s\n", in.c_str(), s.c_str());
        std::printf("Kunos Simulazioni: CRITICAL ERROR\nUndefined controller requested\n");
    }
    const std::string comb = ini.getString(s, "COMBINATOR");
    if (comb == "ADD") combinatorMode = Combinator::Add;
    else if (comb == "MULT") combinatorMode = Combinator::Mult;
    else std::printf("ERROR: COMBINATOR MODE UNDEFINED (%s) FOR DYNAMIC WING CONTROLLER STAGE %s\n", comb.c_str(), s.c_str());
    const std::string lutName = ini.getString(s, "LUT");
    if (auto l = curves(lutName)) lut = *l;
    else std::printf("WARNING: dynamic wing controller curve %s not found\n", lutName.c_str());
    // ((1 − FILTER) · 1.3333334f) · 333.33334f — the grouping of 0x1402aa934..0x1402aa948.
    filter = (1.0f - ini.getFloat(s, "FILTER").value_or(0.0f)) * 1.3333334f * 333.33334f;
    upLimit = ini.getFloat(s, "UP_LIMIT").value_or(0.0f);
    downLimit = ini.getFloat(s, "DOWN_LIMIT").value_or(0.0f);
    outputAngle = 0.0f;
}

float DynamicWingController::getInput() const {
    // 0x1402a9ef0, the car branch.
    switch (inputVar) {
    case Input::Brake: return car->brake ? *car->brake : 0.0f;
    case Input::Gas: return car->gas ? *car->gas : 0.0f;
    case Input::Steer: return car->steer ? *car->steer : 0.0f;
    case Input::LatG:
    case Input::LonG: return 0.0f; // Car::accG.x / .z — not ported
    case Input::SpeedKMH: return car->speed ? *car->speed * 3.6f : 0.0f; // · 3.6f (0x40666666)
    // suspensions[2] / [3]->getStatus().travel · 1000.0f (0x447a0000).
    case Input::SusTravelLR: return car->suspensions[2]->status().travel * 1000.0f;
    case Input::SusTravelRR: return car->suspensions[3]->status().travel * 1000.0f;
    default: return 0.0f;
    }
}

void DynamicWingController::step() {
    // 0x1402aaa70: towards lut(input) by filter · 0.003f (0x3b449ba6),
    // clamped to [0, 1], unless within 0.001f (0x3a83126f) — then at once.
    const float target = lut.getValue(getInput());
    const float out = outputAngle;
    float v = target;
    if (0.001f <= std::fabs(target - out)) {
        float k = filter * 0.003f;
        k = k <= 1.0f ? (0.0f <= k ? k : 0.0f) : 1.0f;
        v = (target - out) * k + out;
    }
    outputAngle = v;
}

void Wing::addDrag(const core::vec3f& v) {
    // 0x1402b2420.
    const float a = data.isVertical ? status.yawAngle : status.aoa;
    const float v2 = v.x * v.x + v.y * v.y + v.z * v.z;
    const float len = std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z);
    core::vec3f n = v;
    if (len != 0.0f) {
        const float r = 1.0f / len;
        n = {v.x * r, v.y * r, v.z * r};
    }
    const float cd = data.lutAOA_CD.getValue(status.angleMult * status.angle + a) * data.cdGain;
    status.cd = cd;
    if (hasDamage && 0.0f < car_->engine->mechanicalDamageRate) {
        const float m = damageLevel(damageCD);
        float k = 1.0f;
        if (m <= 1.0f) k = m < 0.0f ? 0.0f : m;
        status.cd = (k + 1.0f) * cd;
    }
    if (data.lutGH_CD.getCount() != 0) {
        const float g = data.lutGH_CD.getValue(status.groundHeight);
        status.groundEffectDrag = g;
        status.cd = g * status.cd;
    }
    const float f = v2 * status.cd * map_->airDensity * data.area * kHalf;
    status.dragKG = f * kToKG;
    if (v2 != 0.0f) {
        const float nf = -f;
        car_->body->addLocalForceAtLocalPos({n.x * nf, n.y * nf, n.z * nf}, data.position);
    }
}

void Wing::addLift(const core::vec3f& v) {
    // 0x1402b2730.
    const bool vertical = data.isVertical;
    const float a = vertical ? status.yawAngle : status.aoa;
    const float q = vertical ? v.x : v.y;
    const float v2 = q * q + v.z * v.z;
    status.cl = data.lutAOA_CL.getValue(status.angleMult * status.angle + a) * data.clGain;
    if (v.z <= 0.0f && v.z != 0.0f) status.cl = 0.0f; // air from behind
    if (data.yawGain != 0.0f && !vertical) {
        const float g = crt::sinf(std::fabs(status.yawAngle) * kDegToRad) * data.yawGain + 1.0f;
        float k = 1.0f;
        if (g <= 1.0f) k = g < 0.0f ? 0.0f : g;
        status.cl = k * status.cl;
    }
    if (data.lutGH_CL.getCount() != 0) {
        const float g = data.lutGH_CL.getValue(status.groundHeight);
        status.groundEffectLift = g;
        status.cl = g * status.cl;
    }
    if (hasDamage && 0.0f < car_->engine->mechanicalDamageRate) {
        float m = damageLevel(damageCL);
        if (!vertical) {
            const float c = status.cl;
            if (0.0f < c) {
                if (m <= 1.0f) {
                    if (m < 0.0f) m = 0.0f;
                    status.cl = (1.0f - m) * c;
                } else {
                    status.cl = (1.0f - 1.0f) * c;
                }
            }
        } else {
            float k = 1.0f;
            if (m <= 1.0f) k = m < 0.0f ? 0.0f : m;
            status.cl = (1.0f - k) * status.cl;
        }
    }
    const float f = v2 * status.cl * map_->airDensity * data.area * kHalf;
    status.liftKG = f * kToKG;
    if (v2 != 0.0f) {
        float x = v.x, y = v.y, z = v.z;
        const float len = std::sqrt(x * x + y * y + z * z);
        if (len != 0.0f) {
            const float r = 1.0f / len;
            x = x * r;
            y = y * r;
            z = z * r;
        }
        // The lift's direction: the air's direction crossed with the wing's
        // span axis (x for a wing, y for a fin), the products by 0 kept.
        float lx, ly, lz;
        if (!vertical) {
            ly = z - x * 0.0f;
            lz = x * 0.0f - y;
            lx = y * 0.0f - z * 0.0f;
        } else {
            lz = x - y * 0.0f;
            lx = y * 0.0f - z;
            ly = z * 0.0f - x * 0.0f;
        }
        const float nf = -f;
        status.liftVector = {nf * lx, nf * ly, lz * nf};
        car_->body->addLocalForceAtLocalPos(status.liftVector, data.position);
    }
}

void AeroMap::init(const AeroCar& car, const config::Ini& ini, const CurveReader& curves) {
    car_ = &car;
    // loadINI (0x1402b5d50).
    if (ini.hasSection("SLIPSTREAM")) {
        hasSlipStreamSection = true;
        slipStreamEffectGainMult = getF(ini, "SLIPSTREAM", "EFFECT_GAIN_MULT");
        slipStreamSpeedFactorMult = getF(ini, "SLIPSTREAM", "SPEED_FACTOR_MULT");
    }
    for (int i = 0; ini.hasSection("WING_" + std::to_string(i)); ++i) wings.emplace_back(car, *this, ini, i, false, curves);
    for (int i = 0; ini.hasSection("FIN_" + std::to_string(i)); ++i) wings.emplace_back(car, *this, ini, i, true, curves);
    if (wings.empty()) {
        if (!ini.hasSection("DATA")) {
            // printf("Kunos Simulazioni: CRITICAL ERROR\n%S\n") and ksGenerateCrash.
            std::fprintf(stderr, "ERROR: aero.ini does not contain WINGS nor DATA\n");
            std::abort();
        }
        referenceArea = getF(ini, "DATA", "REFERENCE_AREA");
        CD = getF(ini, "DATA", "CD");
        CL = getF(ini, "DATA", "CL");
        frontShare = getF(ini, "DATA", "FRONT_SHARE");
        CDX = getF(ini, "DATA", "CDX");
        CDY = getF(ini, "DATA", "CDY");
    } else if (ini.hasSection("DATA")) {
        std::fprintf(stderr, "ERROR: aero.ini contains DATA with WINGS, which is redundant.\n");
        std::abort();
    }
    for (int i = 0;; ++i) {
        const std::string s = "DYNAMIC_CONTROLLER_" + std::to_string(i);
        if (!ini.hasSection(s)) break;
        const int w = ini.getInt(s, "WING").value_or(0);
        if (w >= 0 && static_cast<std::size_t>(w) < wings.size()) {
            // A DynamicWingController pushed onto the wing, which now takes
            // its WING_n setup item through inputAngle.
            wings[static_cast<std::size_t>(w)].data.hasController = true;
            wings[static_cast<std::size_t>(w)].dynamicControllers.emplace_back(car, ini, s, curves);
            ++dynamicControllerCount;
        } else {
            std::printf("ERROR: DYNAMIC CONTROLLER %s WING OUT OF RANGE %u\n", s.c_str(), static_cast<unsigned>(w));
        }
    }
}

void AeroMap::step(float dt) {
    // 0x1402b7150: the body-wide forces only for a car without wings.
    if (wings.empty()) {
        const core::vec3f v = car_->body->getLocalVelocity();
        addDrag(v);
        addLift(v);
    }
    for (auto& w : wings) w.step(dt);
}

void AeroMap::addDrag(const core::vec3f& v) {
    // 0x1402b5860.
    const float v2 = v.x * v.x + v.y * v.y + v.z * v.z;
    if (v2 == 0.0f) return;
    const float len = std::sqrt(v.y * v.y + v.x * v.x + v.z * v.z);
    core::vec3f n = v;
    if (len != 0.0f) {
        const float r = 1.0f / len;
        n = {v.x * r, v.y * r, v.z * r};
    }
    const float cd = CD;
    dynamicCD = std::fabs(n.x) * cd * CDX + cd + std::fabs(n.y) * cd * CDY;
    const float f = -(dynamicCD * v2 * airDensity * referenceArea * kHalf);
    car_->body->addLocalForce({f * n.x, f * n.y, n.z * f});
    core::vec3f w = car_->body->getAngularVelocity();
    const float w2 = w.x * w.x + w.y * w.y + w.z * w.z;
    if (w2 != 0.0f) {
        if (std::sqrt(w2) != 0.0f) {
            const float r = 1.0f / std::sqrt(w2);
            w = {w.x * r, w.y * r, w.z * r};
        }
        const float k = -w2;
        car_->body->addLocalTorque({w.x * k * CDA, w.y * k * CDA, w.z * k * CDA});
    }
}

void AeroMap::addLift(const core::vec3f& v) {
    // 0x1402b5a90: only the lengthwise speed, split front/rear.
    const float z2 = v.z * v.z;
    const float f = z2 * CL * airDensity * referenceArea * kHalf;
    if (z2 != 0.0f) {
        car_->body->addLocalForceAtLocalPos({0.0f, -(f * frontShare), 0.0f}, frontApplicationPoint);
        car_->body->addLocalForceAtLocalPos({0.0f, -((1.0f - frontShare) * f), 0.0f}, rearApplicationPoint);
    }
}

} // namespace oac::physics
