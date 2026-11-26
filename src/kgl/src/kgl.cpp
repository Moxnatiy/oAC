#include "kgl/kgl.h"

#include "kgl/d3dx_mips.h"
#include "kgl/dxbc.h"
#include "kgl/image.h"
#include "kgl/msl.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <tuple>

namespace oac::kgl {

namespace {

// ---- the input layouts (getInputLayout 0x14001eb00) --------------------
struct LayoutElement {
    const char* semantic;
    std::uint32_t index;
    SDL_GPUVertexElementFormat format;
    std::uint32_t offset;
};
struct Layout {
    std::vector<LayoutElement> elements;
    std::uint32_t stride;
};

const Layout& layoutFor(int ilType) {
    // R32G32B32_FLOAT (6), R32G32_FLOAT (16), R32G32B32A32_FLOAT (2).
    static const Layout layouts[3] = {
        {{{"POSITION", 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, 0},
          {"NORMAL", 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, 12},
          {"TEXCOORD", 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, 24},
          {"TANGENT", 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, 32}},
         44},
        {{{"POSITION", 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, 0},
          {"NORMAL", 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, 12},
          {"TEXCOORD", 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, 24},
          {"TANGENT", 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, 32},
          {"TEXCOORD", 1, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, 44},
          {"TEXCOORD", 2, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, 60}},
         76},
        {{{"POSITION", 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, 0},
          {"COLOR", 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, 12},
          {"TEXCOORD", 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, 28}},
         36},
    };
    return layouts[std::clamp(ilType, 0, 2)];
}

// ---- the fixed states (initBlendStates, initDX11, initCullStates) -----
struct BlendState {
    bool enable;
    SDL_GPUBlendOp alphaOp;
    SDL_GPUColorComponentFlags writeMask;
    bool alphaToCoverage;
};
// Colour: SRC_ALPHA, INV_SRC_ALPHA, ADD; alpha: ONE, ONE, op.
constexpr SDL_GPUColorComponentFlags kRGBA = SDL_GPU_COLORCOMPONENT_R | SDL_GPU_COLORCOMPONENT_G | SDL_GPU_COLORCOMPONENT_B | SDL_GPU_COLORCOMPONENT_A;
const BlendState kBlend[4] = {
    {false, SDL_GPU_BLENDOP_ADD, kRGBA, false},
    {true, SDL_GPU_BLENDOP_MAX, kRGBA, false},
    {false, SDL_GPU_BLENDOP_MAX, kRGBA, true},
    {true, SDL_GPU_BLENDOP_MAX, 0, false},
};
struct DepthState {
    bool test, write;
    SDL_GPUCompareOp op;
};
const DepthState kDepth[4] = {
    {true, true, SDL_GPU_COMPAREOP_LESS},
    {true, false, SDL_GPU_COMPAREOP_LESS_OR_EQUAL},
    {false, false, SDL_GPU_COMPAREOP_ALWAYS},
    {true, true, SDL_GPU_COMPAREOP_LESS_OR_EQUAL},
};
struct CullState {
    SDL_GPUFillMode fill;
    SDL_GPUCullMode cull;
    float depthBias, biasClamp;
};
const CullState kCull[6] = {
    {SDL_GPU_FILLMODE_FILL, SDL_GPU_CULLMODE_FRONT, 0.0f, 0.0f},
    {SDL_GPU_FILLMODE_FILL, SDL_GPU_CULLMODE_BACK, 0.0f, 0.0f},
    {SDL_GPU_FILLMODE_FILL, SDL_GPU_CULLMODE_NONE, 0.0f, 0.0f},
    {SDL_GPU_FILLMODE_FILL, SDL_GPU_CULLMODE_NONE, -100.0f, 0.100000001f}, // −100, clamp 0x3dcccccd
    {SDL_GPU_FILLMODE_LINE, SDL_GPU_CULLMODE_NONE, 0.0f, 0.0f},
    {SDL_GPU_FILLMODE_FILL, SDL_GPU_CULLMODE_FRONT, 0.0f, 0.0f},
};

SDL_GPUPrimitiveType primitive(unsigned t) {
    switch (t) {
    case 1: return SDL_GPU_PRIMITIVETYPE_LINELIST;
    case 2: return SDL_GPU_PRIMITIVETYPE_LINESTRIP;
    case 3: return SDL_GPU_PRIMITIVETYPE_TRIANGLESTRIP;
    default: return SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    }
}

} // namespace

// ---- the objects ------------------------------------------------------
struct KGLShader {
    std::string fileName;
    bool isAlphaTested = false; // 0x18
    int ilType = 0;             // 0x1c
    std::vector<ShaderVarDesc> vars;
    std::vector<ShaderTextureDesc> textures;
    std::vector<ShaderCBufferDesc> cBuffers;
    msl::Translation vsT, psT;
    SDL_GPUShader* vs = nullptr;
    SDL_GPUShader* ps = nullptr;
    // The vertex program's [[attribute(k)]] in the layout: the element, or
    // null when the layout lacks the semantic.
    std::vector<const LayoutElement*> attributes;
    bool layoutComplete = true;
};

struct KGLCBuffer {
    std::vector<std::uint8_t> data; // the buffer's contents (UpdateSubresource)
};

struct KGLTexture {
    SDL_GPUTexture* texture = nullptr;
    unsigned width = 0, height = 0;
    SDL_GPUTextureFormat format = SDL_GPU_TEXTUREFORMAT_INVALID;
    bool cube = false;
    int fileFormat = -1;
    std::string fileName;
    bool ownsView = true; // ownsShaderResourceView (0x38)
};

struct KGLSampler {
    SDL_GPUSampler* sampler = nullptr;
    bool comparison = false;
};

struct KGLVertexBuffer {
    SDL_GPUBuffer* buffer = nullptr;
    unsigned size = 0, stride = 0;
    bool dynamic = false;
};

struct KGLIndexBuffer {
    SDL_GPUBuffer* buffer = nullptr;
};

// KGLRenderTarget (acs.pdb, 0x30 bytes): a colour or a depth target with
// its shader view; the screen's two are ours too (the swapchain's texture
// changes every frame).
struct KGLRenderTarget {
    SDL_GPUTexture* texture = nullptr;
    SDL_GPUTextureFormat format = SDL_GPU_TEXTUREFORMAT_INVALID;
    bool depth = false;
    bool screen = false;
    unsigned width = 0, height = 0;
    int samples = 1;
    int mips = 1;
    // The array slice a view renders into (a cube map's face: the RTV's
    // FirstArraySlice); 0 for every other target.
    unsigned layer = 0;
};

// KGLCubeMap (acs.pdb, 0x58): size 0x0, mips 0x4, txDepth 0x8,
// dsvDepthSingle 0x10, txCube 0x18, rtvCubeSingle[6] 0x20, srvCube 0x50.
// The depth texture with its view is `depth`; the six RTVs are `faces`
// (views of `cube`, one array slice each); the SRV is `cube` itself.
struct KGLCubeMap {
    unsigned size = 0, mips = 0;
    KGLRenderTarget depth;
    SDL_GPUTexture* cube = nullptr;
    KGLRenderTarget faces[6];
};

namespace {

struct PipelineKey {
    const KGLShader* shader;
    unsigned blend, depth, cull, prim;
    SDL_GPUTextureFormat color, depthFormat;
    int samples;
    bool operator<(const PipelineKey& o) const {
        return std::tie(shader, blend, depth, cull, prim, color, depthFormat, samples) <
               std::tie(o.shader, o.blend, o.depth, o.cull, o.prim, o.color, o.depthFormat, o.samples);
    }
};

struct State {
    SDL_GPUDevice* device = nullptr;
    SDL_GPUTextureFormat screenFormat = SDL_GPU_TEXTUREFORMAT_INVALID;
    int aaSamples = 1;
    // The frame.
    SDL_GPUCommandBuffer* commands = nullptr;
    std::uint32_t width = 0, height = 0;
    SDL_GPURenderPass* pass = nullptr;
    // The screen's targets and the active ones (OMSetRenderTargets).
    KGLRenderTarget screenTarget, screenDepth;
    KGLRenderTarget* activeColor = nullptr;
    KGLRenderTarget* activeDepth = nullptr;
    bool targetsSet = false;
    // The bindings.
    KGLShader* shader = nullptr;
    KGLVertexBuffer* vb = nullptr;
    KGLIndexBuffer* ib = nullptr;
    unsigned prim = 0, blend = 0, depthState = 0, cull = 2;
    SDL_GPUViewport viewport{0, 0, 0, 0, 0, 1};
    bool viewportSet = false;
    std::array<KGLCBuffer*, 14> cbuffers{};
    std::array<SDL_GPUTexture*, 128> textures{}; // PSSetShaderResources: a texture's or a target's view
    std::array<KGLSampler*, 16> samplers{};
    // Resources of our own.
    std::map<PipelineKey, SDL_GPUGraphicsPipeline*> pipelines;
    SDL_GPUTexture* blackTexture = nullptr;
    SDL_GPUTexture* blackCube = nullptr;
    SDL_GPUTexture* blackDepth = nullptr;
    SDL_GPUSampler* pointSampler = nullptr;
    // A comparison sampler whose test never passes: with blackDepth it
    // stands in for a SampleCmp on a null view, which D3D11 answers with 0
    // whatever the reference (a depth-0 texel under the slot's own LESS
    // test would pass for a negative reference).
    SDL_GPUSampler* neverCompareSampler = nullptr;
    std::set<std::string> warned;
};

State g;

void warnOnce(const std::string& m) {
    if (g.warned.insert(m).second) std::printf("kgl: %s\n", m.c_str());
}

void endPass() {
    if (g.pass != nullptr) {
        SDL_EndGPURenderPass(g.pass);
        g.pass = nullptr;
    }
}

SDL_GPUTexture* makeTargetTexture(SDL_GPUTextureFormat format, bool depth, unsigned w, unsigned h, int samples, int mips) {
    SDL_GPUTextureCreateInfo t{};
    t.type = SDL_GPU_TEXTURETYPE_2D;
    t.format = format;
    // SDL_GPU cannot sample a multisampled texture: it is resolved first.
    t.usage = (depth ? SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET : SDL_GPU_TEXTUREUSAGE_COLOR_TARGET) |
              (samples > 1 ? 0 : SDL_GPU_TEXTUREUSAGE_SAMPLER);
    t.width = std::max(1u, w);
    t.height = std::max(1u, h);
    t.layer_count_or_depth = 1;
    t.num_levels = static_cast<Uint32>(std::max(1, mips));
    t.sample_count = samples >= 8 ? SDL_GPU_SAMPLECOUNT_8 : samples >= 4 ? SDL_GPU_SAMPLECOUNT_4 : samples >= 2 ? SDL_GPU_SAMPLECOUNT_2 : SDL_GPU_SAMPLECOUNT_1;
    return SDL_CreateGPUTexture(g.device, &t);
}

// The screen's depth buffer at the frame's size (createDepthBuffer
// 0x14001acc0: D32_FLOAT; its sample count is not followed — 1).
bool ensureDepth() {
    KGLRenderTarget& d = g.screenDepth;
    if (d.texture != nullptr && d.width == g.width && d.height == g.height) return true;
    endPass();
    if (d.texture != nullptr) SDL_ReleaseGPUTexture(g.device, d.texture);
    d.texture = makeTargetTexture(SDL_GPU_TEXTUREFORMAT_D32_FLOAT, true, g.width, g.height, 1, 1);
    d.width = g.width;
    d.height = g.height;
    return d.texture != nullptr;
}

SDL_GPUTexture* textureOf(const KGLRenderTarget* rt) { return rt == nullptr ? nullptr : rt->texture; }

// A render pass on the given targets; `color`/`depth` clear values when
// clearing (kglClearColor, kglClearDepth, kglRenderTargetClear).
SDL_GPURenderPass* beginOn(KGLRenderTarget* color, KGLRenderTarget* depth, const SDL_FColor* clearColor, const float* clearDepth,
                           SDL_GPUTexture* resolveInto = nullptr) {
    SDL_GPUColorTargetInfo c{};
    SDL_GPUDepthStencilTargetInfo d{};
    if (textureOf(color) != nullptr) {
        c.texture = color->texture;
        c.layer_or_depth_plane = color->layer;
        c.load_op = clearColor != nullptr ? SDL_GPU_LOADOP_CLEAR : SDL_GPU_LOADOP_LOAD;
        if (clearColor != nullptr) c.clear_color = *clearColor;
        c.store_op = resolveInto != nullptr ? SDL_GPU_STOREOP_RESOLVE_AND_STORE : SDL_GPU_STOREOP_STORE;
        c.resolve_texture = resolveInto;
    }
    if (textureOf(depth) != nullptr) {
        d.texture = depth->texture;
        d.load_op = clearDepth != nullptr ? SDL_GPU_LOADOP_CLEAR : SDL_GPU_LOADOP_LOAD;
        d.clear_depth = clearDepth != nullptr ? *clearDepth : 1.0f;
        d.store_op = SDL_GPU_STOREOP_STORE;
        d.stencil_load_op = SDL_GPU_LOADOP_DONT_CARE;
        d.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;
    }
    return SDL_BeginGPURenderPass(g.commands, c.texture != nullptr ? &c : nullptr, c.texture != nullptr ? 1 : 0,
                                  d.texture != nullptr ? &d : nullptr);
}

bool ensurePass() {
    if (g.pass != nullptr) return true;
    if (g.commands == nullptr) return false;
    if (textureOf(g.activeColor) == nullptr && textureOf(g.activeDepth) == nullptr) return false;
    g.pass = beginOn(g.activeColor, g.activeDepth, nullptr, nullptr);
    if (g.pass == nullptr) return false;
    if (g.viewportSet) SDL_SetGPUViewport(g.pass, &g.viewport);
    return true;
}

// A clear is a pass of its own on that target (the next draws load it).
void clearTarget(KGLRenderTarget* color, KGLRenderTarget* depth, const float* rgba, const float* depthValue) {
    if (g.commands == nullptr) return;
    endPass();
    SDL_FColor c{};
    if (rgba != nullptr) c = SDL_FColor{rgba[0], rgba[1], rgba[2], rgba[3]};
    SDL_GPURenderPass* p = beginOn(rgba != nullptr ? color : nullptr, depthValue != nullptr ? depth : nullptr,
                                   rgba != nullptr ? &c : nullptr, depthValue);
    if (p != nullptr) SDL_EndGPURenderPass(p);
}

// Bytes into a GPU buffer, inside the frame's command buffer when there is
// one (between render passes), else through a command buffer of its own.
void uploadBuffer(SDL_GPUBuffer* buffer, std::uint32_t offset, const void* data, std::uint32_t size, bool cycle) {
    if (size == 0) return;
    SDL_GPUTransferBufferCreateInfo ti{};
    ti.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
    ti.size = size;
    SDL_GPUTransferBuffer* tb = SDL_CreateGPUTransferBuffer(g.device, &ti);
    if (tb == nullptr) return;
    void* p = SDL_MapGPUTransferBuffer(g.device, tb, false);
    std::memcpy(p, data, size);
    SDL_UnmapGPUTransferBuffer(g.device, tb);
    SDL_GPUCommandBuffer* cmd = g.commands;
    const bool own = cmd == nullptr;
    if (own) cmd = SDL_AcquireGPUCommandBuffer(g.device);
    else endPass();
    SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(cmd);
    SDL_GPUTransferBufferLocation src{tb, 0};
    SDL_GPUBufferRegion dst{buffer, offset, size};
    SDL_UploadToGPUBuffer(copy, &src, &dst, cycle);
    SDL_EndGPUCopyPass(copy);
    if (own) SDL_SubmitGPUCommandBuffer(cmd);
    SDL_ReleaseGPUTransferBuffer(g.device, tb);
}

SDL_GPUTexture* makeTexture(const Image& img) {
    SDL_GPUTextureCreateInfo t{};
    t.type = img.cube ? SDL_GPU_TEXTURETYPE_CUBE : SDL_GPU_TEXTURETYPE_2D;
    t.format = img.format;
    t.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER | (img.generateMips ? SDL_GPU_TEXTUREUSAGE_COLOR_TARGET : 0);
    t.width = img.width;
    t.height = img.height;
    t.layer_count_or_depth = img.cube ? 6 : 1;
    std::uint32_t levels = img.levelCount;
    if (img.generateMips) {
        levels = 1;
        for (std::uint32_t s = std::max(img.width, img.height); s > 1; s /= 2) ++levels;
    }
    t.num_levels = levels;
    SDL_GPUTexture* tex = SDL_CreateGPUTexture(g.device, &t);
    if (tex == nullptr) return nullptr;
    SDL_GPUCommandBuffer* cmd = SDL_AcquireGPUCommandBuffer(g.device);
    SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(cmd);
    std::vector<SDL_GPUTransferBuffer*> transfers;
    const int faces = img.cube ? 6 : 1;
    for (int f = 0; f < faces; ++f) {
        std::uint32_t w = img.width, h = img.height;
        for (std::uint32_t l = 0; l < img.levelCount; ++l) {
            const std::vector<std::uint8_t>& bytes = img.levels[static_cast<std::size_t>(f) * img.levelCount + l];
            SDL_GPUTransferBufferCreateInfo ti{SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, static_cast<Uint32>(bytes.size()), 0};
            SDL_GPUTransferBuffer* tb = SDL_CreateGPUTransferBuffer(g.device, &ti);
            std::memcpy(SDL_MapGPUTransferBuffer(g.device, tb, false), bytes.data(), bytes.size());
            SDL_UnmapGPUTransferBuffer(g.device, tb);
            SDL_GPUTextureTransferInfo src{};
            src.transfer_buffer = tb;
            SDL_GPUTextureRegion dst{};
            dst.texture = tex;
            dst.mip_level = l;
            dst.layer = static_cast<Uint32>(f);
            dst.w = w;
            dst.h = h;
            dst.d = 1;
            SDL_UploadToGPUTexture(copy, &src, &dst, false);
            transfers.push_back(tb);
            w = std::max<std::uint32_t>(1, w / 2);
            h = std::max<std::uint32_t>(1, h / 2);
        }
    }
    SDL_EndGPUCopyPass(copy);
    if (img.generateMips && levels > 1) SDL_GenerateMipmapsForGPUTexture(cmd, tex);
    SDL_SubmitGPUCommandBuffer(cmd);
    for (SDL_GPUTransferBuffer* tb : transfers) SDL_ReleaseGPUTransferBuffer(g.device, tb);
    return tex;
}

SDL_GPUTexture* blackOf(SDL_GPUTextureType type, SDL_GPUTextureFormat format, SDL_GPUTextureUsageFlags usage) {
    SDL_GPUTextureCreateInfo t{};
    t.type = type;
    t.format = format;
    t.usage = usage;
    t.width = 1;
    t.height = 1;
    t.layer_count_or_depth = type == SDL_GPU_TEXTURETYPE_CUBE ? 6 : 1;
    t.num_levels = 1;
    SDL_GPUTexture* tex = SDL_CreateGPUTexture(g.device, &t);
    if (tex == nullptr || format == SDL_GPU_TEXTUREFORMAT_D32_FLOAT) return tex;
    Image img;
    img.format = format;
    img.width = img.height = 1;
    img.levelCount = 1;
    img.cube = type == SDL_GPU_TEXTURETYPE_CUBE;
    for (int f = 0; f < (img.cube ? 6 : 1); ++f) img.levels.push_back(std::vector<std::uint8_t>(4, 0));
    SDL_ReleaseGPUTexture(g.device, tex);
    return makeTexture(img);
}

// One read of the whole file (core/file.h's way; kgl does not depend on
// core).
std::optional<std::vector<std::uint8_t>> readAll(const std::filesystem::path& p) {
    std::ifstream f(p, std::ios::binary | std::ios::ate);
    if (!f) return std::nullopt;
    const std::streamoff size = f.tellg();
    if (size < 0) return std::nullopt;
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size));
    f.seekg(0);
    if (size > 0 && !f.read(reinterpret_cast<char*>(bytes.data()), size)) return std::nullopt;
    return bytes;
}

