#pragma once

// DirectX::XMMatrixInverse as acs.exe has it (0x14006c280): DirectXMath's
// SSE path, 105 packed instructions, here a lane-by-lane model of each
// one, in the disassembly's order (ghidra_projects/decomp/xminverse.asm)
// — the shuffles decide which products are summed in which order, so the
// bits follow only if the sequence does. The determinant is splatted and
// 1/det is DIVPS (g_XMOne at 0x141417640), each row times it.

#include "core/math.h"

namespace oac::core {

// The inverse of `m`; `determinant` (when not null) gets the determinant
// (the original's optional first argument, written when RCX ≠ 0).
mat44f xmMatrixInverse(const mat44f& m, float* determinant = nullptr);

} // namespace oac::core
