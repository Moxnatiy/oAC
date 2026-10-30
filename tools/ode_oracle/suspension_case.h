#pragma once

// Op 9 cases for the suspension (call_case.h): a Suspension in acs.pdb's
// layout with its bodies' RigidBodyODE wrappers, its five links as
// DistanceJointODE objects on the world's joints, and a PhysicsEngine whose
// core is a PhysicsCore on the world.

#include "call_case.h"

#include "physics/suspension.h"

#include <algorithm>

namespace oac::oracle {

struct SuspensionCase {
    CallCase c;
    int suspension = -1;
};

inline int jointIndex(dWorldID w, dJointID id) {
    const auto joints = jointsInCreationOrder(w);
    return static_cast<int>(std::find(joints.begin(), joints.end(), id) - joints.begin());
}

// The suspension image with every pointer it holds patched: vtable 0x0,
// carBody 0x38, hub 0x40, joints[0..4] 0x68 (DistanceJointODE, 0x18: vtable
// 0x1405005e0, dxJoint* 0x8, distance 0x10), physicsEngine 0x1d0 (its core
// at +0x190).
inline SuspensionCase suspensionImage(dWorldID w, physics::Suspension& s) {
    SuspensionCase k;
    CallCase& c = k.c;
    k.suspension = c.addBlock(s.acsImage());
    c.pointToVA(k.suspension, 0x0, CallCase::kVtableSuspension);
    const auto bodies = bodiesInCreationOrder(w);
    auto bodyAt = [&bodies](dBodyID id) { return static_cast<int>(std::find(bodies.begin(), bodies.end(), id) - bodies.begin()); };
    c.pointToWrapper(k.suspension, 0x38, bodyAt(s.carBody().id()));
    c.pointToWrapper(k.suspension, 0x40, bodyAt(s.hub().id()));
    for (int j = 0; j < 5; ++j) {
        std::vector<std::uint8_t> jb(0x18, 0);
        const float d = s.jointDistance(j);
        std::memcpy(jb.data() + 0x10, &d, 4);
        const int b = c.addBlock(std::move(jb));
        c.pointToVA(b, 0x0, 0x5005e0); // ??_7DistanceJointODE@@6B@
        c.pointToJoint(b, 0x8, jointIndex(w, s.jointId(j)));
        c.pointToBlock(k.suspension, 0x68 + 8 * j, b);
    }
    const int engine = c.addBlock(std::vector<std::uint8_t>(0x400, 0));
    c.pointToCore(engine, 0x190);
    c.pointToBlock(k.suspension, 0x1d0, engine);
    return k;
}

// Suspension::setSteerLengthOffset (0x1402c3290): (this, float offset).
inline SuspensionCase steerLengthCase(dWorldID w, physics::Suspension& s, float offset) {
    SuspensionCase k = suspensionImage(w, s);
    k.c.setCall(0x2c3290, 0, {{0, k.suspension}, {1, CallCase::floatArg(offset)}});
    return k;
}

} // namespace oac::oracle
