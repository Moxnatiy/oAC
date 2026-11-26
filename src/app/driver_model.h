#pragma once

// DriverModel (acs.pdb 0x180; docs/functions/ksCameraYebis.md "DriverModel",
// docs/research/07-driver-model.md): the driver of one CarAvatar — its kn5
// under the car's bodyTransform, re-seated by driver_base_pos.knh, the
// hands on the wheel (steer.ksanim), the head hidden on board, the head
// moved by the car's g-forces. CarAvatar::initDriver (0x1400d7380) builds
// two: HR (isHR true, content/driver/<NAME>.kn5) and LR (<NAME>_B.kn5).

#include "kscommon/ini_reader.h"
#include "core/math.h"
#include "render/animation.h"
#include "render/scene.h"

#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace oac::app {

// acs.pdb HeadMovement (0x14).
struct HeadMovement {
    float maxG = 1.0f;          // 0x0
    float rollMaxDeg = -12.0f;  // 0x4
    float pitchMaxDeg = -10.0f; // 0x8
    float yawMaxDeg = 20.0f;    // 0xc
    float filter = 0.15f;       // 0x10
};

// acs.pdb ShiftAnimationTimings (0x10): each 1000 / the key's ms.
struct ShiftAnimationTimings {
    float blendTimeMult = 0.5f;
    float positiveTimeMult = 1.0f;
    float staticTimeMult = 0.5f;
    float negativeTimeMult = 1.0f;
};

// What the ctor reads, handed in by the caller (CarAvatar::openINI and
// the install's files).
struct DriverModelFiles {
    std::filesystem::path root;
    std::string unixName;                 // the car's folder
    const ks::INIReader* driver3d = nullptr;   // data/driver3d.ini
    const ks::INIReader* drivetrain = nullptr; // data/drivetrain.ini
    const ks::INIReader* acIni = nullptr;      // system/cfg/assetto_corsa.ini
    std::filesystem::path documents;         // Documents/Assetto Corsa (driverskin.ini, car 0)
    std::string skin;                        // CarAvatar::getCurrentSkin
    bool car0 = true;                        // CarAvatar::getGuid() == 0
};

// The texture folders the ctor adds to its KN5IO before loading the
// driver's kn5 (0x1400f8800..0x1400f8f40), in order — `/` for `\`.
std::vector<std::string> driverSkinFolders(const DriverModelFiles& f);

// acs.pdb AnimationBlender (0x18): targetNodes.
struct AnimationBlender {
    std::vector<render::Node*> targetNodes;
    // addTargetNode(node, recursive) (0x14021b060).
    void addTargetNode(render::Node* n, bool recursive);
    // blendAnimations(a, b, t) (0x14021b0f0, lambda 88bd42f1): every target
    // whose set is active in both players gets lerp(a's bakedMatrix, b's,
    // t) (lerp(mat44f, mat44f, float) 0x140108600).
    void blendAnimations(render::AnimationPlayer* a, render::AnimationPlayer* b, float t);
};

// acs.pdb ShiftAnimationStatus, PaddleShiftStatus.
enum class ShiftAnimationStatus { NoShift = 0, BlendToZero = 1, Positive = 2, Changing = 3, Negative = 4, BlendToSteer = 5 };
enum class PaddleShiftStatus { NoShifting = 0, ShiftingUp = 1, ShiftingDown = 2 };

// What DriverModel::update reads of the car's physics state and info.
struct DriverCarState {
    float graphicSteerDeg = 0.0f;  // CarAvatar::getGraphicSteerDeg
    core::mat44f world;            // physicsState.worldMatrix
    core::vec3f accG;              // physicsState.accG
    int gear = 0;                  // physicsState.gear: drivetrain.currentGear (0 R, 1 N, 2 first…)
    int maxGear = 0;               // physicsInfo.maxGear: gears − 2
    float engineRPM = 0.0f;        // physicsState.engineRPM
    float gas = 0.0f;              // physicsState.gas
    float speed = 0.0f;            // physicsState.speed (m/s)
};

