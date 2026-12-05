#pragma once

// PhysicsEngine::eventQueue (+0x30): the physics thread's events for the
// main thread (docs/functions/ksPhysicsAC.md, "ACPhysicsEvent"). The
// original's is a Concurrency::concurrent_queue<ACPhysicsEvent> (MSVCP120):
// Car::onCollisionCallBack pushes, Sim::stepPhysicsEvent pops until empty.

#include "core/math.h"

#include <cstdint>
#include <deque>
#include <mutex>

namespace oac::physics {

// acs.pdb eACEventType; 0 is the only value pushed by the code read
// (Car::onCollisionCallBack, 0x140274650).
enum class ACEventType : std::int32_t { Collision = 0 };

// acs.pdb ACPhysicsEvent (0x48).
struct ACPhysicsEvent {
    ACEventType type = ACEventType::Collision; // 0x0
    float param1 = 0.0f;                       // 0x4
    float param2 = 0.0f;                       // 0x8
    float param3 = 0.0f;                       // 0xc
    float param4 = 0.0f;                       // 0x10
    core::vec3f vParam1;                       // 0x14
    core::vec3f vParam2;                       // 0x20
    void* voidParam0 = nullptr;                // 0x30
    void* voidParam1 = nullptr;                // 0x38
    std::uint32_t ulParam0 = 0;                // 0x40 (unsigned long)
};

// The concurrent queue's two operations as acs.exe calls them:
// _Internal_push and _Internal_pop_if_present (FIFO).
class PhysicsEventQueue {
public:
    void push(const ACPhysicsEvent& e) {
        std::lock_guard<std::mutex> lock(mutex_);
        events_.push_back(e);
    }
    bool tryPop(ACPhysicsEvent& out) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (events_.empty()) return false;
        out = events_.front();
        events_.pop_front();
        return true;
    }

private:
    std::mutex mutex_;
    std::deque<ACPhysicsEvent> events_;
};

} // namespace oac::physics
