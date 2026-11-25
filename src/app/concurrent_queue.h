#pragma once

// Ours, not an object of acs: the stand-in for the Concurrency Runtime's
// concurrent_queue<std::function<void()>> that the original uses for
// PhysicsAvatar::commandQueue (+0x318) and Sim::chFunctions (+0x288, a
// BufferedChannel over one) — push from any thread, try_pop until empty.
// Both drains (PhysicsAvatar::stepCommandQueue 0x1401223e0, Sim::update
// 0x14019ef90) pop with _Internal_pop_if_present until it fails, so a
// function pushed while the drain runs is run by that same drain.

#include <deque>
#include <functional>
#include <mutex>
#include <utility>

namespace oac::app {

class ConcurrentFunctionQueue {
public:
    void push(std::function<void()> f) {
        std::lock_guard<std::mutex> lock(mutex_);
        queue_.push_back(std::move(f));
    }
    bool tryPop(std::function<void()>& out) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (queue_.empty()) return false;
        out = std::move(queue_.front());
        queue_.pop_front();
        return true;
    }
    // Pop and run until the queue is empty (the lock is not held while a
    // function runs).
    void drain() {
        std::function<void()> f;
        while (tryPop(f)) f();
    }

private:
    std::mutex mutex_;
    std::deque<std::function<void()>> queue_;
};

} // namespace oac::app
