#pragma once

// The seam under our YEBIS: the part of Direct3D 11 that YEBIS's own GPU
// layer (PPFX::IGPUDevice and its resources, docs/functions/yebis.md)
// calls, as plain C++. The descriptions have D3D11's layout and values
// field for field (static_asserts below), so the same bytes describe the
// same state on either side: the oracle's recording device
// (tools/yebis_oracle) hands the original's descriptions to the same log
// formatter (d3d_log.h) our recorder uses, and the two logs compare line
// by line. Backends: Recorder (d3d_recorder.h); SDL_GPU later.

#include <cstddef>
#include <cstdint>
#include <vector>

namespace oac::yebis::d3d {

using Format = std::uint32_t; // DXGI_FORMAT's values
using Bool = std::int32_t;    // Win32 BOOL

struct RenderTargetBlendDesc {
    Bool blendEnable;
    std::uint32_t srcBlend, destBlend, blendOp;
    std::uint32_t srcBlendAlpha, destBlendAlpha, blendOpAlpha;
    std::uint8_t renderTargetWriteMask;
};
struct BlendDesc {
    Bool alphaToCoverageEnable;
    Bool independentBlendEnable;
    RenderTargetBlendDesc renderTarget[8];
};
struct DepthStencilOpDesc {
    std::uint32_t stencilFailOp, stencilDepthFailOp, stencilPassOp, stencilFunc;
};
struct DepthStencilDesc {
    Bool depthEnable;
    std::uint32_t depthWriteMask;
    std::uint32_t depthFunc;
    Bool stencilEnable;
    std::uint8_t stencilReadMask, stencilWriteMask;
    DepthStencilOpDesc frontFace, backFace;
};
struct RasterizerDesc {
    std::uint32_t fillMode, cullMode;
    Bool frontCounterClockwise;
    std::int32_t depthBias;
    float depthBiasClamp, slopeScaledDepthBias;
    Bool depthClipEnable, scissorEnable, multisampleEnable, antialiasedLineEnable;
};
struct SamplerDesc {
    std::uint32_t filter;
    std::uint32_t addressU, addressV, addressW;
    float mipLODBias;
    std::uint32_t maxAnisotropy;
    std::uint32_t comparisonFunc;
    float borderColor[4];
    float minLOD, maxLOD;
};
struct BufferDesc {
    std::uint32_t byteWidth, usage, bindFlags, cpuAccessFlags, miscFlags, structureByteStride;
};
struct SampleDesc {
    std::uint32_t count, quality;
};
struct Texture2DDesc {
    std::uint32_t width, height, mipLevels, arraySize;
    Format format;
    SampleDesc sampleDesc;
    std::uint32_t usage, bindFlags, cpuAccessFlags, miscFlags;
};
struct Texture3DDesc {
    std::uint32_t width, height, depth, mipLevels;
    Format format;
    std::uint32_t usage, bindFlags, cpuAccessFlags, miscFlags;
};
struct SubresourceData {
    const void* sysMem;
    std::uint32_t sysMemPitch, sysMemSlicePitch;
};
struct Viewport {
    float topLeftX, topLeftY, width, height, minDepth, maxDepth;
};
struct Rect {
    std::int32_t left, top, right, bottom;
};
struct Box {
    std::uint32_t left, top, front, right, bottom, back;
};

// The view descriptions: the dimension, then D3D11's union as words (their
// meaning by dimension, as d3d11.h: Texture2D {MipSlice}, Texture2DArray
// {MipSlice, FirstArraySlice, ArraySize}; SRV Texture2D {MostDetailedMip,
// MipLevels}, Texture2DArray {…, FirstArraySlice, ArraySize}).
struct RtvDesc {
    Format format;
    std::uint32_t viewDimension;
    std::uint32_t u[3];
};
struct DsvDesc {
    Format format;
    std::uint32_t viewDimension;
    std::uint32_t flags;
    std::uint32_t u[3];
};
struct SrvDesc {
    Format format;
    std::uint32_t viewDimension;
    std::uint32_t u[4];
};
static_assert(sizeof(RtvDesc) == 20 && sizeof(DsvDesc) == 24 && sizeof(SrvDesc) == 24);

// D3D11_INPUT_ELEMENT_DESC.
struct InputElementDesc {
    const char* semanticName;
    std::uint32_t semanticIndex;
    Format format;
    std::uint32_t inputSlot;
    std::uint32_t alignedByteOffset;
    std::uint32_t inputSlotClass;
    std::uint32_t instanceDataStepRate;
};
static_assert(sizeof(InputElementDesc) == 32);

enum class Stage : std::uint32_t { VS, PS, GS, HS, DS, CS };

static_assert(sizeof(RenderTargetBlendDesc) == 32 && sizeof(BlendDesc) == 0x108);
static_assert(sizeof(DepthStencilDesc) == 52 && offsetof(DepthStencilDesc, frontFace) == 20);
static_assert(sizeof(RasterizerDesc) == 40 && sizeof(SamplerDesc) == 52);
static_assert(sizeof(BufferDesc) == 24 && sizeof(Texture2DDesc) == 44 && sizeof(Texture3DDesc) == 36);
static_assert(sizeof(SubresourceData) == 16 && sizeof(Viewport) == 24 && sizeof(Box) == 24);

// D3D11's enumerations, by the values YEBIS writes (d3d11.h).
enum : std::uint32_t {
    kFillSolid = 3,
    kCullNone = 1,
    kComparisonAlways = 8,
    kStencilOpKeep = 1,
    kBlendZero = 1, kBlendOne = 2, kBlendInvSrcColor = 4, kBlendSrcAlpha = 5, kBlendInvSrcAlpha = 6,
    kBlendInvBlendFactor = 14,
    kBlendOpAdd = 1,
    kFilterMinMagMipPoint = 0x0, kFilterMinMagLinearMipPoint = 0x14, kFilterMinMagMipLinear = 0x15,
    kAddressWrap = 1, kAddressMirror = 2, kAddressClamp = 3, kAddressBorder = 4,
    kBindShaderResource = 0x8, kBindRenderTarget = 0x20, kBindDepthStencil = 0x40,
    // D3D11_RESOURCE_DIMENSION
    kResourceUnknown = 0, kResourceBuffer = 1, kResourceTexture1D = 2, kResourceTexture2D = 3, kResourceTexture3D = 4,
    // D3D11_RTV_DIMENSION / D3D11_DSV_DIMENSION / D3D11_SRV_DIMENSION
    kRtvBuffer = 1, kRtvTexture1D = 2, kRtvTexture1DArray = 3, kRtvTexture2D = 4, kRtvTexture2DArray = 5,
    kRtvTexture2DMS = 6, kRtvTexture2DMSArray = 7, kRtvTexture3D = 8,
    kDsvTexture1D = 1, kDsvTexture1DArray = 2, kDsvTexture2D = 3, kDsvTexture2DArray = 4, kDsvTexture2DMS = 5,
    kDsvTexture2DMSArray = 6,
    kSrvBuffer = 1, kSrvTexture1D = 2, kSrvTexture1DArray = 3, kSrvTexture2D = 4, kSrvTexture2DArray = 5,
    kSrvTexture2DMS = 6, kSrvTexture2DMSArray = 7, kSrvTexture3D = 8, kSrvTextureCube = 9,
};

// An object of the device: a state, a resource, a view, a shader.
struct Object {
    virtual ~Object() = default;
};

struct Resource : Object {
    std::uint32_t dimension = kResourceUnknown;
};
struct Texture2D : Resource {
    Texture2DDesc desc{};
};
struct Buffer : Resource {
    BufferDesc desc{};
    std::vector<std::uint8_t> bytes; // what Map hands out (the recorder's)
};
struct View : Object {
    Resource* resource = nullptr;
};
// Views keep their description as the D3D11 runtime reports it
// (normalised: d3d_views.h).
struct RenderTargetView : View {
    RtvDesc desc{};
};
struct DepthStencilView : View {
    DsvDesc desc{};
};
struct ShaderResourceView : View {
    SrvDesc desc{};
};

// The device and its immediate context in one: YEBIS reaches both.
class Device {
public:
    virtual ~Device() = default;
    virtual Object* createBlendState(const BlendDesc& d) = 0;
    virtual Object* createDepthStencilState(const DepthStencilDesc& d) = 0;
    virtual Object* createRasterizerState(const RasterizerDesc& d) = 0;
    virtual Object* createSamplerState(const SamplerDesc& d) = 0;
    // ID3D11Device::CheckFormatSupport's D3D11_FORMAT_SUPPORT bits.
    virtual std::uint32_t checkFormatSupport(Format f) = 0;

