#include "gfx/screen2d.h"

#include <SDL3_ttf/SDL_ttf.h>

#include <cmath>
#include <cstring>
#include <system_error>

namespace oac::gfx {
namespace {

// The quad is made from the vertex id: no vertex buffer. rect = x0, y0, x1, y1
// in clip space; uv 0..1 top-left to bottom-right.
constexpr const char* kShader = R"MSL(
#include <metal_stdlib>
using namespace metal;

struct Uniforms {
    float4 rect;
    float4 color;
};
struct VertexOut {
    float4 position [[position]];
    float2 uv;
};

vertex VertexOut screen_vertex(uint id [[vertex_id]], constant Uniforms& u [[buffer(0)]]) {
    const float2 corner[6] = {float2(0, 0), float2(1, 0), float2(0, 1), float2(1, 0), float2(1, 1), float2(0, 1)};
    float2 c = corner[id];
    VertexOut out;
    out.position = float4(mix(u.rect.x, u.rect.z, c.x), mix(u.rect.y, u.rect.w, c.y), 0.0, 1.0);
    out.uv = c;
    return out;
}

fragment float4 screen_fragment(VertexOut in [[stage_in]], constant Uniforms& u [[buffer(0)]],
                                texture2d<float> tex [[texture(0)]], sampler smp [[sampler(0)]]) {
    return tex.sample(smp, in.uv) * u.color;
}
)MSL";

SDL_GPUShader* createShader(SDL_GPUDevice* gpu, SDL_GPUShaderStage stage, const char* entry) {
    SDL_GPUShaderCreateInfo info{};
    info.code = reinterpret_cast<const Uint8*>(kShader);
    info.code_size = std::strlen(kShader);
    info.entrypoint = entry;
    info.format = SDL_GPU_SHADERFORMAT_MSL;
    info.stage = stage;
    info.num_uniform_buffers = 1;
    info.num_samplers = stage == SDL_GPU_SHADERSTAGE_FRAGMENT ? 1 : 0;
    return SDL_CreateGPUShader(gpu, &info);
}

// A TrueType file's OS/2 usWinAscent over head's unitsPerEm; 0 when the
// tables cannot be read. Big-endian fields: the table directory at 12,
// 16-byte records (tag, checksum, offset, length); head.unitsPerEm at 18,
// OS/2.usWinAscent at 74.
float winAscentEm(const std::filesystem::path& file) {
    std::FILE* f = std::fopen(file.string().c_str(), "rb");
    if (f == nullptr) return 0.0f;
    std::vector<unsigned char> data;
    unsigned char buf[4096];
    for (std::size_t n; (n = std::fread(buf, 1, sizeof buf, f)) > 0;) data.insert(data.end(), buf, buf + n);
    std::fclose(f);
    auto u16 = [&](std::size_t at) { return at + 2 <= data.size() ? static_cast<unsigned>(data[at] << 8 | data[at + 1]) : 0u; };
    auto u32 = [&](std::size_t at) { return (static_cast<std::size_t>(u16(at)) << 16) | u16(at + 2); };
    std::size_t head = 0, os2 = 0;
    for (unsigned i = 0, n = u16(4); i < n; ++i) {
        const std::size_t rec = 12 + 16 * static_cast<std::size_t>(i);
        if (rec + 16 > data.size()) break;
        if (std::memcmp(&data[rec], "head", 4) == 0) head = u32(rec + 8);
        if (std::memcmp(&data[rec], "OS/2", 4) == 0) os2 = u32(rec + 8);
    }
    const unsigned upm = head != 0 ? u16(head + 18) : 0u;
    if (upm == 0 || os2 == 0) return 0.0f;
    return static_cast<float>(u16(os2 + 74)) / static_cast<float>(upm);
}

} // namespace

std::filesystem::path findFont(const std::filesystem::path& fontsDir, const std::string& family, bool bold, bool italic) {
    if (!TTF_Init()) return {};
    const int weight = bold ? 700 : 400; // DWRITE_FONT_WEIGHT_BOLD / _NORMAL
    std::filesystem::path found;
    std::error_code ec;
    for (const auto& entry : std::filesystem::directory_iterator(fontsDir, ec)) {
        // CCollectionLoader enumerates `content/fonts/*.ttf`.
        if (entry.path().extension() != ".ttf") continue;
        TTF_Font* font = TTF_OpenFont(entry.path().string().c_str(), 12.0f);
        if (font == nullptr) continue;
        // The face's own style name: DWRITE_FONT_STYLE_ITALIC (2) is
        // "Italic" in it, DWRITE_FONT_STYLE_NORMAL is not.
        const char* name = TTF_GetFontFamilyName(font);
        const char* style = TTF_GetFontStyleName(font);
        const bool isItalic = style != nullptr && std::strstr(style, "Italic") != nullptr;
        const bool match = name != nullptr && family == name && TTF_GetFontWeight(font) == weight && isItalic == italic;
        TTF_CloseFont(font);
        if (match && (found.empty() || entry.path() < found)) found = entry.path();
    }
    TTF_Quit();
    return found;
}

