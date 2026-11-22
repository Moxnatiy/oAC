#pragma once

// PPFX::IGPUDevice — YEBIS's own device over D3D11 (GPUInterfaceDevice.cpp
// in its source tree; docs/functions/yebis.md, "IGPUDevice"). YEBIS's
// classes are not in acs.pdb (only its publics are): this layout is ours,
// the behaviour is the binary's; the binary's offsets are named beside the
// fields.

#include "yebis/d3d.h"
#include "yebis/gpu_buffer.h"
#include "yebis/gpu_surface.h"
#include "yebis/gpu_texture.h"

#include <cstdint>
#include <memory>
#include <vector>

namespace oac::yebis {

// EGPURENDERSTATEFLAG: bits 0..2 the blend mode (0 opaque, 1 alpha,
// 2 additive, 3 screen-like, 4 blend-factor), bits 3..4 the colour write
// mask (0 RGBA, 1 RGB, 2 A), bit 5 the scissor test. 64 values, 30 valid
// (InitializeDevice_CreateDeviceStates_RenderStateMode 0x1403d4b00).
// EGPUSAMPLERSTATEFLAG: bits 0..1 the filter (0 linear, no mips; 1 point,
// no mips; 2 linear with mips; 3 trilinear), bits 2..3 the address mode
// (0 border, 1 clamp, 2 mirror, 3 wrap) (…_SamplerStateMode 0x1403d4dd0).
constexpr int kRenderStateModes = 0x40;
constexpr int kSamplerStateModes = 0x10;
constexpr int kSamplerSlots = 20; // the sampler-mode cache, +0x9fc

// GPUDEVICE_PARAMETERS (0x18 bytes). CPostEffect::Initialize passes zeros
// and PFX_DEVICEPARAM's framebuffer view; a zero size is taken from the
// bound viewport (InitializeDeviceBuffers).
struct GPUDeviceParameters {
    std::uint32_t width = 0, height = 0; // +0x00, +0x04
    std::uint32_t unknown8 = 0, unknownC = 0; // +0x08, +0x0c: purpose not established
    d3d::View* framebuffer = nullptr;     // +0x10
};

// GPUVIEWPORT: integer rectangle, float depth range.
struct GPUViewport {
    std::uint32_t x = 0, y = 0, width = 0, height = 0;
    float minDepth = 0.0f, maxDepth = 1.0f;
};

class GPUDevice {
public:
    explicit GPUDevice(d3d::Device& device) : device_(device) {}

    // IGPUDevice::CreateDevice (0x1403d7da0) → InitializeDevice
    // (0x1403d4610). Returns false where the original fails.
    bool initializeDevice(const GPUDeviceParameters* params);

    // InitializeDevice_CreateDeviceStates (0x1403d4fa0).
    bool createDeviceStates();

    // GetDeviceFormatSupport (0x1403d7b90): D3D11_FORMAT_SUPPORT bits as
    // YEBIS's own flags, for resource kinds 3..6.
    std::uint32_t getDeviceFormatSupport(std::uint32_t resourceKind, d3d::Format f);
    // GetDeviceFormatUsageSupported (0x1403d7d00): the first format of the
    // list whose support covers `mask` (an UNKNOWN there is `fallback`),
    // else `fallback`.
    d3d::Format getDeviceFormatUsageSupported(std::uint32_t mask, std::uint32_t resourceKind,
                                              const d3d::Format* list, int n, d3d::Format fallback);
    // CheckDeviceFormat (0x1403d7cb0; vtable +0x260): kinds 3..6 only
    // (E_FAIL otherwise), true when the support covers `mask`.
    bool checkDeviceFormat(std::uint32_t mask, std::uint32_t resourceKind, d3d::Format f);

    // SetRenderTarget (0x1403d5740 = _ED3D10OMRENDERTARGETS 0x1403d5410),
    // SetDepthStencilSurface (0x1403d5750 = 0x1403d54f0), SetViewport
    // (0x1403d5970), GetViewport (0x1403d5a30).
    void setRenderTarget(std::uint32_t slot, GPUSurface* surface);
    void setDepthStencilSurface(GPUSurface* surface);
    // GetRenderTarget (0x1403d57c0; vtable +0x48), GetDepthStencilSurface
    // (0x1403d5810; +0x50): the surfaces kept (+0x8d0[slot], +0x910).
    GPUSurface* getRenderTarget(std::uint32_t slot) const { return renderTarget_[slot]; }
    GPUSurface* getDepthStencilSurface() const { return depthSurface_; }
    // Clear (0x1403d64c0; vtable +0x1a0): with flags bit 28 every colour
    // view of the render target in slot 0 cleared to `colour` (null → 0);
    // with flags & 3 its depth view cleared (those flags, depth, stencil).
    void clear(std::uint32_t flags, const float* colour, float depth, std::uint32_t stencil);
    void setViewport(const GPUViewport& v);
    GPUViewport getViewport();

