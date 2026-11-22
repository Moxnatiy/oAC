#include "yebis/gpu_device.h"

#include "yebis/gpu_format.h"

#include <cstring>

namespace oac::yebis {

using namespace d3d;

namespace {

// FLT_MAX, YEBIS's "every mip" (acs.pdb `__real_7f7fffff`).
constexpr float kFltMax = 3.40282347e+38f;

// The rasterizer every YEBIS pass draws with: solid, no culling,
// counter-clockwise front, no depth clip, multisampling on
// (_DrawRectDefaultStates 0x1403d48c0, the 16-byte constant at
// 0x140522370 = {3, 1, 1, 0} and the zeros after it).
RasterizerDesc passRasterizer(bool scissor) {
    RasterizerDesc r{};
    r.fillMode = kFillSolid;
    r.cullMode = kCullNone;
    r.frontCounterClockwise = 1;
    r.scissorEnable = scissor ? 1 : 0;
    r.multisampleEnable = 1;
    return r;
}

// GetViewport's rounding: + 0.49999 (acs.pdb `__real_3efffeb0`), then a
// 64-bit truncation (CVTTSS2SI RAX) kept to 32 bits (0x1403d5aa0).
constexpr float kViewportRound = 0.49998999f;
std::uint32_t roundViewport(float f) {
    return static_cast<std::uint32_t>(static_cast<std::int64_t>(f + kViewportRound));
}

} // namespace

// IGPUDevice::InitializeDevice (0x1403d4610): the context and its device
// kept, the parameters copied to the static ms_GPUDeviceParameters, the
// states, the buffers; then ms_pGPUDevice, occlusion queries (always
// supported: IGPUQueryOcclusion::IsSupported 0x140438ec0 returns true),
// two fields of purpose not established, and the state caches through the
// vtable: InvalidateRenderStateModeCache (+0x130), InvalidateSampler…(−1)
// (+0x138), SetRenderStateMode(0) (+0x148), SetRenderStateMode_BlendColor
// (0, 0, 0, 0) (+0x188, which invalidates the render cache again).
bool GPUDevice::initializeDevice(const GPUDeviceParameters* params) {
    params_ = params ? *params : GPUDeviceParameters{};
    createDeviceStates();
    if (!initializeDeviceBuffers()) return false;
    occlusionQuery_ = true;
    unknown8c0_ = 0x1000000;
    unknown8c4_ = 0x10001;
    renderStateCache_ = 0xffffffffu;
    for (std::uint32_t& s : samplerCache_) s = 0xffffffffu;
    renderStateMode_ = 0;
    for (float& c : blendColor_) c = 0.0f;
    renderStateCache_ = 0xffffffffu;
    return true;
}

// IGPUDevice::InitializeDeviceBuffers (0x1403d4330).
bool GPUDevice::initializeDeviceBuffers() {
    backBuffer_ = nullptr;
    depthStencilBuffer_ = nullptr;
    // A zero size in the parameters is the bound viewport's (vtable +0x80,
    // GetViewport).
    const GPUViewport vp = getViewport();
    if (params_.width == 0) params_.width = vp.width;
    if (params_.height == 0) params_.height = vp.height;
    // The back buffer: the parameters' view, else the bound render target.
    View* view = params_.framebuffer;
    if (!view) {
        RenderTargetView* bound = nullptr;
        device_.omGetRenderTargets(1, &bound, nullptr);
        view = bound;
    }
    if (!view) return false; // E_FAIL
    backBuffer_ = GPUSurface::createDefaultDeviceSurface(*this, 3, view);
    // The bound depth view becomes a kind-4 default surface, which
    // CreateSurface_D3DDefaultDeviceSurface does not make: always null.
    DepthStencilView* depth = nullptr;
    device_.omGetRenderTargets(0, nullptr, &depth);
    depthStencilBuffer_ = depth ? GPUSurface::createDefaultDeviceSurface(*this, 4, depth) : nullptr;

    viewport_ = {0, 0, backBuffer_->pixelDesc().width, backBuffer_->pixelDesc().height, 0.0f, 1.0f};
    viewportHeightReverse_ = false; // SetViewportHeightReverse(false, 0) (+0x1b0)
    viewportReverseHeight_ = 0;
    viewportPixelOffset_[0] = viewportPixelOffset_[1] = 0.0f; // SetViewportPixelOffset(0, 0) (+0x1b8)
    setRenderTarget(0, backBuffer_);              // +0x30
    setDepthStencilSurface(depthStencilBuffer_); // +0x38
    return true;
}

GPUTexture* GPUDevice::createTexture(std::uint32_t width, std::uint32_t height, std::uint32_t levels,
                                     std::uint32_t usage, Format format, std::uint32_t multisample,
                                     std::uint32_t quality, std::uint32_t flags) {
    if (width == 0 || height == 0) return nullptr;
    return GPUTexture::create(*this, width, height, levels, format, multisample, quality, usage, flags);
}

GPUSurface* GPUDevice::createDepthStencilSurface(std::uint32_t width, std::uint32_t height, Format format,
                                                 std::uint32_t multisample, std::uint32_t quality,
                                                 std::uint32_t flags) {
    if (width == 0 || height == 0) return nullptr;
    return GPUSurface::createSurface(*this, width, height, format, 2, multisample, quality, flags);
}

GPUTexture* GPUDevice::createTextureFromView(std::uint32_t width, std::uint32_t height, Format format,
                                             ShaderResourceView* view) {
    if (width == 0 || height == 0) return nullptr;
    const bool srgb = format != 0 && (format == 29 || (format - 72u < 0x1c && ((0x8280049u >> (format - 72u)) & 1)));
    return GPUTexture::createFromView(*this, view, srgb);
}

GPUSurface* GPUDevice::createSystemSurface(std::uint32_t width, std::uint32_t height, Format format,
                                           std::uint32_t flags) {
    if (width == 0 || height == 0) return nullptr;
    return GPUSurface::createSurface(*this, width, height, format, 0, 0, 0, flags);
}

std::uint8_t GPUDevice::capabilityByte(std::uint32_t offset) const {
    if (offset >= 0x8c0 && offset < 0x8c4) return static_cast<std::uint8_t>(unknown8c0_ >> (8 * (offset - 0x8c0)));
    if (offset >= 0x8c4 && offset < 0x8c8) return static_cast<std::uint8_t>(unknown8c4_ >> (8 * (offset - 0x8c4)));
    if (offset == 0x8c8) return occlusionQuery_ ? 1 : 0;
    return 0;
}

GPUBuffer* GPUDevice::createVertexBuffer(std::uint32_t size, std::uint32_t count, std::uint32_t usage,
                                         std::uint32_t flags, const void* init) {
    return GPUBuffer::create(*this, GPUBuffer::kVertex, size, count, usage, flags, init);
}

GPUBuffer* GPUDevice::createIndexBuffer(std::uint32_t size, std::uint32_t count, Format format, std::uint32_t usage,
                                        std::uint32_t flags, const void* init) {
    return GPUBuffer::create(*this, GPUBuffer::kIndex, size, count, usage, flags, init, format);
}

Format GPUDevice::getDeviceFormatUsageSupported(std::uint32_t mask, std::uint32_t resourceKind, const Format* list,
                                                int n, Format fallback) {
    for (int i = 0; i < n; ++i)
        if ((getDeviceFormatSupport(resourceKind, list[i]) & mask) == mask) return list[i] ? list[i] : fallback;
    return fallback;
}

bool GPUDevice::checkDeviceFormat(std::uint32_t mask, std::uint32_t resourceKind, Format f) {
    if (resourceKind - 3u > 3u) return false;
    return (getDeviceFormatSupport(resourceKind, f) & mask) == mask;
}

std::uint32_t GPUDevice::getDeviceFormatSupport(std::uint32_t resourceKind, Format f) {
    if (resourceKind - 3u >= 4u) return 0;
    const std::uint32_t s = device_.checkFormatSupport(f);
    std::uint32_t r = (s >> 14) & 1;      // RENDER_TARGET
    if ((s >> 16) & 1) r |= 2;            // DEPTH_STENCIL
    if (s & 0x20) r |= 0x10000000;        // TEXTURE2D
    if (s & 0x80) r |= 0x20000000;        // TEXTURECUBE
    if (s & 0x40) r |= 0x40000000;        // TEXTURE3D
    if (s & 0x20) r |= 0x20000;           // TEXTURE2D again, another flag
    if ((s >> 15) & 1) r |= 0x80000;      // BLENDABLE
    if (isSrgbFormat(f)) r |= 0x50000;
    if (isSrgbFormat(f)) r |= 0x40000;    // GPUUtil_IsForceSrgbWriteFormat
    return r;
}

// SetRenderTarget: the surface's output-merger arrays bound as they are
// (count, colour views, depth view), the surface kept in its slot, and for
// a surface the viewport set to its size (vtable +0x78).
void GPUDevice::setRenderTarget(std::uint32_t slot, GPUSurface* surface) {
    if (surface) device_.omSetRenderTargets(surface->omCount(), surface->omRenderTargets(), surface->omDepthStencil());
    else if (slot == 0) device_.omSetRenderTargets(0, nullptr, nullptr);
    renderTarget_[slot] = surface;
    if (surface) setViewport({0, 0, surface->pixelDesc().width, surface->pixelDesc().height, 0.0f, 1.0f});
}

// SetDepthStencilSurface: null unbinds a bound depth view (the colour
// views kept); the surface kept.
void GPUDevice::setDepthStencilSurface(GPUSurface* surface) {
    if (!surface) {
        RenderTargetView* rtv[8] = {};
        DepthStencilView* dsv = nullptr;
        device_.omGetRenderTargets(8, rtv, &dsv);
        if (dsv) device_.omSetRenderTargets(8, rtv, nullptr);
    }
    depthSurface_ = surface;
}

bool GPUDevice::setRenderStateMode(std::uint32_t mode) {
    if (mode >= 0x40) return false;
    renderStateMode_ = mode;
    return true;
}

bool GPUDevice::applyRenderStateMode(std::uint32_t mode, bool cached) {
    if (mode == 0xffffffffu) mode = renderStateMode_;
    if (mode > 0x3f) return false;
    renderStateMode_ = mode;
    if (cached && mode == renderStateCache_) return true;
    const std::uint32_t c = renderStateCache_;
    const bool blend = c == 0xffffffffu || ((c ^ mode) & 7) != 0 || ((c ^ mode) & 0x18) != 0;
    const bool raster = c == 0xffffffffu || ((c ^ mode) & 0x20) != 0;
    if (blend) device_.omSetBlendState(renderState_[mode].blend, blendColor_, 0xffffffffu);
    if (raster) device_.rsSetState(renderState_[mode].rasterizer);
    renderStateCache_ = mode;
    return true;
}

bool GPUDevice::applySamplerStateMode(std::uint32_t slot, std::uint32_t mode, bool cached) {
    if (mode > 0xf || slot > 0x13) return false;
    if (cached && mode == samplerCache_[slot]) return true;
    const std::uint32_t c = samplerCache_[slot];
    const bool filter = c == 0xffffffffu || ((c ^ mode) & 3) != 0;
    const bool address = c == 0xffffffffu || ((c ^ mode) & 0xc) != 0;
    if (filter || address) {
        d3d::Object* s = sampler_[mode];
        if (slot < 0x10) device_.setSamplers(d3d::Stage::PS, slot, 1, &s);
        else device_.setSamplers(d3d::Stage::VS, slot - 0x10, 1, &s);
    }
    samplerCache_[slot] = mode;
    return true;
}

void GPUDevice::applyDefaultStatesForDrawRect() {
    device_.rsSetState(drawRectRasterizer_);
    device_.omSetDepthStencilState(drawRectDepthStencil_, 0);
    device_.omSetBlendState(drawRectBlend_, nullptr, 0xffffffffu);
}

bool GPUDevice::drawIndices(std::uint32_t primitive, std::uint32_t count, std::uint32_t start) {
    if (!indices_) return false;
    device_.iaSetIndexBuffer(indices_->buffer(indices_->current()), indices_->indexFormat(), indexOffset_);
    device_.iaSetPrimitiveTopology(primitive);
    device_.drawIndexed(count, start, 0);
    return true;
}

void GPUDevice::clear(std::uint32_t flags, const float* colour, float depth, std::uint32_t stencil) {
    const float c[4] = {colour ? colour[0] : 0.0f, colour ? colour[1] : 0.0f, colour ? colour[2] : 0.0f,
                        colour ? colour[3] : 0.0f};
    const GPUSurface* rt = renderTarget_[0];
    if (!rt) return;
    if ((flags >> 28) & 1)
        for (std::uint32_t i = 0; i < rt->omCount(); ++i)
            if (rt->omRenderTargets()[i]) device_.clearRenderTargetView(rt->omRenderTargets()[i], c);
    if ((flags & 3) && rt->omDepthStencil())
        device_.clearDepthStencilView(rt->omDepthStencil(), flags & 3, depth, static_cast<std::uint8_t>(stencil));
}

void GPUDevice::setViewport(const GPUViewport& v) {
    const Viewport d{static_cast<float>(v.x), static_cast<float>(v.y), static_cast<float>(v.width),
                     static_cast<float>(v.height), v.minDepth, v.maxDepth};
    device_.rsSetViewports(1, &d);
}

GPUViewport GPUDevice::getViewport() {
    std::uint32_t n = 1;
    Viewport d{}; // the original's stack is not initialised: with no viewport bound it reads garbage
    device_.rsGetViewports(&n, &d);
    GPUViewport v;
    v.x = roundViewport(d.topLeftX);
    v.y = roundViewport(d.topLeftY);
    v.width = roundViewport(d.width);
    v.height = roundViewport(d.height);
    v.minDepth = d.minDepth;
    v.maxDepth = d.maxDepth;
    return v;
}

bool GPUDevice::createDeviceStates() {
    createDrawRectDefaultStates();
    for (int mode = 0; mode < kRenderStateModes; ++mode) createRenderStateMode(mode);
    for (int mode = 0; mode < kSamplerStateModes; ++mode) createSamplerStateMode(mode);
    return true;
}

// IGPUDevice::InitializeDevice_CreateDeviceStates_DrawRectDefaultStates
// (0x1403d48c0): a rasterizer, a depth-stencil and a blend state, in that
// order (ID3D11Device vtable +0xb0, +0xa8, +0xa0).
void GPUDevice::createDrawRectDefaultStates() {
    drawRectRasterizer_ = device_.createRasterizerState(passRasterizer(false));

    // Depth off, no writes, ALWAYS; stencil off with masks 0xff and KEEP /
    // ALWAYS on both faces (constants 0x140522380, 0x1405223b0).
    DepthStencilDesc ds{};
    ds.depthFunc = kComparisonAlways;
    ds.stencilReadMask = 0xff;
    ds.stencilWriteMask = 0xff;
    ds.frontFace = {kStencilOpKeep, kStencilOpKeep, kStencilOpKeep, kComparisonAlways};
    ds.backFace = ds.frontFace;
    drawRectDepthStencil_ = device_.createDepthStencilState(ds);

    // Blending off, ONE/ONE/ADD, every channel written (0x140522390,
    // 0x1405223a0, write mask 0xf).
    BlendDesc b{};
    b.renderTarget[0] = {0, kBlendOne, kBlendOne, kBlendOpAdd, kBlendOne, kBlendOne, kBlendOpAdd, 0xf};
    drawRectBlend_ = device_.createBlendState(b);
}

// IGPUDevice::InitializeDevice_CreateDeviceStates_RenderStateMode
// (0x1403d4b00): for a valid mode a blend state, then a rasterizer state
// (scissor from bit 5); an invalid mode returns 1 and makes nothing.
void GPUDevice::createRenderStateMode(int mode) {
    const int blend = mode & 7, mask = (mode >> 3) & 3, scissor = (mode >> 5) & 1;
    if (blend > 4 || mask > 2) return;

    BlendDesc b{};
    RenderTargetBlendDesc& t = b.renderTarget[0];
    t.blendOp = kBlendOpAdd;
    t.blendOpAlpha = kBlendOpAdd;
    switch (blend) {
    case 0: // opaque
        t = {0, kBlendOne, kBlendOne, kBlendOpAdd, kBlendOne, kBlendOne, kBlendOpAdd, 0};
        break;
    case 1: // alpha: SRC_ALPHA, INV_SRC_ALPHA
        t = {1, kBlendSrcAlpha, kBlendInvSrcAlpha, kBlendOpAdd, kBlendSrcAlpha, kBlendInvSrcAlpha, kBlendOpAdd, 0};
        break;
    case 2: // additive: ONE, ONE
        t = {1, kBlendOne, kBlendOne, kBlendOpAdd, kBlendOne, kBlendOne, kBlendOpAdd, 0};
        break;
    case 3: // ONE, INV_SRC_COLOR; alpha ONE, INV_SRC_ALPHA
        t = {1, kBlendOne, kBlendInvSrcColor, kBlendOpAdd, kBlendOne, kBlendInvSrcAlpha, kBlendOpAdd, 0};
        break;
    default: // 4: ONE, INV_BLEND_FACTOR on both
        t = {1, kBlendOne, kBlendInvBlendFactor, kBlendOpAdd, kBlendOne, kBlendInvBlendFactor, kBlendOpAdd, 0};
        break;
    }
    static constexpr std::uint8_t kMask[3] = {0xf, 0x7, 0x8};
    t.renderTargetWriteMask = kMask[mask];
    renderState_[mode].blend = device_.createBlendState(b);
    renderState_[mode].rasterizer = device_.createRasterizerState(passRasterizer(scissor != 0));
}

// IGPUDevice::InitializeDevice_CreateDeviceStates_SamplerStateMode
// (0x1403d4dd0). The W address is always CLAMP; anisotropy 1, LOD bias 0,
// no comparison, a black transparent border, MinLOD 0.
void GPUDevice::createSamplerStateMode(int mode) {
    const int filter = mode & 3, address = (mode >> 2) & 3;
    SamplerDesc s{};
    s.maxAnisotropy = 1;
    switch (filter) {
    case 0: s.filter = kFilterMinMagLinearMipPoint; s.maxLOD = 0.0f; break;
    case 1: s.filter = kFilterMinMagMipPoint; s.maxLOD = 0.0f; break;
    case 2: s.filter = kFilterMinMagLinearMipPoint; s.maxLOD = kFltMax; break;
    default: s.filter = kFilterMinMagMipLinear; s.maxLOD = kFltMax; break;
    }
    static constexpr std::uint32_t kAddress[4] = {kAddressBorder, kAddressClamp, kAddressMirror, kAddressWrap};
    s.addressU = s.addressV = kAddress[address];
    s.addressW = kAddressClamp;
    sampler_[mode] = device_.createSamplerState(s);
}

} // namespace oac::yebis
