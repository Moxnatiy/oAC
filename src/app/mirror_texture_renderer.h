#pragma once

// MirrorTextureRenderer (acs.exe 1.16.4, MirrorTextureRenderer.obj; acs.pdb
// 0x68): the rear-view texture — the scene drawn from the focused car's
// mirror position into a render target that the car's mirror meshes
// (CarMirrorManager) and the virtual mirror (VirtualMirrorRenderer) show.
// docs/functions/acs.md "The mirrors".

#include "kscommon/ini_reader.h"
#include "render/camera.h"
#include "render/camera_pass.h"
#include "render/render_target.h"
#include "render/resource_store.h"

#include <functional>
#include <memory>

namespace oac::app {

class CarAvatar;

// What render() reaches through its Sim: the scene's nodes, the track's
// ideal line, the focused car.
struct MirrorRenderScene {
    render::Node* rootNode = nullptr;       // Sim::rootNode (+0x120)
    render::Node* particlesNode = nullptr;  // Sim::particlesNode (+0x140)
    render::Node* beforeCarsNode = nullptr; // Sim::beforeCarsNode (+0x178)
    render::Node* idealLine = nullptr;      // sim->track->idealLine (TrackAvatar +0x58); may be null here
    CarAvatar* car = nullptr;               // Sim::getCar(getFocusedCarIndex())
};

class MirrorTextureRenderer {
public:
    // MirrorTextureRenderer(sim) (0x140113c40). `videoIni`: Documents'
    // cfg/video.ini; `acIni`: system/cfg/assetto_corsa.ini; `skyBox`: the
    // scene camera's (Camera +0x98), empty for none.
    MirrorTextureRenderer(render::GraphicsManager& graphics, const ks::INIReader* videoIni, const ks::INIReader* acIni,
                          std::function<void(const render::RenderContext&)> skyBox);
    // ~MirrorTextureRenderer (0x1401143a0): Texture::release, the MS and
    // normal targets and the camera deleted; nullShadowRenderTarget is not
    // (ours frees it too: a leak is not behaviour).
    ~MirrorTextureRenderer();
    MirrorTextureRenderer(const MirrorTextureRenderer&) = delete;
    MirrorTextureRenderer& operator=(const MirrorTextureRenderer&) = delete;

    // render(dt) (0x140114410).
    void render(float dt, const MirrorRenderScene& scene);

    render::Texture texture;      // 0x0: Texture(renderTargetNormal) — kglCreateTextureFromRT
    bool renderSmoke = false;     // 0x28: video.ini [EFFECTS] RENDER_SMOKE_IN_MIRROR > 0
    bool hasBeenRendered = false; // 0x29
    bool rendering = false;       // 0x38
    bool highQuality = false;     // 0x39: video.ini [MIRROR] HQ > 0
    // camera (0x40): a CameraMirror ("MIRROR_CAMERA") — Camera::Camera's
    // fields (KunosSim.md) as the ctor leaves them. tyreSmoke (+0x210) is
    // not set here, not used yet.
    render::Camera camera;
    render::PassCamera pass;      // the camera's fields a pass reads (clear mode, colour, depth, maxLayer, sky)
    // ghostCar (0x48): never set in these functions; not used yet.
    std::unique_ptr<render::RenderTarget> renderTargetMS;         // 0x50: with highQuality only
    std::unique_ptr<render::RenderTarget> renderTargetNormal;     // 0x58
    std::unique_ptr<render::RenderTarget> nullShadowRenderTarget; // 0x60

private:
    render::GraphicsManager& graphics_; // sim->game->graphics
};

} // namespace oac::app