    // IGPUDevice::CreateTexture (0x1403d6800): (width, height, levels,
    // usage, format, multisample, quality, out, flags) → IGPUTexture::
    // CreateTexture; a zero size is E_INVALIDARG (null here).
    GPUTexture* createTexture(std::uint32_t width, std::uint32_t height, std::uint32_t levels, std::uint32_t usage,
                              d3d::Format format, std::uint32_t multisample, std::uint32_t quality,
                              std::uint32_t flags);

    // IGPUDevice::CreateDepthStencilSurface (0x1403d70c0): (width, height,
    // format, multisample, quality, out, flags, …) → IGPUSurface::
    // CreateSurface with usage 2; a zero size is E_INVALIDARG (null).
    GPUSurface* createDepthStencilSurface(std::uint32_t width, std::uint32_t height, d3d::Format format,
                                          std::uint32_t multisample, std::uint32_t quality, std::uint32_t flags);
    // IGPUDevice::CreateSurface(w, h, format, out, flags) (0x1403d72b0;
    // vtable +0x218): IGPUSurface::CreateSurface with usage 0 — a staging
    // texture for flags bit 0 (CPU read); a zero size is E_INVALIDARG.
    GPUSurface* createSystemSurface(std::uint32_t width, std::uint32_t height, d3d::Format format,
                                    std::uint32_t flags);
    // IGPUDevice::CreateTexture(w, h, levels, usage, format, view, out)
    // (0x1403d6ba0; vtable +0x1e0): a zero size is E_INVALIDARG;
    // IGPUTexture::CreateTexture_GPUDEVICETEXTURE (0x140437040): the view
    // wrapped, `srgb` for R8G8B8A8_UNORM_SRGB or 72 + a bit of 0x8280049.
    GPUTexture* createTextureFromView(std::uint32_t width, std::uint32_t height, d3d::Format format,
                                      d3d::ShaderResourceView* view);

    // IGPUDevice::CreateVertexBuffer (0x1403d7620): (size, count, usage,
    // out, flags, init); IGPUDevice::CreateIndexBuffer (0x1403d77d0):
    // (size, count, format, usage, out, flags, init).
    GPUBuffer* createVertexBuffer(std::uint32_t size, std::uint32_t count, std::uint32_t usage, std::uint32_t flags,
                                  const void* init);
    GPUBuffer* createIndexBuffer(std::uint32_t size, std::uint32_t count, d3d::Format format, std::uint32_t usage,
                                 std::uint32_t flags, const void* init);

    // The render-state and sampler-state modes (both caches enabled:
    // ms_bEnableRenderStateModeCache 0x141521a68 and
    // ms_bEnableSamplerStateModeCache 0x141521a69 are 1 in .data).
    // InvalidateRenderStateModeCache (0x1403d5fe0, vtable +0x130): +0x9e4 =
    // −1. InvalidateSamplerStateModeCache (0x1403d6000, +0x138): all 20
    // slots −1. SetRenderStateMode (0x1403d6200, +0x148): +0x9e8 (< 0x40).
    void invalidateRenderStateModeCache() { renderStateCache_ = 0xffffffffu; }
    void invalidateSamplerStateModeCache() {
        for (auto& s : samplerCache_) s = 0xffffffffu;
    }
    bool setRenderStateMode(std::uint32_t mode);
    // ApplyRenderStateMode (0x1403d60a0, +0x140): −1 the mode set; with
    // `cached` and the cache equal, nothing; else the blend state (bits
    // 0..4 changed: OMSetBlendState(mode's, blend colour +0x9ec, ~0)) and
    // the rasterizer (bit 5 changed: RSSetState(mode's)); the cache = mode.
    bool applyRenderStateMode(std::uint32_t mode, bool cached);
    // ApplySamplerStateMode(slot, mode, cached) (0x1403d6340, +0x190):
    // slots 0..15 PSSetSamplers, 16..19 VSSetSamplers, when the filter
    // (bits 0..1) or the address (bits 2..3) differ from the cache.
    bool applySamplerStateMode(std::uint32_t slot, std::uint32_t mode, bool cached);
    // ApplyDefaultStatesForDrawRect (0x1403d6460): RSSetState,
    // OMSetDepthStencilState(…, 0), OMSetBlendState(…, null, ~0) of the
    // draw-rect defaults (+0x28, +0x30, +0x38).
    void applyDefaultStatesForDrawRect();
    // The index buffer DrawIndices draws with (+0x998, offset +0x9a0).
    void setIndices(GPUBuffer* b, std::uint32_t offset) {
        indices_ = b;
        indexOffset_ = offset;
    }
    // DrawIndices(primitive, count, start, …) (0x1403d6730, +0x1d0):
    // IASetIndexBuffer(the buffer's current ring entry, its format,
    // +0x9a0), IASetPrimitiveTopology(primitive), DrawIndexed(count,
    // start, 0); no index buffer is an error.
    bool drawIndices(std::uint32_t primitive, std::uint32_t count, std::uint32_t start);
    // +0x4c0: 128 null views, bound to clear a stage's resources.
    d3d::ShaderResourceView* const* nullViews() const { return nullViews_; }