Screen2D::~Screen2D() {
    if (gpu_ == nullptr) return;
    for (auto& [key, cached] : textCache_) SDL_ReleaseGPUTexture(gpu_, cached.texture.texture);
    for (auto& t : textures_) SDL_ReleaseGPUTexture(gpu_, t.texture);
    for (auto& [key, font] : fonts_) TTF_CloseFont(static_cast<TTF_Font*>(font));
    if (!fontFiles_.empty()) TTF_Quit();
    if (white_) SDL_ReleaseGPUTexture(gpu_, white_);
    if (sampler_) SDL_ReleaseGPUSampler(gpu_, sampler_);
    if (pipeline_) SDL_ReleaseGPUGraphicsPipeline(gpu_, pipeline_);
}

bool Screen2D::init(Device& device, const std::filesystem::path& fontFile, std::string* error) {
    gpu_ = device.gpu();
    auto fail = [error](const char* what) {
        if (error) *error = std::string(what) + ": " + SDL_GetError();
        return false;
    };
    SDL_GPUShader* vs = createShader(gpu_, SDL_GPU_SHADERSTAGE_VERTEX, "screen_vertex");
    SDL_GPUShader* fs = createShader(gpu_, SDL_GPU_SHADERSTAGE_FRAGMENT, "screen_fragment");
    if (!vs || !fs) return fail("shader");

    SDL_GPUColorTargetDescription color{};
    color.format = device.colorFormat();
    color.blend_state.enable_blend = true;
    color.blend_state.src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA;
    color.blend_state.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
    color.blend_state.color_blend_op = SDL_GPU_BLENDOP_ADD;
    color.blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
    color.blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
    color.blend_state.alpha_blend_op = SDL_GPU_BLENDOP_ADD;

    SDL_GPUGraphicsPipelineCreateInfo info{};
    info.vertex_shader = vs;
    info.fragment_shader = fs;
    info.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    info.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
    info.target_info.color_target_descriptions = &color;
    info.target_info.num_color_targets = 1;
    pipeline_ = SDL_CreateGPUGraphicsPipeline(gpu_, &info);
    SDL_ReleaseGPUShader(gpu_, vs);
    SDL_ReleaseGPUShader(gpu_, fs);
    if (!pipeline_) return fail("pipeline");

    SDL_GPUSamplerCreateInfo s{};
    s.min_filter = SDL_GPU_FILTER_LINEAR;
    s.mag_filter = SDL_GPU_FILTER_LINEAR;
    s.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_NEAREST;
    s.address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    s.address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    s.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    sampler_ = SDL_CreateGPUSampler(gpu_, &s);
    if (!sampler_) return fail("sampler");

    const Uint32 white = 0xffffffffu;
    white_ = upload(&white, 1, 1);
    if (!white_) return fail("texture");

    if (!fontFile.empty() && addFont(fontFile) < 0) return fail("TTF_Init");
    return true;
}

int Screen2D::addFont(const std::filesystem::path& fontFile) {
    if (fontFile.empty()) return -1;
    if (fontFiles_.empty() && !TTF_Init()) return -1;
    fontFiles_.push_back(fontFile);
    winAscentEm_.push_back(winAscentEm(fontFile));
    return static_cast<int>(fontFiles_.size()) - 1;
}

