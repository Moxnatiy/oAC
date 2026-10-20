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

void DistanceJoint::reseatLocal(const core::vec3f& localA, const core::vec3f& localB) {
    dVector3 a, b;
    dBodyGetRelPointPos(dJointGetBody(id_, 0), localA.x, localA.y, localA.z, a);
    dBodyGetRelPointPos(dJointGetBody(id_, 1), localB.x, localB.y, localB.z, b);
    dJointSetDBallAnchor1(id_, a[0], a[1], a[2]);
    dJointSetDBallAnchor2(id_, b[0], b[1], b[2]);
    dJointSetDBallDistance(id_, distance_);
}

void DistanceJoint::setERPCFM(float erp, float cfm) {
    // dParamERP = 13, dParamCFM = 8 (0x1402cd5a0).
    if (0.0f < erp) dJointSetBallParam(id_, dParamERP, erp);
    if (0.0f < cfm) dJointSetBallParam(id_, dParamCFM, cfm);
}

} // namespace oac::physics
