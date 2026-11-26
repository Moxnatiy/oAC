#pragma once

// CarFakeShadow (acs.pdb 0x158; docs/functions/acs.md, "The car's fake
// shadows"): the dark quads under a car's body and wheels, drawn from the
// Sim's CAR_SHADOWS NodeEvent in the opaque pass.

#include "kscommon/ini_reader.h"
#include "render/resource_store.h"
#include "render/scene.h"

#include <array>
#include <filesystem>
#include <string>

namespace oac::physics {
struct CarPhysicsState;
}
namespace oac::render {
class GLRenderer;
class GraphicsManager;
class Shader;
} // namespace oac::render

namespace oac::app {

class CarFakeShadow {
public:
    // CarFakeShadow(car) (0x1400e0d80): localGL = createGLRenderer(6); the
    // handler on carFakeShadowsNode->evOnRender; ksFakeCarShadows;
    // data/ambient_shadows.ini (`ambientShadows`, null when it does not
    // open): [SETTINGS] WIDTH, LENGTH, else width 2, length 4; tyreSideSize
    // 0.3, ambientGain 0.5, bodyRefHeight 0, heightGain 0; body_shadow.png
    // exists → loadShadows, else generateFakeShadow (not ported: a warning).
    // `carNode` is CarAvatar::carNode (isConnected reads its isActive),
    // `bodyTransform` the body node. `physicsState` is CarAvatar::
    // physicsState and must outlive this object.
    CarFakeShadow(const std::filesystem::path& root, const std::string& carName, render::GraphicsManager& graphics,
                  render::NodeEvent& carFakeShadowsNode, const render::Node& carNode, const render::Node& bodyTransform,
                  const physics::CarPhysicsState& physicsState, const ks::INIReader* ambientShadows);

    float width = 2.0f, length = 4.0f;   // 0x58, 0x5c
    float tyreSideSize = 0.300000012f;   // 0x138
    float bodyRefHeight = 0.0f;          // 0x13c (not read by the draw)
    float heightGain = 0.0f;             // 0x140 (not read by the draw)
    float ambientGain = 0.5f;            // 0x144 (not read by the draw)

private:
    // loadShadows (0x1400e1eb0).
    void loadShadows(const std::string& carName);
    // onNodeRenderEvent (0x1400e22b0).
    void onNodeRenderEvent(const render::RenderContext& ctx);

    render::GraphicsManager& graphics_;
    const render::Node& carNode_;
    const render::Node& bodyTransform_;
    const physics::CarPhysicsState& physicsState_;
    render::Texture txBody_;                     // 0x70
    std::array<render::Texture, 4> txWheels_{};  // 0x98
    render::Shader* shFakeCarShadows_ = nullptr; // 0x148
    render::GLRenderer* localGL_ = nullptr;      // 0x150
};

} // namespace oac::app
