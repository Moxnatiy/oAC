#include "gfx/debug_view.h"

#include <cmath>
#include <cstring>

namespace oac::gfx {
namespace {

// A fixed light and a height-free grey: a viewing aid, no relation to the
// original's lighting.
constexpr const char* kShader = R"MSL(
#include <metal_stdlib>
using namespace metal;

struct VertexIn {
    float3 position [[attribute(0)]];
    float3 normal   [[attribute(1)]];
};
struct VertexOut {
    float4 position [[position]];
    float3 normal;
};
struct Uniforms {
    float4x4 viewProj;
    float4x4 model;
};

vertex VertexOut debug_vertex(VertexIn in [[stage_in]], constant Uniforms& u [[buffer(0)]]) {
    VertexOut out;
    out.position = u.viewProj * (u.model * float4(in.position, 1.0));
    out.normal = (u.model * float4(in.normal, 0.0)).xyz;
    return out;
}

fragment float4 debug_fragment(VertexOut in [[stage_in]]) {
    float3 n = normalize(in.normal);
    float3 light = normalize(float3(0.4, 1.0, 0.3));
    float diffuse = abs(dot(n, light));
    float3 base = 0.5 + 0.5 * n;
    return float4(base * (0.35 + 0.65 * diffuse), 1.0);
}
)MSL";

SDL_GPUShader* createShader(SDL_GPUDevice* gpu, SDL_GPUShaderStage stage, const char* entry) {
    SDL_GPUShaderCreateInfo info{};
    info.code = reinterpret_cast<const Uint8*>(kShader);
    info.code_size = std::strlen(kShader);
    info.entrypoint = entry;
    info.format = SDL_GPU_SHADERFORMAT_MSL;
    info.stage = stage;
    info.num_uniform_buffers = stage == SDL_GPU_SHADERSTAGE_VERTEX ? 1 : 0;
    return SDL_CreateGPUShader(gpu, &info);
}

SDL_GPUBuffer* upload(SDL_GPUDevice* gpu, SDL_GPUBufferUsageFlags usage, const void* data, Uint32 size) {
    SDL_GPUBufferCreateInfo bufferInfo{};
    bufferInfo.usage = usage;
    bufferInfo.size = size;
    SDL_GPUBuffer* buffer = SDL_CreateGPUBuffer(gpu, &bufferInfo);
    if (buffer == nullptr) return nullptr;

    SDL_GPUTransferBufferCreateInfo transferInfo{};
    transferInfo.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
    transferInfo.size = size;
    SDL_GPUTransferBuffer* transfer = SDL_CreateGPUTransferBuffer(gpu, &transferInfo);
    if (transfer == nullptr) {
        SDL_ReleaseGPUBuffer(gpu, buffer);
        return nullptr;
    }
    std::memcpy(SDL_MapGPUTransferBuffer(gpu, transfer, false), data, size);
    SDL_UnmapGPUTransferBuffer(gpu, transfer);

    SDL_GPUCommandBuffer* commands = SDL_AcquireGPUCommandBuffer(gpu);
    SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(commands);
    SDL_GPUTransferBufferLocation source{transfer, 0};
    SDL_GPUBufferRegion destination{buffer, 0, size};
    SDL_UploadToGPUBuffer(copy, &source, &destination, false);
    SDL_EndGPUCopyPass(copy);
    SDL_SubmitGPUCommandBuffer(commands);
    SDL_ReleaseGPUTransferBuffer(gpu, transfer);
    return buffer;
}

} // namespace

Mat4 multiply(const Mat4& a, const Mat4& b) {
    Mat4 r{};
    for (int c = 0; c < 4; ++c) {
        for (int row = 0; row < 4; ++row) {
            float s = 0.0f;
            for (int k = 0; k < 4; ++k) s += a[k * 4 + row] * b[c * 4 + k];
            r[c * 4 + row] = s;
        }
    }
    return r;
}

