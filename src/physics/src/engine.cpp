#include "physics/engine.h"

#include "core/crt.h"
#include "core/transform.h"
#include "physics/car_controls.h"
#include "physics/car_physics_state.h"

#include <cmath>
#include <cstdio>

namespace oac::physics {

void PhysicsEngine::onNewSession(const SessionInfo& info) {
    std::printf("PhysicsAvatar:: SESSION INFO RECEIVED\n");
    sessionInfo_ = info;
    core_.resetCollisions();
    core_.setNoCollisionSteps(250);
}

void PhysicsEngine::setWind(float speed, float deg) {
    // deg · 0.017453f (0x1414196dc, bits 0x3c8ef998), negated (0x1402645f7..0x1402645ff).
    const core::mat44f m = core::createFromAxisAngle({0.0f, 1.0f, 0.0f}, -(deg * 0.017453f));
    std::printf("Setting wind %f kmh direction: %f deg\n", static_cast<double>(speed * 3.6f), static_cast<double>(deg));
    wind.directionDeg = deg;
    wind.vector.x = m.M21 * 0.0f + m.M11 * 0.0f + m.M31 * speed;
    wind.vector.y = m.M22 * 0.0f + m.M12 * 0.0f + m.M32 * speed;
    wind.vector.z = m.M23 * 0.0f + m.M13 * 0.0f + m.M33 * speed;
    std::printf("wind vector: (%f , %f , %f)\n", static_cast<double>(wind.vector.x), static_cast<double>(wind.vector.y),
                static_cast<double>(wind.vector.z));
    wind.speed = speed;
}

void PhysicsEngine::stepWind() {
    if (0.01f > wind.speed) return;
    const double s = crt::sin((physicsTime_ - sessionInfo_.startTimeMS) * 0.0001);
    const float speed = wind.speed * (static_cast<float>(s) * 0.1f + 1.0f); // Speed::operator* (0x140262e50)
    core::vec3f d = wind.vector;
    const float len = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
    if (len != 0.0f) {
        const float k = 1.0f / len;
        d = {d.x * k, d.y * k, d.z * k};
    }
    const core::vec3f v{speed * d.x, speed * d.y, speed * d.z};
    if (std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z)) wind.vector = v;
}

void PhysicsEngine::getPhysicsStates(std::vector<CarPhysicsState>& states, std::vector<std::vector<WingState>>& wings) {
    // PhysicsEngine::getPhysicsStates (0x140263ac0); additionalPhysicsProviders
    // (vtable +8, +0x10 after the cars): not ported, none.
    const std::size_t n = cars_.size();
    if (states.size() != n) states.resize(n);
    if (wings.size() != n) wings.resize(n);
    for (std::size_t i = 0; i < n; ++i) {
        cars_[i]->getPhysicsState(states[i]);
        cars_[i]->getWingState(wings[i]);
    }
}

void PhysicsEngine::onCollisionCallBack(RigidBody* b1, ICollisionObject* gd1, RigidBody* b2, ICollisionObject* gd2,
                                        core::vec3f normal, core::vec3f pos, float depth) {
    // PhysicsEngine::onCollisionCallBack (0x140264020): which side is a
    // car's body (+0x118); only the second → swapped.
    bool found1 = false, found2 = false;
    for (ICarStep* c : cars_) {
        if (c->collisionBody() == b1) found1 = true;
        if (c->collisionBody() == b2) found2 = true;
    }
    if (!cars_.empty() && !found1 && found2) {
        std::swap(b1, b2);
        std::swap(gd1, gd2);
    }
    // Every car (the call at 0x14026416f); each returns unless it is one side.
    for (ICarStep* c : cars_) c->onCollisionCallBack(b1, gd1, b2, gd2, normal, pos, depth);
}

void PhysicsEngine::stepPaused() {
    if (cars_.empty()) return;
    if (ICarControlsProvider* p = cars_[0]->getControlsProvider()) {
        p->setVibrations(VibrationDef{});
        p->sendFF(0.0f, 0.0f, 0.0f);
    }
}

void PhysicsEngine::step(float dt, double physicsTime, double gameTime) {
    gameTime_ = gameTime;
    physicsTime_ = physicsTime;
    ++stepCounter_;
    // evOnPreStep: Event<double>; the argument it is invoked with is not
    // established (the decompiler drops it) — physicsTime is passed here.
    for (auto& h : onPreStep) h(physicsTime_);
    if (trackStep) trackStep(dt);
    stepWind();
    if (windStep) windStep(dt);
    for (auto* car : cars_) car->stepPreCacheValues(dt);
    for (auto* car : cars_) car->step(dt);
    core_.step(dt);
    for (auto& h : onStepCompleted) h(physicsTime_);
}

} // namespace oac::physics
