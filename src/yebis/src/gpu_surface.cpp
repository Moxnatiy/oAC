#include "yebis/gpu_surface.h"

#include "yebis/gpu_device.h"
#include "yebis/gpu_format.h"
#include "yebis/gpu_texture.h"

namespace oac::yebis {

using namespace d3d;

namespace {

std::uint32_t atLeastOne(std::uint32_t v) { return v < 2 ? 1 : v; }

} // namespace

void ResourceDesc::levelSizes() {
    const std::uint32_t mip = view.mip & 0x1f; // the shift count as the x64 SHR uses it
    levelWidth = atLeastOne(width >> mip);
    levelHeight = atLeastOne(height >> mip);
    levelDepth = atLeastOne(depth >> mip);
}

// D3D10BASE__RESOURCE_DESC::SetFromResource (0x140434540): everything
// cleared (height and depth 1), the dimension from GetType, the fields of
// that dimension's description; the level sizes from the (cleared) view's
// mip.
bool ResourceDesc::setFromResource(const Resource* r) {
    if (!r) return false;
    *this = ResourceDesc{};
    dimension = r->dimension;
    bool ok = true;
    if (dimension == kResourceUnknown) {
        *this = ResourceDesc{};
        ok = false;
    } else if (dimension == kResourceTexture2D) {
        const Texture2DDesc& d = static_cast<const Texture2D*>(r)->desc;
        format = d.format;
        width = d.width;
        height = d.height;
        depth = d.arraySize;
        mipLevels = d.mipLevels;
        usage = d.usage;
        bindFlags = d.bindFlags;
        cpuAccessFlags = d.cpuAccessFlags;
        miscFlags = d.miscFlags;
        samples = d.sampleDesc.count;
        quality = d.sampleDesc.quality;
    }
    // Buffers, 1D and 3D textures: their branches are read (docs) but our
    // seam has no such resources yet.
    // A 2D texture's description is the one GetDesc reports (a full
    // chain's real mip count), as the original reads it.
    levelSizes();
    return ok;
}

// SetFromRenderTargetView (0x140434790): the resource, then the view's
// description, then the level sizes from the view's mip slice.
bool ResourceDesc::setFromRenderTargetView(const RenderTargetView* v) {
    if (!setFromResource(v->resource)) return false;
    if (!setViewDesc(view, v->desc)) return false;
    levelSizes();
    return true;
}

// SetFromRenderTargetOrDepthStencilView (0x140434a90): by the resource's
// bind flags, a render-target or a depth-stencil view.
bool ResourceDesc::setFromRenderTargetOrDepthStencilView(const View* v) {
    if (!setFromResource(v->resource)) return false;
    if (bindFlags & kBindRenderTarget) return setFromRenderTargetView(static_cast<const RenderTargetView*>(v));
    if (bindFlags & kBindDepthStencil) return setFromDepthStencilView(static_cast<const DepthStencilView*>(v));
    return true;
}

bool ResourceDesc::setFromDepthStencilView(const DepthStencilView* v) {
    if (!setFromResource(v->resource)) return false;
    if (!setViewDesc(view, v->desc)) return false;
    levelSizes();
    return true;
}

bool setViewDesc(ViewDesc& out, const DsvDesc& d) {
    out = ViewDesc{};
    out.kind = 2;
    out.format = d.format;
    out.dsvDimension = d.viewDimension;
    switch (d.viewDimension) {
    case 0: out.viewClass = 0; return false;
    case kDsvTexture1D: out.viewClass = 2; out.mip = d.u[0]; return true;
    case kDsvTexture2D: out.viewClass = 4; out.mip = d.u[0]; return true;
    case kDsvTexture2DMS: out.viewClass = 6; return true;
    case kDsvTexture2DMSArray:
        out.viewClass = 7;
        out.firstSlice = d.u[0];
        out.arraySize = d.u[1];
        return true;
    case kDsvTexture1DArray: out.viewClass = 3; break;
    case kDsvTexture2DArray: out.viewClass = 5; break;
    default: return false;
    }
    out.mip = d.u[0];
    out.firstSlice = d.u[1];
    out.arraySize = d.u[2];
    return true;
}

int createViewFromResource(Device& device, View** out, Resource* resource, Format format, std::uint32_t mip,
                           std::uint32_t slice, std::uint32_t count) {
    ResourceDesc r;
    r.setFromResource(resource);
    const std::uint32_t dim = r.dimension, array = r.depth, samples = r.samples;
    if (r.bindFlags & kBindRenderTarget) {
        if (!out) return 1;
        *out = nullptr;
        RtvDesc d{};
        d.format = format;
        if (dim == kResourceTexture1D) {
            if (array == 1) {
                d.viewDimension = kRtvTexture1D;
                d.u[0] = mip;
            } else {
                d.viewDimension = kRtvTexture1DArray;
                d.u[0] = mip, d.u[1] = slice, d.u[2] = count;
            }
        } else if (dim == kResourceTexture2D) {
            if (samples != 1) {
                if (array == 1) d.viewDimension = kRtvTexture2DMS;
                else d.viewDimension = kRtvTexture2DMSArray, d.u[0] = slice, d.u[1] = count;
            } else if (array == 1) {
                d.viewDimension = kRtvTexture2D;
                d.u[0] = mip;
            } else {
                d.viewDimension = kRtvTexture2DArray;
                d.u[0] = mip, d.u[1] = slice, d.u[2] = count;
            }
        } else if (dim == kResourceTexture3D) {
            d.viewDimension = kRtvTexture3D;
            d.u[0] = mip, d.u[1] = slice, d.u[2] = count;
        }
        *out = device.createRenderTargetView(resource, &d);
        return 1;
    }
    if (!(r.bindFlags & kBindDepthStencil)) return 0;
    if (format == 0) format = r.format; // GetDepthStencilFormatFromTypelessFormat first: not ported
    if (!out) return 2;
    *out = nullptr;
    DsvDesc d{};
    d.format = format;
    if (dim == kResourceTexture1D) {
        d.u[0] = mip;
        if (array == 1) d.viewDimension = kDsvTexture1D;
        else d.viewDimension = kDsvTexture1DArray, d.u[1] = slice, d.u[2] = count;
    } else if (dim == kResourceTexture2D) {
        if (samples != 1) {
            if (array == 1) d.viewDimension = kDsvTexture2DMS;
            else d.viewDimension = kDsvTexture2DMSArray, d.u[0] = slice, d.u[1] = count;
        } else {
            d.u[0] = mip;
            if (array == 1) d.viewDimension = kDsvTexture2D;
            else d.viewDimension = kDsvTexture2DArray, d.u[1] = slice, d.u[2] = count;
        }
    }
    *out = device.createDepthStencilView(resource, &d);
    return 2;
}

// IGPUSurface::CreateSurface: the description (the TYPELESS format, bind
// 0x20 / 0x40 by usage, + shader resource when single-sampled and the
// format supports SHADER_SAMPLE (0x200)); neither render target nor depth:
// no shader binding, usage STAGING (flags bit 0; bit 9 of usage DYNAMIC,
// bit 11 IMMUTABLE; STAGING reads 0x20000) and the format as given.
// Then the view, CreateSurface_D3DSurface (RegisterD3DSurface: the view
// wins over the texture), the created flag (+0x20). The bytes counted
// (IncreaseGPUAllocatedMemorySizeInBytes) are not kept.
GPUSurface* GPUSurface::createSurface(GPUDevice& device, std::uint32_t width, std::uint32_t height, Format format,
                                      std::uint32_t usage, std::uint32_t multisample, std::uint32_t quality,
                                      std::uint32_t flags) {
    Texture2DDesc d{};
    d.width = width;
    d.height = height;
    d.mipLevels = 1;
    d.arraySize = 1;
    d.format = typelessFormat(format);
    d.sampleDesc.count = numMultisamples(multisample);
    d.sampleDesc.quality = quality;
    if (usage & 1) d.bindFlags = kBindRenderTarget;
    if (usage & 2) d.bindFlags |= kBindDepthStencil;
    if (d.sampleDesc.count == 1 && (device.d3d().checkFormatSupport(format) & 0x200)) d.bindFlags |= kBindShaderResource;
    if ((usage & 3) == 0) {
        d.bindFlags &= ~kBindShaderResource;
        std::uint32_t u = 0;
        if (flags & 1) u = 3;
        if (flags & 2) u = 0;
        if (flags & 4) u = 0;
        if ((usage >> 9) & 1) u = 2;
        if ((usage >> 11) & 1) u = 1;
        d.usage = u;
        if (u == 3) d.cpuAccessFlags = 0x20000;
        d.format = format;
    }
    Texture2D* t = device.d3d().createTexture2D(d, nullptr);
    if (!t) return nullptr;
    View* view = nullptr;
    createViewFromResource(device.d3d(), &view, t, format, 0, 0, 1);
    if ((usage & 3) && !view) return nullptr;
    auto* s = new GPUSurface(device);
    device.own(s);
    if (!s->registerD3DSurface(view, usage, view ? nullptr : t)) return nullptr;
    s->tag_ = flags;
    s->created_ = true;
    return s;
}

// D3D10BASE__VIEW_DESC::Set(D3D11_RENDER_TARGET_VIEW_DESC) (0x140433cc0).
bool setViewDesc(ViewDesc& out, const RtvDesc& d) {
    out = ViewDesc{};
    out.kind = 1;
    out.format = d.format;
    out.rtvDimension = d.viewDimension;
    switch (d.viewDimension) {
    case 0: out.viewClass = 0; return false;
    case kRtvBuffer:
        out.viewClass = 1;
        out.bufferFirst = d.u[0];
        out.bufferNum = d.u[1];
        return true;
    case kRtvTexture1D: out.viewClass = 2; out.mip = d.u[0]; return true;
    case kRtvTexture2D: out.viewClass = 4; out.mip = d.u[0]; return true;
    case kRtvTexture2DMS: out.viewClass = 6; return true;
    case kRtvTexture2DMSArray:
        out.viewClass = 7;
        out.firstSlice = d.u[0];
        out.arraySize = d.u[1];
        return true;
    case kRtvTexture1DArray: out.viewClass = 3; break;
    case kRtvTexture2DArray: out.viewClass = 5; break;
    case kRtvTexture3D: out.viewClass = 8; break;
    default: return false;
    }
    out.mip = d.u[0];
    out.firstSlice = d.u[1];
    out.arraySize = d.u[2];
    return true;
}

bool ResourceDesc::setFromShaderResourceView(const ShaderResourceView* v, std::uint32_t mipAdd,
                                             std::uint32_t sliceAdd) {
    if (!setFromResource(v->resource)) return false;
    if (!setViewDesc(view, v->desc)) return false;
    view.mip += mipAdd;
    view.firstSlice += sliceAdd;
    levelSizes();
    return true;
}

// D3D10BASE__VIEW_DESC::Set(D3D11_SHADER_RESOURCE_VIEW_DESC) (0x140433f20).
bool setViewDesc(ViewDesc& out, const SrvDesc& d) {
    out = ViewDesc{};
    out.kind = 3;
    out.format = d.format;
    out.srvDimension = d.viewDimension;
    switch (d.viewDimension) {
    case 0: out.viewClass = 0; return false;
    case kSrvBuffer:
        out.viewClass = 1;
        out.bufferFirst = d.u[0];
        out.bufferNum = d.u[1];
        return true;
    case kSrvTexture1D: case kSrvTexture2D: case kSrvTexture3D: case kSrvTextureCube:
        out.viewClass = d.viewDimension == kSrvTexture1D ? 2 : d.viewDimension == kSrvTexture2D ? 4
                      : d.viewDimension == kSrvTexture3D ? 8 : 9;
        out.mip = d.u[0];
        out.mipLevels = d.u[1];
        return true;
    case kSrvTexture2DMS: out.viewClass = 6; return true;
    case kSrvTexture2DMSArray:
        out.viewClass = 7;
        out.firstSlice = d.u[0];
        out.arraySize = d.u[1];
        return true;
    case kSrvTexture1DArray: out.viewClass = 3; break;
    case kSrvTexture2DArray: out.viewClass = 5; break;
    default: return false;
    }
    out.mip = d.u[0];
    out.mipLevels = d.u[1];
    out.firstSlice = d.u[2];
    out.arraySize = d.u[3];
    return true;
}

int createViewFromShaderResourceView(Device& device, View** out, ShaderResourceView* srv, Format format,
                                     std::uint32_t mip, std::uint32_t slice, std::uint32_t count) {
    ResourceDesc r;
    r.setFromShaderResourceView(srv, 0, 0);
    const std::uint32_t m = r.view.mip + mip, s = r.view.firstSlice + slice;
    if (!(r.bindFlags & kBindRenderTarget)) {
        if (!(r.bindFlags & kBindDepthStencil)) return 0;
        return 2; // the depth-stencil view: not ported (see the header)
    }
    if (format == 0 && isTypelessFormat(r.format)) format = r.view.format;
    if (!out) return 1;
    *out = nullptr;
    RtvDesc d{};
    d.format = format;
    switch (r.view.srvDimension) {
    case kSrvTexture1D: d.viewDimension = kRtvTexture1D; d.u[0] = m; break;
    case kSrvTexture1DArray: d.viewDimension = kRtvTexture1DArray; d.u[0] = m; d.u[1] = s; d.u[2] = count; break;
    case kSrvTexture2D: d.viewDimension = kRtvTexture2D; d.u[0] = m; break;
    case kSrvTexture2DArray: d.viewDimension = kRtvTexture2DArray; d.u[0] = m; d.u[1] = s; d.u[2] = count; break;
    case kSrvTexture2DMS: d.viewDimension = kRtvTexture2DMS; break;
    case kSrvTexture2DMSArray: d.viewDimension = kRtvTexture2DMSArray; d.u[0] = s; d.u[1] = count; break;
    case kSrvTexture3D: d.viewDimension = kRtvTexture3D; d.u[0] = m; d.u[1] = s; d.u[2] = count; break;
    // A cube's view becomes dimension 7 (TEXTURE2DMSARRAY) with the array
    // fields of the 2D array, as the binary writes it.
    case kSrvTextureCube: d.viewDimension = kRtvTexture2DMSArray; d.u[0] = m; d.u[1] = s; d.u[2] = count; break;
    default: break;
    }
    *out = device.createRenderTargetView(srv->resource, &d);
    return 1;
}

GPUSurface* GPUSurface::createTextureAttached(GPUDevice& device, GPUTexture& texture, std::uint32_t level,
                                              std::uint32_t slice) {
    auto* s = new GPUSurface(device);
    device.own(s);
    View* view = nullptr;
    const int kind = createViewFromShaderResourceView(device.d3d(), &view, texture.srv(), 0, level, slice, 1);
    if (kind == 0) {
        s->registerNonBoundRenderTextureResource(texture.srv(), level, slice); // vtable +0x40
    } else {
        if (!view) return nullptr;
        // The fourth argument: whether the texture's format is sRGB (not
        // used by RegisterD3DSurface's view path as read).
        s->registerD3DSurface(view, 0);
    }
    s->tag_ = texture.tag();
    s->objectType_ = kTextureLevel;
    s->texture_ = &texture;
    s->level_ = level;
    s->slice_ = slice;
    return s;
}

// RegisterD3DNonBoundRenderTextureResource (0x140435880).
bool GPUSurface::registerNonBoundRenderTextureResource(ShaderResourceView* srv, std::uint32_t level,
                                                       std::uint32_t slice) {
    objectType_ = kView;
    resource_.setFromShaderResourceView(srv, level, slice);
    pixel_.format = resource_.view.format ? resource_.view.format : resource_.format;
    pixel_.type = 6;
    pixel_.width = resource_.levelWidth;
    pixel_.height = resource_.levelHeight;
    pixel_.multisampleType = multisampleType(static_cast<std::int32_t>(resource_.samples));
    pixel_.quality = resource_.quality;
    tag_ = 0;
    usageFlags_ = (resource_.bindFlags & kBindRenderTarget) ? 1 : 0;
    if (resource_.bindFlags & kBindDepthStencil) usageFlags_ |= 2;
    updateUsageQuery();
    view_ = nullptr;
    rtv_ = nullptr;
    dsv_ = nullptr;
    d3dResource_ = srv->resource;
    return true;
}

// CheckSetImage2D (IGPUPixelContainer 0x14043a4d0 through IGPUSurface
// 0x140435920): data given, not multisampled; a view surface only for
// level 0 slice 0; a type-3 container only slice 0; then only a DEFAULT-
// usage resource.
bool GPUSurface::setImage2D(const void* data, std::uint32_t level, std::uint32_t slice, bool) {
    if (!data || pixel_.multisampleType || pixel_.quality) return false;
    if (!((objectType_ != kView || (level == 0 && slice == 0)) && (pixel_.type != 3 || slice == 0))) return false;
    if (resource_.usage != 0) return false;
    // IGPUResource::GetD3DSubresourceIndex (0x140434b70).
    const std::uint32_t sub = resource_.view.firstSlice * resource_.mipLevels + resource_.view.mip;
    device_.d3d().updateSubresource(d3dResource_, sub, nullptr, data, pixel_.width * pixelFormatSize(pixel_.format), 0);
    return true;
}

std::uint32_t multisampleType(std::int32_t samples) {
    if (samples < 0 || samples > 0x40) return 0x40;
    return samples > 1 ? static_cast<std::uint32_t>(samples) : 0;
}

GPUSurface* GPUSurface::createDefaultDeviceSurface(GPUDevice& device, std::uint32_t kind, View* view) {
    if (kind != 3) return nullptr;
    GPUSurface* s = createD3DSurface(device, view, 1, 0);
    s->objectType_ = kDefaultDeviceSurface;
    return s;
}

// CreateSurface_D3DSurface (0x140435180): a new surface (0x170 bytes),
// RegisterD3DSurface (its vtable +0x38), the tag at +0x28.
GPUSurface* GPUSurface::createD3DSurface(GPUDevice& device, View* view, std::uint32_t arg, std::uint32_t tag) {
    auto* s = new GPUSurface(device);
    device.own(s);
    if (!s->registerD3DSurface(view, arg)) return nullptr;
    s->tag_ = tag;
    return s;
}

// IGPUSurface::RegisterD3DSurface (0x140435650): a view wins over a
// texture; with only a texture the description is the texture's (object
// type 2).
bool GPUSurface::registerD3DSurface(View* view, std::uint32_t, Texture2D* texture) {
    if (view && texture) texture = nullptr;
    view_ = nullptr;
    rtv_ = nullptr;
    dsv_ = nullptr;
    objectType_ = kView;
    if (!texture) {
        resource_.setFromRenderTargetOrDepthStencilView(view);
    } else {
        objectType_ = kTexture;
        resource_.setFromResource(texture);
    }
    // GPUPIXELCONTAINER_DESC::SetFromD3DResourceDesc (0x14043a1f0).
    pixel_.format = resource_.view.format ? resource_.view.format : resource_.format;
    pixel_.type = 6;
    pixel_.width = resource_.levelWidth;
    pixel_.height = resource_.levelHeight;
    pixel_.multisampleType = multisampleType(static_cast<std::int32_t>(resource_.samples));
    pixel_.quality = resource_.quality;

    usageFlags_ = (resource_.bindFlags & kBindRenderTarget) ? 1 : 0;
    if (resource_.bindFlags & kBindDepthStencil) usageFlags_ |= 2;
    tag_ = 0;
    updateUsageQuery();
    view_ = view;
    if (texture) d3dResource_ = texture;
    if (objectType_ != kTexture) {
        d3dResource_ = view->resource;
        if (resource_.view.kind == 1) rtv_ = static_cast<RenderTargetView*>(view);
        else if (resource_.view.kind == 2) dsv_ = static_cast<DepthStencilView*>(view);
    }
    if (usageFlags_ & 1) {
        generateFramebufferAttachmentTable();
        attachFramebuffer(0, this); // vtable +0x48
    }
    return true;
}

// IGPUPixelContainer::UpdateGPUUSAGE_QUERY (0x14043a3e0): the device's
// translation of the format's support, then the raw bits.
void GPUSurface::updateUsageQuery() {
    deviceFormatSupport_ = device_.getDeviceFormatSupport(resourceKind_, pixel_.format);
    formatSupport_ = device_.d3d().checkFormatSupport(pixel_.format);
}

// GenerateFramebufferAttachmentTable (0x140434da0): ten empty slots.
void GPUSurface::generateFramebufferAttachmentTable() {
    for (GPUSurface*& s : attachmentStorage_) s = nullptr;
    attachments_ = attachmentStorage_;
}

// AttachFramebuffer (0x1404359e0): detach what the slot held, then
// `to`'s AttachToOtherSurfaceFramebuffer (vtable +0x60).
void GPUSurface::attachFramebuffer(std::uint32_t attachment, GPUSurface* to) {
    detachFramebuffer(attachment);
    if (to) to->attachToOtherSurfaceFramebuffer(this, attachment);
}

// DetachFramebuffer (0x140435a30): the surface in the slot detaches
// (vtable +0x68, not read: no slot is occupied in the cases measured).
void GPUSurface::detachFramebuffer(std::uint32_t attachment) {
    if (!attachments_ || attachment == 0xffffffffu) return;
    (void)attachments_[attachment];
}

// AttachToOtherSurfaceFramebuffer (0x140435b20): another owner must have
// this surface's size and multisampling (pixel desc +8..+0x14); the owner's
// output-merger slot takes this surface's view; the pair is remembered
// both ways.
void GPUSurface::attachToOtherSurfaceFramebuffer(GPUSurface* owner, std::uint32_t attachment) {
    if (attachment == 0xffffffffu) return;
    if (owner != this && (owner->pixel_.width != pixel_.width || owner->pixel_.height != pixel_.height ||
                          owner->pixel_.multisampleType != pixel_.multisampleType ||
                          owner->pixel_.quality != pixel_.quality))
        return;
    owner->attachOMRenderTargetFromOtherSurface(attachment, this);
    attachedTo_.push_back({attachment, owner});
    owner->attachments_[attachment] = this;
    if (owner == this) attachmentIndex_ = attachment;
}

// AttachOMRenderTargetFromOtherSurface (0x140435000): slot 0..7 takes the
// other's render-target view, slot 8 its depth view; the count is the
// highest occupied colour slot + 1.
bool GPUSurface::attachOMRenderTargetFromOtherSurface(std::uint32_t attachment, GPUSurface* from) {
    if (!from) return false;
    if (attachment < 8) {
        if (!from->rtv_) return false;
        omRtv_[attachment] = from->rtv_;
    } else if (attachment == 8) {
        if (!from->dsv_) return false;
        omDsv_ = from->dsv_;
    }
    omCount_ = 0;
    for (std::uint32_t i = 0; i < 8; ++i)
        if (omRtv_[i]) omCount_ = i + 1;
    return true;
}

} // namespace oac::yebis
