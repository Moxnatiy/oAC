#pragma once

// The ODE world as ksPhysicsCoreODE's PhysicsCore sets it up and steps it
// (acs.exe 1.16.4; docs/functions/ksPhysicsCoreODE.md). ODE is the same
// version and configuration (third_party/ode, 0.13.1).

#include "physics/collision.h"

#include <ode/ode.h>

#include <cstdint>
#include <functional>
#include <map>

namespace oac::physics {

// CoreCPUTimes (acs.pdb): what PhysicsCore reports per step. The times are
// wall-clock and not part of the simulation; the counts are.
struct CoreCPUTimes {
    double solverTime = 0;
    double collisionTime = 0;
    int contactPoints = 0;
    int narrowPhaseTests = 0;
};

class PhysicsCore {
public:
    // PhysicsCore::PhysicsCore (0x1402cba80).
    PhysicsCore();
    ~PhysicsCore();
    // PhysicsCore::initMultithreading (0x1402ccc60, IPhysicsCore vtable +8):
    // dAllocateODEDataForThread(~0) — ODE's per-thread data for the calling
    // thread; PhysicsDriveThread::run calls it on its first pass.
    void initMultithreading();
    PhysicsCore(const PhysicsCore&) = delete;
    PhysicsCore& operator=(const PhysicsCore&) = delete;

    // PhysicsCore::step (0x1402cd690): the collision half for this step's
    // parity (unless collisions are suspended), then dWorldStep.
    void step(float dt);
    // setNoCollisionSteps (+0x98): skip the collision pass for n steps.
    void setNoCollisionSteps(int n) { noCollisionCounter_ = n; }
    // resetCollisions (IPhysicsCore +0x0, 0x1402cd570): empties both contact
    // groups (contactGroupDynamic, then contactGroup).
    void resetCollisions() {
        dJointGroupEmpty(contactGroupDynamic_);
        dJointGroupEmpty(contactGroup_);
    }

    dWorldID world() const { return world_; }
    dSpaceID staticSpace() const { return spaceStatic_; }
    dSpaceID dynamicSpace() const { return spaceDynamic_; }
    // PhysicsCore::getDynamicSubSpace (0x1402cc920): 0 → the dynamic space;
    // any other index → a dSimpleSpace inside it, created on first use
    // (`CREATING DYNAMIC SUBSPACE AT INDEX:%d`). A car's colliders use its
    // physicsGUID + 1.
    dSpaceID getDynamicSubSpace(unsigned index);
    const CoreCPUTimes& cpuTimes() const { return cpu_; }
    std::uint32_t currentFrame() const { return currentFrame_; }

    // nearCallback (0x1402ccc70) and onCollision (0x1402ccda0); public for
    // the ODE callback trampoline.
    void nearCallback(dGeomID g1, dGeomID g2);
    // setCollisionCallback (IPhysicsCore +0x48, 0x1402cd590): collisionCallback
    // (+0x58). The PhysicsEngine ctor passes itself.
    void setCollisionCallback(ICollisionCallback* cb) { collisionCallback_ = cb; }

    // Instruments, not behaviour: called right before and right after
    // dWorldStep (tools/ode_oracle snapshots the world there). Empty: nothing.
    std::function<void(dWorldID, float)> beforeWorldStep, afterWorldStep;
    // An instrument (tools/ode_oracle op 10): every narrow-phase dCollide of
    // nearCallback with its inputs and the contacts it returned.
    static inline std::function<void(dGeomID g1, dGeomID g2, int maxContacts, const dContactGeom* contacts, int n)>
        collideHook;

private:
    void collisionStep(float dt); // 0x1402cbf90
    void onCollision(const dContactGeom* contacts, int n, dGeomID g1, dGeomID g2);

    dWorldID world_ = nullptr;
    dSpaceID spaceStatic_ = nullptr;
    dSpaceID spaceDynamic_ = nullptr;
    std::map<unsigned, dSpaceID> dynamicSubSpaces_; // PhysicsCore::dynamicSubSpaces
    CoreCPUTimes cpu_;
    dJointGroupID contactGroup_ = nullptr;
    dJointGroupID contactGroupDynamic_ = nullptr;
    dJointGroupID currentContactGroup_ = nullptr;
    dGeomID ray_ = nullptr;
    ICollisionCallback* collisionCallback_ = nullptr; // +0x58
    int noCollisionCounter_ = 0;
    std::uint32_t currentFrame_ = 0;
    int geomCollideTestCount_ = 0; // a global in the original
    int broadTestCount_ = 0;       // idem
};

} // namespace oac::physics
