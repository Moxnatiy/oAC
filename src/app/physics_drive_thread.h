#pragma once

// PhysicsDriveThread (acs.exe 1.16.4, PhysicsDriveThread.obj; acs.pdb
// 0xb8): the physics on its own thread — PhysicsEngine::step every 3 ms of
// the clock, evPhysicsStepCompleted after each step. docs/functions/acs.md,
// "PhysicsDriveThread — the physics loop". The step arithmetic is
// physics/drive_loop.h (shared with the tools); this is the thread around it.
//
// Not ported: DirectInput and DICommandManager (useDirectInput is read
// as the original reads it, nothing is polled), the thread affinity masks
// (ksSetCurrentThreadAffinityMask: Windows only — the flag is read and
// printed), TimerProcess (useTimerProcess true starts no TimerProcess here:
// a warning, and the std::thread runs instead) and PhysicsDriveThread::step
// (0x140123560, TimerProcess's callback).

#include "physics/drive_loop.h"
#include "physics/engine.h"

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <thread>
#include <vector>

namespace oac::app {

class PhysicsDriveThread {
public:
    // PhysicsDriveThread::PhysicsDriveThread (0x140122a60): the fields, then
    // system/cfg/assetto_corsa.ini [THREADING] (verbose) and Documents'
    // cfg/controls.ini [HEADER] INPUT_METHOD. `clockMs` is ksGetTime.
    PhysicsDriveThread(physics::PhysicsEngine& engine, const std::filesystem::path& root,
                       const std::filesystem::path& documentsCfg, std::function<double()> clockMs);
    // ~PhysicsDriveThread (0x140122fb0): shuttingDown = true; a thread still
    // joinable is std::terminate there — here it is joined.
    ~PhysicsDriveThread();
    PhysicsDriveThread(const PhysicsDriveThread&) = delete;
    PhysicsDriveThread& operator=(const PhysicsDriveThread&) = delete;

    void start(); // 0x140123480
    void stop();  // 0x140123820
    void pause() { isPaused = true; } // 0x140123140
    void run();   // 0x140123150, the thread's body

    bool hasStarted = false;                    // 0x0
    std::atomic<unsigned> physicsLateLoops{0};  // 0x4
    std::atomic<int> occupancy{0};              // 0x8
    std::atomic<float> cpuTimeAtomic{0.0f};     // 0xc
    // evPhysicsStepCompleted (0x10): called with engine.physicsTime after
    // every step, on this thread.
    std::vector<std::function<void(double)>> evPhysicsStepCompleted;
    double timeScale = 1.0;                     // 0x28
    bool useDirectInput = true;                 // 0x30
    float cpuTimeLocal = 0.0f;                  // 0x34
    std::atomic<bool> shuttingDown{false};      // 0x38
    double currentTime = 0.0;                   // 0x40 (kept in loop_)
    double startTime = 0.0;                     // 0x48: ksGetTime() in the ctor
    physics::PhysicsEngine& engine;             // 0x50
    std::atomic<bool> isPaused{false};          // 0x58
    std::thread thread;                         // 0x68
    bool useTimerProcess = true;                // 0x78
    bool setAffinityMask = false;               // 0x79
    bool isPhysicsInitialized = false;          // 0x7a
    double lastStepTimestamp = 0.0;             // 0x80

    // Ours, an instrument: called on this thread before every step with the
    // counter the step will have and its physicsTime (the app's --drive).
    std::function<void(std::uint32_t, double)> beforeStep;
    // Ours: run's first pass seeds the thread's C runtime generator,
    // srand((uint)ksGetSystemTime()) — the generator lives with the caller.
    std::function<void(unsigned)> srandPhysicsThread;

private:
    physics::DriveLoop loop_;
    std::function<double()> clock_;
};

} // namespace oac::app
