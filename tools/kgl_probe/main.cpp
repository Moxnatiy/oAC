// kgl_probe: kgl (src/kgl) end to end on the original's own GL and
// GLTextured shaders (system/shaders/win), into a 64×64 offscreen target
// read back: a quad in the GL shader's vertex colour (MeshVertex: the colour
// in NORMAL.xyz and TANGENT.x, as the translated program reads it), then a
// GLTextured quad with a 2×2 texture through a point sampler, blended with
// blend state 1. Every pixel checked against the expected bytes.
//
//   kgl_probe <install root>

#include "kgl/kgl.h"

#include <SDL3/SDL.h>

#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

using namespace oac::kgl;

namespace {

// MeshVertex (acs.pdb): pos, normal, texCoord, tangent — 44 bytes.
struct MeshVertex {
    float pos[3], normal[3], uv[2], tangent[3];
};

MeshVertex v(float x, float y, float u, float w, const float c[4]) {
    return {{x, y, 0.5f}, {c[0], c[1], c[2]}, {u, w}, {c[3], 0.0f, 0.0f}};
}

// A quad from (x0, y0) to (x1, y1) at depth z, as two triangles.
void quad(MeshVertex* out, float x0, float y0, float x1, float y1, float z, const float c[4]) {
    const MeshVertex a = v(x0, y0, 0, 0, c), b = v(x1, y0, 1, 0, c), d = v(x0, y1, 0, 1, c), e = v(x1, y1, 1, 1, c);
    out[0] = a;
    out[1] = b;
    out[2] = d;
    out[3] = b;
    out[4] = e;
    out[5] = d;
    for (int i = 0; i < 6; ++i) out[i].pos[2] = z;
}

std::uint8_t unorm(float f) { return static_cast<std::uint8_t>(std::lround(std::fmin(std::fmax(f, 0.0f), 1.0f) * 255.0f)); }

} // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        std::fprintf(stderr, "usage: kgl_probe <install root>\n");
        return 2;
    }
    const std::filesystem::path shaders = std::filesystem::path(argv[1]) / "system" / "shaders" / "win";
    if (!SDL_Init(SDL_INIT_VIDEO)) return 1;
    SDL_GPUDevice* dev = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_MSL, false, nullptr);
    if (dev == nullptr) {
        std::fprintf(stderr, "device: %s\n", SDL_GetError());
        return 1;
    }
    const std::uint32_t W = 64, H = 64;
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
    if (target == nullptr || !kglInit(dev, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, 1, &error)) {
        std::fprintf(stderr, "init: %s %s\n", error.c_str(), SDL_GetError());
        return 1;
    }

    KGLShader* gl = kglCreateShader(shaders / "GL");
    KGLShader* glt = kglCreateShader(shaders / "GLTextured");
    std::printf("GL: ilType %d, %u vars, %u cbuffers; GLTextured: %u textures\n", kglShaderGetParam(gl, 1), kglShaderGetVarsCount(gl),
                kglShaderGetCBuffersCount(gl), kglShaderGetTexturesCount(glt));
    for (unsigned i = 0; i < kglShaderGetCBuffersCount(gl); ++i) {
        const ShaderCBufferDesc d = kglShaderGetCBufferDescAtIndex(gl, i);
        std::printf("  cbuffer %s slot %u size %u\n", d.name.c_str(), d.slot, d.size);
    }
    // Identity world, view and projection: cb0 = view (4 rows) then
    // projection (4 rows), cb1 = world.
    float cam[32] = {}, world[16] = {};
    for (int i = 0; i < 4; ++i) {
        cam[i * 4 + i] = 1.0f;
        cam[16 + i * 4 + i] = 1.0f;
        world[i * 4 + i] = 1.0f;
    }
    KGLCBuffer* cb0 = kglCreateCBuffer(sizeof cam);
    KGLCBuffer* cb1 = kglCreateCBuffer(sizeof world);
    kglCBufferMap(cb0, cam, sizeof cam);
    kglCBufferMap(cb1, world, sizeof world);

    // The left half: GL, colour (0.25, 0.5, 0.75, 1).
    const float c1[4] = {0.25f, 0.5f, 0.75f, 1.0f};
    // The right half: GLTextured over it at alpha 0.5, white vertex colour.
    const float c2[4] = {1.0f, 1.0f, 1.0f, 0.5f};
    const MeshVertex quads[12] = {
        v(-1, 1, 0, 0, c1), v(0, 1, 0, 0, c1), v(-1, -1, 0, 0, c1), v(0, 1, 0, 0, c1), v(0, -1, 0, 0, c1), v(-1, -1, 0, 0, c1),
        v(0, 1, 0, 0, c2), v(1, 1, 1, 0, c2), v(0, -1, 0, 1, c2), v(1, 1, 1, 0, c2), v(1, -1, 1, 1, c2), v(0, -1, 0, 1, c2),
    };
    KGLVertexBuffer* vb = kglCreateDynamicVertexBuffer(sizeof quads, sizeof(MeshVertex), nullptr);
    // A 2×2 texture: red, green / blue, white.
    const std::uint8_t px[16] = {255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255, 255, 255, 255, 255};
    KGLTexture* tex = kglCreateTextureFromBufferWithFormat(px, 1, 2, 2);
    KGLSampler* point = kglCreateSampler(2, 1, 1, 0.0f);

    SDL_GPUCommandBuffer* cmd = SDL_AcquireGPUCommandBuffer(dev);
    kglBeginFrame(cmd, target, W, H);
    const float clear[4] = {0, 0, 0, 1};
    kglClearColor(clear);
    kglClearDepth(1.0f);
    kglSetDefaultState();
    kglSetDepthState(2);
    kglSetViewport(0, 0, static_cast<float>(W), static_cast<float>(H));
    kglCBufferBind(cb0, 0);
    kglCBufferBind(cb1, 1);
    kglVertexBufferMap(vb, quads, sizeof quads);
    kglSetVertexBuffer(vb);
    kglSetShader(gl);
    kglDraw(6, 0);
    kglSetShader(glt);
    kglSetBlendState(1);
    kglSetTexture(0, tex);
    kglSetSamplerPS(point, 0);
    kglDraw(6, 6);
    kglEndFrame();

    // Read the target back.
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

    // Expected: left GL colour; right, each texel quadrant blended at 0.5
    // over black (blend 1: SRC_ALPHA, INV_SRC_ALPHA; alpha ONE, ONE, MAX).
    int bad = 0;
    for (std::uint32_t y = 0; y < H; ++y) {
        for (std::uint32_t x = 0; x < W; ++x) {
            float e[4];
            if (x < W / 2) {
                for (int k = 0; k < 4; ++k) e[k] = c1[k];
            } else {
                const int tx = x < W * 3 / 4 ? 0 : 1, ty = y < H / 2 ? 0 : 1;
                const std::uint8_t* t = px + (ty * 2 + tx) * 4;
                const float a = 0.5f * (t[3] / 255.0f);
                for (int k = 0; k < 3; ++k) e[k] = (t[k] / 255.0f) * a;
                e[3] = std::fmax(a, 1.0f);
            }
            const std::uint8_t* p = &pixels[(y * W + x) * 4];
            for (int k = 0; k < 4; ++k) {
                if (std::abs(static_cast<int>(p[k]) - static_cast<int>(unorm(e[k]))) > 1) {
                    if (bad++ < 5) std::printf("pixel (%u, %u) channel %d: %d, expected %d\n", x, y, k, p[k], unorm(e[k]));
                }
            }
        }
    }
    std::printf("kgl_probe: %d of %u pixel channels differ by more than 1/255\n", bad, W * H * 4);

    // A second frame through render targets: a 4× multisampled target
    // cleared blue, the GL quad on its left half, resolved into a
    // single-sampled target, that target as a texture (kglCreateTextureFromRT)
    // drawn over the whole screen with GLTextured.
    KGLRenderTarget* msaa = kglCreateRenderTarget(32, 32, 0, 4, 1);
    KGLRenderTarget* resolved = kglCreateRenderTarget(32, 32, 0, 1, 1);
    KGLTexture* fromRT = kglCreateTextureFromRT(resolved);
    const float blue[4] = {0, 0, 1, 1};
    const MeshVertex full[6] = {v(-1, 1, 0, 0, c2), v(1, 1, 1, 0, c2), v(-1, -1, 0, 1, c2), v(1, 1, 1, 0, c2), v(1, -1, 1, 1, c2), v(-1, -1, 0, 1, c2)};
    KGLVertexBuffer* vbFull = kglCreateVertexBuffer(sizeof full, sizeof(MeshVertex), full);
    cmd = SDL_AcquireGPUCommandBuffer(dev);
    kglBeginFrame(cmd, target, W, H);
    kglSetRenderTargets(msaa, nullptr);
    kglRenderTargetClear(msaa, blue, 1.0f);
    kglSetViewport(0, 0, 32, 32);
    kglSetBlendState(0);
    kglSetShader(gl);
    kglSetVertexBuffer(vb);
    kglDraw(6, 0);
    kglResolveRenderTarget(msaa, resolved, 0);
    kglSetRenderTargets(kglGetScreenRenderTarget(), kglGetScreenDepthTarget());
    kglSetViewport(0, 0, static_cast<float>(W), static_cast<float>(H));
    kglClearColor(clear);
    kglSetShader(glt);
    kglSetTexture(0, fromRT);
    kglSetVertexBuffer(vbFull);
    kglDraw(6, 0);
    kglEndFrame();
    copy = SDL_BeginGPUCopyPass(cmd);
    SDL_DownloadFromGPUTexture(copy, &src, &dst);
    SDL_EndGPUCopyPass(copy);
    fence = SDL_SubmitGPUCommandBufferAndAcquireFence(cmd);
    SDL_WaitForGPUFences(dev, true, &fence, 1);
    SDL_ReleaseGPUFence(dev, fence);
    std::memcpy(pixels.data(), SDL_MapGPUTransferBuffer(dev, tb, false), pixels.size());
    SDL_UnmapGPUTransferBuffer(dev, tb);
    int bad2 = 0;
    for (std::uint32_t y = 0; y < H; ++y) {
        for (std::uint32_t x = 0; x < W; ++x) {
            // Blend 0 is off: the texture's colour times (1, 1, 1, 0.5).
            const float* e = x < W / 2 ? c1 : blue;
            const std::uint8_t* p = &pixels[(y * W + x) * 4];
            for (int k = 0; k < 4; ++k) {
                const float want = e[k] * (k == 3 ? 0.5f : 1.0f);
                if (std::abs(static_cast<int>(p[k]) - static_cast<int>(unorm(want))) > 1) {
                    if (bad2++ < 5) std::printf("RT pixel (%u, %u) channel %d: %d, expected %d\n", x, y, k, p[k], unorm(want));
                }
            }
        }
    }
    std::printf("kgl_probe: render targets: %d of %u pixel channels differ by more than 1/255\n", bad2, W * H * 4);
    bad += bad2;

    // A third frame: a colour target with a depth target of its own
    // (kglCreateRenderTargetDepth: D32_FLOAT), both cleared (depth 1), depth
    // state 0 (test and write, LESS): the GL quad over the whole target at
    // z 0.5, a red one at z 0.75 (behind: hidden), a green one on the right
    // half at z 0.25 (in front); then the target on the screen through
    // GLTextured with depth state 2 (off).
    KGLRenderTarget* color = kglCreateRenderTarget(32, 32, 0, 1, 1);
    KGLRenderTarget* depth = kglCreateRenderTargetDepth(32, 32, 1, 1);
    KGLTexture* colorTex = kglCreateTextureFromRT(color);
    const float red[4] = {1, 0, 0, 1}, green[4] = {0, 1, 0, 1}, black[4] = {0, 0, 0, 1};
    MeshVertex layered[18];
    quad(layered, -1, 1, 1, -1, 0.5f, c1);
    quad(layered + 6, -1, 1, 1, -1, 0.75f, red);
    quad(layered + 12, 0, 1, 1, -1, 0.25f, green);
    KGLVertexBuffer* vbLayered = kglCreateVertexBuffer(sizeof layered, sizeof(MeshVertex), layered);
    cmd = SDL_AcquireGPUCommandBuffer(dev);
    kglBeginFrame(cmd, target, W, H);
    kglSetRenderTargets(color, depth);
    kglRenderTargetClear(color, black, 1.0f);
    kglRenderTargetClear(depth, black, 1.0f);
    kglSetViewport(0, 0, 32, 32);
    kglSetBlendState(0);
    kglSetDepthState(0);
    kglSetShader(gl);
    kglSetVertexBuffer(vbLayered);
    kglDraw(18, 0);
    kglSetRenderTargets(kglGetScreenRenderTarget(), kglGetScreenDepthTarget());
    kglSetDepthState(2);
    kglSetViewport(0, 0, static_cast<float>(W), static_cast<float>(H));
    kglClearColor(clear);
    kglSetShader(glt);
    kglSetTexture(0, colorTex);
    kglSetVertexBuffer(vbFull);
    kglDraw(6, 0);
    kglEndFrame();
    copy = SDL_BeginGPUCopyPass(cmd);
    SDL_DownloadFromGPUTexture(copy, &src, &dst);
    SDL_EndGPUCopyPass(copy);
    fence = SDL_SubmitGPUCommandBufferAndAcquireFence(cmd);
    SDL_WaitForGPUFences(dev, true, &fence, 1);
    SDL_ReleaseGPUFence(dev, fence);
    std::memcpy(pixels.data(), SDL_MapGPUTransferBuffer(dev, tb, false), pixels.size());
    SDL_UnmapGPUTransferBuffer(dev, tb);
    int bad3 = 0;
    for (std::uint32_t y = 0; y < H; ++y) {
        for (std::uint32_t x = 0; x < W; ++x) {
            const float* e = x < W / 2 ? c1 : green;
            const std::uint8_t* p = &pixels[(y * W + x) * 4];
            for (int k = 0; k < 4; ++k) {
                const float want = e[k] * (k == 3 ? 0.5f : 1.0f);
                if (std::abs(static_cast<int>(p[k]) - static_cast<int>(unorm(want))) > 1) {
                    if (bad3++ < 5) std::printf("depth pixel (%u, %u) channel %d: %d, expected %d\n", x, y, k, p[k], unorm(want));
                }
            }
        }
    }
    std::printf("kgl_probe: depth target: %d of %u pixel channels differ by more than 1/255\n", bad3, W * H * 4);
    bad += bad3;

    // A fourth frame: blend state 2 (alpha to coverage, the kn5 materials
    // with alphaTested) on the one-sample screen, cleared black: the GL quad
    // with alpha 1 on the left half, alpha 0.25 on the right. A covered
    // pixel takes the quad's colour, an uncovered one keeps the clear.
    const float a1[4] = {0.25f, 0.5f, 0.75f, 1.0f}, aq[4] = {0.25f, 0.5f, 0.75f, 0.25f};
    MeshVertex a2c[12];
    quad(a2c, -1, 1, 0, -1, 0.5f, a1);
    quad(a2c + 6, 0, 1, 1, -1, 0.5f, aq);
    KGLVertexBuffer* vbA2c = kglCreateVertexBuffer(sizeof a2c, sizeof(MeshVertex), a2c);
    cmd = SDL_AcquireGPUCommandBuffer(dev);
    kglBeginFrame(cmd, target, W, H);
    kglSetViewport(0, 0, static_cast<float>(W), static_cast<float>(H));
    kglClearColor(clear);
    kglSetDepthState(2);
    kglSetBlendState(2);
    kglSetShader(gl);
    kglSetVertexBuffer(vbA2c);
    kglDraw(12, 0);
    kglSetBlendState(0);
    kglEndFrame();
    copy = SDL_BeginGPUCopyPass(cmd);
    SDL_DownloadFromGPUTexture(copy, &src, &dst);
    SDL_EndGPUCopyPass(copy);
    fence = SDL_SubmitGPUCommandBufferAndAcquireFence(cmd);
    SDL_WaitForGPUFences(dev, true, &fence, 1);
    SDL_ReleaseGPUFence(dev, fence);
    std::memcpy(pixels.data(), SDL_MapGPUTransferBuffer(dev, tb, false), pixels.size());
    SDL_UnmapGPUTransferBuffer(dev, tb);
    int coveredLeft = 0, coveredRight = 0;
    for (std::uint32_t y = 0; y < H; ++y)
        for (std::uint32_t x = 0; x < W; ++x)
            if (pixels[(y * W + x) * 4 + 2] != 0) ++(x < W / 2 ? coveredLeft : coveredRight);
    std::printf("kgl_probe: alpha to coverage, one sample: alpha 1 covers %d of %u pixels, alpha 0.25 %d of %u\n",
                coveredLeft, W * H / 2, coveredRight, W * H / 2);
    kglDestroyVertexBuffer(vbA2c);
    kglDestroyTexture(colorTex);
    kglDestroyRenderTarget(color);
    kglDestroyRenderTarget(depth);
    kglDestroyVertexBuffer(vbLayered);
    kglDestroyTexture(fromRT);
    kglDestroyRenderTarget(msaa);
    kglDestroyRenderTarget(resolved);
    kglDestroyVertexBuffer(vbFull);
    SDL_ReleaseGPUTransferBuffer(dev, tb);
    kglDestroyShader(gl);
    kglDestroyShader(glt);
    kglDestroyCBuffer(cb0);
    kglDestroyCBuffer(cb1);
    kglDestroyVertexBuffer(vb);
    kglDestroyTexture(tex);
    kglDestroySampler(point);
    kglShutdown();
    SDL_ReleaseGPUTexture(dev, target);
    SDL_DestroyGPUDevice(dev);
    return bad == 0 ? 0 : 1;
}
