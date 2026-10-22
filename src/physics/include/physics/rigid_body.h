#pragma once

// RigidBodyODE (ksPhysicsCoreODE, acs.exe 1.16.4): IRigidBody over a dBody.
// Each method makes the ODE calls the original makes, in its order
// (docs/functions/ksPhysicsCoreODE.md).

#include "core/math.h"
#include "physics/core.h"

namespace oac::physics {

class RigidBody {
public:
    explicit RigidBody(PhysicsCore& core); // 0x1402cd800
    ~RigidBody();
    RigidBody(const RigidBody&) = delete;
    RigidBody& operator=(const RigidBody&) = delete;

    // setMassBox (0x1402ce890): dMassSetBoxTotal(mass, lx, ly, lz).
    void setMassBox(float mass, float lx, float ly, float lz);
    // setMassExplicitInertia (0x1402ce910): writes I[0], I[4], I[8] — the
    // first column, as the original does; ODE then falls back to invI =
    // identity. Reproduced, not fixed.
    void setMassExplicitInertia(float mass, float ix, float iy, float iz);
    core::vec3f getLocalInertia() const; // 0x1402ce480: I[0], I[5], I[10]
    float getMass() const;               // 0x1402ce570

    void setPosition(const core::vec3f& p);     // 0x1402ce9e0
    void setRotation(const core::mat44f& m);    // 0x1402cea00: transposed into ODE's R
    void setVelocity(const core::vec3f& v);        // RigidBodyODE::setVelocity 0x1402ceab0: dBodySetLinearVel
    void setAngularVelocity(const core::vec3f& w); // RigidBodyODE::setAngularVelocity 0x1402ce820: dBodySetAngularVel
    core::mat44f getWorldMatrix() const;        // 0x1402ce6c0
    core::vec3f getVelocity() const;            // 0x1402ce680: dBodyGetRelPointVel(0,0,0)
    core::vec3f getLocalPointVelocity(const core::vec3f& p) const; // 0x1402ce4e0
    void stop();                                // 0x1402cead0

    core::vec3f getPosition() const;                                // dBodyGetPosition
    core::vec3f localToWorld(const core::vec3f& p) const;           // dBodyGetRelPointPos
    core::vec3f worldToLocal(const core::vec3f& p) const;           // dBodyGetPosRelPoint
    core::vec3f getPointVelocity(const core::vec3f& worldP) const;  // dBodyGetPointVel
    core::vec3f getAngularVelocity() const;                         // dBodyGetAngularVel
    core::vec3f worldToLocalNormal(const core::vec3f& v) const;     // 0x1402ceb70: dBodyVectorFromWorld
    // 0x1402ce520: worldToLocalNormal(getVelocity()) through the vtable
    // (+0x78, then +0x68).
    core::vec3f getLocalVelocity() const;
    void addLocalForce(const core::vec3f& f);                       // 0x1402cdf80: dBodyAddRelForceAtRelPos(f, 0)
    void addForceAtPos(const core::vec3f& f, const core::vec3f& p); // dBodyAddForceAtPos
    void addTorque(const core::vec3f& t);                           // dBodyAddTorque

    void addForceAtLocalPos(const core::vec3f& f, const core::vec3f& p);      // 0x1402cdee0
    void addLocalForceAtLocalPos(const core::vec3f& f, const core::vec3f& p); // 0x1402cdfc0
    void addLocalTorque(const core::vec3f& t);                                // 0x1402ce060

    void setEnabled(bool enabled);     // 0x1402ce870
    void setAutoDisable(bool enabled); // 0x1402ce840

    dBodyID id() const { return id_; }

private:
    dBodyID id_ = nullptr;
};

} // namespace oac::physics
