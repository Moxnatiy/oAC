#pragma once

// The double-wishbone suspension (TYPE=DWB): Suspension in ksPhysicsAC,
// acs.exe 1.16.4. Hub = its own rigid body on five DBall links to the body;
// spring, packer, damper and bump stops as forces between the two.
// docs/functions/ksPhysicsAC.md, "Suspension".

#include "kscommon/ini_reader.h"
#include "core/math.h"
#include "core/random.h"
#include "physics/joints.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <vector>

namespace oac::physics {

// SDWSuspensionData (acs.pdb, 0x7c).
struct SDWSuspensionData {
    core::vec3f carTopWB_F, carTopWB_R, carBottomWB_F, carBottomWB_R;
    core::vec3f tyreTopWB, tyreBottomWB, carSteer, tyreSteer;
    core::vec3f refPoint;
    float hubMass = 0;
    core::vec3f hubInertiaBox;
};

// Damper (acs.pdb, 0x18); getForce 0x1402b3280.
struct Damper {
    float reboundSlow = 0, reboundFast = 0, bumpSlow = 0, bumpFast = 0;
    float fastThresholdBump = 0, fastThresholdRebound = 0;
    float getForce(float v) const;
};

struct SuspensionStatus {
    float travel = 0;
    float damperSpeedMS = 0;
};

class Suspension {
public:
    // Suspension::Suspension (0x1402c0720): loadINI, mirroring, the hub body,
    // attach, the joints' ERP/CFM.
    // `random` is the main thread's CRT rand state (the ctor draws the
    // damage direction from it); null draws nothing (damageData.damageDirection 0).
    Suspension(PhysicsCore& core, RigidBody& carBody, const ks::INIReader& suspensionsIni, int index,
               core::CrtRandom* random = nullptr);
    // acs.pdb SusDamageDef (0x1c), Suspension::damageData (+0x1f0).
    struct SusDamageDef {
        float damageAmount = 0.0f;    // 0x0: setDamage; read by setSteerLengthOffset, getDamage
        float damageDirection = 0.0f; // 0x4: ±1, drawn in the ctor (0x1402c08d6)
        float minVelocity = 15.0f;    // 0x8: the ctor's 15 (0x1402c0720), then [DAMAGE] MIN_VELOCITY
        float damageGain = 0.0f;      // 0xc: [DAMAGE] GAIN
        float maxDamage = 0.0f;       // 0x10: [DAMAGE] MAX_DAMAGE
        bool isDebug = false;         // 0x14: [DAMAGE] DEBUG_LOG (getInt ≠ 0)
        float lastAmount = 0.0f;      // 0x18: setDamage's, when isDebug
    } damageData;
    // setDamage (ISuspension +0x78, 0x1402c31e0): v > minVelocity → d = (v −
    // minVelocity) · damageGain, damageAmount = maxDamage < d ? maxDamage :
    // d; then isDebug && v != lastAmount → lastAmount = v.
    void setDamage(float v);
    // resetDamage (ISuspension +0x80, 0x1402c31d0): damageAmount = 0.
    void resetDamage() { damageData.damageAmount = 0.0f; }
    // getDamage (ISuspension +0x88, 0x1402c1500): maxDamage != 0 (UCOMISS) →
    // damageAmount / maxDamage, else 0.
    float getDamage() const {
        return damageData.maxDamage != 0.0f ? damageData.damageAmount / damageData.maxDamage : 0.0f;
    }

    void step(float dt);                       // 0x1402c3390
    void setERPCFM(float erp, float cfm);      // 0x1402c3230
    void setSteerLengthOffset(float offset);   // 0x1402c3290
    // Suspension::addForceAtPos (0x1402c0bf0) without the steer-torque part
    // (steering is not implemented yet).
    void addForceAtPos(const core::vec3f& f, const core::vec3f& p);
    void addTorque(const core::vec3f& t) { hub_->addTorque(t); }      // 0x1402c0f10, steer part omitted
    core::mat44f getHubWorldMatrix() const;    // 0x1402c4c50
    core::vec3f getPointVelocity(const core::vec3f& p) const { return hub_->getPointVelocity(p); }
    core::vec3f getHubAngularVelocity() const { return hub_->getAngularVelocity(); }
    float getMass() const { return hub_->getMass(); }

