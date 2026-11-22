// scene_probe: one kn5 built the way KN5IO builds it (render/scene_kn5.h)
// and drawn by KunosSim's scene graph (render/scene.h) with the original's
// own shaders through kgl, into an offscreen target saved as a BMP — the
// renderer's first look, before the lighting, the sky and the shadows are
// ported (docs/functions/KunosSim.md, "The 3D scene without
// post-processing"). The camera looks at the model's bounding box from a
// fixed direction: a viewing aid, not a camera of the original.
//
//   scene_probe <install root> <file.kn5> <out.bmp> [width height] [--skin <folder>]... [--pre <kn5>]...
//
// <file.kn5> and each <folder> are relative to the install root, as the
// original passes them (KN5IO::loadingFilename, addTextureFolder).

#include "gfx/camera.h"
#include "model/kn5.h"
#include "render/graphics_manager.h"
#include "render/scene.h"
#include "render/scene_kn5.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

using namespace oac;

namespace {

void bounds(const render::Node& n, core::vec3f& lo, core::vec3f& hi, const core::mat44f& world, bool& any) {
    if (const auto* m = dynamic_cast<const render::Mesh*>(&n)) {
        for (const auto& v : m->vertices) {
            const core::vec3f p = core::transformPoint({v.pos[0], v.pos[1], v.pos[2]}, world);
            if (!any) {
                lo = hi = p;
                any = true;
            }
            lo = {std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z)};
            hi = {std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z)};
        }
    }
    for (const auto& c : n.nodes) bounds(*c, lo, hi, c->needsMatrixWS ? c->matrixWS : world, any);
}

void countSkinned(const render::Node& n, int& meshes, int& bones) {
    if (const auto* s = dynamic_cast<const render::SkinnedMesh*>(&n)) {
        ++meshes;
        bones += static_cast<int>(s->bones.size());
    }
    for (const auto& c : n.nodes) countSkinned(*c, meshes, bones);
}

bool writeBmp(const char* path, const std::vector<std::uint8_t>& rgba, std::uint32_t w, std::uint32_t h) {
    std::ofstream f(path, std::ios::binary);
    if (!f) return false;
    const std::uint32_t data = w * h * 4, fileSize = 54 + data;
    std::uint8_t hdr[54] = {'B', 'M'};
    auto put = [&](int off, std::uint32_t v) { std::memcpy(hdr + off, &v, 4); };
    put(2, fileSize);
    put(10, 54);
    put(14, 40);
    put(18, w);
    put(22, static_cast<std::uint32_t>(-static_cast<std::int32_t>(h))); // top-down
    hdr[26] = 1;
    hdr[28] = 32;
    put(34, data);
    f.write(reinterpret_cast<const char*>(hdr), 54);
    std::vector<std::uint8_t> bgra(rgba.size());
    for (std::size_t i = 0; i < rgba.size(); i += 4) {
        bgra[i] = rgba[i + 2];
        bgra[i + 1] = rgba[i + 1];
        bgra[i + 2] = rgba[i];
        bgra[i + 3] = rgba[i + 3];
    }
    f.write(reinterpret_cast<const char*>(bgra.data()), static_cast<std::streamsize>(bgra.size()));
    return static_cast<bool>(f);
}

} // namespace

