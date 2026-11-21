#pragma once

// What a frame of the GUI draws, in the original's screen pixels (the video
// settings' width × height, y down), in order. GLRenderer's quads and lines
// and Font::blitString's strings (KunosSim) become these; the gfx side
// draws them.

#include <string>
#include <vector>

namespace oac::ui {

struct Color {
    float r = 0.0f, g = 0.0f, b = 0.0f, a = 0.0f;
};

enum class Align { Left, Center, Right };

// Font(eFontType, size, italic, bold) (KunosSim; Font::Font 0x140200bb0):
// the family is chosen by the type — "Segoe UI" for proportional,
// "Consolas" for monospaced (and for any other type); Font::getFontWrapper
// (0x1402010d0) passes italic and bold on to kglCreateFont (0x1400198b0).
enum class FontType { Proportional, Monospaced };

struct Font {
    FontType type = FontType::Proportional;
    float size = 0.0f; // Font::scale
    bool italic = false;
    bool bold = false;
};

struct DrawCmd {
    // Quad: GLRenderer::quad or begin(eQuads) and its four corners. Line:
    // begin(eLines) and two vertices. LineStrip: begin(eLinesStrip) and
    // `strip`'s vertices. Text: Font::blitString.
    enum class Kind { Quad, Line, LineStrip, Text } kind = Kind::Quad;
    Color color;
    // Quad: x0, y0 the top-left, x1, y1 the bottom-right; texture −1 =
    // untextured. Line: from (x0, y0) to (x1, y1).
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    // LineStrip: the vertices as x, y pairs.
    std::vector<float> strip;
    int texture = -1;
    // Quad: GLRenderer::quadCentredRotated's angle (0x1401ff6b0) in radians
    // about the quad's centre — a corner (dx, dy) goes to (dx cos − dy sin,
    // dx sin + dy cos): mat44f::createFromAxisAngle (0x1400571a0) about z,
    // row vectors.
    float angle = 0.0f;
    // Text at (x0, y0): the string (UTF-8), the font, its pixel size
    // (Font size · scale), the alignment.
    std::string text;
    FontType font = FontType::Proportional;
    bool italic = false, bold = false;
    float size = 0.0f;
    Align align = Align::Left;
};

using DrawList = std::vector<DrawCmd>;

// Font::blitString(x, y, text, scale, align) (0x140200e20): the string at
// the font's size times `scale` in the font's colour. The shadowed pass
// (Font::shadowed) is not ported: no caller read sets it.
inline DrawCmd blitString(const Font& f, float x, float y, std::string text, float scale, Align align, Color color) {
    DrawCmd t;
    t.kind = DrawCmd::Kind::Text;
    t.color = color;
    t.x0 = x;
    t.y0 = y;
    t.text = std::move(text);
    t.font = f.type;
    t.italic = f.italic;
    t.bold = f.bold;
    t.size = f.size * scale;
    t.align = align;
    return t;
}

// GLRenderer::quad(x, y, w, h) in the current colour, `texture` −1 for an
// untextured one.
inline DrawCmd quadCmd(float x, float y, float w, float h, Color color, int texture = -1) {
    DrawCmd q;
    q.color = color;
    q.x0 = x;
    q.y0 = y;
    q.x1 = x + w;
    q.y1 = y + h;
    q.texture = texture;
    return q;
}

} // namespace oac::ui
