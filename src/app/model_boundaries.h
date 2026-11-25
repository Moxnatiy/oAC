#pragma once

// ModelBoundaries::computeAAModelBoundaries (acs.exe 0x140218d60) on the
// car's collider: CarAvatar::modelBoundaries (+0xf88), set in initPhysics
// (0x1400d8525) from the "MESH_COLLIDER" node holding collider.kn5's root
// (docs/functions/acs.md, "modelBoundaries"). The cockpit and chase
// cameras' look-back points come from it.

#include "model/kn5.h"

namespace oac::app {

// acs.pdb ModelBoundariesCoordinates (0x18).
struct ModelBoundariesCoordinates {
    float front = 0.0f;  // 0x0: the largest z
    float rear = 0.0f;   // 0x4: the smallest z
    float left = 0.0f;   // 0x8: the smallest x
    float right = 0.0f;  // 0xc: the largest x
    float top = 0.0f;    // 0x10: the largest y
    float bottom = 0.0f; // 0x14: the smallest y
};

// computeAAModelBoundariesRecursive (0x140218dd0): every Mesh's vertices
// (stride 0x2c, the position first) through its parent's matrixWS (+0x48);
// each bound taken when it is still 0 or the vertex goes beyond it. The
// parent's matrixWS at that moment (the collider is not drawn yet) is
// taken as the kn5's node matrices multiplied down — identity in the
// install's colliders checked (lotus_elise_sc: both identity). The
// accumulated matrix the recursion carries for non-mesh nodes is not read
// by the mesh branch.
ModelBoundariesCoordinates computeModelBoundaries(const model::Kn5File& collider);

} // namespace oac::app
