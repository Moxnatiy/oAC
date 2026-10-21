#pragma once

// DistanceJointODE (ksPhysicsCoreODE): PhysicsCore::createDistanceJoint
// (acs.exe 0x1402cc190) is an ODE DBall joint between two bodies, both anchors
// given in world space; setERPCFM (0x1402cd5a0) sets ERP/CFM only when > 0
// (through dJointSetBallParam — the same fields on a DBall in ODE 0.13.1).

#include "core/math.h"
#include "physics/core.h"
#include "physics/rigid_body.h"

namespace oac::physics {

class DistanceJoint {
public:
    DistanceJoint(PhysicsCore& core, RigidBody& a, RigidBody& b, const core::vec3f& anchorA, const core::vec3f& anchorB);
    ~DistanceJoint();
    DistanceJoint(const DistanceJoint&) = delete;
    DistanceJoint& operator=(const DistanceJoint&) = delete;

    void setERPCFM(float erp, float cfm);
    // PhysicsCore::reseatDistanceJointLocal (0x1402cd480): the anchors from
    // points local to the joint's first and second body (dBodyGetRelPointPos),
    // then dJointSetDBallDistance with the stored initial distance — the link
    // keeps its length while its ends move.
    void reseatLocal(const core::vec3f& localA, const core::vec3f& localB);
    float distance() const { return distance_; }
    dJointID id() const { return id_; }

private:
    dJointID id_ = nullptr;
    float distance_ = 0;
};

} // namespace oac::physics
