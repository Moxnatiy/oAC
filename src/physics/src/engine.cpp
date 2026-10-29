#include "physics/engine.h"

#include "core/crt.h"
#include "core/transform.h"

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