Mat4 lookAtLH(const core::vec3f& eye, const core::vec3f& target, const core::vec3f& up) {
    auto sub = [](core::vec3f a, core::vec3f b) { return core::vec3f{a.x - b.x, a.y - b.y, a.z - b.z}; };
    auto cross = [](core::vec3f a, core::vec3f b) {
        return core::vec3f{a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
    };
    auto dot = [](core::vec3f a, core::vec3f b) { return a.x * b.x + a.y * b.y + a.z * b.z; };
    auto norm = [&](core::vec3f v) {
        const float l = std::sqrt(dot(v, v));
        return core::vec3f{v.x / l, v.y / l, v.z / l};
    };
    const auto z = norm(sub(target, eye));
    const auto x = norm(cross(up, z));
    const auto y = cross(z, x);
    // Rows x, y, z; translation -dot(axis, eye). Column-major storage.
    return {x.x, y.x, z.x, 0, x.y, y.y, z.y, 0, x.z, y.z, z.z, 0, -dot(x, eye), -dot(y, eye), -dot(z, eye), 1};
}

Mat4 perspectiveLH(float fovY, float aspect, float zNear, float zFar) {
    const float h = 1.0f / std::tan(fovY * 0.5f);
    const float w = h / aspect;
    const float q = zFar / (zFar - zNear);
    return {w, 0, 0, 0, 0, h, 0, 0, 0, 0, q, 1, 0, 0, -q * zNear, 0};
}

Mat4 orthoLH(float width, float height, float zNear, float zFar) {
    const float q = 1.0f / (zFar - zNear);
    return {2.0f / width, 0, 0, 0, 0, 2.0f / height, 0, 0, 0, 0, q, 0, 0, 0, -q * zNear, 1};
}

DebugView::~DebugView() {
    if (gpu_ == nullptr) return;
    if (pipeline_) SDL_ReleaseGPUGraphicsPipeline(gpu_, pipeline_);
    if (vertices_) SDL_ReleaseGPUBuffer(gpu_, vertices_);
    if (indices_) SDL_ReleaseGPUBuffer(gpu_, indices_);
}

bool DebugView::init(Device& device, const model::FlatGeometry& geometry, std::string* error) {
    gpu_ = device.gpu();
    auto fail = [error](const char* what) {
        if (error) *error = std::string(what) + ": " + SDL_GetError();
        return false;
    };
    SDL_GPUShader* vs = createShader(gpu_, SDL_GPU_SHADERSTAGE_VERTEX, "debug_vertex");
    SDL_GPUShader* fs = createShader(gpu_, SDL_GPU_SHADERSTAGE_FRAGMENT, "debug_fragment");
    if (!vs || !fs) return fail("shader");

    SDL_GPUVertexBufferDescription vb{};
    vb.slot = 0;
    vb.pitch = sizeof(model::FlatVertex);
    vb.input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX;
    SDL_GPUVertexAttribute attributes[2]{};
    attributes[0] = {0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, 0};
    attributes[1] = {1, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, 12};

    SDL_GPUColorTargetDescription color{};
    color.format = device.colorFormat();
    device.acquireDepthTarget(16, 16); // decides the depth format

    SDL_GPUGraphicsPipelineCreateInfo info{};
    info.vertex_shader = vs;
    info.fragment_shader = fs;
    info.vertex_input_state.vertex_buffer_descriptions = &vb;
    info.vertex_input_state.num_vertex_buffers = 1;
    info.vertex_input_state.vertex_attributes = attributes;
    info.vertex_input_state.num_vertex_attributes = 2;
    info.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    info.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
    info.depth_stencil_state.enable_depth_test = true;
    info.depth_stencil_state.enable_depth_write = true;
    info.depth_stencil_state.compare_op = SDL_GPU_COMPAREOP_LESS;
    info.target_info.color_target_descriptions = &color;
    info.target_info.num_color_targets = 1;
    info.target_info.depth_stencil_format = device.depthFormat();
    info.target_info.has_depth_stencil_target = true;
    pipeline_ = SDL_CreateGPUGraphicsPipeline(gpu_, &info);
    SDL_ReleaseGPUShader(gpu_, vs);
    SDL_ReleaseGPUShader(gpu_, fs);
    if (!pipeline_) return fail("pipeline");

    vertices_ = upload(gpu_, SDL_GPU_BUFFERUSAGE_VERTEX, geometry.vertices.data(),
                       static_cast<Uint32>(geometry.vertices.size() * sizeof(model::FlatVertex)));
    indices_ = upload(gpu_, SDL_GPU_BUFFERUSAGE_INDEX, geometry.indices.data(),
                      static_cast<Uint32>(geometry.indices.size() * sizeof(std::uint32_t)));
    if (!vertices_ || !indices_) return fail("geometry upload");
    indexCount_ = static_cast<Uint32>(geometry.indices.size());
    return true;
}

void DebugView::draw(Device& device, const Frame& frame, const Mat4& viewProj) {
    draw(device, frame, viewProj, {{0, indexCount_, core::mat44f{}}});
}

void DebugView::draw(Device& device, const Frame& frame, const Mat4& viewProj, const std::vector<DrawItem>& items) {
    SDL_GPUColorTargetInfo target{};
    target.texture = frame.swapchain;
    target.clear_color = SDL_FColor{0.42f, 0.55f, 0.70f, 1.0f};
    target.load_op = SDL_GPU_LOADOP_CLEAR;
    target.store_op = SDL_GPU_STOREOP_STORE;

    SDL_GPUDepthStencilTargetInfo depth{};
    depth.texture = device.acquireDepthTarget(frame.width, frame.height);
    depth.clear_depth = 1.0f;
    depth.load_op = SDL_GPU_LOADOP_CLEAR;
    depth.store_op = SDL_GPU_STOREOP_DONT_CARE;
    depth.stencil_load_op = SDL_GPU_LOADOP_DONT_CARE;
    depth.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;

    SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(frame.commands, &target, 1, &depth);
    SDL_BindGPUGraphicsPipeline(pass, pipeline_);
    SDL_GPUBufferBinding vb{vertices_, 0};
    SDL_BindGPUVertexBuffers(pass, 0, &vb, 1);
    SDL_GPUBufferBinding ib{indices_, 0};
    SDL_BindGPUIndexBuffer(pass, &ib, SDL_GPU_INDEXELEMENTSIZE_32BIT);
    for (const DrawItem& item : items) {
        if (item.indexCount == 0) continue;
        // viewProj then the model matrix: a row-vector matrix's 16 floats read
        // column-major are its transpose, so clip = VP · (M · p) is p · M · VP.
        float uniforms[32];
        std::memcpy(uniforms, viewProj.data(), sizeof(float) * 16);
        std::memcpy(uniforms + 16, &item.model.M11, sizeof(float) * 16);
        SDL_PushGPUVertexUniformData(frame.commands, 0, uniforms, sizeof(uniforms));
        SDL_DrawGPUIndexedPrimitives(pass, item.indexCount, 1, item.firstIndex, 0, 0);
    }
    SDL_EndGPURenderPass(pass);
}

} // namespace oac::gfx