// Reads the reflection of one program into the shader's lists, as
// KGLShader::reflectVars (0x14001f5f0) does.
void reflect(KGLShader& s, const dxbc::Shader& d) {
    if (!d.reflection) return;
    for (const dxbc::Binding& b : d.reflection->bindings) {
        if (b.type == 0) { // a constant buffer: addCBuffer(name, size, slot) when new
            for (const dxbc::ConstantBuffer& cb : d.reflection->constantBuffers) {
                if (cb.name != b.name) continue;
                const bool known = std::any_of(s.cBuffers.begin(), s.cBuffers.end(), [&](const auto& c) { return c.name == cb.name; });
                if (!known) s.cBuffers.push_back({cb.name, cb.size, b.bindPoint});
                for (const dxbc::Variable& v : cb.variables) {
                    const bool vknown = std::any_of(s.vars.begin(), s.vars.end(), [&](const auto& x) { return x.name == v.name; });
                    if (!vknown) s.vars.push_back({v.name, cb.name, b.bindPoint, v.size, v.offset});
                }
            }
        } else if (b.type == 2 && b.bindPoint - 6u > 13u) {
            s.textures.push_back({b.name, static_cast<int>(b.bindPoint)});
        }
    }
}

SDL_GPUShader* compile(const msl::Translation& t, SDL_GPUShaderStage stage, const std::string& what) {
    SDL_GPUShaderCreateInfo info{};
    info.code = reinterpret_cast<const Uint8*>(t.source.c_str());
    info.code_size = t.source.size();
    info.entrypoint = t.entry.c_str();
    info.format = SDL_GPU_SHADERFORMAT_MSL;
    info.stage = stage;
    info.num_samplers = static_cast<Uint32>(t.samplerPairs.size());
    info.num_uniform_buffers = t.constantBuffers.empty() ? 0u : 1u;
    SDL_GPUShader* sh = SDL_CreateGPUShader(g.device, &info);
    if (sh == nullptr) std::printf("ERROR: kgl cannot compile %s: %s\n", what.c_str(), SDL_GetError());
    return sh;
}