SDL_GPUTexture* Screen2D::upload(const void* rgba, int width, int height) {
    SDL_GPUTextureCreateInfo t{};
    t.type = SDL_GPU_TEXTURETYPE_2D;
    t.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    t.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
    t.width = static_cast<Uint32>(width);
    t.height = static_cast<Uint32>(height);
    t.layer_count_or_depth = 1;
    t.num_levels = 1;
    SDL_GPUTexture* texture = SDL_CreateGPUTexture(gpu_, &t);
    if (texture == nullptr) return nullptr;

    const Uint32 size = static_cast<Uint32>(width) * static_cast<Uint32>(height) * 4u;
    SDL_GPUTransferBufferCreateInfo b{};
    b.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
    b.size = size;
    SDL_GPUTransferBuffer* transfer = SDL_CreateGPUTransferBuffer(gpu_, &b);
    if (transfer == nullptr) {
        SDL_ReleaseGPUTexture(gpu_, texture);
        return nullptr;
    }
    std::memcpy(SDL_MapGPUTransferBuffer(gpu_, transfer, false), rgba, size);
    SDL_UnmapGPUTransferBuffer(gpu_, transfer);
    // Its own command buffer, submitted now: before the frame's, which is
    // submitted later, so the texture is there when it is drawn.
    SDL_GPUCommandBuffer* commands = SDL_AcquireGPUCommandBuffer(gpu_);
    SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(commands);
    SDL_GPUTextureTransferInfo source{};
    source.transfer_buffer = transfer;
    SDL_GPUTextureRegion destination{};
    destination.texture = texture;
    destination.w = static_cast<Uint32>(width);
    destination.h = static_cast<Uint32>(height);
    destination.d = 1;
    SDL_UploadToGPUTexture(copy, &source, &destination, false);
    SDL_EndGPUCopyPass(copy);
    SDL_SubmitGPUCommandBuffer(commands);
    SDL_ReleaseGPUTransferBuffer(gpu_, transfer);
    return texture;
}

int Screen2D::loadPng(const std::filesystem::path& file, int& width, int& height) {
    SDL_Surface* loaded = SDL_LoadPNG(file.string().c_str());
    if (loaded == nullptr) return -1;
    SDL_Surface* rgba = SDL_ConvertSurface(loaded, SDL_PIXELFORMAT_RGBA32);
    SDL_DestroySurface(loaded);
    if (rgba == nullptr) return -1;
    // Rows packed for the upload.
    std::vector<Uint8> pixels(static_cast<std::size_t>(rgba->w) * static_cast<std::size_t>(rgba->h) * 4u);
    for (int y = 0; y < rgba->h; ++y) {
        std::memcpy(pixels.data() + static_cast<std::size_t>(y) * static_cast<std::size_t>(rgba->w) * 4u,
                    static_cast<const Uint8*>(rgba->pixels) + static_cast<std::size_t>(y) * static_cast<std::size_t>(rgba->pitch),
                    static_cast<std::size_t>(rgba->w) * 4u);
    }
    width = rgba->w;
    height = rgba->h;
    SDL_DestroySurface(rgba);
    SDL_GPUTexture* texture = upload(pixels.data(), width, height);
    if (texture == nullptr) return -1;
    textures_.push_back({texture, width, height});
    return static_cast<int>(textures_.size()) - 1;
}

void* Screen2D::fontFor(int face, float size) {
    if (face < 0 || face >= static_cast<int>(fontFiles_.size())) return nullptr;
    const std::pair<int, int> key{face, static_cast<int>(std::lround(size * 100.0f))};
    auto it = fonts_.find(key);
    if (it != fonts_.end()) return it->second;
    // SDL_ttf's point size at its 72 dpi is a pixel size: the em size in
    // pixels, as DirectWrite's size in DIPs at 96 dpi.
    TTF_Font* font = TTF_OpenFont(fontFiles_[static_cast<std::size_t>(face)].string().c_str(), size);
    fonts_[key] = font;
    return font;
}

void Screen2D::begin(float screenWidth, float screenHeight) {
    screenWidth_ = screenWidth;
    screenHeight_ = screenHeight;
    draws_.clear();
    ++frameNumber_;
}

void Screen2D::quad(float x, float y, float w, float h, int texture, float r, float g, float b, float a) {
    SDL_GPUTexture* t = white_;
    if (texture >= 0 && texture < static_cast<int>(textures_.size())) t = textures_[static_cast<std::size_t>(texture)].texture;
    else if (texture >= 0) return;
    draws_.push_back({x, y, x + w, y + h, r, g, b, a, t});
}

void Screen2D::line(float x0, float y0, float x1, float y1, float r, float g, float b, float a) {
    const float left = std::fmin(x0, x1), right = std::fmax(x0, x1);
    const float top = std::fmin(y0, y1), bottom = std::fmax(y0, y1);
    draws_.push_back({left == right ? left - 1.0f : left, top, right, top == bottom ? bottom + 1.0f : bottom, r, g, b, a, white_});
}