    const SuspensionStatus& status() const { return status_; }
    RigidBody& hub() { return *hub_; }
    RigidBody& carBody() { return carBody_; }
    // ISuspension +0x98 stop (0x1402c6b20): hub->stop.
    void stop() { hub_->stop(); }
    // ISuspension +0x40 attach (0x1402c0fb0) again: the hub to the body's
    // rotation and to body->localToWorld(basePosition); the joints are kept.
    void attach() { attach(core_); }
    const core::vec3f& getBasePosition() const { return basePosition_; } // 0x1402c4690
    // getPackerRange (ISuspension +0x68; 0x14029cf60, shared with
    // SuspensionML: MOVSS XMM0,[RCX + 0x2c]).
    float getPackerRange() const { return packerRange_; }
    const SDWSuspensionData& dataRelToWheel() const { return dataRelToWheel_; }
    int index() const { return index_; }
    float baseCFM() const { return baseCFM_; }
    float bumpStopUp() const { return bumpStopUp_; }
    float bumpStopDn() const { return bumpStopDn_; }

    // The fields SetupManager::initItems connects setup items to: ISuspension
    // bumpStopRate 0x10, k 0x8, progressiveK 0xc, rodLength 0x24, staticCamber
    // 0x18, toeOUT_Linear 0x28, packerRange 0x2c, and the damper (getDamper,
    // vtable +0x60).
    struct SetupTargets {
        float *bumpStopRate, *k, *progressiveK, *rodLength, *staticCamber, *toeOutLinear, *packerRange;
        Damper* damper;
    };
    SetupTargets setupTargets() {
        return {&bumpStopRate_, &k_, &progressiveK_, &rodLength_, &staticCamber_, &toeOutLinear_, &packerRange_, &damper_};
    }

    // This object as acs.exe lays it out (acs.pdb `Suspension`, 0x210 bytes)
    // with every pointer zero — for tools/ode_oracle, which runs acs.exe's
    // own Suspension::step on it. Also the field-by-field map of ours onto
    // the original's.
    static constexpr std::size_t kAcsSize = 0x210;
    std::vector<std::uint8_t> acsImage() const;
    // The five links' ODE joints (joints[0..4]) — for the oracle.
    dJointID jointId(int i) const { return joints_[i] ? joints_[i]->id() : nullptr; }
    float jointDistance(int i) const { return joints_[i] ? joints_[i]->distance() : 0.0f; }
    // A diagnostic hook around setSteerLengthOffset (tools/rest_probe's
    // --steer-case): before (after == false) and after, with the offset.
    static inline std::function<void(Suspension&, bool after, float offset)> steerLengthHook;

    // An instrument, not behaviour: called in the constructor right before
    // attach (after == false; basePosition set, no joints yet) and at its
    // end (after == true) — tools/ode_oracle runs acs.exe's own attach and
    // setSteerLengthOffset on the first and compares with the second.
    static inline std::function<void(Suspension&, bool after)> constructionHook;

private:
    void loadINI(const ks::INIReader& ini, int index); // 0x1402c1d90
    void attach(PhysicsCore& core);                  // 0x1402c0fb0

    PhysicsCore& core_;
    RigidBody& carBody_;
    std::unique_ptr<RigidBody> hub_;
    int index_;
    // ISuspension fields
    float k_ = 90000.0f; // the ctor's value before loadINI (0x47afc800)
    float progressiveK_ = 0, bumpStopRate_ = 0, bumpStopProgressive_ = 0, staticCamber_ = 0;
    float bumpStopUp_ = 0, bumpStopDn_ = 0, rodLength_ = 0, toeOutLinear_ = 0, packerRange_ = 0;
    float baseCFM_ = 1e-7f; // 0x33d6bf95
    core::vec3f basePosition_;
    SDWSuspensionData dataRelToWheel_, dataRelToBody_;
    Damper damper_;
    SuspensionStatus status_;
    float steerLinkBaseLength_ = 0;
    core::vec3f baseCarSteerPosition_; // 0x1e0
    std::unique_ptr<DistanceJoint> joints_[5];
};

} // namespace oac::physics
