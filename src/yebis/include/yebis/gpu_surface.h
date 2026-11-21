#pragma once

// PPFX::IGPUSurface — a render target or depth buffer as YEBIS knows it
// (GPUInterfaceSurface.cpp), with what it derives from the D3D objects:
// D3D10BASE__RESOURCE_DESC, D3D10BASE__VIEW_DESC, GPUPIXELCONTAINER_DESC
// (docs/functions/yebis.md, "IGPUSurface"). Our layout; the binary's
// offsets are named beside each field.

#include "yebis/d3d.h"

#include <cstdint>
#include <list>

namespace oac::yebis {

class GPUDevice;

// D3D10BASE__VIEW_DESC (0x30 bytes, at +0x30 of the resource description).
struct ViewDesc {
    std::uint32_t kind = 0;      // +0x00: 1 render target, 2 depth-stencil, 3 shader resource
    d3d::Format format = 0;      // +0x04
    std::uint32_t viewClass = 0; // +0x08: 1 buffer, 2 1D, 3 1D array, 4 2D, 5 2D array, 6 2DMS, 7 2DMS array, 8 3D, 9 cube
    std::uint32_t srvDimension = 0, dsvDimension = 0, rtvDimension = 0; // +0x0c, +0x10, +0x14
    std::uint32_t bufferFirst = 0, bufferNum = 0;                       // +0x18, +0x1c
    std::uint32_t firstSlice = 0;                                       // +0x20
    std::uint32_t arraySize = 1;                                        // +0x24
    std::uint32_t mip = 0;                                              // +0x28: mip slice / most detailed mip
    std::uint32_t mipLevels = 0;                                        // +0x2c
};

// D3D10BASE__RESOURCE_DESC (0x6c bytes).
struct ResourceDesc {
    d3d::Format format = 0;     // +0x00
    std::uint32_t width = 0;    // +0x04
    std::uint32_t height = 1;   // +0x08
    std::uint32_t depth = 1;    // +0x0c: the depth of a 3D texture, the array size of 1D/2D
    std::uint32_t mipLevels = 0; // +0x10
    std::uint32_t usage = 0, bindFlags = 0, cpuAccessFlags = 0, miscFlags = 0; // +0x14..+0x20
    std::uint32_t samples = 0, quality = 0; // +0x24, +0x28
    std::uint32_t dimension = 0;            // +0x2c: D3D11_RESOURCE_DIMENSION
    ViewDesc view;                          // +0x30
    std::uint32_t levelWidth = 0, levelHeight = 0, levelDepth = 0; // +0x60..+0x68: max(1, size >> view mip)

    // SetFromResource 0x140434540, SetFromRenderTargetView 0x140434790,
    // SetFromRenderTargetOrDepthStencilView 0x140434a90.
    bool setFromResource(const d3d::Resource* r);
    bool setFromRenderTargetView(const d3d::RenderTargetView* v);
    bool setFromRenderTargetOrDepthStencilView(const d3d::View* v);
    // SetFromDepthStencilView (0x140434880).
    bool setFromDepthStencilView(const d3d::DepthStencilView* v);
    // SetFromShaderResourceView (0x140434970): the view's mip and first
    // slice moved on by `mipAdd`, `sliceAdd` (a level surface's).
    bool setFromShaderResourceView(const d3d::ShaderResourceView* v, std::uint32_t mipAdd, std::uint32_t sliceAdd);

private:
    void levelSizes();
};

// D3D10BASE__VIEW_DESC::Set for a render-target view (0x140433cc0) and a
// shader-resource view (0x140433f20).
bool setViewDesc(ViewDesc& out, const d3d::RtvDesc& d);
bool setViewDesc(ViewDesc& out, const d3d::SrvDesc& d);
// … and a depth-stencil view (0x140433e00).
bool setViewDesc(ViewDesc& out, const d3d::DsvDesc& d);

// PPFX::CreateRenderTargetOrDepthStencilViewFromResource (0x140434330):
// by the resource's bind a render-target view (1) or a depth-stencil view
// (2) of mip `mip`, slices from `slice` (`count`), the dimension from the
// resource's (1D / 2D / 3D), array size and samples; 0 for neither. A
// depth view of format UNKNOWN takes GPUUtil_GetDepthStencilFormatFromTypelessFormat
// of the resource's (not ported) or the resource's own.
int createViewFromResource(d3d::Device& device, d3d::View** out, d3d::Resource* resource, d3d::Format format,
                           std::uint32_t mip, std::uint32_t slice, std::uint32_t count);

// PPFX::CreateRenderTargetOrDepthStencilViewFromShaderResourceView
// (0x1404340b0): by the resource's bind flags a render-target view (1), a
// depth-stencil view (2, not ported: no depth texture in the cases
// measured) or none (0), of the SRV's mip + `mip` and first slice +
// `slice`; a TYPELESS resource takes the SRV's format.
int createViewFromShaderResourceView(d3d::Device& device, d3d::View** out, d3d::ShaderResourceView* srv,
                                     d3d::Format format, std::uint32_t mip, std::uint32_t slice,
                                     std::uint32_t count);

class GPUTexture;

// GPUPIXELCONTAINER_DESC (at +0xa8 of a pixel container).
struct PixelContainerDesc {
    d3d::Format format = 0;        // +0x00: the view's, else the resource's
    std::uint32_t type = 0;        // +0x04: 6
    std::uint32_t width = 0, height = 0; // +0x08, +0x0c: the view's level
    std::uint32_t multisampleType = 0;   // +0x10: GPUUtil_GetGPUMultisampleType(samples)
    std::uint32_t quality = 0;           // +0x14
};

// GPUUTIL::GPUUtil_GetGPUMultisampleType (0x1403d0480): 0 for 0 or 1
// sample, the count for 2..64, 64 above or below.
std::uint32_t multisampleType(std::int32_t samples);

class GPUSurface {
public:
    // EGPURESOURCEOBJECTTYPE at +0x14.
    enum ObjectType : std::uint32_t {
        kNone = 0xffffffffu, kView = 1, kTexture = 2, kDefaultDeviceSurface = 3, kTextureLevel = 5
    };
    static constexpr int kAttachmentSlots = 10; // the table at +0xe8: 8 colour, 8 = depth, 9

