#pragma once

// The car cameras (F6): CarAvatar::initCameraCar reads the car's
// data/cameras.ini into CameraCarDefinitions, and CameraCarManager (the
// camera manager's eCar mode) puts the scene camera on the focused car's
// current one (docs/functions/ksACCamera.md, "CameraCarManager").

#include "kscommon/ini_reader.h"
#include "core/math.h"

#include <optional>
#include <vector>

namespace oac::app {

// acs.pdb CameraMode (ACCameraManager::mode).
enum class CameraMode {
    Cockpit = 0,
    Car = 1,
    Drivable = 2,
    Track = 3,
    Helicopter = 4,
    OnBoardFree = 5,
    Free = 6,
    Deprecated = 7,
    ImageGeneratorCamera = 8,
    Start = 9,
};

// acs.pdb CameraCarDefinition (0x4c).
struct CameraCarDefinition {
    core::mat44f matrix;        // 0x0: in the car's body frame
    float fov = 0.0f;           // 0x40
    float exposure = 0.0f;      // 0x44
    bool externalSound = false; // 0x48: CarAudioFMOD::shouldUseInternalSounds
};

// CarAvatar::initCameraCar (0x1400d47c0) on CarAvatar::openINI("content/
// cars/<car>/data/cameras.ini") — data.acd first; nullopt: not opened (no
// cameras). The count: CAMERA_0, CAMERA_1, … while the section exists, at
// most 6. Each: the default {createLookAt((0,0,0), (0,0,1), (0,1,0)), fov
// 60, exposure 40, externalSound true} pushed, then — its section being
// there — POSITION, FORWARD, UP (getFloat3), FOV (≤ 0 → 60 (0x42700000)),
// EXPOSURE (≤ 0 → 40 (0x42200000)): forward and up normalised, side =
// normalize(forward × up), up = normalize(side × forward), side =
// normalize(forward × up); rows side, up, −forward, position (w 0, 0, 0,
// 1); EXTERNAL_SOUND (getInt ≠ 0) when the key is there. A missing
// section (not reachable: the count stops at the first): the default's
// translation (−index, 4, −4).
std::vector<CameraCarDefinition> initCameraCar(const std::optional<ks::INIReader>& camerasIni);

// What CameraCarManager::update writes into the scene camera
// (CameraForward).
struct CarCameraOut {
    core::mat44f matrix;          // 0xc: definition.matrix · bodyTransform's matrix (XMMatrixMultiply)
    float fov = 0.0f;             // 0x8: the definition's
    float exposure = 0.0f;        // 0x19c: the definition's
    float minExposure = 0.0f;     // 0x1a0: Sim::hdrLevels.minExposure
    float maxExposure = 10000.0f; // 0x1a4: Sim::hdrLevels.maxExposure
    float dofFactor = 0.0f;       // 0x1b0
    bool chromaticAberrationEnabled = true; // 0x2a9
    bool lensFlare = true;        // 0x2aa
    // setShadowMapsSplits(1.3f (0x3fa66666), 80, 250, 500).
    float splits[4] = {1.29999995f, 80.0f, 250.0f, 500.0f};
};

// acs.pdb CameraCarManager: GameObject "CAMERA_CAR_MANAGER", sim 0x58,
// camera 0x60, currentCameraIndex 0x68 (ctor 0x1400c4470: 0). Every
// method reads Sim::getCar(getFocusedCarIndex())->cameras: here the
// caller hands them in.
class CameraCarManager {
public:
    // getCameraCount (0x1400c46c0).
    static int getCameraCount(const std::vector<CameraCarDefinition>& cams) { return static_cast<int>(cams.size()); }
    // nextCamera (0x1400c4710): + 1, back to 0 at the count.
    void nextCamera(const std::vector<CameraCarDefinition>& cams);
    // setCurrentCamera (0x1400c4770): only an index below the count.
    void setCurrentCamera(unsigned index, const std::vector<CameraCarDefinition>& cams);
    // update (0x1400c47d0): the index back to 0 when not below the count;
    // the camera's fields (CarCameraOut); then AudioEngine::setListener
    // at the camera's matrix (+0xc) with the focused car's
    // physicsState.velocity (tail jump 0x1400c4976) — the caller's
    // (Sim::updateCameraManager). With no cameras the original reads past
    // the vector: here nullopt.
    std::optional<CarCameraOut> update(const std::vector<CameraCarDefinition>& cams, const core::mat44f& bodyMatrix,
                                       float minExposure, float maxExposure);

    unsigned currentCameraIndex = 0; // 0x68
};

} // namespace oac::app
