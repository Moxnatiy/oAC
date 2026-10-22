#pragma once

// The debug geometry view: world-space triangles drawn with a normal-based
// shade. **Not the original's renderer** — none of KunosSim's shaders, passes
// or camera is reversed yet; this exists to see that the data loads and sits
// where it should. Its projection follows Direct3D's conventions (left-handed
// view, depth 0..1), the API the original is written for; whether the image
// matches the original's is to be checked against a capture.

#include "gfx/device.h"
#include "model/kn5_flatten.h"

#include <array>
#include <vector>

namespace oac::gfx {

// Column-major 4x4 for the shader (clip = M * v).
using Mat4 = std::array<float, 16>;

Mat4 lookAtLH(const core::vec3f& eye, const core::vec3f& target, const core::vec3f& up);
Mat4 perspectiveLH(float fovY, float aspect, float zNear, float zFar);
Mat4 orthoLH(float width, float height, float zNear, float zFar);
Mat4 multiply(const Mat4& a, const Mat4& b); // a * b

// A range of the geometry's indices drawn under its own model matrix (row
// vectors, applied before viewProj).
struct DrawItem {
    Uint32 firstIndex = 0, indexCount = 0;
    core::mat44f model;
};

class DebugView {
public:
    ~DebugView();
    bool init(Device& device, const model::FlatGeometry& geometry, std::string* error);
    void draw(Device& device, const Frame& frame, const Mat4& viewProj); // everything, identity model
    void draw(Device& device, const Frame& frame, const Mat4& viewProj, const std::vector<DrawItem>& items);

private:
    SDL_GPUDevice* gpu_ = nullptr;
    SDL_GPUGraphicsPipeline* pipeline_ = nullptr;
    SDL_GPUBuffer* vertices_ = nullptr;
    SDL_GPUBuffer* indices_ = nullptr;
    Uint32 indexCount_ = 0;
};

} // namespace oac::gfx
