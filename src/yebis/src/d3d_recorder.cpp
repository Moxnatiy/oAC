#include "yebis/d3d_recorder.h"

#include "yebis/d3d_log.h"
#include "yebis/d3d_views.h"

#include <cstring>

namespace oac::yebis::d3d {

template <class T> T* Recorder::made(const char* kind) {
    objects_.push_back(std::make_unique<T>());
    T* o = static_cast<T*>(objects_.back().get());
    names_[o] = fmt("%s#%d", kind, counts_[kind]++);
    return o;
}

std::string Recorder::nameOf(const Object* o) const {
    if (!o) return "null";
    auto it = names_.find(o);
    return it != names_.end() ? it->second : "?";
}

Object* Recorder::createBlendState(const BlendDesc& d) {
    Object* o = made<Object>("BS");
    lines_.push_back("CreateBlendState " + nameOf(o) + " " + describe(d));
    return o;
}

Object* Recorder::createDepthStencilState(const DepthStencilDesc& d) {
    Object* o = made<Object>("DSS");
    lines_.push_back("CreateDepthStencilState " + nameOf(o) + " " + describe(d));
    return o;
}

Object* Recorder::createRasterizerState(const RasterizerDesc& d) {
    Object* o = made<Object>("RS");
    lines_.push_back("CreateRasterizerState " + nameOf(o) + " " + describe(d));
    return o;
}

Object* Recorder::createSamplerState(const SamplerDesc& d) {
    Object* o = made<Object>("SS");
    lines_.push_back("CreateSamplerState " + nameOf(o) + " " + describe(d));
    return o;
}

std::uint32_t Recorder::checkFormatSupport(Format f) {
    const std::uint32_t s = 0xffffffffu;
    lines_.push_back(fmt("CheckFormatSupport fmt=%u -> 0x%x", f, s));
    return s;
}

void Recorder::omSetRenderTargets(std::uint32_t n, RenderTargetView* const* rtv, DepthStencilView* dsv) {
    std::string list = "[";
    for (std::uint32_t i = 0; i < n; ++i) list += (i ? "," : "") + nameOf(rtv ? rtv[i] : nullptr);
    for (std::uint32_t i = 0; i < 8; ++i) rtv_[i] = i < n && rtv ? rtv[i] : nullptr;
    dsv_ = dsv;
    lines_.push_back("OMSetRenderTargets " + list + "] " + nameOf(dsv));
}

void Recorder::omGetRenderTargets(std::uint32_t n, RenderTargetView** rtv, DepthStencilView** dsv) {
    if (rtv)
        for (std::uint32_t i = 0; i < n; ++i) rtv[i] = i < 8 ? rtv_[i] : nullptr;
    if (dsv) *dsv = dsv_;
}

void Recorder::rsSetViewports(std::uint32_t n, const Viewport* v) {
    viewportCount_ = n < 16 ? n : 16;
    for (std::uint32_t i = 0; i < viewportCount_; ++i) viewports_[i] = v[i];
    lines_.push_back(fmt("RSSetViewports %u", n) + describe(viewportCount_, v));
}

// As the oracle's fake logs them: each float as its bits and value.
void Recorder::clearRenderTargetView(RenderTargetView* v, const float colour[4]) {
    lines_.push_back("ClearRenderTargetView " + nameOf(v) + " " + floatBits(colour[0]) + "," + floatBits(colour[1]) + "," +
                     floatBits(colour[2]) + "," + floatBits(colour[3]));
}

void Recorder::clearDepthStencilView(DepthStencilView* v, std::uint32_t flags, float depth, std::uint8_t stencil) {
    lines_.push_back(fmt("ClearDepthStencilView %s flags=%u %s %u", nameOf(v).c_str(), flags, floatBits(depth).c_str(),
                         static_cast<unsigned>(stencil)));
}

void Recorder::rsGetViewports(std::uint32_t* n, Viewport* v) {
    if (v)
        for (std::uint32_t i = 0; i < *n && i < viewportCount_; ++i) v[i] = viewports_[i];
    *n = viewportCount_;
}

std::string Recorder::blob(const void* data, std::size_t size) {
    if (!data) return "nodata";
    const auto* p = static_cast<const unsigned char*>(data);
    blobs_.emplace_back(p, p + size);
    return blobTag(static_cast<std::uint32_t>(blobs_.size() - 1), data, size);
}

namespace {

ResourceInfo infoOf(const Resource* r) {
    ResourceInfo i;
    i.dimension = r->dimension;
    if (r->dimension == kResourceTexture2D) {
        const Texture2DDesc& d = static_cast<const Texture2D*>(r)->desc;
        i.format = d.format;
        i.mips = d.mipLevels;
        i.arraySize = d.arraySize;
        i.samples = d.sampleDesc.count;
    }
    return i;
}

} // namespace

// As the oracle's device logs it: the requested description; the initial
// data per subresource (requested mips, or 1, × array size) as pitch ×
// height bytes.
Texture2D* Recorder::createTexture2D(const Texture2DDesc& d, const SubresourceData* init) {
    auto* t = made<Texture2D>("T2D");
    t->dimension = kResourceTexture2D;
    t->desc = d;
    if (!t->desc.mipLevels) t->desc.mipLevels = fullMipChain(d.width, d.height);
    std::string data = "init=none";
    if (init) {
        data = "init=";
        const std::uint32_t subs = (d.mipLevels ? d.mipLevels : 1) * d.arraySize;
        for (std::uint32_t i = 0; i < subs; ++i)
            data += fmt("%s{pitch=%u,%u ", i ? "," : "", init[i].sysMemPitch, init[i].sysMemSlicePitch) +
                    blob(init[i].sysMem, static_cast<std::size_t>(init[i].sysMemPitch) * (d.height ? d.height : 1)) + "}";
    }
    lines_.push_back("CreateTexture2D " + nameOf(t) + " " + describe(d) + " " + data);
    return t;
}

ShaderResourceView* Recorder::createShaderResourceView(Resource* r, const SrvDesc* d) {
    auto* v = made<ShaderResourceView>("SRV");
    v->resource = r;
    v->desc = normalise(d, infoOf(r));
    lines_.push_back("CreateShaderResourceView " + nameOf(v) + " of " + nameOf(r) + " " + describe(v->desc) +
                     (d ? "" : " (desc=null)"));
    return v;
}

RenderTargetView* Recorder::createRenderTargetView(Resource* r, const RtvDesc* d) {
    auto* v = made<RenderTargetView>("RTV");
    v->resource = r;
    v->desc = normalise(d, infoOf(r));
    lines_.push_back("CreateRenderTargetView " + nameOf(v) + " of " + nameOf(r) + " " + describe(v->desc) +
                     (d ? "" : " (desc=null)"));
    return v;
}

Buffer* Recorder::createBuffer(const BufferDesc& d, const void* init) {
    auto* b = made<Buffer>("BUF");
    b->dimension = kResourceBuffer;
    b->desc = d;
    b->bytes.assign(d.byteWidth, 0);
    if (init) std::memcpy(b->bytes.data(), init, d.byteWidth);
    lines_.push_back("CreateBuffer " + nameOf(b) + " " + describe(d) + " " +
                     (init ? "init=" + blob(init, d.byteWidth) : std::string("init=none")));
    return b;
}

DepthStencilView* Recorder::createDepthStencilView(Resource* r, const DsvDesc* d) {
    auto* v = made<DepthStencilView>("DSV");
    v->resource = r;
    if (d) v->desc = *d;
    lines_.push_back("CreateDepthStencilView " + nameOf(v) + " of " + nameOf(r) + " " +
                     (d ? describe(*d) : std::string("desc=null")));
    return v;
}

// The bytes logged as the oracle's device counts them: a 2D texture's
// rows (the box's, or the subresource's level height) × the row pitch.
void Recorder::updateSubresource(Resource* r, std::uint32_t sub, const Box* box, const void* data,
                                 std::uint32_t rowPitch, std::uint32_t depthPitch) {
    std::size_t n = rowPitch;
    if (r->dimension == kResourceTexture2D) {
        const Texture2DDesc& t = static_cast<const Texture2D*>(r)->desc;
        const std::uint32_t mip = sub % (t.mipLevels ? t.mipLevels : 1);
        const std::uint32_t h = box ? box->bottom - box->top : ((t.height >> mip) ? (t.height >> mip) : 1);
        n = static_cast<std::size_t>(rowPitch) * h;
    }
    lines_.push_back(fmt("UpdateSubresource %s sub=%u box=%s row=%u depth=%u ", nameOf(r).c_str(), sub,
                         box ? fmt("%u,%u,%u-%u,%u,%u", box->left, box->top, box->front, box->right, box->bottom,
                                   box->back).c_str()
                             : "null",
                         rowPitch, depthPitch) +
                     blob(data, n));
}

Texture2D* Recorder::appTexture2D(const std::string& name, const Texture2DDesc& d) {
    objects_.push_back(std::make_unique<Texture2D>());
    auto* t = static_cast<Texture2D*>(objects_.back().get());
    t->dimension = kResourceTexture2D;
    t->desc = d;
    names_[t] = name;
    return t;
}

RenderTargetView* Recorder::appRenderTargetView(const std::string& name, Texture2D* t) {
    objects_.push_back(std::make_unique<RenderTargetView>());
    auto* v = static_cast<RenderTargetView*>(objects_.back().get());
    v->resource = t;
    ResourceInfo r;
    r.dimension = t->dimension;
    r.format = t->desc.format;
    r.mips = t->desc.mipLevels;
    r.arraySize = t->desc.arraySize;
    r.samples = t->desc.sampleDesc.count;
    v->desc = normalise(static_cast<const RtvDesc*>(nullptr), r);
    names_[v] = name;
    return v;
}

ShaderResourceView* Recorder::appShaderResourceView(const std::string& name, Texture2D* t, Format format) {
    objects_.push_back(std::make_unique<ShaderResourceView>());
    auto* v = static_cast<ShaderResourceView*>(objects_.back().get());
    v->resource = t;
    v->desc.format = format;
    v->desc.viewDimension = 4; // D3D11_SRV_DIMENSION_TEXTURE2D
    v->desc.u[0] = 0;
    v->desc.u[1] = 1;
    names_[v] = name;
    return v;
}

void Recorder::appViewport(const Viewport& v) {
    viewports_[0] = v;
    viewportCount_ = 1;
}

} // namespace oac::yebis::d3d
