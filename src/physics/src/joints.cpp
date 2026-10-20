#include "physics/joints.h"

namespace oac::physics {

DistanceJoint::DistanceJoint(PhysicsCore& core, RigidBody& a, RigidBody& b, const core::vec3f& anchorA,
                             const core::vec3f& anchorB) {
    id_ = dJointCreateDBall(core.world(), nullptr);
    dJointAttach(id_, a.id(), b.id());
    dJointSetDBallAnchor1(id_, anchorA.x, anchorA.y, anchorA.z);
    dJointSetDBallAnchor2(id_, anchorB.x, anchorB.y, anchorB.z);
    distance_ = dJointGetDBallDistance(id_);
}

DistanceJoint::~DistanceJoint() {
    if (id_) dJointDestroy(id_);
}

void DistanceJoint::setERPCFM(float erp, float cfm) {
    // dParamERP = 13, dParamCFM = 8 (0x1402cd5a0).
    if (0.0f < erp) dJointSetBallParam(id_, dParamERP, erp);
    if (0.0f < cfm) dJointSetBallParam(id_, dParamCFM, cfm);
}

} // namespace oac::physics
