#pragma once

// Car 0 and the track in our physics, built in RaceManager::initOffline's
// order (docs/functions/acs.md "The session's entry"; the same pieces and
// order as tools/rest_probe): applyRaceIni, the track's surfaces, the car
// (Car::Car with the main thread's rand), DynamicTempData, the driving
// assists, the collider mesh, the controls locked (brake 1, as the
// original's page shows at rest), then the physics thread's queue:
// generateWind, goToSpawnPosition("PIT"), the session (onNewSession), the
// session's SPAWN_SET, the setup screen. Stepped by PhysicsDriveThread::
// run's 3 ms clock (physics/drive_loop.h). Not ported: AI cars, the other
// race.ini cars, the physics thread itself (stepped on the main thread).

#include "config/ini.h"
#include "core/random.h"
#include "physics/drive_loop.h"
#include "physics/session.h"
#include "physics/session_setup.h"

#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace oac::app {

class PhysicsSession {
public:
    // Null after printing the error. `beforeCar` runs where initOffline's
    // car loop draws the skin (after applyRaceIni's draws, before
    // Car::Car's): the caller's chooseSkin.
    static std::unique_ptr<PhysicsSession> create(const std::filesystem::path& root, const std::string& track,
                                                  const std::string& car, const config::Ini& raceIni,
                                                  const std::filesystem::path& documentsCfg, core::CrtRandom& mainRandom,
                                                  const std::function<void()>& beforeCar);

    // PhysicsDriveThread::run's pass at wall time `nowMs`.
    void update(double nowMs);

    // CarAvatar::bodyMatrix: makeBodyMatrix(the body's world matrix, car.ini
    // GRAPHICS_OFFSET, GRAPHICS_PITCH_ROTATION · 0.017453).
    core::mat44f bodyMatrix() const;
    physics::Car& car() { return *car_; }
    // PhysicsEngine::stepCounter.
    std::uint32_t stepCounter() const { return engine_.stepCounter(); }
    // The track's collision (Track::rayCast's).
    const physics::TrackSurfaces& trackSurfaces() const { return track_->surfaces; }
    // The body's world matrix (physicsState.worldMatrix).
    core::mat44f worldMatrix() const { return car_->body().getWorldMatrix(); }
    // CarAvatar::pitPosition: the PIT spawn the car was given (entry 0).
    const core::mat44f& pitPosition() const { return pitPosition_; }
    // car.ini [GRAPHICS] DRIVEREYES (CarAvatar::driverEyesPosition).
    core::vec3f driverEyesPosition() const { return driverEyes_; }
    // CarAvatar::openINI: one of the car's data files (data.acd first);
    // nullopt when it is absent.
    std::optional<config::Ini> carDataIni(const std::string& name) const;
    physics::PhysicsEngine& engine() { return engine_; }
    // An instrument: called before every physics step with the counter the
    // step will have and its physicsTime (the app's --drive).
    std::function<void(std::uint32_t, double)> beforeStep;
    // CarAvatar::goToSpawnPosition(set): entry 0 of the track's set (the
    // car's index, 0), as the physics thread's queued lambda does it.
    void goToSpawnPosition(const std::string& set);
    // CarAvatar::lapQueue (+0x11f8) and splitQueue (+0x1220): the
    // transponder's events pushed on the physics step; CarAvatar::
    // updateFromChannels (0x1400dd390) takes them once per frame, laps first.
    std::vector<physics::OnLapCompletedEvent> takeLaps() { return std::exchange(lapQueue_, {}); }
    std::vector<physics::OnSectorSplitEvent> takeSplits() { return std::exchange(splitQueue_, {}); }

private:
    PhysicsSession() : engine_(core_) {}
    physics::PhysicsCore core_;
    physics::PhysicsEngine engine_;
    std::unique_ptr<physics::TrackPhysics> track_;
    std::unique_ptr<physics::CarFilesOwned> files_;
    std::unique_ptr<physics::Car> car_;
    core::CrtRandom physicsRandom_;
    physics::DriveLoop loop_;
    bool started_ = false;
    core::vec3f graphicsOffset_, driverEyes_;
    core::mat44f pitPosition_;
    float graphicsPitchRad_ = 0.0f;
    std::vector<physics::OnLapCompletedEvent> lapQueue_;
    std::vector<physics::OnSectorSplitEvent> splitQueue_;
};

} // namespace oac::app
