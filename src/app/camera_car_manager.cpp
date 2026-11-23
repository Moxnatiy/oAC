#include "camera_car_manager.h"

#include "core/transform.h"

#include <cmath>
#include <string>

namespace oac::app {

std::vector<CameraCarDefinition> initCameraCar(const std::optional<config::Ini>& ini) {
    std::vector<CameraCarDefinition> cams;
    if (!ini) return cams;
    int count = 0;
    while (ini->hasSection("CAMERA_" + std::to_string(count))) ++count;
    if (6 < count) count = 6;
    for (int i = 0; i < count; ++i) {
        CameraCarDefinition d;
        d.matrix = core::createLookAt({0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, {0.0f, 1.0f, 0.0f});
        d.fov = 60.0f;
        d.exposure = 40.0f;
        d.externalSound = true;
        const std::string sec = "CAMERA_" + std::to_string(i);
        if (!ini->hasSection(sec)) {
            d.matrix.M41 = static_cast<float>(-i);
            d.matrix.M42 = 4.0f;  // 0x40800000
            d.matrix.M43 = -4.0f; // 0xc0800000
            cams.push_back(d);
            continue;
        }
        // getFloat3: a missing key throws in the original; (0, 0, 0) here.
        const core::vec3f pos = ini->getVector3(sec, "POSITION").value_or(core::vec3f{});
        core::vec3f f = ini->getVector3(sec, "FORWARD").value_or(core::vec3f{});
        core::vec3f u = ini->getVector3(sec, "UP").value_or(core::vec3f{});
        float fov = ini->getFloat(sec, "FOV").value_or(0.0f);
        float exposure = ini->getFloat(sec, "EXPOSURE").value_or(0.0f);
        if (fov <= 0.0f) fov = 60.0f;            // 0x42700000
        if (exposure <= 0.0f) exposure = 40.0f;  // 0x42200000
        // The normalisations (0x1400d50bd..): length sqrt((x² + y²) + z²)
        // (the sums chained as the disassembly adds them), 1.0f / length,
        // each component multiplied; a zero length leaves the vector.
        auto norm = [](float& x, float& y, float& z) {
            const float l = std::sqrt(x * x + y * y + z * z);
            if (l != 0.0f) {
                const float inv = 1.0f / l;
                x = x * inv;
                y = inv * y;
                z = inv * z;
            }
        };
        norm(f.x, f.y, f.z);
        norm(u.x, u.y, u.z);
        // side = forward × up.
        float sx = u.z * f.y - u.y * f.z;
        float sy = u.x * f.z - u.z * f.x;
        float sz = u.y * f.x - u.x * f.y;
        norm(sx, sy, sz);
        // up = side × forward.
        float ux = sy * f.z - sz * f.y;
        float uy = sz * f.x - sx * f.z;
        float uz = sx * f.y - sy * f.x;
        norm(ux, uy, uz);
        // side = forward × up, again.
        sx = uz * f.y - uy * f.z;
        sy = ux * f.z - uz * f.x;
        sz = uy * f.x - ux * f.y;
        norm(sx, sy, sz);
        core::mat44f& m = d.matrix;
        m.M11 = sx; m.M12 = sy; m.M13 = sz; m.M14 = 0.0f;
        m.M21 = ux; m.M22 = uy; m.M23 = uz; m.M24 = 0.0f;
        m.M31 = -f.x; m.M32 = -f.y; m.M33 = -f.z; m.M34 = 0.0f;
        m.M41 = pos.x; m.M42 = pos.y; m.M43 = pos.z; m.M44 = 1.0f;
        d.fov = fov;
        d.exposure = exposure;
        if (ini->hasKey(sec, "EXTERNAL_SOUND")) d.externalSound = ini->getInt(sec, "EXTERNAL_SOUND").value_or(0) != 0;
        cams.push_back(d);
    }
    return cams;
}

void CameraCarManager::nextCamera(const std::vector<CameraCarDefinition>& cams) {
    currentCameraIndex = currentCameraIndex + 1;
    if (cams.size() <= currentCameraIndex) currentCameraIndex = 0;
}

void CameraCarManager::setCurrentCamera(unsigned index, const std::vector<CameraCarDefinition>& cams) {
    if (index < cams.size()) currentCameraIndex = index;
}

std::optional<CarCameraOut> CameraCarManager::update(const std::vector<CameraCarDefinition>& cams, const core::mat44f& body,
                                                     float minExposure, float maxExposure) {
    if (cams.size() <= currentCameraIndex) currentCameraIndex = 0;
    if (cams.empty()) return std::nullopt;
    const CameraCarDefinition& d = cams[currentCameraIndex];
    CarCameraOut o;
    o.fov = d.fov;
    o.exposure = d.exposure;
    o.minExposure = minExposure;
    o.maxExposure = maxExposure;
    // XMMatrixMultiply(definition (XMM0–3), bodyTransform->matrix) at
    // 0x1400c4926.
    o.matrix = core::mulXM(d.matrix, body);
    return o;
}

} // namespace oac::app
