#pragma once

// The bar colours the race control panels draw with. A header of the
// original defines them per translation unit (acs.pdb has a copy for each:
// colTitleBar at 0x1415158f0, 0x141515a10, 0x141515c50 …); every copy the
// race control reads holds the same bytes, initialised in .data.

#include "ui/draw_list.h"

namespace oac::app {

// colTitleBar (0x141515a10): 0x3f3d70a4, 0, 0, 0x3f800000.
inline constexpr ui::Color colTitleBar{0.74000001f, 0.0f, 0.0f, 1.0f};
// colDarkBar (0x141515a20): 0x3e570a3d ×3, 0x3f800000.
inline constexpr ui::Color colDarkBar{0.209999993f, 0.209999993f, 0.209999993f, 1.0f};
// colDarkTransp (0x141515a30): 0x3dcccccd ×3, 0x3f333333.
inline constexpr ui::Color colDarkTransp{0.100000001f, 0.100000001f, 0.100000001f, 0.699999988f};

} // namespace oac::app
