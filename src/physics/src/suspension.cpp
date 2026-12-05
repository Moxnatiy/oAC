#include "physics/suspension.h"

#include "core/crt.h"

#include <cmath>
#include <cstdio>
#include <cstring>

namespace oac::physics {
namespace {

core::vec3f add(core::vec3f a, core::vec3f b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
core::vec3f scale(core::vec3f a, float s) { return {a.x * s, a.y * s, a.z * s}; }
core::vec3f neg(core::vec3f a) { return {-a.x, -a.y, -a.z}; }

// mat44f::createFromAxisAngle (0x1400571a0), in its operation order.
core::mat44f axisAngle(const core::vec3f& axis, float angle) {
    const float c = crt::cosf(angle); // cosf, 0x1400571c6
    const float s = crt::sinf(angle); // sinf, 0x1400571d1
    const float x = axis.x, y = axis.y, z = axis.z;
    const float t = 1.0f - c;
    core::mat44f m;
    m.M44 = 1.0f;
    m.M14 = m.M24 = m.M34 = m.M41 = m.M42 = m.M43 = 0.0f;
    const float yx = y * x * t;
    m.M11 = x * x * t + c;
    m.M22 = y * y * t + c;
    m.M33 = z * z * t + c;
    m.M12 = z * s + yx;
    m.M21 = yx - z * s;
    const float zy = z * y * t;
    const float zx = z * x * t;
    m.M13 = zx - y * s;
    m.M31 = y * s + zx;
    m.M32 = zy - x * s;
    m.M23 = x * s + zy;
    return m;
}

} // namespace

float Damper::getForce(float v) const {
    // Damper::getForce (0x1402b3280).
    if (v <= 0.0f) {
        const float th = fastThresholdRebound;
        if (th < std::fabs(v)) return th * reboundSlow - (th + v) * reboundFast;
        return -(v * reboundSlow);
    }
    const float th = fastThresholdBump;
    if (th < v) return -((v - th) * bumpFast + th * bumpSlow);
    return -(v * bumpSlow);
}

void Suspension::loadINI(const ks::INIReader& ini, int index) {
    // Suspension::loadINI (0x1402c1d90); destinations from its disassembly.
    const int version = ini.getInt("HEADER", "VERSION");
    const float wheelbase = ini.getFloat("BASIC", "WHEELBASE");
    const float cg = ini.getFloat("BASIC", "CG_LOCATION");
    const float baseYF = ini.getFloat("FRONT", "BASEY");
    const float trackF = ini.getFloat("FRONT", "TRACK") * 0.5f;
    const float baseYR = ini.getFloat("REAR", "BASEY");
    const float trackR = ini.getFloat("REAR", "TRACK") * 0.5f;
    const float front = (1.0f - cg) * wheelbase;
    const float rear = -(cg * wheelbase);
    const core::vec3f refs[4] = {{trackF, baseYF, front}, {-trackF, baseYF, front}, {trackR, baseYR, rear}, {-trackR, baseYR, rear}};
    auto& d = dataRelToWheel_;
    d.refPoint = refs[index];
    const std::string s = index < 2 ? "FRONT" : "REAR";
    d.carTopWB_F = ini.getFloat3(s, "WBCAR_TOP_FRONT");
    d.carTopWB_R = ini.getFloat3(s, "WBCAR_TOP_REAR");
    d.carBottomWB_F = ini.getFloat3(s, "WBCAR_BOTTOM_FRONT");
    d.carBottomWB_R = ini.getFloat3(s, "WBCAR_BOTTOM_REAR");
    d.tyreTopWB = ini.getFloat3(s, "WBTYRE_TOP");
    d.tyreBottomWB = ini.getFloat3(s, "WBTYRE_BOTTOM");
    d.tyreSteer = ini.getFloat3(s, "WBTYRE_STEER");
    d.carSteer = ini.getFloat3(s, "WBCAR_STEER");
    if (1 < version) {
        const float rim = -ini.getFloat(s, "RIM_OFFSET");
        if (rim != 0.0f) {
            for (core::vec3f* p : {&d.carTopWB_F, &d.carTopWB_R, &d.carBottomWB_F, &d.carBottomWB_R, &d.tyreTopWB, &d.tyreBottomWB,
                                   &d.tyreSteer, &d.carSteer}) {
                p->x = rim + p->x;
            }
        }
    }
    d.hubMass = ini.getFloat(s, "HUB_MASS");
    bumpStopUp_ = ini.getFloat(s, "BUMPSTOP_UP");
    bumpStopDn_ = -ini.getFloat(s, "BUMPSTOP_DN");
    rodLength_ = ini.getFloat(s, "ROD_LENGTH");
    toeOutLinear_ = ini.getFloat(s, "TOE_OUT");
    k_ = ini.getFloat(s, "SPRING_RATE");
    progressiveK_ = ini.getFloat(s, "PROGRESSIVE_SPRING_RATE");
    damper_.bumpSlow = ini.getFloat(s, "DAMP_BUMP");
    damper_.reboundSlow = ini.getFloat(s, "DAMP_REBOUND");
    damper_.bumpFast = ini.getFloat(s, "DAMP_FAST_BUMP");
    damper_.reboundFast = ini.getFloat(s, "DAMP_FAST_REBOUND");
    damper_.fastThresholdBump = ini.getFloat(s, "DAMP_FAST_BUMPTHRESHOLD");
    damper_.fastThresholdRebound = ini.getFloat(s, "DAMP_FAST_REBOUNDTHRESHOLD");
    if (damper_.fastThresholdBump == 0.0f) damper_.fastThresholdBump = 0.2f;
    if (damper_.fastThresholdRebound == 0.0f) damper_.fastThresholdRebound = 0.2f;
    if (damper_.bumpFast == 0.0f) damper_.bumpFast = damper_.bumpSlow;
    if (damper_.reboundFast == 0.0f) damper_.reboundFast = damper_.reboundSlow;
    bumpStopRate_ = ini.getFloat(s, "BUMP_STOP_RATE");
    if (bumpStopRate_ == 0.0f) bumpStopRate_ = 500000.0f; // 0x48f42400
    if (ini.hasKey(s, "BUMP_STOP_PROGRESSIVE")) {
        bumpStopProgressive_ = ini.getFloat(s, "BUMP_STOP_PROGRESSIVE");
        std::printf("Using progressive bump rate %f for %s\n", bumpStopProgressive_, s.c_str());
    }
    // deg → rad with acs.exe's constant 0.017453f (__real@3c8ef998), not π/180.
    staticCamber_ = -(ini.getFloat(s, "STATIC_CAMBER") * 0.017453f);
    if (index % 2 != 0) staticCamber_ = -staticCamber_;
    packerRange_ = ini.getFloat(s, "PACKER_RANGE");
    // [DAMAGE], only when the section exists (hasSection): MIN_VELOCITY,
    // GAIN, MAX_DAMAGE (getFloat), DEBUG_LOG (getInt ≠ 0) into damageData.
    if (ini.hasSection("DAMAGE")) {
        damageData.minVelocity = ini.getFloat("DAMAGE", "MIN_VELOCITY");
        damageData.damageGain = ini.getFloat("DAMAGE", "GAIN");
        damageData.maxDamage = ini.getFloat("DAMAGE", "MAX_DAMAGE");
        damageData.isDebug = ini.getInt("DAMAGE", "DEBUG_LOG") != 0;
    }
    // [RIGIDITY]: hasSection, and nothing done with it.
}

void Suspension::setDamage(float v) {
    // Suspension::setDamage (0x1402c31e0), from the disassembly.
    SusDamageDef& d = damageData;
    if (v > d.minVelocity) {
        const float amount = (v - d.minVelocity) * d.damageGain;
        d.damageAmount = d.maxDamage < amount ? d.maxDamage : amount;
    }
    if (d.isDebug && v != d.lastAmount) d.lastAmount = v;
}

Suspension::Suspension(PhysicsCore& core, RigidBody& carBody, const ks::INIReader& ini, int index,
                       core::CrtRandom* random)
    : core_(core), carBody_(carBody), index_(index) {
    // Before loadINI (0x1402c08d6..0x1402c0910): ((float)rand() · 3.0518509e-5f)
    // · 100.0f (0x1404abb78); below 50.0f (0x1404ad320) → −1, else +1.
    // damageData.minVelocity = 15 just before (the field's initialiser).
    if (random)
        damageData.damageDirection = static_cast<float>(random->rand()) * 3.0518509e-5f * 100.0f < 50.0f ? -1.0f : 1.0f;
    loadINI(ini, index);
    auto& d = dataRelToWheel_;
    if (0.0f < d.refPoint.x) {
        for (core::vec3f* p :
             {&d.carBottomWB_F, &d.carBottomWB_R, &d.carSteer, &d.carTopWB_F, &d.carTopWB_R, &d.tyreBottomWB, &d.tyreSteer, &d.tyreTopWB}) {
            p->x = -p->x;
        }
    }
    hub_ = std::make_unique<RigidBody>(core);
    const float mass = d.hubMass <= 0.0f ? 20.0f : d.hubMass;
    core::vec3f box = d.hubInertiaBox;
    if (box.x * box.x + box.y * box.y + box.z * box.z == 0.0f) box = {0.2f, 0.6f, 0.6f};
    hub_->setMassBox(mass, box.x, box.y, box.z);
    basePosition_ = d.refPoint;
    if (constructionHook) constructionHook(*this, false);
    attach(core);
    baseCarSteerPosition_ = dataRelToBody_.carSteer;
    setSteerLengthOffset(0.0f);
    setERPCFM(0.3f, baseCFM_); // 0.3f at 0x1404ada54, every link (0x1402c0af0)
    if (constructionHook) constructionHook(*this, true);
}

void Suspension::setSteerLengthOffset(float offset) {
    // Suspension::setSteerLengthOffset (0x1402c3290), from the disassembly:
    // the car-side end of the steer link moves along x by the damage, the
    // offset and the toe-out (signed by the side: 1.0f for refPoint.x > 0,
    // -1.0f (0x1404abb9c) for < 0, 0 at 0), added in that order; y and z stay.
    // Then IPhysicsCore +0x50, reseatDistanceJointLocal(joints[4], carSteer,
    // dataRelToWheel.tyreSteer). The damage term: damageDirection (+0x1f4)
    // · damageAmount (+0x1f0) (MULSS XMM2,[RCX + 0x1f0] at 0x1402c3314).
    if (steerLengthHook) steerLengthHook(*this, false, offset);
    const float rx = dataRelToWheel_.refPoint.x;
    const float side = 0.0f < rx ? 1.0f : (rx < 0.0f ? -1.0f : 0.0f);
    const float damage = damageData.damageDirection * damageData.damageAmount;
    dataRelToBody_.carSteer.x = damage + offset + side * toeOutLinear_ + baseCarSteerPosition_.x;
    dataRelToBody_.carSteer.y = baseCarSteerPosition_.y;
    dataRelToBody_.carSteer.z = baseCarSteerPosition_.z;
    joints_[4]->reseatLocal(dataRelToBody_.carSteer, dataRelToWheel_.tyreSteer);
    if (steerLengthHook) steerLengthHook(*this, true, offset);
}

void Suspension::attach(PhysicsCore& core) {
    const core::mat44f m = carBody_.getWorldMatrix();
    hub_->setRotation(m);
    hub_->setPosition(carBody_.localToWorld(basePosition_));
    if (joints_[0]) return;
    const auto& w = dataRelToWheel_;
    auto& b = dataRelToBody_;
    b.carBottomWB_F = carBody_.localToWorld(add(w.refPoint, w.carBottomWB_F));
    b.carBottomWB_R = carBody_.localToWorld(add(w.refPoint, w.carBottomWB_R));
    b.carTopWB_F = carBody_.localToWorld(add(w.refPoint, w.carTopWB_F));
    b.carTopWB_R = carBody_.localToWorld(add(w.refPoint, w.carTopWB_R));
    b.tyreBottomWB = carBody_.localToWorld(add(w.refPoint, w.tyreBottomWB));
    b.tyreTopWB = carBody_.localToWorld(add(w.refPoint, w.tyreTopWB));
    b.carSteer = carBody_.localToWorld(add(w.refPoint, w.carSteer));
    b.tyreSteer = carBody_.localToWorld(add(w.refPoint, w.tyreSteer));
    joints_[0] = std::make_unique<DistanceJoint>(core, carBody_, *hub_, b.carTopWB_R, b.tyreTopWB);
    joints_[1] = std::make_unique<DistanceJoint>(core, carBody_, *hub_, b.carTopWB_F, b.tyreTopWB);
    joints_[2] = std::make_unique<DistanceJoint>(core, carBody_, *hub_, b.carBottomWB_R, b.tyreBottomWB);
    joints_[3] = std::make_unique<DistanceJoint>(core, carBody_, *hub_, b.carBottomWB_F, b.tyreBottomWB);
    joints_[4] = std::make_unique<DistanceJoint>(core, carBody_, *hub_, b.carSteer, b.tyreSteer);
    const float dy = b.carSteer.y - b.tyreSteer.y;
    const float dx = b.carSteer.x - b.tyreSteer.x;
    const float dz = b.carSteer.z - b.tyreSteer.z;
    const float sq = dy * dy + dx * dx + dz * dz;
    steerLinkBaseLength_ = sq != 0.0f ? std::sqrt(sq) : 0.0f;
    // createBumpJoint is `xor eax,eax; ret` in acs.exe: no joint.
}

void Suspension::setERPCFM(float erp, float cfm) {
    for (auto& j : joints_) j->setERPCFM(erp, cfm);
}

void Suspension::addForceAtPos(const core::vec3f& f, const core::vec3f& p) { hub_->addForceAtPos(f, p); }

std::vector<std::uint8_t> Suspension::acsImage() const {
    // acs.pdb: ISuspension (vfptr 0x0, k 0x8, progressiveK 0xc, bumpStopRate
    // 0x10, bumpStopProgressive 0x14, staticCamber 0x18, bumpStopUp 0x1c,
    // bumpStopDn 0x20, rodLength 0x24, toeOUT_Linear 0x28, packerRange 0x2c,
    // baseCFM 0x30); Suspension: carBody 0x38, hub 0x40 (pointers: left 0),
    // basePosition 0x48, car 0x58, useActiveActuator 0x60 (false: not
    // ported), joints 0x68, bumpStopJoint 0x90, dataRelToWheel 0x98,
    // dataRelToBody 0x114 (SDWSuspensionData 0x7c, the same field order as
    // ours), damper 0x190 (Damper 0x18, the same order), activeActuator
    // 0x1a8, status 0x1c0, index 0x1c8, casterOffset 0x1cc, physicsEngine
    // 0x1d0, steerLinkBaseLength 0x1d8, steerTorque 0x1dc,
    // baseCarSteerPosition 0x1e0, steerAngle 0x1ec, damageData 0x1f0
    // (SusDamageDef 0x1c), casterOffsetCache 0x20c.
    static_assert(sizeof(SDWSuspensionData) == 0x7c && sizeof(Damper) == 0x18 && sizeof(core::vec3f) == 12);
    std::vector<std::uint8_t> img(kAcsSize, 0);
    auto put = [&img](std::size_t off, const void* p, std::size_t n) { std::memcpy(img.data() + off, p, n); };
    const float isusp[] = {k_, progressiveK_, bumpStopRate_, bumpStopProgressive_, staticCamber_, bumpStopUp_,
                           bumpStopDn_, rodLength_, toeOutLinear_, packerRange_, baseCFM_};
    put(0x8, isusp, sizeof isusp);
    put(0x48, &basePosition_, 12);
    put(0x98, &dataRelToWheel_, 0x7c);
    put(0x114, &dataRelToBody_, 0x7c);
    put(0x190, &damper_, 0x18);
    put(0x1c0, &status_, 8);
    const std::int32_t idx = index_;
    put(0x1c8, &idx, 4);
    put(0x1d8, &steerLinkBaseLength_, 4);
    put(0x1e0, &baseCarSteerPosition_, 12);
    const SusDamageDef& dd = damageData;
    const float dmg[] = {dd.damageAmount, dd.damageDirection, dd.minVelocity, dd.damageGain, dd.maxDamage};
    put(0x1f0, dmg, sizeof dmg);
    const std::uint8_t debug = dd.isDebug ? 1 : 0;
    put(0x204, &debug, 1);
    put(0x208, &dd.lastAmount, 4);
    return img;
}

core::mat44f Suspension::getHubWorldMatrix() const {
    // createFromAxisAngle((0,0,1), staticCamber) * hub world (0x1402c4c50).
    return core::mul(axisAngle({0.0f, 0.0f, 1.0f}, staticCamber_), hub_->getWorldMatrix());
}

void Suspension::step(float) {
    // Suspension::step (0x1402c3390), from the disassembly.
    const core::vec3f hubPos = hub_->getPosition();
    const core::vec3f local = carBody_.worldToLocal(hubPos);
    const core::mat44f m = carBody_.getWorldMatrix();
    const core::vec3f up{m.M21, m.M22, m.M23};
    const float d = local.y - dataRelToWheel_.refPoint.y;
    const float travel = d + rodLength_;
    status_.travel = travel;

    float F = (travel * progressiveK_ + k_) * travel;
    if (packerRange_ != 0.0f && packerRange_ < travel && k_ != 0.0f) {
        const float x = travel - packerRange_;
        F = F + (x * bumpStopProgressive_ + bumpStopRate_) * x;
    }
    if (0.0f < F) {
        addForceAtPos(scale(up, -F), hubPos);
        carBody_.addLocalForceAtLocalPos({0.0f, F, 0.0f}, dataRelToWheel_.refPoint);
    }
    const core::vec3f hv = hub_->getVelocity();
    const core::vec3f bv = carBody_.getLocalPointVelocity(dataRelToWheel_.refPoint);
    const float s = (hv.y - bv.y) * up.y + (hv.x - bv.x) * up.x + (hv.z - bv.z) * up.z;
    const float df = damper_.getForce(s);
    status_.damperSpeedMS = s;
    const core::vec3f f = scale(up, df);
    addForceAtPos(f, hubPos);
    carBody_.addForceAtLocalPos(neg(f), dataRelToWheel_.refPoint);

    if (bumpStopUp_ != 0.0f && bumpStopUp_ < d && k_ != 0.0f) {
        const float x = d - bumpStopUp_;
        const float B = (x * bumpStopProgressive_ + bumpStopRate_) * x;
        addForceAtPos(scale(up, -B), hubPos);
        carBody_.addLocalForceAtLocalPos({0.0f, B, 0.0f}, local);
    }
    if (bumpStopDn_ != 0.0f && !(d >= bumpStopDn_) && k_ != 0.0f) {
        const float x = d - bumpStopDn_;
        const float B = (x * bumpStopProgressive_ + bumpStopRate_) * x;
        addForceAtPos(scale(up, -B), hubPos);
        carBody_.addLocalForceAtLocalPos({0.0f, B, 0.0f}, local);
    }
}

} // namespace oac::physics
