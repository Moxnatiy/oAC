#pragma once

// SuspensionAvatar (acs.pdb 0xe0; docs/functions/acs.md, "The wheels"):
// the physics-driven wheels, suspensions and brake discs of a car's model —
// car.ini [GRAPHICS] USE_ANIMATED_SUSPENSIONS 0 (SuspensionAnimator, the
// animated kind, is not ported).

#include "kscommon/ini_reader.h"
#include "render/scene.h"

#include <array>

namespace oac::physics {
struct CarPhysicsState;
}

namespace oac::app {

class SuspensionAvatar {
public:
    // SuspensionAvatar(car) (0x1401b2fe0): for each of the four wheels a
    // Node "WHEEL_TR", "SUS_TRANSFORM" and "DISC_TRANSFORM", each added to
    // the car's carNode; rearAxle null; graphicsRadius 0.
    explicit SuspensionAvatar(render::Node& carNode);

    // addModel(model) (0x1401b32b0), from CarLodManager::loadLod for every
    // LOD model: the car's data/suspensions.ini (CarAvatar::openINI); for
    // i = 0..3 the model's WHEEL_LF/RF/LR/RR, SUSP_*, DISC_* (findChildByName
    // recursive) each get the identity with M41 = [GRAPHICS_OFFSETS]
    // <WHEEL_x> (the disc too takes its wheel's key; the suspension its own
    // SUSP_x) and are moved under wheelTransforms[i] / susTransforms[i] /
    // discTransforms[i] (Node::addChild takes a child from its old
    // parent); REAR_AXLE, when found: a "REAR_AXLE_TRANSFORM" made once under
    // carNode, the node identity and moved under it. The first call: the
    // graphics radii (get_node_radius of wheelTransforms[0] and [2]) and
    // "GRAPHICS RADIUS: %f %f".
    void addModel(render::Node& model, const ks::INIReader* suspensionsIni);

    // update(dt) (0x1401b3840): wheelTransforms[i] and discTransforms[i] =
    // physicsState.tyreMatrix[i], susTransforms[i] = suspensionMatrix[i];
    // rearAxle = suspensionMatrix[2] with the translation the mean of
    // suspensions 2 and 3 ((a + b) · 0.5), from CarAvatar::physicsState.
    void update(const physics::CarPhysicsState& physicsState);

    float graphicsRadius(int axle) const { return graphicsRadius_[axle]; } // getGraphicsRadius
    render::Node* getSusTransform(int i) const { return susTransforms_[static_cast<std::size_t>(i)]; }     // 0x1401b3820
    render::Node* getWheelTransform(int i) const { return wheelTransforms_[static_cast<std::size_t>(i)]; } // 0x1401b3830

private:
    render::Node& carNode_;
    std::array<render::Node*, 4> wheelTransforms_{}; // 0x60
    std::array<render::Node*, 4> susTransforms_{};   // 0x80
    std::array<render::Node*, 4> discTransforms_{};  // 0xa0
    render::Node* rearAxle_ = nullptr;               // 0xc0
    float graphicsRadius_[2] = {0, 0};               // 0xd0
    bool isGraphicsRadiusInitialized_ = false;       // 0xd8
};

// get_node_radius(node, r) (0x1401b2490): a Mesh → r = the larger of r and
// the largest |vertex.y| of its vertices (0 for none); then each child's,
// in order.
float getNodeRadius(const render::Node& node, float r);

} // namespace oac::app
