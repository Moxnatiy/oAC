#pragma once

// RigidBodyODE (ksPhysicsCoreODE, acs.exe 1.16.4): IRigidBody over a dBody.
// Each method makes the ODE calls the original makes, in its order
// (docs/functions/ksPhysicsCoreODE.md).

#include "core/math.h"
#include "physics/core.h"

#include <cstdint>
#include <memory>
#include <vector>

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
    core::vec3f getLocalAngularVelocity() const; // 0x1402ce430
    void addLocalForce(const core::vec3f& f);                       // 0x1402cdf80: dBodyAddRelForceAtRelPos(f, 0)
    void addForceAtPos(const core::vec3f& f, const core::vec3f& p); // dBodyAddForceAtPos
    void addTorque(const core::vec3f& t);                           // dBodyAddTorque

    void addForceAtLocalPos(const core::vec3f& f, const core::vec3f& p);      // 0x1402cdee0
    void addLocalForceAtLocalPos(const core::vec3f& f, const core::vec3f& p); // 0x1402cdfc0
    void addLocalTorque(const core::vec3f& t);                                // 0x1402ce060

    void setEnabled(bool enabled);     // 0x1402ce870
    void setAutoDisable(bool enabled); // 0x1402ce840

    dBodyID id() const { return id_; }

    // addBoxCollider (0x1402cddb0): dCreateBox(core.getDynamicSubSpace(
    // subspace), size), dGeomSetBody, dGeomSetOffsetPosition(centre),
    // dGeomSetRotation(geom, dBodyGetRotation(body)), kept in `geoms`, then
    // dGeomSetCollideBits(collide), dGeomSetCategoryBits(category).
    dGeomID addBoxCollider(const core::vec3f& centre, const core::vec3f& size, unsigned category, unsigned collide,
                           unsigned subspace);
    // addMeshCollider (0x1402ce080): a BodyCollisionMesh owning copies of the
    // vertices (float x3) and the u16 indices; dGeomTriMeshDataCreate,
    // dGeomTriMeshDataBuildSingle(data, verts, 12, nverts, indices, nindices,
    // 6), dCreateTriMesh(0, data), dSpaceAdd(core.getDynamicSubSpace(
    // subspace)), dGeomSetBody, dGeomSetData(an RBCollisionMesh: category,
    // collide, this body), dGeomSetOffsetRotation(the 3x3 of `offset`, rows
    // into ODE's columns as dRSetIdentity + the nine copies do),
    // dGeomSetOffsetPosition(offset row 4), dGeomSetCollideBits(collide),
    // dGeomSetCategoryBits(category).
    void addMeshCollider(const std::vector<float>& vertices, const std::vector<std::uint16_t>& indices,
                         const core::mat44f& offset, unsigned category, unsigned collide, unsigned subspace);

    // acs.pdb RBCollisionMesh (0x20): a body mesh collider's geom data.
    // getGroup (0x1402ce420) is `group`.
    class RBCollisionMesh : public ICollisionObject {
    public:
        RBCollisionMesh(RigidBody* b, std::uint32_t g, std::uint32_t m) : group(g), mask(m), body(b) {}
        std::uint32_t getGroup() const override { return group; }
        std::uint32_t group = 0;     // 0x8: the category
        std::uint32_t mask = 0;      // 0xc: the collide bits
        RigidBody* body = nullptr;   // 0x10
        void* userPointer = nullptr; // 0x18: not used yet
    };

private:
    struct CollisionMesh {
        std::vector<float> vertices;
        std::vector<std::uint16_t> indices;
        dTriMeshDataID data = nullptr;
        dGeomID geom = nullptr;
        std::unique_ptr<RBCollisionMesh> userData; // dGeomSetData's
    };
    PhysicsCore& core_;
    dBodyID id_ = nullptr;
    std::vector<dGeomID> geoms_;                // RigidBodyODE::geoms (the boxes)
    std::vector<std::unique_ptr<CollisionMesh>> collisionMeshes_; // RigidBodyODE::collisionMeshes
};

} // namespace oac::physics
