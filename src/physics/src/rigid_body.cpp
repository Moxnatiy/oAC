#include "physics/rigid_body.h"

namespace oac::physics {

RigidBody::RigidBody(PhysicsCore& core) : core_(core) {
    id_ = dBodyCreate(core.world());
    dBodySetFiniteRotationMode(id_, 1);
    dBodySetFiniteRotationAxis(id_, 0.0f, 0.0f, 0.0f);
    dBodySetLinearDamping(id_, 0.0f);
    dBodySetAngularDamping(id_, 0.0f);
    dBodySetData(id_, this);
}

RigidBody::~RigidBody() {
    for (dGeomID g : geoms_) dGeomDestroy(g);
    for (auto& m : collisionMeshes_) {
        dGeomDestroy(m->geom);
        dGeomTriMeshDataDestroy(m->data);
    }
    if (id_) dBodyDestroy(id_);
}

dGeomID RigidBody::addBoxCollider(const core::vec3f& centre, const core::vec3f& size, unsigned category,
                                  unsigned collide, unsigned subspace) {
    const dGeomID g = dCreateBox(core_.getDynamicSubSpace(subspace), size.x, size.y, size.z);
    dGeomSetBody(g, id_);
    dGeomSetOffsetPosition(g, centre.x, centre.y, centre.z);
    dGeomSetRotation(g, dBodyGetRotation(id_));
    geoms_.push_back(g);
    dGeomSetCollideBits(g, collide);
    dGeomSetCategoryBits(g, category);
    return g;
}

void RigidBody::addMeshCollider(const std::vector<float>& vertices, const std::vector<std::uint16_t>& indices,
                                const core::mat44f& offset, unsigned category, unsigned collide, unsigned subspace) {
    auto m = std::make_unique<CollisionMesh>();
    m->data = dGeomTriMeshDataCreate();
    m->indices = indices;
    m->vertices = vertices;
    dGeomTriMeshDataBuildSingle(m->data, m->vertices.data(), 12, static_cast<int>(m->vertices.size() / 3),
                                m->indices.data(), static_cast<int>(m->indices.size()), 6);
    m->geom = dCreateTriMesh(nullptr, m->data, nullptr, nullptr, nullptr);
    dSpaceAdd(core_.getDynamicSubSpace(subspace), m->geom);
    dGeomSetBody(m->geom, id_);
    // dGeomSetData(new RBCollisionMesh(this, category, collide)): what
    // PhysicsCore::onCollision hands the collision callback.
    m->userData = std::make_unique<RBCollisionMesh>(this, category, collide);
    dGeomSetData(m->geom, static_cast<ICollisionObject*>(m->userData.get()));
    dMatrix3 r;
    dRSetIdentity(r);
    r[0] = offset.M11; r[4] = offset.M12; r[8] = offset.M13;
    r[1] = offset.M21; r[5] = offset.M22; r[9] = offset.M23;
    r[2] = offset.M31; r[6] = offset.M32; r[10] = offset.M33;
    dGeomSetOffsetRotation(m->geom, r);
    dGeomSetOffsetPosition(m->geom, offset.M41, offset.M42, offset.M43);
    dGeomSetCollideBits(m->geom, collide);
    dGeomSetCategoryBits(m->geom, category);
    collisionMeshes_.push_back(std::move(m));
}

void RigidBody::setMassBox(float mass, float lx, float ly, float lz) {
    dMass m;
    dMassSetZero(&m);
    dMassSetBoxTotal(&m, mass, lx, ly, lz);
    dBodySetMass(id_, &m);
}

void RigidBody::setMassExplicitInertia(float mass, float ix, float iy, float iz) {
    dMass m;
    dMassSetZero(&m);
    dMassSetZero(&m);
    m.mass = mass;
    // Byte offsets 0x14, 0x24, 0x34 of dMass in the original's disassembly:
    // I[0], I[4], I[8].
    m.I[0] = ix;
    m.I[4] = iy;
    m.I[8] = iz;
    dBodySetMass(id_, &m);
}

core::vec3f RigidBody::getLocalInertia() const {
    dMass m;
    dMassSetZero(&m);
    dBodyGetMass(id_, &m);
    return {m.I[0], m.I[5], m.I[10]};
}

float RigidBody::getMass() const {
    dMass m;
    dMassSetZero(&m);
    dBodyGetMass(id_, &m);
    return m.mass;
}

void RigidBody::setPosition(const core::vec3f& p) { dBodySetPosition(id_, p.x, p.y, p.z); }

void RigidBody::setVelocity(const core::vec3f& v) { dBodySetLinearVel(id_, v.x, v.y, v.z); }

void RigidBody::setAngularVelocity(const core::vec3f& w) { dBodySetAngularVel(id_, w.x, w.y, w.z); }

void RigidBody::setRotation(const core::mat44f& m) {
    dMatrix3 r;
    dRSetIdentity(r);
    r[0] = m.M11;
    r[1] = m.M21;
    r[2] = m.M31;
    r[4] = m.M12;
    r[5] = m.M22;
    r[6] = m.M32;
    r[8] = m.M13;
    r[9] = m.M23;
    r[10] = m.M33;
    dBodySetRotation(id_, r);
}

core::mat44f RigidBody::getWorldMatrix() const {
    const dReal* r = dBodyGetRotation(id_);
    const dReal* p = dBodyGetPosition(id_);
    core::mat44f m;
    m.M11 = r[0];
    m.M12 = r[4];
    m.M13 = r[8];
    m.M14 = 0.0f;
    m.M21 = r[1];
    m.M22 = r[5];
    m.M23 = r[9];
    m.M24 = 0.0f;
    m.M31 = r[2];
    m.M32 = r[6];
    m.M33 = r[10];
    m.M34 = 0.0f;
    m.M41 = p[0];
    m.M42 = p[1];
    m.M43 = p[2];
    m.M44 = 1.0f;
    return m;
}

core::vec3f RigidBody::getVelocity() const {
    dVector3 v = {0, 0, 0, 0};
    dBodyGetRelPointVel(id_, 0.0f, 0.0f, 0.0f, v);
    return {v[0], v[1], v[2]};
}

core::vec3f RigidBody::getLocalPointVelocity(const core::vec3f& p) const {
    dVector3 v = {0, 0, 0, 0};
    dBodyGetRelPointVel(id_, p.x, p.y, p.z, v);
    return {v[0], v[1], v[2]};
}

core::vec3f RigidBody::getPosition() const {
    const dReal* p = dBodyGetPosition(id_);
    return {p[0], p[1], p[2]};
}

core::vec3f RigidBody::localToWorld(const core::vec3f& p) const {
    dVector3 r;
    dBodyGetRelPointPos(id_, p.x, p.y, p.z, r);
    return {r[0], r[1], r[2]};
}

core::vec3f RigidBody::worldToLocal(const core::vec3f& p) const {
    dVector3 r;
    dBodyGetPosRelPoint(id_, p.x, p.y, p.z, r);
    return {r[0], r[1], r[2]};
}

core::vec3f RigidBody::getPointVelocity(const core::vec3f& p) const {
    dVector3 r;
    dBodyGetPointVel(id_, p.x, p.y, p.z, r);
    return {r[0], r[1], r[2]};
}

core::vec3f RigidBody::getAngularVelocity() const {
    const dReal* w = dBodyGetAngularVel(id_);
    return {w[0], w[1], w[2]};
}

void RigidBody::addForceAtPos(const core::vec3f& f, const core::vec3f& p) {
    dBodyAddForceAtPos(id_, f.x, f.y, f.z, p.x, p.y, p.z);
}

void RigidBody::addTorque(const core::vec3f& t) { dBodyAddTorque(id_, t.x, t.y, t.z); }

void RigidBody::stop() {
    dBodySetLinearVel(id_, 0, 0, 0);
    dBodySetAngularVel(id_, 0, 0, 0);
    dBodySetForce(id_, 0, 0, 0);
    dBodySetTorque(id_, 0, 0, 0);
}

void RigidBody::addForceAtLocalPos(const core::vec3f& f, const core::vec3f& p) {
    dBodyAddForceAtRelPos(id_, f.x, f.y, f.z, p.x, p.y, p.z);
}

void RigidBody::addLocalForceAtLocalPos(const core::vec3f& f, const core::vec3f& p) {
    dBodyAddRelForceAtRelPos(id_, f.x, f.y, f.z, p.x, p.y, p.z);
}

void RigidBody::addLocalTorque(const core::vec3f& t) { dBodyAddRelTorque(id_, t.x, t.y, t.z); }

core::vec3f RigidBody::worldToLocalNormal(const core::vec3f& v) const {
    dVector3 r = {0, 0, 0, 0};
    dBodyVectorFromWorld(id_, v.x, v.y, v.z, r);
    return {r[0], r[1], r[2]};
}

core::vec3f RigidBody::getLocalVelocity() const { return worldToLocalNormal(getVelocity()); }

// RigidBodyODE::getLocalAngularVelocity (0x1402ce430): the vtable's
// getAngularVelocity (+0xa8) through worldToLocalNormal (+0x68).
core::vec3f RigidBody::getLocalAngularVelocity() const { return worldToLocalNormal(getAngularVelocity()); }

void RigidBody::addLocalForce(const core::vec3f& f) { dBodyAddRelForceAtRelPos(id_, f.x, f.y, f.z, 0.0f, 0.0f, 0.0f); }

void RigidBody::setEnabled(bool enabled) {
    if (enabled) {
        dBodyEnable(id_);
    } else {
        dBodyDisable(id_);
    }
}

void RigidBody::setAutoDisable(bool enabled) { dBodySetAutoDisableFlag(id_, enabled ? 1 : 0); }

} // namespace oac::physics
