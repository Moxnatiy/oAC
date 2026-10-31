#pragma once

// Screen-space drawing: coloured and textured quads, and strings, in a
// virtual screen of the caller's size (the original's video settings width
// × height) stretched over the swapchain. What the original does with them
// is GLRenderer::quad / Font::blitString (KunosSim; FW1FontWrapper over
// DirectWrite for the text) — their shaders and blend state are not read:
// this modulates the texture by the colour and blends straight alpha
// (SRC_ALPHA, ONE_MINUS_SRC_ALPHA), which is not measured against a capture.

#include "gfx/device.h"

#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace oac::gfx {

enum class Align { Left, Center, Right };

class Screen2D {
public:
    ~Screen2D();
    // `fontFile`: a TrueType file for the text (face 0); empty = no text
    // drawn with face 0.
    bool init(Device& device, const std::filesystem::path& fontFile, std::string* error);
    // Another TrueType file; its face index for text(), −1 when empty.
    int addFont(const std::filesystem::path& fontFile);

    // A PNG as a texture (SDL_LoadPNG); -1 when it cannot be read. Its size in pixels.
    int loadPng(const std::filesystem::path& file, int& width, int& height);

    // The frame: draws are recorded, then end() renders them in order over
    // what the frame already holds (clear = false) or over black.
    void begin(float screenWidth, float screenHeight);
    void quad(float x, float y, float w, float h, int texture, float r, float g, float b, float a);
    // A horizontal or vertical line (GLRenderer eLines) as a 1-pixel quad
    // from (x0, y0) to (x1, y1). A vertical line on the pixel edge x lands in
    // the pixel column to its LEFT (x − 1): measured on the original's ESC
    // menu edge line at x = 100, drawn in column 99
    // (docs/research/01-running-the-original.md, captures/menu_orig). A
    // horizontal line takes the row below it — not measured.
    void line(float x0, float y0, float x1, float y1, float r, float g, float b, float a);
    // `size` in pixels of the virtual screen (the em size). (x, y) is the
    // top of the line at the alignment point; `face` from init (0) or
    // addFont.
    void text(const std::string& utf8, float x, float y, float size, Align align, float r, float g, float b, float a, int face = 0);
    void end(const Frame& frame, bool clear);

private:
    struct Texture {
        SDL_GPUTexture* texture = nullptr;
        int width = 0, height = 0;
    };
    struct Draw {
        float x0, y0, x1, y1;
        float r, g, b, a;
        SDL_GPUTexture* texture; // nullptr = untextured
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

    SDL_GPUTexture* upload(const void* rgba, int width, int height);
    void* fontFor(int face, float size);

    SDL_GPUDevice* gpu_ = nullptr;
    SDL_GPUGraphicsPipeline* pipeline_ = nullptr;
    SDL_GPUSampler* sampler_ = nullptr;
    SDL_GPUTexture* white_ = nullptr;
    std::vector<Texture> textures_;
    std::vector<std::filesystem::path> fontFiles_; // by face
    std::vector<float> winAscentEm_;               // by face: OS/2 usWinAscent / unitsPerEm
    std::map<std::pair<int, int>, void*> fonts_;   // (face, size · 100) → TTF_Font*
    std::map<TextKey, CachedText> textCache_;
    int frameNumber_ = 0;
    float screenWidth_ = 1, screenHeight_ = 1;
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