SDL_GPUGraphicsPipeline* pipelineFor(KGLShader* s) {
    const SDL_GPUTextureFormat colorFormat = textureOf(g.activeColor) != nullptr ? g.activeColor->format : SDL_GPU_TEXTUREFORMAT_INVALID;
    const SDL_GPUTextureFormat depthFormat = textureOf(g.activeDepth) != nullptr ? g.activeDepth->format : SDL_GPU_TEXTUREFORMAT_INVALID;
    const int samples = textureOf(g.activeColor) != nullptr ? g.activeColor->samples : (g.activeDepth != nullptr ? g.activeDepth->samples : 1);
    const PipelineKey key{s, g.blend, g.depthState, g.cull, g.prim, colorFormat, depthFormat, samples};
    const auto it = g.pipelines.find(key);
    if (it != g.pipelines.end()) return it->second;
    const Layout& layout = layoutFor(s->ilType);
    SDL_GPUVertexBufferDescription vbd{0, layout.stride, SDL_GPU_VERTEXINPUTRATE_VERTEX, 0};
    std::vector<SDL_GPUVertexAttribute> attrs;
    for (std::size_t k = 0; k < s->attributes.size(); ++k) {
        if (s->attributes[k] == nullptr) continue;
        attrs.push_back({static_cast<Uint32>(k), 0, s->attributes[k]->format, s->attributes[k]->offset});
    }
    SDL_GPUGraphicsPipelineCreateInfo info{};
    info.vertex_shader = s->vs;
    info.fragment_shader = s->ps;
    info.vertex_input_state.vertex_buffer_descriptions = &vbd;
    info.vertex_input_state.num_vertex_buffers = 1;
    info.vertex_input_state.vertex_attributes = attrs.data();
    info.vertex_input_state.num_vertex_attributes = static_cast<Uint32>(attrs.size());
    info.primitive_type = primitive(g.prim);
    const CullState& c = kCull[g.cull];
    info.rasterizer_state.fill_mode = c.fill;
    info.rasterizer_state.cull_mode = c.cull;
    info.rasterizer_state.front_face = SDL_GPU_FRONTFACE_CLOCKWISE; // FrontCounterClockwise 0
    info.rasterizer_state.enable_depth_bias = c.depthBias != 0.0f;
    info.rasterizer_state.depth_bias_constant_factor = c.depthBias;
    info.rasterizer_state.depth_bias_clamp = c.biasClamp;
    info.rasterizer_state.enable_depth_clip = true;
    const DepthState& d = kDepth[g.depthState];
    info.depth_stencil_state.enable_depth_test = d.test;
    info.depth_stencil_state.enable_depth_write = d.write;
    info.depth_stencil_state.compare_op = d.op;
    const BlendState& b = kBlend[g.blend];
    SDL_GPUColorTargetDescription color{};
    color.format = colorFormat;
    color.blend_state.enable_blend = b.enable;
    color.blend_state.src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA;
    color.blend_state.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
    color.blend_state.color_blend_op = SDL_GPU_BLENDOP_ADD;
    color.blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
    color.blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
    color.blend_state.alpha_blend_op = b.alphaOp;
    color.blend_state.color_write_mask = b.writeMask;
    color.blend_state.enable_color_write_mask = true;
    info.multisample_state.enable_alpha_to_coverage = b.alphaToCoverage;
    info.multisample_state.sample_count = samples >= 8 ? SDL_GPU_SAMPLECOUNT_8 : samples >= 4 ? SDL_GPU_SAMPLECOUNT_4
                                        : samples >= 2 ? SDL_GPU_SAMPLECOUNT_2 : SDL_GPU_SAMPLECOUNT_1;
    info.target_info.color_target_descriptions = colorFormat != SDL_GPU_TEXTUREFORMAT_INVALID ? &color : nullptr;
    info.target_info.num_color_targets = colorFormat != SDL_GPU_TEXTUREFORMAT_INVALID ? 1 : 0;
    info.target_info.has_depth_stencil_target = depthFormat != SDL_GPU_TEXTUREFORMAT_INVALID;
    info.target_info.depth_stencil_format = depthFormat;
    // A depth state with no depth target: the test cannot run.
    if (depthFormat == SDL_GPU_TEXTUREFORMAT_INVALID) {
        info.depth_stencil_state.enable_depth_test = false;
        info.depth_stencil_state.enable_depth_write = false;
    }
    SDL_GPUGraphicsPipeline* p = SDL_CreateGPUGraphicsPipeline(g.device, &info);
    if (p == nullptr) warnOnce("pipeline for " + s->fileName + ": " + SDL_GetError());
    g.pipelines[key] = p;
    return p;
}

