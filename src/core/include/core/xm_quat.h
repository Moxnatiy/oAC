#pragma once

// DirectXMath's quaternion functions as acs.exe has them (DirectXMath of
// the Windows 8.1 SDK, the SSE path), each a lane-by-lane model of the
// disassembly (ghidra_projects/decomp/xmquat.asm, xmtrig.asm;
// docs/functions/KunosSim.md, "Animations"). Every packed operation is IEEE
// per lane, so a scalar operation per lane, in the same order, gives the
// same bits; the shuffles decide which lanes meet.

#include "core/math.h"

namespace oac::core {

// XMQuaternionRotationMatrix (0x1400c4540): the quaternion of the rows
// M11..M33 as they are (a scaled matrix is not normalised first).
vec4f xmQuaternionRotationMatrix(const mat44f& m);

// XMQuaternionNormalize as quatpos(const mat44f&) inlines it
// (0x140207781..0x1402077ce): q / sqrt((x² + z²) + (y² + w²)); a lane is 0
// where the root is 0, QNaN where the length² is +inf.
vec4f xmQuaternionNormalize(const vec4f& q);

// XMVectorATan (0x140107670), XMVectorATan2 (0x140107420), XMVectorSin
// (0x140107790): DirectXMath's polynomial approximations, per lane.
float xmATan(float v);
float xmATan2(float y, float x);
float xmSin(float v);

// XMQuaternionSlerpV (0x140107300) with t splatted in every lane.
vec4f xmQuaternionSlerp(const vec4f& q0, const vec4f& q1, float t);

// XMMatrixRotationQuaternion as quatpos::lerp inlines it
// (0x140208d9e..): the rotation rows, the fourth column 0, the
// translation row (0, 0, 0, 1).
mat44f xmMatrixRotationQuaternion(const vec4f& q);

} // namespace oac::core
