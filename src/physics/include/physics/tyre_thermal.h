#pragma once

// TyreThermalModel (ksPhysicsAC, acs.exe 1.16.4): the tyre's surface as a grid
// of patches (3 stripes inner/middle/outer × 12 elements round the
// circumference) over one core temperature. docs/functions/ksPhysicsAC.md,
// "TyreThermalModel".
//
// Every float expression keeps the grouping of the disassembly (rule 14);
// where the decompiler prints a different one it is noted.

#include "config/curve.h"
#include "physics/engine.h"

#include <cstdint>
#include <vector>

namespace oac::physics {

// TyrePatchData (acs.pdb, 0x14): the [THERMAL_FRONT] / [THERMAL_REAR] transfer
// rates. Defaults from TyreCompoundDef's ctor (0x14027d060, +0x35c..+0x36c).
struct TyrePatchData {
    float surfaceTransfer = 0.3f;        // SURFACE_TRANSFER (0x3e99999a)
    float patchTransfer = 0.2f;          // PATCH_TRANSFER (0x3e4ccccd)
    float patchCoreTransfer = 0.2f;      // CORE_TRANSFER (0x3e4ccccd)
    float internalCoreTransfer = 0.004f; // INTERNAL_CORE_TRANSFER, VERSION > 4 (0x3b83126f)
    float coolFactorGain = 0.0f;         // (COOL_FACTOR − 1) · 0.000324f, VERSION > 4 and the key present
};

// TyreThermalPatch (acs.pdb, 0x28). `connections` holds pointers in the
// original; here indices into TyreThermalModel::patches, in the same order.
struct TyreThermalPatch {
    std::vector<int> connections;
    float T = 0.0f;
    float inputT = 0.0f;
    int elementIndex = 0, stripeIndex = 0;
};

class TyreThermalModel {
public:
    // TyreThermalModel::init (0x1402ae170), called by the Tyre ctor with
    // (12, 3, car). `physics` stands for car->ksPhysics and `carSpeed` for
    // Car::getSpeed (0x140272160, valueCache.speed); both null is the
    // original's "no car" branch.
    void init(int elements, int stripes, const PhysicsEngine* physics, const float* carSpeed);
    void reset();                          // 0x1402ae1c0
    void setTemperature(float t);          // 0x1402ae310
    void addThermalInput(float camberRAD, float pressureRatio, float input); // 0x1402ad090
    void addThermalCoreInput(float input) { coreTInput = input + coreTInput; } // 0x1402ad070
    void step(float dt, float angularSpeed, float camberRAD);                 // 0x1402ae340
    float getCurrentCPTemp(float camberRAD) const;  // 0x1402adbe0
    float getPracticalTemp(float camberRAD) const;  // 0x1402ae140
    void getIMO(float out[3]) const;                // 0x1402addb0
    float getCorrectedD(float d) const { return isActive ? d * thermalMultD : d; } // 0x1402adbc0

    TyreThermalPatch& getPatchAt(int stripe, int element);             // 0x1402adfb0
    const TyreThermalPatch& getPatchAt(int stripe, int element) const;

    // acs.pdb's layout (0xe0), every field.
    int elements = 0;                       // +0x0
    int stripes = 0;                        // +0x4
    std::vector<TyreThermalPatch> patches;  // +0x8
    double phase = 0.0;                     // +0x20
    TyrePatchData patchData;                // +0x28
    float coreTemp = 0.0f;                  // +0x3c
    config::Curve performanceCurve;         // +0x40
    bool isActive = true;                   // +0xc0 (ctor 0x14026df80)
    float thermalMultD = 1.0f;              // +0xc4 (ctor)
    float practicalTemp = 0.0f;             // +0xc8
    float camberSpreadK = 1.4f;             // +0xcc (ctor); [ADDITIONAL1] CAMBER_TEMP_SPREAD_K
    // +0xd0 car: physics_ and carSpeed_ below.
    float coreTInput = 0.0f;                // +0xd8

private:
    void buildTyre();                       // 0x1402ad300
    float ambient() const;
    // The element under the contact patch: (phase · 0.15915494309644432 ·
    // elements) truncated to an unsigned 64-bit integer, modulo elements.
    int contactElement() const;

    const PhysicsEngine* physics_ = nullptr;
    const float* carSpeed_ = nullptr;
};

} // namespace oac::physics