// The uniform block a translated program reads: the bound constant
// buffers at their offsets.
void pushUniforms(const msl::Translation& t, bool vertex) {
    if (t.constantBuffers.empty()) return;
    std::vector<std::uint8_t> block(t.uniformBytes, 0);
    for (const msl::ConstantBufferSlot& c : t.constantBuffers) {
        const KGLCBuffer* cb = c.slot < g.cbuffers.size() ? g.cbuffers[c.slot] : nullptr;
        if (cb == nullptr) continue;
        std::memcpy(&block[c.offset], cb->data.data(), std::min<std::size_t>(cb->data.size(), c.vec4s * 16u));
    }
    if (vertex) SDL_PushGPUVertexUniformData(g.commands, 0, block.data(), static_cast<Uint32>(block.size()));
    else SDL_PushGPUFragmentUniformData(g.commands, 0, block.data(), static_cast<Uint32>(block.size()));
}

void bindSamplers(const msl::Translation& t, bool vertex) {
    if (t.samplerPairs.empty()) return;
    std::vector<SDL_GPUTextureSamplerBinding> b;
    for (const msl::SamplerPair& p : t.samplerPairs) {
        SDL_GPUTextureSamplerBinding x{};
        SDL_GPUTexture* tex = !vertex && p.texture < g.textures.size() ? g.textures[p.texture] : nullptr;
        const KGLSampler* smp = !vertex && p.sampler >= 0 && static_cast<std::size_t>(p.sampler) < g.samplers.size() ? g.samplers[static_cast<std::size_t>(p.sampler)] : nullptr;
        // A null view (nothing set at the slot) reads as 0 in D3D11, every
        // sample instruction included: black stand-ins, and for a
        // comparison the never-passing sampler.
        const bool compare = smp != nullptr && smp->comparison;
        x.texture = tex != nullptr ? tex : (p.dimension == 6 ? g.blackCube : (compare ? g.blackDepth : g.blackTexture));
        x.sampler = tex == nullptr && compare ? g.neverCompareSampler : (smp != nullptr ? smp->sampler : g.pointSampler);
        b.push_back(x);
    }
    if (vertex) SDL_BindGPUVertexSamplers(g.pass, 0, b.data(), static_cast<Uint32>(b.size()));
    else SDL_BindGPUFragmentSamplers(g.pass, 0, b.data(), static_cast<Uint32>(b.size()));
}

