#include "physics/drive_loop.h"

#include <cstdio>

namespace oac::physics {

DriveLoopResult DriveLoop::run(double now, const std::function<void(float, double, double)>& step) {
    DriveLoopResult r;
    if (kResetMs < now - currentTime_) {
        std::printf("RESET PHYSICS TIMER\n");
        currentTime_ = now;
        r.reset = true;
    }
    // `currentTime <= now && now != currentTime`, as the original writes it.
    while (currentTime_ <= now && now != currentTime_) {
        currentTime_ = currentTime_ + kStepMs;
        ++r.steps;
        step(kDt, currentTime_, now);
    }
    if (r.steps > 0) lastStepTimestamp_ = now;
    if (r.steps > 1) {
        std::printf("WAS LATE, HAD TO LOOP %d times\n", r.steps);
        r.late = true;
        if (kCountLateAfterMs < now) {
            ++physicsLateLoops_;
            r.lateCounted = true;
        }
    }
    return r;
}

} // namespace oac::physics
