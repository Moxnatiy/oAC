#pragma once

// What a contact reports past the ODE world (docs/functions/ksPhysicsCoreODE.md,
// "ICollisionObject and its two classes"; ksPhysicsAC.md, "Collisions"):
// the geoms' user data (ICollisionObject) and the core's collision callback
// (ICollisionCallback), which PhysicsEngine implements.

#include "core/math.h"

#include <cstdint>

namespace oac::physics {

class RigidBody;

// acs.pdb ICollisionObject: release +0x0, setUserPointer +0x8,
// getUserPointer +0x10, getGroup +0x18, getMask +0x20. Only getGroup is
// read by the ported code (Car::onCollisionCallBack); the others are not
// ported. A geom's dGeomGetData is one of these, stored as
// ICollisionObject* (RBCollisionMesh on a body's mesh collider,
// CollisionMeshODE — TrackSurfaces' mesh here — on a static one); a box
// collider has none.
class ICollisionObject {
public:
    virtual ~ICollisionObject() = default;
    // getGroup (+0x18): the collision category (unsigned long: 32 bits).
    virtual std::uint32_t getGroup() const = 0;
};

// The geom data as ICollisionObject (null when the geom has none).
inline ICollisionObject* collisionObjectOf(void* geomData) { return static_cast<ICollisionObject*>(geomData); }

// acs.pdb ICollisionCallback: onCollisionCallBack (+0x8), called by
// PhysicsCore::onCollision (0x1402ccda0) once per contact joint made, with
// both bodies' data (the RigidBody, null for a static geom), both geoms'
// data, the contact's normal, position and depth.
class ICollisionCallback {
public:
    virtual ~ICollisionCallback() = default;
    virtual void onCollisionCallBack(RigidBody* body1, ICollisionObject* geom1, RigidBody* body2,
                                     ICollisionObject* geom2, core::vec3f normal, core::vec3f pos, float depth) = 0;
};

} // namespace oac::physics
