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

// Font(eFontType, size) (KunosSim; Font::Font 0x140200bb0): the family is
// chosen by the type — "Segoe UI" for proportional, "Consolas" for
// monospaced.
enum class FontType { Proportional, Monospaced };

struct DrawCmd {
    enum class Kind { Quad, Line, Text } kind = Kind::Quad;
    Color color;
    // Quad: x0, y0 the top-left, x1, y1 the bottom-right; texture −1 =
    // untextured. Line: from (x0, y0) to (x1, y1).
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    int texture = -1;
    // Text at (x0, y0): the string (UTF-8), the font, its pixel size
    // (Font size · scale), the alignment.
    std::string text;
    FontType font = FontType::Proportional;
    float size = 0.0f;
    Align align = Align::Left;
};

using DrawList = std::vector<DrawCmd>;

} // namespace oac::ui