class DriverModel {
public:
    // The ctor (0x1400f76d0) after the caller loaded `driverRoot`
    // (KN5IO::load of content/driver/<NAME>[_B].kn5 — `modelPath` returns
    // which; nullopt: the car has no driver_base_pos.knh, the older driver
    // system, not ported). The root is attached under bodyTransform by
    // CarAvatar::initDriver; here too.
    static std::optional<std::string> modelPath(const DriverModelFiles& f, bool isHR);
    DriverModel(const DriverModelFiles& f, bool isHR, std::unique_ptr<render::Node> driverRoot, render::Node& bodyTransform);

    // update(dt) (0x1400fb5d0). `graphicSteerDeg`: CarAvatar::
    // getGraphicSteerDeg; `carWorld`: physicsState.worldMatrix; `cameraWorld`:
    // the scene camera's matrix; `onBoard`: ACCameraManager::
    // isCameraOnBoard(car); `accG`: physicsState.accG.
    void update(float dt, const DriverCarState& car, const core::mat44f& cameraWorld, bool onBoard);
    // animateHShifter(dt') (0x1400fa8b0) and animatePaddles(dt') (0x1400fac40).
    void animateHShifter(float dt, const DriverCarState& car);
    void animatePaddles(float dt);
    // updateHeadMovement(dt, dt', accG) (0x1400fb9a0).
    void updateHeadMovement(float dt, float dtScaled, const core::vec3f& accG);
    // setVisible (0x1400fb5a0): driver_root active only when `v` and not forceHidden.
    void setVisible(bool v) { driverRoot->isActive = v && !forceHidden; }
    // setLockedPosition (0x1400fb580): steerPlayer at 0.5.
    void setLockedPosition() {
        if (steerPlayer) steerPlayer->setCurrentPos(0.5f, false);
    }
    // getEyesPosition (0x1400fb020): the neck's local (0, 0.13, 0.14) in
    // the world; (0, 0, 0) without a neck.
    core::vec3f getEyesPosition() const;

    render::Node* driverRoot = nullptr;   // 0x58
    bool lockAnimation = false;           // 0x60
    HeadMovement headMovement;            // 0x64
    unsigned short driverIniVersion = 1;  // 0x78
    bool isHR = false;                    // 0x7a
    bool animationEnabled = true;         // 0x7b
    bool paddleShifts = false;            // 0x7c: the shift_up / shift_dw pair
    bool shiftHandsInverted = false;      // 0x7d
    bool debugHideHeadMode = false;       // 0x7e
    bool forceHidden = false;             // 0xb8
    render::Node* neckNode = nullptr;     // 0xc8
    core::mat44f nextRestMatrix;          // 0xd0: the neck's rest matrix
    core::vec3f localAcc;                 // 0x110
    std::vector<render::Renderable*> headHideNodes; // 0x120
    float headAnimationTime = 0.0f;       // 0x138
    float headAnimationMult = 5.0f;       // 0x13c
    float headMaxRAD = 0.65f;             // 0x140
    float animationLock = 0.0f;           // 0x144: [STEER_ANIMATION] LOCK
    PaddleShiftStatus paddleShiftStatus = PaddleShiftStatus::NoShifting;       // 0x80
    ShiftAnimationStatus shiftAnimationStatus = ShiftAnimationStatus::NoShift; // 0x84
    AnimationBlender shiftBlender;        // 0xa0
    float shiftBlendTime = 0.0f;          // 0x148
    ShiftAnimationTimings shiftTimings;   // 0x14c
    float oldRpm = 0.0f;                  // 0x15c
    bool preLoadShift = false;            // 0x160
    int preLoadRPM = 0;                   // 0x164
    int lastGear = 0;                     // 0x168
    double gearChangeTimer = 0.3;         // 0x170
    double gearTimer = 0.0;               // 0x178
    std::unique_ptr<render::Animation> steerAnimation, shiftAnimation, shiftDownAnimation;
    std::unique_ptr<render::AnimationPlayer> steerPlayer;     // 0x88
    std::unique_ptr<render::AnimationPlayer> shiftPlayer;     // 0x90
    std::unique_ptr<render::AnimationPlayer> shiftDownPlayer; // 0x98

private:
    void addNodeHierarchyToHeadHide(render::Node* n);
    // The ctor's hand-and-fingers insertion: a plain Node `fingers` between
    // `hand` and its children; null when the hand is missing.
    render::Node* insertFingers(const char* hand, const char* fingers);
};

} // namespace oac::app
