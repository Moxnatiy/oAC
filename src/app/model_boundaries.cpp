#include "model_boundaries.h"

#include "core/math.h"

namespace oac::app {

namespace {

void walk(const model::Kn5Node& n, const core::mat44f& parentWS, ModelBoundariesCoordinates& b) {
    if (n.nodeClass == model::Kn5NodeClass::eMesh) {
        const core::mat44f& m = parentWS;
        for (const model::Kn5Vertex& v : n.vertices) {
            const float x = v.pos.x, y = v.pos.y, z = v.pos.z;
            // The sums as 0x140218ec0.. adds them.
            const float wx = y * m.M21 + x * m.M11 + z * m.M31 + m.M41;
            const float wz = x * m.M13 + y * m.M23 + z * m.M33 + m.M43;
            const float wy = y * m.M22 + x * m.M12 + z * m.M32 + m.M42;
            if (b.front == 0.0f || b.front < wz) b.front = wz;
            if (b.rear == 0.0f || wz < b.rear) b.rear = wz;
            if (b.left == 0.0f || wx < b.left) b.left = wx;
            if (b.right == 0.0f || b.right < wx) b.right = wx;
            if (b.top == 0.0f || b.top < wy) b.top = wy;
            if (b.bottom == 0.0f || wy < b.bottom) b.bottom = wy;
        }
    }
    // A transform's children see its world matrix (matrix · parent's).
    const core::mat44f ws = n.nodeClass == model::Kn5NodeClass::eTransform ? core::mulXM(n.matrix, parentWS) : parentWS;
    for (const auto& c : n.children) walk(c, ws, b);
}

} // namespace

ModelBoundariesCoordinates computeModelBoundaries(const model::Kn5File& collider) {
    ModelBoundariesCoordinates b;
    walk(collider.root, core::mat44f{}, b);
    return b;
}

} // namespace oac::app
