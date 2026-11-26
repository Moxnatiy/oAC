#include "physics_drive_thread.h"

#include "kscommon/ini_reader.h"
#include "kscommon/ks_timer.h"
#include "kscommon/kssystem.h"

#include <cstdio>
#include <optional>

namespace oac::app {

PhysicsDriveThread::PhysicsDriveThread(physics::PhysicsEngine& e, const std::filesystem::path& root,
                                       const std::filesystem::path& documentsCfg, std::function<double()> clockMs)
    : engine(e), clock_(std::move(clockMs)) {
    // The ctor's field writes (0x140122a60): timeScale 1, useDirectInput
    // true, useTimerProcess true, setAffinityMask false, startTime =
    // ksGetTime(), the counters 0.
    startTime = clock_();
    loop_.setCurrentTime(0.0);
    // system/cfg/assetto_corsa.ini: with a [THREADING] section, the core
    // count printed, then (verbose) SET_THREAD_AFFINITY_MASK ≠ 0 with more
    // than 4 processors → setAffinityMask; USE_TIMER_PROCESS −1 → cores < 3,
    // else ≠ 0; "TimerProcess: ON/OFF". Without the section neither key is
    // read and useTimerProcess stays true.
    auto ac = ks::INIReader::open((root / "system" / "cfg" / "assetto_corsa.ini").string());
    if (ac && ac->hasSection("THREADING")) {
        const int cores = ks::ksGetNumberOfProcessors();
        std::printf("Initialising threading with: %d cores\n", cores);
        ac->setVerboseMode(true); // 0x140122c27
        setAffinityMask = ac->getInt("THREADING", "SET_THREAD_AFFINITY_MASK") != 0 && 4 < ks::ksGetNumberOfProcessors();
        const int t = ac->getInt("THREADING", "USE_TIMER_PROCESS");
        useTimerProcess = t == -1 ? cores < 3 : t != 0;
        std::printf(useTimerProcess ? "TimerProcess: ON\n" : "TimerProcess: OFF\n");
    }
    // setAffinityMask → ksSetCurrentThreadAffinityMask(2) on the calling
    // (main) thread: not ported.
    // Documents' cfg/controls.ini [HEADER] INPUT_METHOD == "EXTERNAL" →
    // useDirectInput false.
    useDirectInput = true;
    const auto controls = ks::INIReader::open((documentsCfg / "controls.ini").string());
    if (controls && controls->getString("HEADER", "INPUT_METHOD") == "EXTERNAL") useDirectInput = false;
}

PhysicsDriveThread::~PhysicsDriveThread() {
    shuttingDown = true;
    if (thread.joinable()) thread.join();
}

void PhysicsDriveThread::start() {
    // PhysicsDriveThread::start (0x140123480): once — the std::thread on run
    // (or a TimerProcess at 3 ms); a later call only clears isPaused.
    if (!hasStarted) {
        if (useTimerProcess) {
            std::printf("WARNING: PhysicsDriveThread: TimerProcess is not ported; running the physics thread instead\n");
        }
        thread = std::thread([this] { run(); });
        hasStarted = true;
    } else {
        isPaused = false;
    }
}

void PhysicsDriveThread::stop() {
    // PhysicsDriveThread::stop (0x140123820): shuttingDown, then the join
    // (the TimerProcess branch deletes it and sleeps 500 ms).
    shuttingDown = true;
    if (thread.joinable()) thread.join();
}

void PhysicsDriveThread::run() {
    // PhysicsDriveThread::run (0x140123150).
    while (!shuttingDown) {
        if (!isPhysicsInitialized) {
            // srand((uint)(longlong)ksGetSystemTime()) on this thread — the
            // C runtime's generator is per thread.
            if (srandPhysicsThread) srandPhysicsThread(static_cast<unsigned>(static_cast<long long>(ks::ksGetSystemTime())));
            // setAffinityMask → ksSetCurrentThreadAffinityMask(4): not
            // ported. engine.getCore()'s vtable +8: initMultithreading.
            engine.getCore().initMultithreading();
            isPhysicsInitialized = true;
        }
        if (!isPaused) {
            // PhysicsEngine::isTestMode → timeScale 20: not ported (false).
            const double now = clock_() * timeScale;
            const physics::DriveLoopResult r = loop_.run(now, [this](float dt, double physicsTime, double gameTime) {
                const double t0 = ks::ksGetQPTTime();
                if (beforeStep) beforeStep(engine.stepCounter() + 1, physicsTime);
                engine.step(dt, physicsTime, gameTime);
                cpuTimeLocal = static_cast<float>(ks::ksGetQPTTime() - t0);
                // The step's CPU time in % of the 3 ms budget: · 0.33333334f
                // (0x3eaaaaab) · 100.0f (0x42c80000), 299 < x → 300.
                const int o = static_cast<int>(cpuTimeLocal * 0.33333334f * 100.0f);
                occupancy = 299 < o ? 300 : o;
                for (auto& h : evPhysicsStepCompleted) h(engine.physicsTime());
            });
            if (r.steps > 0) lastStepTimestamp = loop_.lastStepTimestamp();
            currentTime = loop_.currentTime();
            physicsLateLoops = loop_.physicsLateLoops();
        } else {
            occupancy = 0;
            cpuTimeLocal = 0.0f;
            engine.stepPaused();
            ks::ksSleep(10);
        }
        cpuTimeAtomic = cpuTimeLocal;
        std::this_thread::yield(); // ksSleep(0)
    }
}

} // namespace oac::app
