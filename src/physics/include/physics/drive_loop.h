#pragma once

// The timing of PhysicsDriveThread::run (acs.exe 0x140123150;
// docs/functions/acs.md): fixed 3 ms steps against a millisecond clock,
// with the backlog dropped beyond one second. The thread, input polling and
// CPU accounting are the caller's; this is the arithmetic, so it can be
// tested and replayed.

#include <functional>

namespace oac::physics {

struct DriveLoopResult {
    int steps = 0;        // PhysicsEngine::step calls made
    bool reset = false;   // "RESET PHYSICS TIMER" was printed
    bool late = false;    // "WAS LATE, HAD TO LOOP %d times" was printed
    bool lateCounted = false; // and physicsLateLoops was incremented
};

class DriveLoop {
public:
    static constexpr double kStepMs = 3.0;     // currentTime += 3.0 (0x4008000000000000)
    static constexpr float kDt = 0.003f;       // the dt handed to the step (0x3b449ba6)
    static constexpr double kResetMs = 1000.0; // 0x408f400000000000
    static constexpr double kCountLateAfterMs = 30000.0; // 0x40dd4c0000000000

    // One pass of the not-paused branch at wall time `nowMs` (already scaled
    // by timeScale). `step(dt, physicsTime, gameTime)` is PhysicsEngine::step.
    DriveLoopResult run(double nowMs, const std::function<void(float, double, double)>& step);

    double currentTime() const { return currentTime_; }
    void setCurrentTime(double t) { currentTime_ = t; }
    unsigned physicsLateLoops() const { return physicsLateLoops_; }
    double lastStepTimestamp() const { return lastStepTimestamp_; }

private:
    double currentTime_ = 0.0;
    double lastStepTimestamp_ = 0.0;
    unsigned physicsLateLoops_ = 0;
};

} // namespace oac::physics