    virtual void omSetRenderTargets(std::uint32_t n, RenderTargetView* const* rtv, DepthStencilView* dsv) = 0;
    // n slots; the views are not reference-counted here.
    virtual void omGetRenderTargets(std::uint32_t n, RenderTargetView** rtv, DepthStencilView** dsv) = 0;
    virtual void rsSetViewports(std::uint32_t n, const Viewport* v) = 0;
    // *n in: room; out: how many are set (0 writes nothing).
    virtual void rsGetViewports(std::uint32_t* n, Viewport* v) = 0;

    // A texture keeps the description GetDesc reports (MipLevels 0 → the
    // full chain); `init` is one SubresourceData per subresource, or null.
    virtual Texture2D* createTexture2D(const Texture2DDesc& d, const SubresourceData* init) = 0;
    // Views keep their normalised description (d3d_views.h); null desc = derived.
    virtual ShaderResourceView* createShaderResourceView(Resource* r, const SrvDesc* d) = 0;
    virtual RenderTargetView* createRenderTargetView(Resource* r, const RtvDesc* d) = 0;
    // Kept as given (the oracle's device does not normalise it either).
    virtual DepthStencilView* createDepthStencilView(Resource* r, const DsvDesc* d) = 0;
    // `init` (byteWidth bytes) or null.
    virtual Buffer* createBuffer(const BufferDesc& d, const void* init) = 0;
    // `rowPitch` bytes per row; a null box is the whole subresource.
    virtual void updateSubresource(Resource* r, std::uint32_t sub, const Box* box, const void* data,
                                   std::uint32_t rowPitch, std::uint32_t depthPitch) = 0;
    // ID3D11DeviceContext::ClearRenderTargetView / ClearDepthStencilView.
    virtual void clearRenderTargetView(RenderTargetView* v, const float colour[4]) = 0;
    virtual void clearDepthStencilView(DepthStencilView* v, std::uint32_t flags, float depth, std::uint8_t stencil) = 0;