bool prepareDraw() {
    KGLShader* s = g.shader;
    if (s == nullptr || s->vs == nullptr || s->ps == nullptr) return false;
    if (!s->layoutComplete) {
        warnOnce("draw skipped: " + s->fileName + "'s inputs are not in its input layout (type " + std::to_string(s->ilType) + ")");
        return false;
    }
    if (!ensurePass()) return false;
    SDL_GPUGraphicsPipeline* p = pipelineFor(s);
    if (p == nullptr) return false;
    SDL_BindGPUGraphicsPipeline(g.pass, p);
    if (g.vb != nullptr) {
        SDL_GPUBufferBinding vb{g.vb->buffer, 0};
        SDL_BindGPUVertexBuffers(g.pass, 0, &vb, 1);
    }
    pushUniforms(s->vsT, true);
    pushUniforms(s->psT, false);
    bindSamplers(s->vsT, true);
    bindSamplers(s->psT, false);
    return true;
}

} // namespace

// ---- init and the frame -----------------------------------------------
bool kglInit(SDL_GPUDevice* device, SDL_GPUTextureFormat screenFormat, int aaSamples, std::string* error) {
    g = State{};
    g.device = device;
    g.screenFormat = screenFormat;
    g.aaSamples = aaSamples;
    g.blackTexture = blackOf(SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, SDL_GPU_TEXTUREUSAGE_SAMPLER);
    g.blackCube = blackOf(SDL_GPU_TEXTURETYPE_CUBE, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, SDL_GPU_TEXTUREUSAGE_SAMPLER);
    g.blackDepth = blackOf(SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREFORMAT_D32_FLOAT, SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET);
    SDL_GPUSamplerCreateInfo si{};
    si.min_filter = SDL_GPU_FILTER_NEAREST;
    si.mag_filter = SDL_GPU_FILTER_NEAREST;
    si.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_NEAREST;
    g.pointSampler = SDL_CreateGPUSampler(device, &si);
    si.enable_compare = true;
    si.compare_op = SDL_GPU_COMPAREOP_NEVER;
    g.neverCompareSampler = SDL_CreateGPUSampler(device, &si);
    if (g.blackTexture == nullptr || g.blackCube == nullptr || g.blackDepth == nullptr || g.pointSampler == nullptr ||
        g.neverCompareSampler == nullptr) {
        if (error) *error = std::string("kgl resources: ") + SDL_GetError();
        return false;
    }
    // initDX11 (0x14001a590): the back buffer's view as screenRenderTarget
    // (samples −1), the depth buffer as screenDepthTarget; both active.
    g.screenTarget.screen = true;
    g.screenTarget.format = screenFormat;
    g.screenTarget.samples = 1;
    g.screenDepth.screen = true;
    g.screenDepth.depth = true;
    g.screenDepth.format = SDL_GPU_TEXTUREFORMAT_D32_FLOAT;
    g.activeColor = &g.screenTarget;
    g.activeDepth = &g.screenDepth;
    return true;
}

void kglShutdown() {
    if (g.device == nullptr) return;
    for (auto& [k, p] : g.pipelines) {
        if (p != nullptr) SDL_ReleaseGPUGraphicsPipeline(g.device, p);
    }
    for (SDL_GPUTexture* t : {g.screenDepth.texture, g.blackTexture, g.blackCube, g.blackDepth}) {
        if (t != nullptr) SDL_ReleaseGPUTexture(g.device, t);
    }
    if (g.pointSampler != nullptr) SDL_ReleaseGPUSampler(g.device, g.pointSampler);
    if (g.neverCompareSampler != nullptr) SDL_ReleaseGPUSampler(g.device, g.neverCompareSampler);
    g = State{};
}

bool kglBeginFrame(SDL_GPUCommandBuffer* commands, SDL_GPUTexture* screen, std::uint32_t width, std::uint32_t height) {
    g.commands = commands;
    g.screenTarget.texture = screen;
    g.screenTarget.width = width;
    g.screenTarget.height = height;
    g.width = width;
    g.height = height;
    if (!g.viewportSet) g.viewport = {0, 0, static_cast<float>(width), static_cast<float>(height), 0, 1};
    return ensureDepth();
}

void kglEndFrame() {
    endPass();
    g.commands = nullptr;
    g.screenTarget.texture = nullptr; // the swapchain's texture is this frame's only
}

// ---- shaders ----------------------------------------------------------
KGLShader* kglCreateShader(const std::filesystem::path& name) {
    auto* s = new KGLShader;
    s->fileName = name.string();
    // loadShaderBinary (0x14001f0c0): the meta's ALPHATEST, PARTICLE, SKINNED.
    std::filesystem::path meta = name;
    meta += "_meta.ini";
    std::ifstream m(meta);
    if (!m) std::printf("ERROR: Cannot find shader meta %s\n", meta.string().c_str());
    std::string line;
    int alpha = 0, particle = 0, skinned = 0;
    while (std::getline(m, line)) {
        const auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        const std::string key = line.substr(0, eq);
        const int v = std::atoi(line.c_str() + eq + 1);
        if (key == "ALPHATEST") alpha = v;
        else if (key == "PARTICLE") particle = v;
        else if (key == "SKINNED") skinned = v;
    }
    s->isAlphaTested = alpha != 0;
    s->ilType = particle != 0 ? 2 : (skinned != 0 ? 1 : 0);
    for (int stage = 0; stage < 2; ++stage) {
        std::filesystem::path file = name;
        file += stage == 0 ? "_vs.fxo" : "_ps.fxo";
        const auto bytes = readAll(file);
        std::string why;
        auto parsed = bytes ? dxbc::parse(bytes->data(), bytes->size(), &why) : std::nullopt;
        auto t = parsed ? msl::translate(*parsed, &why) : std::nullopt;
        if (!t) {
            std::printf("ERROR: kgl cannot read %s: %s\n", file.string().c_str(), bytes ? why.c_str() : "missing");
            continue;
        }
        reflect(*s, *parsed);
        if (stage == 0) {
            s->vsT = std::move(*t);
            s->vs = compile(s->vsT, SDL_GPU_SHADERSTAGE_VERTEX, file.string());
            // Each input of the program to its element of the layout.
            const Layout& layout = layoutFor(s->ilType);
            for (const msl::VertexInput& in : s->vsT.vertexInputs) {
                const LayoutElement* found = nullptr;
                for (const LayoutElement& e : layout.elements) {
                    if (in.semanticName == e.semantic && in.semanticIndex == e.index) found = &e;
                }
                if (found == nullptr) s->layoutComplete = false;
                s->attributes.push_back(found);
            }
        } else {
            s->psT = std::move(*t);
            s->ps = compile(s->psT, SDL_GPU_SHADERSTAGE_FRAGMENT, file.string());
        }
    }
    return s;
}

void kglDestroyShader(KGLShader* s) {
    if (s == nullptr) return;
    for (auto it = g.pipelines.begin(); it != g.pipelines.end();) {
        if (it->first.shader == s) {
            if (it->second != nullptr) SDL_ReleaseGPUGraphicsPipeline(g.device, it->second);
            it = g.pipelines.erase(it);
        } else {
            ++it;
        }
    }
    if (s->vs != nullptr) SDL_ReleaseGPUShader(g.device, s->vs);
    if (s->ps != nullptr) SDL_ReleaseGPUShader(g.device, s->ps);
    if (g.shader == s) g.shader = nullptr;
    delete s;
}

