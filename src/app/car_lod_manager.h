#pragma once

// CarLodManager (acs.pdb 0xb0): the car's LOD models under CarAvatar::
// bodyTransform, which one is shown, the cockpit's and the steering
// wheel's high/low variants and CarAvatar::isDriverHR by the camera's
// distance (docs/functions/acs.md, "CarLodManager").

#include "kscommon/ini_reader.h"
#include "core/math.h"
#include "render/scene.h"

#include <memory>
#include <string>
#include <vector>

namespace oac::app {

// acs.pdb CarLodDef (0x68).
struct CarLodDef {
    std::string filename;               // 0x0: [LOD_n] FILE
    float in = 0.0f;                    // 0x20: [LOD_n] IN (0 when not set)
    float out = 10000.0f;               // 0x24: [LOD_n] OUT (0x461c4000 when not set)
    int index = 0;                      // 0x28: n
    std::vector<render::Node*> nodes;   // 0x30: the model, its wheels, suspensions, discs, REAR_AXLE, STEER_HR/LR
    render::Node* cockpitHR = nullptr;  // 0x48
    render::Node* cockpitLR = nullptr;  // 0x50
    render::Node* steerHR = nullptr;    // 0x58
    render::Node* steerLR = nullptr;    // 0x60
};

class CarLodManager {
public:
    // The ctor (0x1400e2f80) on CarAvatar::openINI("data/lods.ini") (null:
    // not opened): [COCKPIT_HR] DISTANCE_SWITCH (0 → 2.0), [DRIVER_HR]
    // DISTANCE_SWITCH when the key exists (else 15.0), [LOD_0], [LOD_1], …
    // while the section exists. Then the caller loads each (loadLod) — the
    // original does it at the ctor's end.
    explicit CarLodManager(const ks::INIReader* lodsIni);

    // loadLod (0x1400e4370) after KN5IO::load of `content/cars/<car>/<FILE>`
    // (the skin's folder added): `model` into def.nodes and under
    // bodyTransform; "INIT LOD:%d"; WHEEL_*, SUSP_*, DISC_* (LF, RF, LR,
    // RR in turn) and REAR_AXLE found → def.nodes; LOD 0 only:
    // initNoBodyNodes (proview_nodes.ini — not ported: the original writes
    // it into the install), STEER_HR → steerTransform's matrix and
    // orgSteerMatrix = its getWorldMatrix (printed), its own matrix the
    // identity, into def.nodes and under steerTransform (def.steerHR);
    // missing → "ERROR: CANNOT FIND STEER_HR IN FILE: …". Every LOD:
    // STEER_LR the same but for the two matrices (its world printed, its
    // matrix the identity, def.steerLR); COCKPIT_HR, COCKPIT_LR. The
    // constrained objects and SuspensionAvatar::addModel(model) follow in
    // the original — the caller runs addModel.
    void loadLod(CarLodDef& def, std::unique_ptr<render::Node> model, render::Node& bodyTransform,
                 render::Node& steerTransform, core::mat44f& orgSteerMatrix, const std::string& path);

    // updateLodVisibility (0x1400e5810): d = (|camera − body| · fov ·
    // 0.016666668f) / lodDistDivisor (1.0; · 10 in eTrack); each LOD's
    // nodes active iff IN ≤ d < OUT (currentLod its index); d >
    // cockpitHRDistance → the LR cockpit / steer shown, else the HR;
    // returns CarAvatar::isDriverHR = d ≤ driverHRDistance. The pro view
    // (Sim::useProView with the camera on board) is not ported.
    bool updateLodVisibility(const core::vec3f& cameraPosition, float cameraFov, const core::mat44f& bodyMatrix,
                             bool trackCameraMode);

    std::vector<CarLodDef> lods;     // 0x60
    int currentLod = 0;              // 0x88
    float cockpitHRDistance = 0.0f;  // 0x8c
    float driverHRDistance = 15.0f;  // 0x90
    float debugMode = 0.0f;          // 0x58: the "lodDebug" console variable (renderHUD), not used yet
};

// mat44f::print as log.txt shows it: four lines "|a b c d|", line k the
// column k (M1k M2k M3k M4k), "%f" each.
void printMatrix(const core::mat44f& m);

} // namespace oac::app
