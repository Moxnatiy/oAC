#pragma once

// The screen-space layer of a frame, drawn as the original draws it:
// through KunosSim's GraphicsManager and GLRenderer (src/render) on kgl,
// with the original's GL / GLTextured programs and its blend, depth and
// cull states. A frame's draws are recorded, then end() replays them in
// Game::onIdle's order: beginScene, setScreenSpaceMode, then GUI::render's
// states (resetRenderStates, depth off, alpha blend) and the draws.
//
// Strings: Font::blitString draws through FW1FontWrapper over DirectWrite
// (identified, not reversed); here each string is rasterised by SDL_ttf
// into a texture and drawn as a textured GLRenderer quad — the glyphs'
// rasterisation and FW1's own pipeline are not the original's.

#include "gfx/device.h"
#include "render/graphics_manager.h"

#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace oac::gfx {

enum class Align { Left, Center, Right };

class Screen2D {
public:
    ~Screen2D();
    // kglInit on the device (the swapchain's format, the video settings'
    // antialiasing samples), then GraphicsManager over `root` (the install:
    // system/shaders/win). `fontFile`: a TrueType file for the text (face
    // 0); empty = no text drawn with face 0.
    bool init(Device& device, const std::filesystem::path& root, const render::VideoSettings& video,
              const render::RendererFlags& flags, const std::filesystem::path& fontFile, std::string* error);
    // Another TrueType file; its face index for text(), −1 when empty.
    int addFont(const std::filesystem::path& fontFile);

    // An image file as a kgl texture (kglCreateTextureFromFile: what
    // ResourceStore loads a GUI texture with); −1 when it cannot be read.
    // Its size in pixels.
    int loadPng(const std::filesystem::path& file, int& width, int& height);

    void begin();
    // GLRenderer::quad (0x1401ff420) in the colour; a texture through
    // GraphicsManager::setTexture at slot 0 and the textured quad. `angle`
    // ≠ 0: GLRenderer::quadCentredRotated (0x1401ff6b0) about the centre.
    void quad(float x, float y, float w, float h, int texture, float r, float g, float b, float a, float angle = 0.0f);
    // GLRenderer begin(eLines), two vertices, end.
    void line(float x0, float y0, float x1, float y1, float r, float g, float b, float a);
    // GLRenderer begin(eLinesStrip), the points (x, y pairs), end.
    void lineStrip(const std::vector<float>& points, float r, float g, float b, float a);
    // `size` in pixels of the virtual screen (the em size). (x, y) is the
    // top of the line at the alignment point; `face` from init (0) or
    // addFont.
    void text(const std::string& utf8, float x, float y, float size, Align align, float r, float g, float b, float a, int face = 0);
    // The recorded draws onto the frame's swapchain, over what it holds
    // (clear = false) or over black.
    void end(const Frame& frame, bool clear);

    render::GraphicsManager* graphics() { return graphics_.get(); }

    // The 3D scene, drawn in end() after GraphicsManager::beginScene and
    // before the screen-space mode — Game::onIdle's order (the Sim renders,
    // then the GUI). When set, end()'s own clear is skipped (the scene's
    // camera clears). Empty: none.
    void setScene(std::function<void(render::GraphicsManager&)> scene) { scene_ = std::move(scene); }
    // Game::evOnPreGUI's handlers (Game +0x1c8): drawn in end() after the
    // screen-space mode and before GUI::render's states. Empty: none.
    void setPreGui(std::function<void(render::GraphicsManager&)> preGui) { preGui_ = std::move(preGui); }

private:
    struct Texture {
        kgl::KGLTexture* texture = nullptr;
        int width = 0, height = 0;
    };
    struct Draw {
        enum class Kind { Quad, Line, LineStrip } kind = Kind::Quad;
        float x0 = 0, y0 = 0, x1 = 0, y1 = 0; // Quad: the corners; Line: the ends
        float r = 0, g = 0, b = 0, a = 0;
        kgl::KGLTexture* texture = nullptr;   // nullptr = untextured
        float angle = 0.0f;                   // radians about the centre
        std::vector<float> points;            // LineStrip
    };
    struct TextKey {
        std::string text;
        int face;
        int size100; // size · 100, rounded
        bool operator<(const TextKey& o) const {
            if (face != o.face) return face < o.face;
            return size100 != o.size100 ? size100 < o.size100 : text < o.text;
        }
    };
    struct CachedText {
        Texture texture;
        int lastFrame = 0;
    };

    void* fontFor(int face, float size);

    std::unique_ptr<render::GraphicsManager> graphics_;
    std::function<void(render::GraphicsManager&)> scene_;
    std::function<void(render::GraphicsManager&)> preGui_;
    bool kglReady_ = false;
    std::vector<Texture> textures_;
    std::vector<std::filesystem::path> fontFiles_; // by face
    std::vector<float> winAscentEm_;               // by face: OS/2 usWinAscent / unitsPerEm
    std::map<std::pair<int, int>, void*> fonts_;   // (face, size · 100) → TTF_Font*
    std::map<TextKey, CachedText> textCache_;
    int frameNumber_ = 0;
    std::vector<Draw> draws_;
};

// kglCreateFont (acs.exe 0x1400198b0) asks FW1FontWrapper for `family` at
// weight 400 (700 when bold), style normal (italic, DWRITE_FONT_STYLE 2,
// when italic), from `acFontCollection` — the DirectWrite collection
// CCollectionLoader (0x140017de0) builds from content/fonts/*.ttf. This
// finds that file in `fontsDir` by the fonts' own family name, weight and
// style; empty when none matches. DirectWrite's fallback when nothing
// matches is not ported.
std::filesystem::path findFont(const std::filesystem::path& fontsDir, const std::string& family, bool bold, bool italic = false);

} // namespace oac::gfx
