#include "physics/core.h"

#include <cstdio>

namespace oac::physics {
namespace {

void nearCallbackTrampoline(void* data, dGeomID g1, dGeomID g2) {
    static_cast<PhysicsCore*>(data)->nearCallback(g1, g2);
}

} // namespace

void PhysicsCore::initMultithreading() { dAllocateODEDataForThread(0xffffffffu); }

PhysicsCore::PhysicsCore() {
    // PhysicsCore::PhysicsCore (0x1402cba80), in its order.
    dInitODE2(0);
    dAllocateODEDataForThread(0xffffffffu);
    std::printf("ODE BUILD FLAGS: %s\n", dGetConfiguration());
    world_ = dWorldCreate();
    // Gravity -9.806f (__real@c11ce560).
    dWorldSetGravity(world_, 0.0f, -9.806f, 0.0f);
    contactGroup_ = dJointGroupCreate(0);
    contactGroupDynamic_ = dJointGroupCreate(0);
    currentContactGroup_ = contactGroup_;
    dWorldSetERP(world_, 0.3f);                       // __real@3e99999a
    dWorldSetCFM(world_, 1e-7f);                      // __real@33d6bf95
    dWorldSetContactMaxCorrectingVel(world_, 3.0f);   // __real@40400000
    dWorldSetContactSurfaceLayer(world_, 0.0f);       // immediate 0
    spaceStatic_ = dSimpleSpaceCreate(nullptr);
    spaceDynamic_ = dSimpleSpaceCreate(nullptr);
    ray_ = dCreateRay(nullptr, 100.0f);               // __real@42c80000
    dGeomRaySetFirstContact(ray_, 1);
    dGeomRaySetBackfaceCull(ray_, 1);
    dWorldSetDamping(world_, 0.0f, 0.0f);
    // The constructor ends with dGeomSetCategoryBits(?, 0x30); the decompiler
    // shows the world as its argument — what it is, is not established, so it
    // is not reproduced yet.
}

PhysicsCore::~PhysicsCore() {
    if (ray_) dGeomDestroy(ray_);
    if (contactGroup_) dJointGroupDestroy(contactGroup_);
    if (contactGroupDynamic_) dJointGroupDestroy(contactGroupDynamic_);
    if (spaceDynamic_) dSpaceDestroy(spaceDynamic_);
    if (spaceStatic_) dSpaceDestroy(spaceStatic_);
    if (world_) dWorldDestroy(world_);
}

dSpaceID PhysicsCore::getDynamicSubSpace(unsigned index) {
    if (index == 0) return spaceDynamic_;
    if (const auto it = dynamicSubSpaces_.find(index); it != dynamicSubSpaces_.end()) return it->second;
    std::printf("CREATING DYNAMIC SUBSPACE AT INDEX:%d\n", static_cast<int>(index));
    const dSpaceID s = dSimpleSpaceCreate(spaceDynamic_);
    dynamicSubSpaces_.emplace(index, s);
    return s;
}

void PhysicsCore::step(float dt) {
    if (noCollisionCounter_ == 0) {
        collisionStep(dt);
    } else {
        --noCollisionCounter_;
    }
    if (beforeWorldStep) beforeWorldStep(world_, dt);
    dWorldStep(world_, dt);
    if (afterWorldStep) afterWorldStep(world_, dt);
    geomCollideTestCount_ = 0;
}

void PhysicsCore::collisionStep(float) {
    cpu_.contactPoints = 0;
    broadTestCount_ = 0;
    if ((currentFrame_ & 1u) == 0) {
        // Even steps: dynamic against dynamic, into contactGroup.
        dJointGroupEmpty(contactGroup_);
        currentContactGroup_ = contactGroup_;
        dSpaceCollide(spaceDynamic_, this, nearCallbackTrampoline);
    } else {
        // Odd steps: dynamic against static, into contactGroupDynamic.
        dJointGroupEmpty(contactGroupDynamic_);
        currentContactGroup_ = contactGroupDynamic_;
        dSpaceCollide2(reinterpret_cast<dGeomID>(spaceDynamic_), reinterpret_cast<dGeomID>(spaceStatic_), this,
                       nearCallbackTrampoline);
    }
    ++currentFrame_;
    cpu_.narrowPhaseTests = geomCollideTestCount_;
}

void PhysicsCore::nearCallback(dGeomID g1, dGeomID g2) {
    if (dGeomIsSpace(g1) || dGeomIsSpace(g2)) {
        ++broadTestCount_;
        dSpaceCollide2(g1, g2, this, nearCallbackTrampoline);
        return;
    }
    if ((dGeomGetCategoryBits(g1) & dGeomGetCollideBits(g2)) == 0) return;
    if ((dGeomGetCategoryBits(g2) & dGeomGetCollideBits(g1)) == 0) return;
    ++geomCollideTestCount_;
    // 4 contacts between two bodies, 32 when one side is static.
    const int maxContacts = (dGeomGetBody(g1) != nullptr && dGeomGetBody(g2) != nullptr) ? 4 : 0x20;
    dContactGeom contacts[64];
    const int n = dCollide(g1, g2, maxContacts, contacts, sizeof(dContactGeom));
    if (collideHook) collideHook(g1, g2, maxContacts, contacts, n);
    if (n != 0) onCollision(contacts, n, g1, g2);
}

void PhysicsCore::onCollision(const dContactGeom* contacts, int n, dGeomID g1, dGeomID g2) {
    cpu_.contactPoints += n;
    for (int i = 0; i < n; ++i) {
        dContact c{};
        c.geom = contacts[i];
        // Default surface: mode 0x7014, mu 0.25, bounce 0.01, soft_cfm 1e-4.
        c.surface.mode = 0x7014;
        c.surface.mu = 0.25f;
        c.surface.bounce = 0.01f;
        c.surface.soft_cfm = 1e-4f;
        bool make = true;
        const bool boxMesh = (dGeomGetClass(g2) == dTriMeshClass && dGeomGetClass(g1) == dBoxClass) ||
                             (dGeomGetClass(g1) == dTriMeshClass && dGeomGetClass(g2) == dBoxClass);
        if (boxMesh) {
            // The box's body: g1's when it has one, else g2's (the original
            // tests g1 first).
            dBodyID body = dGeomGetBody(g1);
            if (body == nullptr) body = dGeomGetBody(g2);
            if (body == nullptr) {
                std::printf("Warning, box collision with no body attached");
            } else {
                dVector3 local;
                dBodyVectorFromWorld(body, c.geom.normal[0], c.geom.normal[1], c.geom.normal[2], local);
                if (local[1] < 0.9f) make = false; // __real@3f666666
            }
            c.surface.mode = 0x701c;
            c.surface.soft_cfm = 0.00095238094f; // 0x3a79a934
            c.surface.soft_erp = 0.71428573f;    // 0x3f36db6e
            c.surface.mu = 0.1f;                 // 0x3dcccccd
            c.surface.bounce = 0.0f;
        }
        if (!make) continue;
        dJointID joint = dJointCreateContact(world_, currentContactGroup_, &c);
        dJointAttach(joint, dGeomGetBody(g1), dGeomGetBody(g2));
        // The collision callback (ICollisionCallback +8, the call at
        // 0x1402cd011): the bodies' data (null without a body), the geoms'
        // data, the contact's normal, position and depth.
        if (collisionCallback_ != nullptr) {
            const dBodyID b1 = dGeomGetBody(g1);
            const dBodyID b2 = dGeomGetBody(g2);
            RigidBody* r1 = b1 != nullptr ? static_cast<RigidBody*>(dBodyGetData(b1)) : nullptr;
            RigidBody* r2 = b2 != nullptr ? static_cast<RigidBody*>(dBodyGetData(b2)) : nullptr;
            const dContactGeom& cg = contacts[i];
            collisionCallback_->onCollisionCallBack(
                r1, collisionObjectOf(dGeomGetData(g1)), r2, collisionObjectOf(dGeomGetData(g2)),
                core::vec3f{cg.normal[0], cg.normal[1], cg.normal[2]}, core::vec3f{cg.pos[0], cg.pos[1], cg.pos[2]},
                cg.depth);
        }
    }
}

} // namespace oac::physics