    // IGPUSurface::CreateSurface_D3DDefaultDeviceSurface (0x140435130):
    // kind 3 only (the back buffer); any other kind gives null.
    static GPUSurface* createDefaultDeviceSurface(GPUDevice& device, std::uint32_t kind, d3d::View* view);
    // CreateSurface_D3DSurface (0x140435180) with a view and no texture.
    static GPUSurface* createD3DSurface(GPUDevice& device, d3d::View* view, std::uint32_t arg, std::uint32_t tag);
    // IGPUSurface::CreateSurface (0x140435e80): a texture of its own with a
    // render-target (usage bit 0) or depth-stencil (bit 1) view; null on
    // failure.
    static GPUSurface* createSurface(GPUDevice& device, std::uint32_t width, std::uint32_t height,
                                     d3d::Format format, std::uint32_t usage, std::uint32_t multisample,
                                     std::uint32_t quality, std::uint32_t flags);
    // CreateSurface_D3DTEXTURE_ATTACHED_D3DSURFACE (0x140435250): a level
    // (and slice) of a texture: with a render-target view when the texture
    // is one (RegisterD3DSurface), else a view-less surface
    // (RegisterD3DNonBoundRenderTextureResource); object type 5.
    static GPUSurface* createTextureAttached(GPUDevice& device, GPUTexture& texture, std::uint32_t level,
                                             std::uint32_t slice);

    // IGPUSurface::SetImage2D (0x140435950): CheckSetImage2D, then
    // UpdateSubresource of the whole subresource with a row pitch of
    // width × pixel size.
    bool setImage2D(const void* data, std::uint32_t level, std::uint32_t slice, bool flag);

    std::uint32_t objectType() const { return objectType_; }
    const ResourceDesc& resourceDesc() const { return resource_; }
    const PixelContainerDesc& pixelDesc() const { return pixel_; }
    std::uint32_t usageFlags() const { return usageFlags_; }
    std::uint32_t formatSupport() const { return formatSupport_; }
    std::uint32_t deviceFormatSupport() const { return deviceFormatSupport_; }
    // The output-merger arrays (+0x120 count, +0x128 colour[8], +0x168 depth).
    std::uint32_t tag() const { return tag_; }
    // AttachFramebuffer (0x1404359e0; vtable +0x48): `to` goes into this
    // surface's slot (0..7 colour, 8 depth).
    void attachFramebuffer(std::uint32_t attachment, GPUSurface* to);
    std::uint32_t omCount() const { return omCount_; }
    d3d::RenderTargetView* const* omRenderTargets() const { return omRtv_; }
    d3d::DepthStencilView* omDepthStencil() const { return omDsv_; }

private:
    explicit GPUSurface(GPUDevice& device) : device_(device) {}
    bool registerD3DSurface(d3d::View* view, std::uint32_t arg, d3d::Texture2D* texture = nullptr);
    bool registerNonBoundRenderTextureResource(d3d::ShaderResourceView* srv, std::uint32_t level,
                                               std::uint32_t slice);
    void generateFramebufferAttachmentTable();
    void detachFramebuffer(std::uint32_t attachment);
    void attachToOtherSurfaceFramebuffer(GPUSurface* owner, std::uint32_t attachment);
    bool attachOMRenderTargetFromOtherSurface(std::uint32_t attachment, GPUSurface* from);
    void updateUsageQuery();

    GPUDevice& device_;
    std::uint32_t resourceKind_ = 6;    // +0x10: 6, a surface
    std::uint32_t objectType_ = kNone;  // +0x14
    bool created_ = false;              // +0x20: made by CreateSurface
    std::uint32_t usageFlags_ = 0;      // +0x24: 1 render target, 2 depth-stencil
    std::uint32_t tag_ = 0;             // +0x28
    d3d::Resource* d3dResource_ = nullptr; // +0x30
    ResourceDesc resource_;             // +0x38
    PixelContainerDesc pixel_;          // +0xa8
    std::uint32_t deviceFormatSupport_ = 0; // +0xc0: IGPUDevice::GetDeviceFormatSupport
    std::uint32_t formatSupport_ = 0;       // +0xc4: CheckFormatSupport itself
    GPUTexture* texture_ = nullptr;         // +0xd0: the texture of a level surface
    std::uint32_t level_ = 0xffffffffu, slice_ = 0xffffffffu; // +0xe0, +0xe4
    GPUSurface** attachments_ = nullptr;    // +0xe8: the table, when the surface is a render target
    GPUSurface* attachmentStorage_[kAttachmentSlots] = {};
    std::uint32_t attachmentIndex_ = 0xffffffffu; // +0xf0
    struct Attachment {
        std::uint32_t attachment;
        GPUSurface* surface;
    };
    std::list<Attachment> attachedTo_; // +0xf8
    d3d::View* view_ = nullptr;             // +0x108
    d3d::RenderTargetView* rtv_ = nullptr;  // +0x110
    d3d::DepthStencilView* dsv_ = nullptr;  // +0x118
    std::uint32_t omCount_ = 0;             // +0x120
    d3d::RenderTargetView* omRtv_[8] = {};  // +0x128
    d3d::DepthStencilView* omDsv_ = nullptr; // +0x168
};

} // namespace oac::yebis