    // Shaders from DXBC, and an input layout against a vertex shader's.
    virtual Object* createVertexShader(const void* code, std::size_t size) = 0;
    virtual Object* createPixelShader(const void* code, std::size_t size) = 0;
    virtual Object* createGeometryShader(const void* code, std::size_t size) = 0;
    virtual Object* createInputLayout(const InputElementDesc* e, std::uint32_t n, const void* code,
                                      std::size_t size) = 0;
    // The stages' bindings (VS, PS, GS keep state; HS and DS are only ever
    // cleared by YEBIS).
    virtual void setShader(Stage s, Object* shader) = 0;
    virtual void setShaderResources(Stage s, std::uint32_t start, std::uint32_t n, ShaderResourceView* const* v) = 0;
    virtual void setConstantBuffers(Stage s, std::uint32_t start, std::uint32_t n, Buffer* const* b) = 0;
    virtual void setSamplers(Stage s, std::uint32_t start, std::uint32_t n, Object* const* v) = 0;
    virtual void soSetTargets(std::uint32_t n, Buffer* const* b) = 0;
    virtual void iaSetInputLayout(Object* layout) = 0;
    virtual void iaSetVertexBuffers(std::uint32_t start, std::uint32_t n, Buffer* const* b, const std::uint32_t* strides,
                                    const std::uint32_t* offsets) = 0;
    virtual void iaSetIndexBuffer(Buffer* b, Format f, std::uint32_t offset) = 0;
    virtual void iaSetPrimitiveTopology(std::uint32_t t) = 0;
    virtual void omSetBlendState(Object* s, const float* factor, std::uint32_t mask) = 0;
    virtual void omSetDepthStencilState(Object* s, std::uint32_t ref) = 0;
    virtual void rsSetState(Object* s) = 0;
    virtual void rsSetScissorRects(std::uint32_t n, const Rect* r) = 0;
    // Map hands out the resource's bytes (a buffer keeps them across maps,
    // as the oracle's device does); Unmap logs what a buffer holds.
    virtual void* map(Resource* r, std::uint32_t sub, std::uint32_t type, std::uint32_t flags) = 0;
    virtual void unmap(Resource* r, std::uint32_t sub) = 0;
    virtual void draw(std::uint32_t n, std::uint32_t start) = 0;
    virtual void drawIndexed(std::uint32_t n, std::uint32_t start, std::int32_t base) = 0;
};

} // namespace oac::yebis::d3d
