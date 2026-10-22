#include "physics/engine.h"

#include <cstdio>

namespace oac::physics {

void PhysicsEngine::onNewSession(const SessionInfo& info) {
    std::printf("PhysicsAvatar:: SESSION INFO RECEIVED\n");
    sessionInfo_ = info;
    core_.resetCollisions();
    core_.setNoCollisionSteps(250);
}

void PhysicsEngine::step(float dt, double physicsTime, double gameTime) {
    gameTime_ = gameTime;
    physicsTime_ = physicsTime;
    ++stepCounter_;
    // evOnPreStep: Event<double>; the argument it is invoked with is not
    // established (the decompiler drops it) — physicsTime is passed here.
    for (auto& h : onPreStep) h(physicsTime_);
    if (trackStep) trackStep(dt);
    if (windStep) windStep(dt);
    for (auto* car : cars_) car->stepPreCacheValues(dt);
    for (auto* car : cars_) car->step(dt);
    core_.step(dt);
    for (auto& h : onStepCompleted) h(physicsTime_);
}

} // namespace oac::physics