void Screen2D::text(const std::string& utf8, float x, float y, float size, Align align, float r, float g, float b, float a, int face) {
    if (utf8.empty()) return;
    TTF_Font* font = static_cast<TTF_Font*>(fontFor(face, size));
    if (font == nullptr) return;
    const TextKey key{utf8, face, static_cast<int>(std::lround(size * 100.0f))};
    auto it = textCache_.find(key);
    if (it == textCache_.end()) {
        SDL_Surface* s = TTF_RenderText_Blended(font, utf8.c_str(), utf8.size(), SDL_Color{255, 255, 255, 255});
        if (s == nullptr) return;
        SDL_Surface* rgba = SDL_ConvertSurface(s, SDL_PIXELFORMAT_RGBA32);
        SDL_DestroySurface(s);
        if (rgba == nullptr) return;
        std::vector<Uint8> pixels(static_cast<std::size_t>(rgba->w) * static_cast<std::size_t>(rgba->h) * 4u);
        for (int row = 0; row < rgba->h; ++row) {
            std::memcpy(pixels.data() + static_cast<std::size_t>(row) * static_cast<std::size_t>(rgba->w) * 4u,
                        static_cast<const Uint8*>(rgba->pixels) + static_cast<std::size_t>(row) * static_cast<std::size_t>(rgba->pitch),
                        static_cast<std::size_t>(rgba->w) * 4u);
        }
        CachedText cached;
        cached.texture = {upload(pixels.data(), rgba->w, rgba->h), rgba->w, rgba->h};
        SDL_DestroySurface(rgba);
        if (cached.texture.texture == nullptr) return;
        it = textCache_.emplace(key, cached).first;
    }
    it->second.lastFrame = frameNumber_;
    const float w = static_cast<float>(it->second.texture.width);
    const float h = static_cast<float>(it->second.texture.height);
    const float left = align == Align::Left ? x : align == Align::Center ? x - w * 0.5f : x - w;
    // DirectWrite puts the first baseline usWinAscent below the layout's top
    // (FW1FontWrapper draws at the top); SDL_ttf's surface has it at hhea's
    // ascender. Consolas: 1884 against 1521 of 2048 — measured on the
    // original's race control titles, 4 px at size 25, 2 px at 14
    // (docs/research/01-running-the-original.md).
    const float winAscent = winAscentEm_[static_cast<std::size_t>(face)];
    const float shift = winAscent > 0.0f ? winAscent * size - static_cast<float>(TTF_GetFontAscent(font)) : 0.0f;
    draws_.push_back({left, y + shift, left + w, y + shift + h, r, g, b, a, it->second.texture.texture});
}

void Screen2D::end(const Frame& frame, bool clear) {
    SDL_GPUColorTargetInfo target{};
    target.texture = frame.swapchain;
    target.clear_color = SDL_FColor{0.0f, 0.0f, 0.0f, 1.0f};
    target.load_op = clear ? SDL_GPU_LOADOP_CLEAR : SDL_GPU_LOADOP_LOAD;
    target.store_op = SDL_GPU_STOREOP_STORE;
    SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(frame.commands, &target, 1, nullptr);
    SDL_BindGPUGraphicsPipeline(pass, pipeline_);
    for (const Draw& d : draws_) {
        // Virtual screen pixels (y down) to clip space (y up).
        const float u[8] = {d.x0 / screenWidth_ * 2.0f - 1.0f, 1.0f - d.y0 / screenHeight_ * 2.0f,
                            d.x1 / screenWidth_ * 2.0f - 1.0f, 1.0f - d.y1 / screenHeight_ * 2.0f,
                            d.r, d.g, d.b, d.a};
        SDL_PushGPUVertexUniformData(frame.commands, 0, u, sizeof(u));
        SDL_PushGPUFragmentUniformData(frame.commands, 0, u, sizeof(u));
        SDL_GPUTextureSamplerBinding binding{d.texture, sampler_};
        SDL_BindGPUFragmentSamplers(pass, 0, &binding, 1);
        SDL_DrawGPUPrimitives(pass, 6, 1, 0, 0);
    }
    SDL_EndGPURenderPass(pass);

    // Strings not drawn this frame or the last are dropped (SDL_GPU keeps a
    // released texture alive while a submitted frame still uses it).
    for (auto it = textCache_.begin(); it != textCache_.end();) {
        if (frameNumber_ - it->second.lastFrame > 1) {
            SDL_ReleaseGPUTexture(gpu_, it->second.texture.texture);
            it = textCache_.erase(it);
        } else {
            ++it;
        }
    }
}

} // namespace oac::gfx