void kglSetShader(KGLShader* s) { g.shader = s; }

int kglShaderGetParam(KGLShader* s, unsigned param) {
    if (param == 0) return s->isAlphaTested ? 1 : 0;
    if (param == 1) return s->ilType;
    return -1;
}

unsigned kglShaderGetVarsCount(KGLShader* s) { return static_cast<unsigned>(s->vars.size()); }
ShaderVarDesc kglShaderGetVarDescAtIndex(KGLShader* s, unsigned i) { return s->vars.at(i); }
unsigned kglShaderGetCBuffersCount(KGLShader* s) { return static_cast<unsigned>(s->cBuffers.size()); }
ShaderCBufferDesc kglShaderGetCBufferDescAtIndex(KGLShader* s, unsigned i) { return s->cBuffers.at(i); }
unsigned kglShaderGetTexturesCount(KGLShader* s) { return static_cast<unsigned>(s->textures.size()); }
ShaderTextureDesc kglShaderGetTextureDescAtIndex(KGLShader* s, unsigned i) { return s->textures.at(i); }

// ---- constant buffers -------------------------------------------------
KGLCBuffer* kglCreateCBuffer(unsigned size) {
    auto* cb = new KGLCBuffer;
    cb->data.assign(size, 0);
    return cb;
}

void kglDestroyCBuffer(KGLCBuffer* cb) {
    for (auto& b : g.cbuffers) {
        if (b == cb) b = nullptr;
    }
    delete cb;
}

void kglCBufferMap(KGLCBuffer* cb, const void* data, unsigned size) {
    std::memcpy(cb->data.data(), data, std::min<std::size_t>(size, cb->data.size()));
}

void kglCBufferBind(KGLCBuffer* cb, unsigned slot) {
    if (slot < g.cbuffers.size()) g.cbuffers[slot] = cb;
}

// ---- textures and samplers --------------------------------------------
namespace {
// `filter`: the mip filter D3DX builds the chain with — TRIANGLE for
// KGLTexture(data, size)'s load info, LINEAR for the default one
// kglCreateTextureFromFile uses (docs/functions/kgl.md).
KGLTexture* textureFrom(const std::uint8_t* data, std::size_t size, const std::string& name, MipFilter filter) {
    std::string why;
    auto img = decodeImage(data, size, &why);
    if (!img) {
        std::printf("ERROR: kgl cannot decode %s: %s\n", name.c_str(), why.c_str());
        return nullptr;
    }
    completeMipChain(*img, filter);
    auto* t = new KGLTexture;
    t->texture = makeTexture(*img);
    t->width = img->width;
    t->height = img->height;
    t->format = img->format;
    t->cube = img->cube;
    t->fileFormat = img->fileFormat;
    t->fileName = name;
    return t;
}
} // namespace

KGLTexture* kglCreateTextureFromFile(const std::filesystem::path& path) {
    const auto bytes = readAll(path);
    if (!bytes) {
        std::printf("ERROR: D3DX11CreateShaderResourceViewFromFileA failed %s\n", path.string().c_str());
        return nullptr;
    }
    return textureFrom(bytes->data(), bytes->size(), path.string(), MipFilter::Linear);
}

KGLTexture* kglCreateTextureFromBuffer(const void* data, unsigned size) {
    return textureFrom(static_cast<const std::uint8_t*>(data), size, "(memory)", MipFilter::Triangle);
}

KGLTexture* kglCreateTextureFromBufferWithFormat(const void* data, unsigned format, unsigned width, unsigned height) {
    Image img;
    img.format = format == 1 ? SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM
               : format == 2 ? SDL_GPU_TEXTUREFORMAT_R32G32B32A32_FLOAT : SDL_GPU_TEXTUREFORMAT_INVALID;
    if (img.format == SDL_GPU_TEXTUREFORMAT_INVALID) return nullptr;
    img.width = width;
    img.height = height;
    img.levelCount = 1;
    const std::size_t bytes = levelBytes(img.format, width, height);
    img.levels.emplace_back(static_cast<const std::uint8_t*>(data), static_cast<const std::uint8_t*>(data) + bytes);
    auto* t = new KGLTexture;
    t->texture = makeTexture(img);
    if (t->texture == nullptr) std::printf("FAILED CREATING  TEXTURE\n");
    t->width = width;
    t->height = height;
    t->format = img.format;
    return t;
}

void kglDestroyTexture(KGLTexture* t) {
    if (t == nullptr) return;
    if (t->ownsView) {
        for (auto& b : g.textures) {
            if (b == t->texture) b = nullptr;
        }
        if (t->texture != nullptr) SDL_ReleaseGPUTexture(g.device, t->texture);
    }
    delete t;
}

unsigned kglTextureGetWidth(KGLTexture* t) { return t != nullptr ? t->width : 0; }
unsigned kglTextureGetHeight(KGLTexture* t) { return t != nullptr ? t->height : 0; }

void kglSetTexture(unsigned slot, KGLTexture* t) {
    if (slot < g.textures.size()) g.textures[slot] = t != nullptr ? t->texture : nullptr;
}

// ---- render targets ---------------------------------------------------
namespace {
SDL_GPUTextureFormat rtFormat(unsigned f) {
    switch (f) {
    case 1: return SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT;
    case 2: return SDL_GPU_TEXTUREFORMAT_R32_FLOAT;
    case 3: return SDL_GPU_TEXTUREFORMAT_R16_FLOAT;
    case 4: return SDL_GPU_TEXTUREFORMAT_R32_FLOAT; // R32_TYPELESS as a colour target: read as R32_FLOAT
    default: return SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    }
}
} // namespace

KGLRenderTarget* kglCreateRenderTarget(int width, int height, unsigned format, int samples, int mips) {
    std::printf("Creating render target %d %d\n", width, height);
    auto* rt = new KGLRenderTarget;
    rt->format = rtFormat(format);
    rt->width = static_cast<unsigned>(width);
    rt->height = static_cast<unsigned>(height);
    rt->samples = std::max(1, samples);
    rt->mips = std::max(1, mips);
    rt->texture = makeTargetTexture(rt->format, false, rt->width, rt->height, rt->samples, rt->mips);
    if (rt->texture == nullptr) std::printf("ERROR: CreateTexture2D rtTexture failed\n");
    return rt;
}

KGLRenderTarget* kglCreateRenderTargetDepth(int width, int height, int samples, int mips) {
    auto* rt = new KGLRenderTarget;
    rt->format = SDL_GPU_TEXTUREFORMAT_D32_FLOAT;
    rt->depth = true;
    rt->width = static_cast<unsigned>(width);
    rt->height = static_cast<unsigned>(height);
    rt->samples = std::max(1, samples);
    rt->mips = std::max(1, mips);
    rt->texture = makeTargetTexture(rt->format, true, rt->width, rt->height, rt->samples, rt->mips);
    if (rt->texture == nullptr) std::printf("ERROR: CreateTexture2D rtTextureDepth failed\n");
    return rt;
}

