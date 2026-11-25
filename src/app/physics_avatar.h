#pragma once

// PhysicsAvatar (acs.exe 1.16.4, PhysicsAvatar.obj; acs.pdb 0x498): the
// physics' game object. It owns the drive thread, the queue of functions
// for the physics thread (stepCommandQueue on evOnPreStep), and the
// snapshot the main thread reads: after every step onPhysicsStepCompleted
// fills currentStates under the mutex (PhysicsEngine::getPhysicsStates);
// once per frame update copies them out and hands each CarAvatar its
// state (setNewPhysicsState). docs/functions/acs.md, "PhysicsAvatar".
//
// The PhysicsEngine itself (PhysicsAvatar::engine, +0x58) lives in
// PhysicsSession with the track and the car it builds; this class holds a
// reference to it.

#include "concurrent_queue.h"
#include "physics_drive_thread.h"
#include "physics/aero.h"
#include "physics/car_physics_state.h"

#include <filesystem>
#include <functional>
#include <mutex>
#include <vector>

namespace oac::app {

class CarAvatar;
class PhysicsSession;

// acs.pdb TemperatureInfo (0x8).
struct TemperatureInfo {
    float ambientTemperature = 0.0f;
    float roadTemperature = 0.0f;
};

// acs.pdb WindData (0x8).
struct WindData {
    float speed = 0.0f;       // Speed (m/s)
    float directionDEG = 0.0f;
};

// acs.pdb DynamicTrackStatus (0x8).
struct DynamicTrackStatus {
    bool enabled = false;
    float currentGripLevel = 1.0f;
};

// acs.pdb OnPhysicsStepCompleted: the physics time and the states.
struct OnPhysicsStepCompleted {
    double physicsTime = 0.0;
    const std::vector<physics::CarPhysicsState>* states = nullptr;
};

class PhysicsAvatar {
public:
    // PhysicsAvatar::PhysicsAvatar (0x140120930), the ported part: the
    // fields, the drive thread, the handlers on evOnPreStep
    // (stepCommandQueue, lambda ac4834ed) and evPhysicsStepCompleted
    // (onPhysicsStepCompleted, lambda 0315ffb6). `executeOnMainThread` is
    // Sim::executeOnMainThread.
    PhysicsAvatar(PhysicsSession& session, const std::filesystem::path& root, const std::filesystem::path& documentsCfg,
                  std::function<double()> clockMs, std::function<void(std::function<void()>)> executeOnMainThread);
    ~PhysicsAvatar(); // 0x140120d20: shutdown's join
    PhysicsAvatar(const PhysicsAvatar&) = delete;
    PhysicsAvatar& operator=(const PhysicsAvatar&) = delete;

    // executeOnPhysicsThread (0x140121f20): into commandQueue, from any thread.
    void executeOnPhysicsThread(std::function<void()> f) { commandQueue.push(std::move(f)); }
    // stepCommandQueue (0x1401223e0): on the physics thread, every queued
    // function, until the queue is empty.
    void stepCommandQueue() { commandQueue.drain(); }
    // onPhysicsStepCompleted (0x1401221a0), on the physics thread.
    void onPhysicsStepCompleted(double physicsTime);
    // updateCrossThreadValues (0x1401228a0), from onPhysicsStepCompleted.
    void updateCrossThreadValues();
    // update(dt) (0x140122480), on the main thread once per frame: the
    // states to `cars` (Sim::cars, in order) when their counts agree.
    void update(float dt, const std::vector<CarAvatar*>& cars);
    // startPhysics (0x1401223a0): "STARTING PHYSICS ENGINE", the drive
    // thread's start unless it has started.
    void startPhysics();
    // pausePhysics (0x140122300): isPaused; false → driveThread.start()
    // (which unpauses it), true → driveThread.isPaused.
    void pausePhysics(bool pause);
    // shutdown (0x140122360): the drive thread stopped if it started
    // (DirectInput::cleanup: not ported).
    void shutdown();
    // setAllowedTyresOut (0x140122350): engine.allowedTyresOut — not ported
    // in our PhysicsEngine (the penalties).
    // getTemperatureInfo (0x140121fc0), getDynamicTrackStatus (0x140121fb0):
    // the main thread's copies.
    TemperatureInfo getTemperatureInfo() const { return temperatureInfo; }
    DynamicTrackStatus getDynamicTrackStatus() const { return dynamicTrackStatus; }

    physics::PhysicsEngine& engine;                                  // 0x58 (PhysicsSession's)
    std::vector<std::function<void(const OnPhysicsStepCompleted&)>> evOnStepCompleted; // 0x2d0, physics thread
    // evOnFlagEvent (0x2e8): the engine's flag events forwarded to the main
    // thread (lambdas f40c66b6 → 183286ed) — the flags are not ported.
    int occupancy = 0;                // 0x300
    float cpuTimeMS = 1.0f;           // 0x304: 1 from the ctor
    // 0x308: true then false in the ctor; no other writer found
    // (physengine_all.c), so update's matrix smoothing (getTimeCorrectedMatrix
    // 0x140121fd0) is never reached and is not ported.
    bool useMatrixSmoothing = false;
    unsigned physicsLateLoops = 0;    // 0x30c
    WindData windData;                // 0x310: main thread (lambda 11151673)
    ConcurrentFunctionQueue commandQueue; // 0x318
    PhysicsDriveThread driveThread;   // 0x340
    float timeMult = 1.0f;            // 0x3f8
    bool isPaused = false;            // 0x3fc: true then false in the ctor
    TemperatureInfo temperatureInfo{26.0f, 32.0f};   // 0x408: main thread
    TemperatureInfo temperatureInfoPT{26.0f, 32.0f}; // 0x410: physics thread
    std::mutex mutex;                 // 0x418 (ThreadMutex)
    std::vector<physics::CarPhysicsState> currentStates;        // 0x440
    std::vector<std::vector<physics::WingState>> wingStates;    // 0x458
    DynamicTrackStatus dynamicTrackStatus;   // 0x470: main thread
    DynamicTrackStatus dynamicTrackStatusPT; // 0x478: physics thread
    // penaltyRecords (0x480): not ported.

    // Ours, an instrument: PhysicsEngine::stepCounter taken with the
    // states (PT under the mutex), and the one the main thread's copy
    // belongs to — `# step` of a shot, the key script's lines.
    std::uint32_t stepCounterPT = 0;
    std::uint32_t stateStepCounter = 0;

private:
    std::function<void(std::function<void()>)> executeOnMainThread_; // Sim::executeOnMainThread
};

} // namespace oac::app
