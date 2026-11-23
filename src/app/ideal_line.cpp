#include "ideal_line.h"

#include "render/graphics_manager.h"
#include "render/resource_store.h"
#include "render/spline_strip_builder.h"

#include <cstdio>
#include <system_error>

namespace oac::app {

namespace {

// One point of the strip (0x140109ec0..0x140109fcc): the payload's colour
// and the ray's hit.
void addLinePoint(render::SplineStripBuilder& b, const physics::AISpline& spline, const physics::TrackSurfaces& track,
                  float t) {
    const physics::AISplinePayload pl = spline.payloadAtPosition(t);
    // g: 0 when braking (> 0.1 0x1414196e0), 1 at full gas (> 0.9
    // 0x1404ae7e8), else 0.5 (0x1414196ec).
    float g = 0.5f;
    if (pl.brake > 0.1f) g = 0.0f;
    else if (pl.gas > 0.9f) g = 1.0f;
    // Track::rayCast(from, (0, −1, 0), &hit, 100) (100 0x1404abb78); the
    // hit's position is used whether or not it hit (zeroed before).
    const physics::RayHit hit = track.rayCast(spline.spline.splineToWorld(t), {0.0f, -1.0f, 0.0f}, 100.0f);
    const core::vec3f color{(1.0f - g) * 3.0f, g * 3.0f, 0.0f}; // 3 0x1414196f8
    b.addPoint({hit.pos.x, hit.pos.y + 0.0900000036f, hit.pos.z}, {0.0f, 1.0f, 0.0f}, color, 1.0f); // 0.09 0x1404c52d8
}

} // namespace

std::unique_ptr<render::Node> buildIdealLine(const physics::AISpline& spline, render::GraphicsManager& graphics,
                                             const physics::TrackSurfaces& track) {
    auto node = std::make_unique<render::Node>("IDEAL_LINE");
    render::SplineStripBuilder b;
    b.textureStep = 4.0f; // 0x1404a6868
    b.width = 2.0f;       // 0x1404a6864
    // t += 5 / length (5 0x141419708) while t < 1 (COMISS JC).
    for (float t = 0.0f; t < 1.0f; t += 5.0f / spline.spline.length()) addLinePoint(b, spline, track, t);
    addLinePoint(b, spline, track, 5.0f / spline.spline.length());
    std::unique_ptr<render::Mesh> mesh = b.buildMesh();
    auto material = std::make_shared<render::Material>("IDEAL_LINE", &graphics);
    material->setShader("ksIdealLine");
    material->blendMode = render::eAlphaBlend; // Material +0xa0 = 1
    mesh->material = material;
    mesh->isTransparent = true; // +0xe2
    mesh->castShadows = false;  // +0xe0
    const render::Texture tex = graphics.resourceStore->getTexture("content/texture/ideal_line.png", false);
    mesh->material->setTexture("txDiffuse", tex);
    node->addChild(std::move(mesh));
    return node;
}

render::Node* addIdealLine(const std::filesystem::path& root, const std::string& dataFolder, render::GraphicsManager& graphics,
                           const physics::TrackSurfaces& track, render::Node& trackNode) {
    const std::string file = dataFolder + "/data/ideal_line.ai";
    std::error_code ec;
    if (!std::filesystem::is_regular_file(root / file, ec)) {
        std::printf("IDEAL LINE FROM AI LINE\n");
        std::printf("WARNING: the ideal line from the AI recorder's best lap is not ported\n");
        return nullptr;
    }
    std::printf("IDEAL LINE FROM FILE: %s\n", file.c_str());
    physics::AISpline spline;
    spline.loadFast(root / file, file);
    std::unique_ptr<render::Node> node = buildIdealLine(spline, graphics, track);
    node->compile(&graphics); // GraphicsManager::compile
    render::Node* out = node.get();
    trackNode.addChild(std::move(node));
    return out;
}

} // namespace oac::app
