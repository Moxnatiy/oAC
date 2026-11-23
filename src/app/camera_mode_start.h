#pragma once

// CameraModeStart (acs.pdb 0x100; docs/functions/ksACCamera.md): the start
// camera after loading — around car 0, from its side, re-aimed with
// rand() jitter.

#include "core/random.h"
#include "gfx/camera.h"
#include "physics/car.h"

#include <filesystem>
#include <string>

namespace oac::app {

// What updateCar reads of car 0 (CarAvatar): the physics state's tyre
// contact points and body matrix, driverEyesPosition, pitPosition.
struct StartCameraCar {
    core::vec3f contact[4];
    core::mat44f worldMatrix;     // physicsState.worldMatrix (the body's)
    core::vec3f driverEyesPosition; // car.ini [GRAPHICS] DRIVEREYES
    core::mat44f pitPosition;     // CarAvatar::pitPosition: the PIT spawn of the car
};

// What updateCar writes into the camera (CameraForward).
struct StartCameraOut {
    core::mat44f matrix;
    float fov = 40.0f;            // 0x8 (0x42200000)
    float nearPlane = 0.1f;       // 0x70 (0x3dcccccd)
    float farPlane = 15000.0f;    // 0x74 (0x466a6000)
    float exposure = 30.0f;       // 0x19c (0x41f00000)
    float at1a4 = 2000.0f;        // 0x1a4 (0x44fa0000): which field, not established
    float dofFactor = 1.0f;       // 0x1b0
    float dofFocus = 20.0f;       // 0x1b4 (0x41a00000)
    float splits[4] = {5.0f, 25.0f, 250.0f, 500.0f}; // setShadowMapsSplits
};

class CameraModeStart {
public:
    // The ctor (0x14005f940): the track's data/crew.ini [HEADER] SIDE →
    // crewSide = −SIDE (−1 without the file).
    CameraModeStart(const std::filesystem::path& root, const std::string& track, const std::string& layout);

    // updateCar(dt) (0x140060470) with the main thread's rand().
    StartCameraOut updateCar(float dt, const StartCameraCar& car, core::CrtRandom& rng);

    // The object's state (acs.pdb's fields; currentVel and phase are kept,
    // nothing ported reads them).
    float phase_ = 1000.0f;
    core::vec3f targetCarPos_;
    core::vec3f currentTarget_;
    float targetCarPosBlend_ = 2.0f;
    float panVel_ = 0.400000006f;
    core::vec3f targetPos_;
    core::vec3f currentPos_;
    float currentVel_ = 0.100000001f;
    float posBlend_ = -2.0f;
    int isFirstFrameCounter_ = 0;
    float crewSide_ = -1.0f;
};

// CarAvatar::isInPit (0x1400d8bd0): the body's distance to pitPosition
// ((dy² + dx²) + dz², its root unless 0) below 1.5 (0x3fc00000).
bool isInPit(const core::mat44f& world, const core::mat44f& pit);

} // namespace oac::app