void kglDestroyRenderTarget(KGLRenderTarget* rt) {
    if (rt == nullptr || rt->screen) return;
    if (g.activeColor == rt) {
        endPass();
        g.activeColor = nullptr;
    }
    if (g.activeDepth == rt) {
        endPass();
        g.activeDepth = nullptr;
    }
    for (auto& b : g.textures) {
        if (b == rt->texture) b = nullptr;
    }
    if (rt->texture != nullptr) SDL_ReleaseGPUTexture(g.device, rt->texture);
    delete rt;
}

KGLRenderTarget* kglGetScreenRenderTarget() { return &g.screenTarget; }
KGLRenderTarget* kglGetScreenDepthTarget() { return &g.screenDepth; }

void kglSetRenderTarget(KGLRenderTarget* rt) {
    if (g.activeColor == rt) return;
    endPass();
    g.activeColor = rt;
}

void kglSetRenderTargets(KGLRenderTarget* rt, KGLRenderTarget* depth) {
    if (g.activeColor == rt && g.activeDepth == depth) return;
    endPass();
    g.activeColor = rt;
    g.activeDepth = depth;
}

void kglRenderTargetClear(KGLRenderTarget* rt, const float* rgba, float depth) {
    if (rt == nullptr) return;
    if (rt->depth) clearTarget(nullptr, rt, nullptr, &depth);
    else clearTarget(rt, nullptr, rgba, nullptr);
}

void kglResolveRenderTarget(KGLRenderTarget* src, KGLRenderTarget* dst, unsigned /*format*/) {
    // ResolveSubresource(dst, src) with the format kglResolveRenderTarget
    // picks (0x1c, 10, 0x29, 0x36): SDL_GPU resolves at a pass's end, so an
    // empty pass on the source stores into the destination.
    if (dst == nullptr || src == nullptr || g.commands == nullptr || textureOf(src) == nullptr || textureOf(dst) == nullptr) return;
    endPass();
    SDL_GPURenderPass* p = beginOn(src, nullptr, nullptr, nullptr, dst->texture);
    if (p != nullptr) SDL_EndGPURenderPass(p);
}

void kglSetTextureRT(unsigned slot, KGLRenderTarget* rt) {
    if (slot >= g.textures.size()) return;
    if (rt != nullptr && rt->samples > 1) {
        warnOnce("a multisampled target read as a texture: not supported by SDL_GPU (resolve it first)");
        g.textures[slot] = nullptr;
        return;
    }
    g.textures[slot] = rt != nullptr ? rt->texture : nullptr;
}

KGLTexture* kglCreateTextureFromRT(KGLRenderTarget* rt) {
    auto* t = new KGLTexture;
    t->texture = rt->texture;
    t->ownsView = false; // KGLTexture::ownsShaderResourceView = false
    t->fileFormat = 4;
    t->width = rt->width;
    t->height = rt->height;
    t->format = rt->format;
    return t;
}

unsigned kglRenderTargetGetWidth(KGLRenderTarget* rt) { return rt != nullptr ? rt->width : 0; }
unsigned kglRenderTargetGetHeight(KGLRenderTarget* rt) { return rt != nullptr ? rt->height : 0; }

// ---- cube maps ------------------------------------------------------------

KGLCubeMap* kglCreateCubeMap(unsigned size, unsigned format, unsigned mips) {
    auto* c = new KGLCubeMap;
    c->size = size;
    c->mips = mips;
    // txDepth: size × size, `mips` levels, one slice, D16_UNORM (0x37),
    // DEPTH_STENCIL (0x40); its DSV: TEXTURE2D, mip 0.
    c->depth.format = SDL_GPU_TEXTUREFORMAT_D16_UNORM;
    c->depth.depth = true;
    c->depth.width = c->depth.height = size;
    c->depth.mips = static_cast<int>(std::max(1u, mips));
    c->depth.texture = makeTargetTexture(c->depth.format, true, size, size, 1, c->depth.mips);
    if (c->depth.texture == nullptr) std::printf("ERROR: FAILED TO CREATE CUBE DEPTH %d\n", 0);
    // txCube: format 1 → R16G16B16A16_FLOAT (10), anything else →
    // R8G8B8A8_UNORM (0x1c); `mips` levels, 6 slices, RENDER_TARGET |
    // SHADER_RESOURCE (0x28), GENERATE_MIPS | TEXTURECUBE (5).
    const SDL_GPUTextureFormat f = format == 1 ? SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT : SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    SDL_GPUTextureCreateInfo t{};
    t.type = SDL_GPU_TEXTURETYPE_CUBE;
    t.format = f;
    t.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
    t.width = t.height = std::max(1u, size);
    t.layer_count_or_depth = 6;
    t.num_levels = std::max(1u, mips);
    t.sample_count = SDL_GPU_SAMPLECOUNT_1;
    c->cube = SDL_CreateGPUTexture(g.device, &t);
    if (c->cube == nullptr) std::printf("ERROR: FAILED TO CREATE CUBE TEXTURE\n");
    // rtvCubeSingle[i]: TEXTURE2DARRAY, mip 0, FirstArraySlice i, one slice.
    for (unsigned i = 0; i < 6; ++i) {
        KGLRenderTarget& r = c->faces[i];
        r.texture = c->cube;
        r.format = f;
        r.width = r.height = size;
        r.mips = static_cast<int>(t.num_levels);
        r.layer = i;
    }
    return c;
}

void kglDestroyCubeMap(KGLCubeMap* c) {
    if (c == nullptr) return;
    for (KGLRenderTarget* rt : {&c->faces[0], &c->faces[1], &c->faces[2], &c->faces[3], &c->faces[4], &c->faces[5], &c->depth}) {
        if (g.activeColor == rt || g.activeDepth == rt) {
            endPass();
            if (g.activeColor == rt) g.activeColor = nullptr;
            if (g.activeDepth == rt) g.activeDepth = nullptr;
        }
    }
    for (auto& b : g.textures) {
        if (b == c->cube) b = nullptr;
    }
    if (c->cube != nullptr) SDL_ReleaseGPUTexture(g.device, c->cube);
    if (c->depth.texture != nullptr) SDL_ReleaseGPUTexture(g.device, c->depth.texture);
    delete c;
}

void kglCubeMapBeginFace(KGLCubeMap* c, unsigned face) {
    // OMSetRenderTargets(1, &rtvCubeSingle[face], dsvDepthSingle); the
    // viewport {0, 0, size, size, 0, 1}; activeDepthStencilView = the DSV.
    kglSetRenderTargets(&c->faces[face], &c->depth);
    kglSetViewport(0.0f, 0.0f, static_cast<float>(c->size), static_cast<float>(c->size));
}

void kglCubeMapEndFace(KGLCubeMap*) {
    // 0x140017870 is a bare RET.
}

void kglCubeMapGenerateMips(KGLCubeMap* c, unsigned level) {
    // GenerateMips(srvCube) when the cube has more than one level and the
    // level asked is −1 (0xffffffff).
    if (c->mips > 1 && level == 0xffffffffu && g.commands != nullptr && c->cube != nullptr) {
        endPass();
        SDL_GenerateMipmapsForGPUTexture(g.commands, c->cube);
    }
}

void kglSetTextureCubeMap(KGLCubeMap* c, unsigned slot) {
    // PSSetShaderResources(slot, 1, &srvCube), or a null view.
    if (slot < g.textures.size()) g.textures[slot] = c != nullptr ? c->cube : nullptr;
}

