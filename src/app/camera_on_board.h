#pragma once

// CameraOnBoard (acs.pdb 0x170): the cockpit camera, ACCameraManager's
// eCockpit object (docs/functions/ksACCamera.md, "CameraOnBoard"): the
// driver's eyes in the body frame, moved by the g-forces and the speed's
// shake, turned by the glance keys and car.ini's pitch.

#include "kscommon/ini_reader.h"
#include "model_boundaries.h"
#include "core/math.h"
#include "core/random.h"
#include "render/camera.h"

#include <optional>

namespace oac::app {

// acs.pdb SinSignalGenerator over SignalGenerator (0x10): freqScale 0x8,
// value 0xc (an int, ms).
struct SinSignalGenerator {
    float freqScale = 1.0f; // SignalGenerator ctor 0x14022d240
    int value = 0;
    // SignalGenerator::step (0x14022d300): value += (int)((dt · 1000) · freqScale).
    void step(float dt) { value = value + static_cast<int>(dt * 1000.0f * freqScale); }
    // SinSignalGenerator::getValue (0x140218930): sinf((float)value ·
    // 0.001f (0x1404abae0)); a non-finite result also prints (not ported).
    float getValue() const;
};

// acs.pdb SignalGenerator3D<SinSignalGenerator> (0x58).
struct SignalGenerator3D {
    // The ctor (0x1400c8400): freqScale and scale (1, 1, 1), sins[0]
    // stepped by 0.5, sins[1] by 1.5 (their phases), randomBlend 0.
    SignalGenerator3D();
    // step (0x1400c9e10): each sin stepped by (((float)rand() ·
    // 3.0518509e-5f · dt − dt) · randomBlend) + dt — three main-thread
    // rand() a call.
    void step(float dt, core::CrtRandom& rng);
    // getValue (0x1400c99d0): the sins' freqScale = freqScale (x, y, z),
    // then (sin_x · scale.x, sin_y · scale.y, sin_z · scale.z).
    core::vec3f getValue();
    core::vec3f freqScale{1.0f, 1.0f, 1.0f}; // 0x8
    core::vec3f scale{1.0f, 1.0f, 1.0f};     // 0x14
    float randomBlend = 0.0f;                // 0x20
    SinSignalGenerator sins[3];              // 0x28
};

// What update reads of the focused car.
struct OnBoardCar {
    core::mat44f bodyMatrix;          // CarAvatar::bodyMatrix
    core::vec3f driverEyesPosition;   // car.ini [GRAPHICS] DRIVEREYES
    core::vec3f accG;                 // physicsState.accG
    float speed = 0.0f;               // physicsState.speed (m/s)
    bool lookingLeft = false;         // physicsState.actionsState bit 0
    bool lookingRight = false;        // bit 1
    bool lookingBack = false;         // bit 9
};

class CameraOnBoard {
public:
    // The ctor (0x1400c84e0) for car 0: Documents' cfg/camera_onboard.ini
    // and cfg/camera_manager.ini, the car's data/car.ini, Documents'
    // cfg/cars/<car>/view.ini (null: not opened).
    CameraOnBoard(const ks::INIReader* cameraOnboardIni, const ks::INIReader* cameraManagerIni, const ks::INIReader* carIni,
                  const ks::INIReader* viewIni, const ModelBoundariesCoordinates& bounds);
    // update (0x1400c9ea0) into `camera` (its matrix, fov, far, near).
    void update(float dt, const OnBoardCar& car, render::Camera& camera, core::CrtRandom& rng);

    bool stillCamera = false;           // 0x80: the pause (not ported)
    core::vec3f gForceMix;              // 0x84
    float onBoardFov = 54.0f;           // 0x90
    float gForceLagMix = 0.8f;          // 0x94
    float headRotationDegrees = 60.0f;  // 0x98
    float headRotationAnimation = 0.0f; // 0x9c
    float headRotationSpeed = 5.0f;     // 0xa0
    float shakeMul = 1.0f;              // 0xa4
    float farPlane = 15000.0f;          // 0xa8
    float customPitch = 0.0f;           // 0xc8 customCameraSettings[car].pitch
    float customYaw = 0.0f;             // customCameraSettings[car].yaw (always 0)
    core::vec3f gForceMixCurrentOffset; // 0xe0
    core::vec3f shakeFreq;              // 0xec
    core::vec3f shakeScale;             // 0xf8
    SignalGenerator3D shakeGenerator;   // 0x108
    bool isWorldAligned = true;         // 0x160
    core::vec3f lookBackPoint;          // lookBackPoints[car] (0xb0)

private:
    void lookLeftRight(float dt, const OnBoardCar& car, render::Camera& camera);
    // lookBack (0x1400c9a60): the camera at lookBackPoint through
    // bodyMatrix, rotateHeading(3.14154005f (0x40490efe — not π's bits)).
    void lookBack(const OnBoardCar& car, render::Camera& camera);
};

} // namespace oac::app