int main(int argc, char** argv) {
    std::vector<std::string> pos, skins, pre;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--skin") == 0 && i + 1 < argc)
            skins.push_back(argv[++i]);
        else if (std::strcmp(argv[i], "--pre") == 0 && i + 1 < argc)
            pre.push_back(argv[++i]);
        else
            pos.push_back(argv[i]);
    }
    if (pos.size() < 3) {
        std::fprintf(stderr, "usage: scene_probe <install root> <file.kn5> <out.bmp> [width height] [--skin <folder>]...\n");
        return 2;
    }
    const std::uint32_t W = pos.size() > 4 ? static_cast<std::uint32_t>(std::atoi(pos[3].c_str())) : 1024;
    const std::uint32_t H = pos.size() > 4 ? static_cast<std::uint32_t>(std::atoi(pos[4].c_str())) : 640;
    std::ifstream in(std::filesystem::path(pos[0]) / pos[1], std::ios::binary);
    const std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    model::Kn5Result parsed = model::parseKn5(bytes);
    if (!parsed.file) {
        std::fprintf(stderr, "kn5: %s\n", parsed.error.c_str());
        return 1;
    }
    if (!SDL_Init(SDL_INIT_VIDEO)) return 1;
    SDL_GPUDevice* dev = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_MSL, false, nullptr);
    if (dev == nullptr) return 1;
    SDL_GPUTextureCreateInfo ti{};
    ti.type = SDL_GPU_TEXTURETYPE_2D;
    ti.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    ti.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
    ti.width = W;
    ti.height = H;
    ti.layer_count_or_depth = 1;
    ti.num_levels = 1;
    SDL_GPUTexture* target = SDL_CreateGPUTexture(dev, &ti);
    std::string error;
    if (target == nullptr || !kgl::kglInit(dev, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, 1, &error)) {
        std::fprintf(stderr, "init: %s\n", error.c_str());
        return 1;
    }
    {
        render::VideoSettings video;
        video.width = static_cast<int>(W);
        video.height = static_cast<int>(H);
        render::GraphicsManager graphics(video, render::RendererFlags{}, pos[0]);
        // The --pre files go through the same GraphicsManager first (their
        // textures stay in its ResourceStore), then are dropped undrawn.
        for (const std::string& p : pre) {
            std::ifstream pin(std::filesystem::path(pos[0]) / p, std::ios::binary);
            const std::vector<std::uint8_t> pb((std::istreambuf_iterator<char>(pin)), std::istreambuf_iterator<char>());
            model::Kn5Result pp = model::parseKn5(pb);
            if (!pp.file) {
                std::fprintf(stderr, "kn5 %s: %s\n", p.c_str(), pp.error.c_str());
                return 1;
            }
            render::Kn5Scene dropped = render::buildKn5Scene(*pp.file, pb, graphics, p, skins);
        }
        render::Kn5Scene scene = render::buildKn5Scene(*parsed.file, bytes, graphics, pos[1], skins);
        if (!scene.root) return 1;
        render::traverseWorldMatrices(*scene.root);
        core::vec3f lo, hi;
        bool any = false;
        bounds(*scene.root, lo, hi, scene.root->matrixWS, any);
        const core::vec3f c{(lo.x + hi.x) * 0.5f, (lo.y + hi.y) * 0.5f, (lo.z + hi.z) * 0.5f};
        const float r = std::sqrt((hi.x - lo.x) * (hi.x - lo.x) + (hi.y - lo.y) * (hi.y - lo.y) + (hi.z - lo.z) * (hi.z - lo.z)) * 0.5f;
        gfx::Camera cam;
        cam.fov = 40.0f;
        cam.nearPlane = std::max(0.05f, r * 0.01f);
        cam.farPlane = r * 10.0f + 10.0f;
        const core::vec3f eye{c.x + r * 1.6f, c.y + r * 0.9f, c.z + r * 1.6f};
        // The camera's world matrix is the view's inverse.
        cam.matrix = gfx::inverseRigid(gfx::createLookAt(eye, c, {0, 1, 0}));
        render::BoundingFrustum frustum;
        render::CameraLod lod{eye, cam.fov, 1.0f, &frustum};

        SDL_GPUCommandBuffer* cmd = SDL_AcquireGPUCommandBuffer(dev);
        kgl::kglBeginFrame(cmd, target, W, H);
        graphics.beginScene();
        render::renderCamera(graphics, cam.getPerspectiveMatrix(static_cast<float>(W) / static_cast<float>(H)),
                             cam.getViewMatrix(), false, frustum);
        const float grey[4] = {0.25f, 0.25f, 0.25f, 1.0f};
        graphics.clearRenderTarget(grey);
        graphics.clearRenderTargetDepth(1.0f);
        render::MaterialFilter materials;
        render::CameraMeshFilter opaque(&lod, render::Opaque, 0x7fffffff);
        graphics.setDepthMode(render::eDepthNormal);
        scene.root->render({&graphics, &materials, &opaque});
        render::CameraMeshFilter transparent(&lod, render::Transparent, 0x7fffffff);
        graphics.setDepthMode(render::eDepthNoWrite);
        scene.root->render({&graphics, &materials, &transparent});
        graphics.setDepthMode(render::eDepthNormal);
        kgl::kglEndFrame();

        SDL_GPUTransferBufferCreateInfo tbi{SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD, W * H * 4, 0};
        SDL_GPUTransferBuffer* tb = SDL_CreateGPUTransferBuffer(dev, &tbi);
        SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(cmd);
        SDL_GPUTextureRegion src{};
        src.texture = target;
        src.w = W;
        src.h = H;
        src.d = 1;
        SDL_GPUTextureTransferInfo dst{};
        dst.transfer_buffer = tb;
        SDL_DownloadFromGPUTexture(copy, &src, &dst);
        SDL_EndGPUCopyPass(copy);
        SDL_GPUFence* fence = SDL_SubmitGPUCommandBufferAndAcquireFence(cmd);
        SDL_WaitForGPUFences(dev, true, &fence, 1);
        SDL_ReleaseGPUFence(dev, fence);
        std::vector<std::uint8_t> pixels(W * H * 4);
        std::memcpy(pixels.data(), SDL_MapGPUTransferBuffer(dev, tb, false), pixels.size());
        SDL_UnmapGPUTransferBuffer(dev, tb);
        SDL_ReleaseGPUTransferBuffer(dev, tb);
        int skinned = 0, bones = 0;
        countSkinned(*scene.root, skinned, bones);
        std::printf("scene_probe: %zu materials, %zu textures, %d texture errors, %d skinned meshes (%d bones)\n",
                    scene.materials.size(), scene.textures.size(), scene.textureErrors, skinned, bones);
        if (!writeBmp(pos[2].c_str(), pixels, W, H)) return 1;
    }
    kgl::kglShutdown();
    SDL_ReleaseGPUTexture(dev, target);
    SDL_DestroyGPUDevice(dev);
    return 0;
}