KGLSampler* kglCreateSampler(unsigned filter, unsigned address, unsigned maxAnisotropy, float mipLodBias) {
    SDL_GPUSamplerCreateInfo si{};
    const SDL_GPUSamplerAddressMode mode = address == 1 ? SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE : SDL_GPU_SAMPLERADDRESSMODE_REPEAT;
    si.address_mode_u = si.address_mode_v = si.address_mode_w = mode;
    si.mip_lod_bias = mipLodBias;
    si.min_lod = 0.0f;
    si.max_lod = 3.40282347e+38f; // FLT_MAX (0x7f7fffff)
    auto* s = new KGLSampler;
    switch (filter) {
    case 0: // ANISOTROPIC (0x55)
        si.min_filter = si.mag_filter = SDL_GPU_FILTER_LINEAR;
        si.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_LINEAR;
        si.enable_anisotropy = maxAnisotropy > 1;
        si.max_anisotropy = static_cast<float>(maxAnisotropy);
        break;
    case 1: // MIN_MAG_MIP_LINEAR (0x15)
        si.min_filter = si.mag_filter = SDL_GPU_FILTER_LINEAR;
        si.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_LINEAR;
        break;
    case 3: // COMPARISON_MIN_MAG_LINEAR_MIP_POINT (0x94), LESS
        si.min_filter = si.mag_filter = SDL_GPU_FILTER_LINEAR;
        si.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_NEAREST;
        si.enable_compare = true;
        si.compare_op = SDL_GPU_COMPAREOP_LESS;
        s->comparison = true;
        break;
    default: // 2: MIN_MAG_MIP_POINT (0)
        si.min_filter = si.mag_filter = SDL_GPU_FILTER_NEAREST;
        si.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_NEAREST;
        break;
    }
    s->sampler = SDL_CreateGPUSampler(g.device, &si);
    return s;
}

void kglDestroySampler(KGLSampler* s) {
    if (s == nullptr) return;
    for (auto& b : g.samplers) {
        if (b == s) b = nullptr;
    }
    if (s->sampler != nullptr) SDL_ReleaseGPUSampler(g.device, s->sampler);
    delete s;
}

void kglSetSamplerPS(KGLSampler* s, unsigned slot) {
    if (slot < g.samplers.size()) g.samplers[slot] = s;
}

// ---- buffers ----------------------------------------------------------
namespace {
KGLVertexBuffer* makeVertexBuffer(unsigned size, unsigned stride, const void* data, bool dynamic) {
    auto* vb = new KGLVertexBuffer;
    vb->size = size;
    vb->stride = stride;
    vb->dynamic = dynamic;
    SDL_GPUBufferCreateInfo bi{SDL_GPU_BUFFERUSAGE_VERTEX, size, 0};
    vb->buffer = SDL_CreateGPUBuffer(g.device, &bi);
    if (vb->buffer == nullptr) std::printf("FAILED TO CREATE VERTEX BUFFER size:%u stride:%u dynamic:%d\n", size, stride, dynamic ? 1 : 0);
    else if (data != nullptr) uploadBuffer(vb->buffer, 0, data, size, false);
    return vb;
}
} // namespace

KGLVertexBuffer* kglCreateVertexBuffer(unsigned size, unsigned stride, const void* data) { return makeVertexBuffer(size, stride, data, false); }
KGLVertexBuffer* kglCreateDynamicVertexBuffer(unsigned size, unsigned stride, const void* data) { return makeVertexBuffer(size, stride, data, true); }

void kglDestroyVertexBuffer(KGLVertexBuffer* vb) {
    if (vb == nullptr) return;
    if (g.vb == vb) g.vb = nullptr;
    if (vb->buffer != nullptr) SDL_ReleaseGPUBuffer(g.device, vb->buffer);
    delete vb;
}

void kglVertexBufferMap(KGLVertexBuffer* vb, const void* data, unsigned size) {
    // WRITE_DISCARD: a fresh buffer for what follows (cycle).
    uploadBuffer(vb->buffer, 0, data, std::min(size, vb->size), true);
}

void kglVertexBufferMapNoOverwrite(KGLVertexBuffer* vb, const void* data, unsigned offset, unsigned size) {
    if (offset >= vb->size) return;
    uploadBuffer(vb->buffer, offset, static_cast<const std::uint8_t*>(data) + offset, std::min(size, vb->size - offset), false);
}

void kglSetVertexBuffer(KGLVertexBuffer* vb) { g.vb = vb; }

KGLIndexBuffer* kglCreateIndexBuffer(unsigned bytes, const std::uint16_t* indices) {
    auto* ib = new KGLIndexBuffer;
    SDL_GPUBufferCreateInfo bi{SDL_GPU_BUFFERUSAGE_INDEX, bytes, 0};
    ib->buffer = SDL_CreateGPUBuffer(g.device, &bi);
    if (ib->buffer != nullptr && indices != nullptr) uploadBuffer(ib->buffer, 0, indices, bytes, false);
    return ib;
}

void kglDestroyIndexBuffer(KGLIndexBuffer* ib) {
    if (ib == nullptr) return;
    if (g.ib == ib) g.ib = nullptr;
    if (ib->buffer != nullptr) SDL_ReleaseGPUBuffer(g.device, ib->buffer);
    delete ib;
}

void kglSetIndexBuffer(KGLIndexBuffer* ib) { g.ib = ib; }

// ---- state and drawing ------------------------------------------------
void kglSetPrimitiveType(unsigned type) { g.prim = type <= 3 ? type : g.prim; }
void kglSetBlendState(unsigned i) { g.blend = std::min(i, 3u); }
void kglSetDepthState(unsigned i) { g.depthState = std::min(i, 3u); }
void kglSetCullState(unsigned i) { g.cull = std::min(i, 5u); }

void kglSetDefaultState() {
    // kglSetDefaultState (0x140018920): triangle list, no buffers or
    // shaders, blend 0, cull 2, depth 0.
    g.prim = 0;
    g.vb = nullptr;
    g.shader = nullptr;
    g.blend = 0;
    g.cull = 2;
    g.depthState = 0;
}

void kglSetViewport(float x, float y, float width, float height) {
    g.viewport = {x, y, width, height, 0.0f, 1.0f};
    g.viewportSet = true;
    if (g.pass != nullptr) SDL_SetGPUViewport(g.pass, &g.viewport);
}

void kglClearColor(const float* rgba) {
    // kglClearColor (0x140018f80): the active colour view, when there is one.
    if (textureOf(g.activeColor) != nullptr) clearTarget(g.activeColor, nullptr, rgba, nullptr);
}

void kglClearDepth(float depth) {
    // kglClearDepth (0x140018fb0): the active depth view, when there is one.
    if (textureOf(g.activeDepth) != nullptr) clearTarget(nullptr, g.activeDepth, nullptr, &depth);
}

void kglDraw(unsigned count, unsigned start) {
    if (!prepareDraw()) return;
    SDL_DrawGPUPrimitives(g.pass, count, 1, start, 0);
}

void kglDrawIndexed(unsigned count, unsigned start, int baseVertex) {
    if (g.ib == nullptr || !prepareDraw()) return;
    SDL_GPUBufferBinding ib{g.ib->buffer, 0};
    SDL_BindGPUIndexBuffer(g.pass, &ib, SDL_GPU_INDEXELEMENTSIZE_16BIT);
    SDL_DrawGPUIndexedPrimitives(g.pass, count, 1, start, baseVertex, 0);
}

} // namespace oac::kgl
