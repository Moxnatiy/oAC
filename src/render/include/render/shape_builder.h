#pragma once

// ShapeBuilder (KunosSim; docs/functions/KunosSim.md "The sky"): the parts
// the sky uses.

#include "render/scene.h"

#include <memory>

namespace oac::render {

// getSpherePos(a, b) (0x140226e90): (0, 0, −1) through createFromAxisAngle(
// (0,1,0), a·k); that through createFromAxisAngle(p × (0, −1, 0), −(b·k)),
// normalised; each component floored to a multiple of 0.001 (×1000
// (0x141419720), the inlined floorf — CVTTSS2SI, the sign-bit correction,
// the value kept when exact or out of int range —, ×0.001 (0x3a83126f)).
// k = 0x3c8ef998.
core::vec3f getSpherePos(float a, float b);

// addQuadIndicesToMesh(mesh, a, b, c, d) (0x1402264d0): indices a, c, b,
// a, d, c.
void addQuadIndicesToMesh(Mesh& mesh, unsigned a, unsigned b, unsigned c, unsigned d);

// buildHemiSphere(radius, n, name) (0x1402267d0): a Mesh "HemiSphere";
// h = (1/n)·360 (0x1404b8654), v = (1/n)·180 (0x141419714); for i = −1 ..
// n − 1 and j = −1 .. n/2 − 1 a quad of four vertices getSpherePos(i·h,
// j·v), ((i+1)·h, j·v), ((i+1)·h, (j+1)·v), (i·h, (j+1)·v) — position
// ·radius, normal the point, tangent 0 — each given uv (asinf(n.y)·(1/π)
// + 0.5, (atan2f(n.z, n.x)·(1/π) + 1)·0.5) (1/π 0x3ea2f982); the seam:
// |uv.y[3] − uv.y[4]| or |uv.y[1] − uv.y[2]| (counted from the end) above
// 0.1 → uv.y[2] and uv.y[3] −= 1; the pole: |uv.x[1] − 1| and |uv.x[2] −
// 1| below 0.001 → uv.y[1] = uv.y[2] = (uv.y[4] + uv.y[3])·0.5; then the
// quad's indices.
std::unique_ptr<Mesh> buildHemiSphere(float radius, int n);

} // namespace oac::render
