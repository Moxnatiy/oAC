#include "gfx/screen2d.h"

#include "render/gl_renderer.h"

#include <SDL3_ttf/SDL_ttf.h>

#include <cmath>
#include <cstring>
#include <system_error>

namespace oac::gfx {
namespace {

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
    for (auto& [key, cached] : textCache_) kgl::kglDestroyTexture(cached.texture.texture);
    for (auto& t : textures_) kgl::kglDestroyTexture(t.texture);
    for (auto& [key, font] : fonts_) TTF_CloseFont(static_cast<TTF_Font*>(font));
    if (!fontFiles_.empty()) TTF_Quit();
    graphics_.reset();
    if (kglReady_) kgl::kglShutdown();
}

bool Screen2D::init(Device& device, const std::filesystem::path& root, const render::VideoSettings& video,
                    const render::RendererFlags& flags, const std::filesystem::path& fontFile, std::string* error) {
    if (!kgl::kglInit(device.gpu(), device.colorFormat(), video.aaSamples, error)) return false;
    kglReady_ = true;
    graphics_ = std::make_unique<render::GraphicsManager>(video, flags, root);
    if (!fontFile.empty() && addFont(fontFile) < 0) {
        if (error) *error = std::string("TTF_Init: ") + SDL_GetError();
        return false;
    }
    return true;
}

int Screen2D::addFont(const std::filesystem::path& fontFile) {
    if (fontFile.empty()) return -1;
    if (fontFiles_.empty() && !TTF_Init()) return -1;
    fontFiles_.push_back(fontFile);
    winAscentEm_.push_back(winAscentEm(fontFile));
    return static_cast<int>(fontFiles_.size()) - 1;
}

int Screen2D::loadPng(const std::filesystem::path& file, int& width, int& height) {
    kgl::KGLTexture* t = kgl::kglCreateTextureFromFile(file);
    if (t == nullptr) return -1;
    width = static_cast<int>(kgl::kglTextureGetWidth(t));
    height = static_cast<int>(kgl::kglTextureGetHeight(t));
    textures_.push_back({t, width, height});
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

void Screen2D::begin() {
    draws_.clear();
    ++frameNumber_;
}

void Screen2D::quad(float x, float y, float w, float h, int texture, float r, float g, float b, float a, float angle) {
    kgl::KGLTexture* t = nullptr;
    if (texture >= 0 && texture < static_cast<int>(textures_.size())) t = textures_[static_cast<std::size_t>(texture)].texture;
    else if (texture >= 0) return;
    Draw d;
    d.x0 = x, d.y0 = y, d.x1 = x + w, d.y1 = y + h;
    d.r = r, d.g = g, d.b = b, d.a = a;
    d.texture = t;
    d.angle = angle;
    draws_.push_back(std::move(d));
}

void Screen2D::line(float x0, float y0, float x1, float y1, float r, float g, float b, float a) {
    Draw d;
    d.kind = Draw::Kind::Line;
    d.x0 = x0, d.y0 = y0, d.x1 = x1, d.y1 = y1;
    d.r = r, d.g = g, d.b = b, d.a = a;
    draws_.push_back(std::move(d));
}

void Screen2D::lineStrip(const std::vector<float>& points, float r, float g, float b, float a) {
    Draw d;
    d.kind = Draw::Kind::LineStrip;
    d.points = points;
    d.r = r, d.g = g, d.b = b, d.a = a;
    draws_.push_back(std::move(d));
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
        // kglCreateTextureFromBufferWithFormat's format 1: R8G8B8A8_UNORM.
        cached.texture = {kgl::kglCreateTextureFromBufferWithFormat(pixels.data(), 1, static_cast<unsigned>(rgba->w),
                                                                    static_cast<unsigned>(rgba->h)),
                          rgba->w, rgba->h};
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
    Draw d;
    d.x0 = left, d.y0 = y + shift, d.x1 = left + w, d.y1 = y + shift + h;
    d.r = r, d.g = g, d.b = b, d.a = a;
    d.texture = it->second.texture.texture;
    draws_.push_back(std::move(d));
}

void Screen2D::end(const Frame& frame, bool clear) {
    render::GraphicsManager& gm = *graphics_;
    render::GLRenderer& gl = *gm.getGL();
    if (!kgl::kglBeginFrame(frame.commands, frame.swapchain, frame.width, frame.height)) return;
    // Game::onIdle (0x140242730): beginScene, then the screen-space mode
    // (0x1402048e0) for GUI::render, renderHUD and evOnPostGui.
    gm.beginScene();
    if (scene_) {
        scene_(gm);
    } else if (clear) {
        const float black[4] = {0.0f, 0.0f, 0.0f, 1.0f};
        gm.clearRenderTarget(black);
    }
    gm.setScreenSpaceMode();
    // evOnPreGUI (Game::onIdle 0x140242730): its handlers before the GUI.
    if (preGui_) preGui_(gm);
    // GUI::render (0x140254c10): resetRenderStates, depth off, alpha blend.
    // The splash (SplashScreen::renderHUD 0x1401a0f90) and the start lights
    // set the same depth and blend modes.
    gm.resetRenderStates();
    gm.setDepthMode(render::eDepthOff);
    gm.setBlendMode(render::eAlphaBlend);
    for (const Draw& d : draws_) {
        if (d.kind == Draw::Kind::Line) {
            gl.begin(render::eLines);
            gl.color4f(d.r, d.g, d.b, d.a);
            gl.vertex3f(d.x0, d.y0, 0.0f);
            gl.vertex3f(d.x1, d.y1, 0.0f);
            gl.end();
            continue;
        }
        if (d.kind == Draw::Kind::LineStrip) {
            gl.begin(render::eLinesStrip);
            gl.color4f(d.r, d.g, d.b, d.a);
            for (std::size_t i = 0; i + 1 < d.points.size(); i += 2) gl.vertex3f(d.points[i], d.points[i + 1], 0.0f);
            gl.end();
            continue;
        }
        const bool textured = d.texture != nullptr;
        if (textured) gm.setTexture(0, d.texture);
        gl.color4f(d.r, d.g, d.b, d.a);
        if (d.angle != 0.0f) {
            gl.quadCentredRotated((d.x0 + d.x1) * 0.5f, (d.y0 + d.y1) * 0.5f, d.x1 - d.x0, d.y1 - d.y0, d.angle, textured);
        } else {
            gl.quad(d.x0, d.y0, d.x1 - d.x0, d.y1 - d.y0, textured);
        }
    }
    gm.endScene();
    kgl::kglEndFrame();

    // Strings not drawn this frame or the last are dropped (SDL_GPU keeps a
    // released texture alive while a submitted frame still uses it); a slot
    // still naming one is forgotten, as kglDestroyTexture unbinds it.
    for (auto it = textCache_.begin(); it != textCache_.end();) {
        if (frameNumber_ - it->second.lastFrame > 1) {
            for (auto& slot : gm.state.textures) {
                if (slot == it->second.texture.texture) slot = nullptr;
            }
            kgl::kglDestroyTexture(it->second.texture.texture);
            it = textCache_.erase(it);
        } else {
            ++it;
        }
    }
}

} // namespace oac::gfx