    d3d::Device& d3d() { return device_; }
    void own(GPUSurface* s) { surfaces_.emplace_back(s); }
    void own(GPUTexture* t) { textures_.emplace_back(t); }
    void own(GPUBuffer* b) { buffers_.emplace_back(b); }

    GPUSurface* backBuffer() const { return backBuffer_; }
    GPUSurface* depthStencil() const { return depthStencilBuffer_; }
    const GPUDeviceParameters& parameters() const { return params_; }
    d3d::Object* drawRectRasterizer() const { return drawRectRasterizer_; }
    d3d::Object* drawRectDepthStencil() const { return drawRectDepthStencil_; }
    d3d::Object* drawRectBlend() const { return drawRectBlend_; }
    d3d::Object* renderStateBlend(int mode) const { return renderState_[mode].blend; }
    d3d::Object* renderStateRasterizer(int mode) const { return renderState_[mode].rasterizer; }
    d3d::Object* samplerState(int mode) const { return sampler_[mode]; }
    std::uint32_t renderStateMode() const { return renderStateMode_; }
    // A byte of the capability words +0x8c0 (0x1000000), +0x8c4 (0x10001)
    // and +0x8c8 (occlusion queries) — read byte-wise by the effects:
    // +0x8c0 (0), +0x8c3 (1, the depth-texture path), +0x8c4 (1, depth
    // textures supported). What each byte means: not established beyond
    // where it is read.
    std::uint8_t capabilityByte(std::uint32_t offset) const;

private:
    void createDrawRectDefaultStates();
    void createRenderStateMode(int mode);
    void createSamplerStateMode(int mode);
    bool initializeDeviceBuffers();

    d3d::Device& device_;
    std::vector<std::unique_ptr<GPUSurface>> surfaces_;
    std::vector<std::unique_ptr<GPUTexture>> textures_;
    std::vector<std::unique_ptr<GPUBuffer>> buffers_;
    // The static ms_GPUDeviceParameters (0x14155e3c8).
    GPUDeviceParameters params_;
    // +0x28, +0x30, +0x38.
    d3d::Object* drawRectRasterizer_ = nullptr;
    d3d::Object* drawRectDepthStencil_ = nullptr;
    d3d::Object* drawRectBlend_ = nullptr;
    // +0x40 + mode·0x10: the blend state, then the rasterizer state.
    struct RenderState {
        d3d::Object* blend = nullptr;
        d3d::Object* rasterizer = nullptr;
    } renderState_[kRenderStateModes];
    d3d::Object* sampler_[kSamplerStateModes] = {}; // +0x440 + mode·8
    GPUSurface* renderTarget_[8] = {};   // +0x8d0
    GPUSurface* depthSurface_ = nullptr; // +0x910
    std::uint32_t unknown8c0_ = 0, unknown8c4_ = 0; // +0x8c0 = 0x1000000, +0x8c4 = 0x10001: purpose not established
    bool occlusionQuery_ = false;        // +0x8c8: IGPUQueryOcclusion::IsSupported
    GPUViewport viewport_;               // +0x9a4: the back buffer's
    GPUSurface* backBuffer_ = nullptr;          // +0x9c0
    GPUSurface* depthStencilBuffer_ = nullptr;  // +0x9c8
    bool viewportHeightReverse_ = false; // +0x9d4
    std::uint32_t viewportReverseHeight_ = 0; // +0x9d8
    float viewportPixelOffset_[2] = {};  // +0x9dc
    std::uint32_t renderStateCache_ = 0; // +0x9e4: −1 invalid
    std::uint32_t renderStateMode_ = 0;  // +0x9e8
    float blendColor_[4] = {};           // +0x9ec
    std::uint32_t samplerCache_[kSamplerSlots] = {}; // +0x9fc: −1 invalid
    GPUBuffer* indices_ = nullptr;       // +0x998
    std::uint32_t indexOffset_ = 0;      // +0x9a0
    d3d::ShaderResourceView* nullViews_[128] = {}; // +0x4c0
};

} // namespace oac::yebis
