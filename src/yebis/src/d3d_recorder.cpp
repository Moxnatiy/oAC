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

// --- The pipeline, as the oracle's FakeContext writes it ---------------------

namespace {

const char* stagePrefix(Stage s) {
    switch (s) {
    case Stage::VS: return "VS";
    case Stage::PS: return "PS";
    case Stage::GS: return "GS";
    case Stage::HS: return "HS";
    case Stage::DS: return "DS";
    default: return "CS";
    }
}

} // namespace

Recorder::StageState& Recorder::stage(Stage s) {
    switch (s) {
    case Stage::VS: return vs_;
    case Stage::PS: return ps_;
    case Stage::GS: return gs_;
    default: return cs_;
    }
}

Object* Recorder::createVertexShader(const void* code, std::size_t size) {
    Object* s = made<Object>("VS");
    lines_.push_back(fmt("CreateVertexShader %s %zu %016llx", nameOf(s).c_str(), size,
                         static_cast<unsigned long long>(fnv1a(code, size))));
    return s;
}

Object* Recorder::createPixelShader(const void* code, std::size_t size) {
    Object* s = made<Object>("PS");
    lines_.push_back(fmt("CreatePixelShader %s %zu %016llx", nameOf(s).c_str(), size,
                         static_cast<unsigned long long>(fnv1a(code, size))));
    return s;
}

Object* Recorder::createGeometryShader(const void* code, std::size_t size) {
    Object* s = made<Object>("GS");
    lines_.push_back(fmt("CreateGeometryShader %s %zu %016llx", nameOf(s).c_str(), size,
                         static_cast<unsigned long long>(fnv1a(code, size))));
    return s;
}

Object* Recorder::createInputLayout(const InputElementDesc* e, std::uint32_t n, const void* code, std::size_t size) {
    Object* l = made<Object>("IL");
    std::string s;
    for (std::uint32_t i = 0; i < n; ++i)
        s += fmt(" %s%u:%d@%u/%u", e[i].semanticName, e[i].semanticIndex, static_cast<int>(e[i].format),
                 e[i].alignedByteOffset, e[i].inputSlot);
    lines_.push_back(fmt("CreateInputLayout %s vs=%016llx", nameOf(l).c_str(),
                         static_cast<unsigned long long>(fnv1a(code, size))) + s);
    return l;
}

void Recorder::setShader(Stage s, Object* shader) {
    if (s != Stage::HS && s != Stage::DS) stage(s).shader = shader;
    lines_.push_back(std::string(stagePrefix(s)) + "SetShader " + nameOf(shader));
}

template <class T> static std::string listOf(const Recorder& r, std::uint32_t n, T* const* p) {
    std::string s = "[";
    for (std::uint32_t i = 0; i < n; ++i) s += (i ? "," : "") + r.nameOf(p ? p[i] : nullptr);
    return s + "]";
}

void Recorder::setShaderResources(Stage s, std::uint32_t start, std::uint32_t n, ShaderResourceView* const* v) {
    StageState& st = stage(s);
    for (std::uint32_t i = 0; i < n && start + i < 128; ++i) st.srv[start + i] = v ? v[i] : nullptr;
    lines_.push_back(fmt("%sSetShaderResources %u ", stagePrefix(s), start) + listOf(*this, n, v));
}

void Recorder::setConstantBuffers(Stage s, std::uint32_t start, std::uint32_t n, Buffer* const* b) {
    StageState& st = stage(s);
    for (std::uint32_t i = 0; i < n && start + i < 14; ++i) st.cb[start + i] = b ? b[i] : nullptr;
    lines_.push_back(fmt("%sSetConstantBuffers %u ", stagePrefix(s), start) + listOf(*this, n, b));
}

void Recorder::setSamplers(Stage s, std::uint32_t start, std::uint32_t n, Object* const* v) {
    StageState& st = stage(s);
    for (std::uint32_t i = 0; i < n && start + i < 16; ++i) st.samp[start + i] = v ? v[i] : nullptr;
    lines_.push_back(fmt("%sSetSamplers %u ", stagePrefix(s), start) + listOf(*this, n, v));
}

void Recorder::soSetTargets(std::uint32_t n, Buffer* const* b) { lines_.push_back("SOSetTargets " + listOf(*this, n, b)); }

void Recorder::iaSetInputLayout(Object* layout) {
    layout_ = layout;
    lines_.push_back("IASetInputLayout " + nameOf(layout));
}

void Recorder::iaSetVertexBuffers(std::uint32_t start, std::uint32_t n, Buffer* const* b, const std::uint32_t* strides,
                                  const std::uint32_t* offsets) {
    std::string x;
    for (std::uint32_t i = 0; i < n && start + i < 16; ++i)
        x += fmt(" %s/%u/%u", nameOf(b ? b[i] : nullptr).c_str(), strides ? strides[i] : 0, offsets ? offsets[i] : 0);
    lines_.push_back(fmt("IASetVertexBuffers %u", start) + x);
}

void Recorder::iaSetIndexBuffer(Buffer* b, Format f, std::uint32_t offset) {
    lines_.push_back(fmt("IASetIndexBuffer %s fmt=%d off=%u", nameOf(b).c_str(), static_cast<int>(f), offset));
}

void Recorder::iaSetPrimitiveTopology(std::uint32_t t) {
    topology_ = t;
    lines_.push_back(fmt("IASetPrimitiveTopology %d", static_cast<int>(t)));
}

void Recorder::omSetBlendState(Object* s, const float* f, std::uint32_t mask) {
    blend_ = s;
    lines_.push_back("OMSetBlendState " + nameOf(s) + " " +
                     (f ? floatBits(f[0]) + "," + floatBits(f[1]) + "," + floatBits(f[2]) + "," + floatBits(f[3])
                        : std::string("factor=null")) +
                     fmt(" mask=0x%x", mask));
}

void Recorder::omSetDepthStencilState(Object* s, std::uint32_t ref) {
    depthState_ = s;
    lines_.push_back(fmt("OMSetDepthStencilState %s ref=%u", nameOf(s).c_str(), ref));
}

void Recorder::rsSetState(Object* s) {
    raster_ = s;
    lines_.push_back("RSSetState " + nameOf(s));
}

void Recorder::rsSetScissorRects(std::uint32_t n, const Rect* r) {
    std::string s;
    for (std::uint32_t i = 0; i < n && i < 16; ++i) s += fmt(" %d,%d,%d,%d", r[i].left, r[i].top, r[i].right, r[i].bottom);
    lines_.push_back(fmt("RSSetScissorRects %u", n) + s);
}

void* Recorder::map(Resource* r, std::uint32_t sub, std::uint32_t type, std::uint32_t flags) {
    void* p = nullptr;
    if (r->dimension == kResourceBuffer) {
        p = static_cast<Buffer*>(r)->bytes.data();
    } else if (r->dimension == kResourceTexture2D) {
        // A zeroed area of the top level (a read-back reads zeros), 16
        // bytes per texel at most.
        const Texture2D* t = static_cast<const Texture2D*>(r);
        auto& b = textureBytes_[r];
        b.assign(static_cast<std::size_t>(t->desc.width) * t->desc.height * 16, 0);
        p = b.data();
    }
    lines_.push_back(fmt("Map %s sub=%u type=%d flags=0x%x", nameOf(r).c_str(), sub, static_cast<int>(type), flags));
    return p;
}

void Recorder::unmap(Resource* r, std::uint32_t sub) {
    if (r->dimension == kResourceBuffer) {
        const auto& b = static_cast<Buffer*>(r)->bytes;
        lines_.push_back(fmt("Unmap %s sub=%u ", nameOf(r).c_str(), sub) + blob(b.data(), b.size()));
    } else {
        lines_.push_back(fmt("Unmap %s sub=%u", nameOf(r).c_str(), sub));
    }
}

void Recorder::drawState(const std::string& what) {
    auto bound = [this](const Object* const* a, std::uint32_t cap) {
        std::string s;
        for (std::uint32_t i = 0; i < cap; ++i)
            if (a[i]) s += fmt(" %u:%s", i, nameOf(a[i]).c_str());
        return s;
    };
    const Object* rt[8];
    for (int i = 0; i < 8; ++i) rt[i] = rtv_[i];
    lines_.push_back(fmt("%s #%u vs=%s ps=%s gs=%s il=%s topo=%d rt=[%s] ds=%s bs=%s dss=%s rs=%s vp=%u | ps.srv%s | "
                         "ps.cb%s | ps.samp%s | vs.cb%s | vs.srv%s",
                         what.c_str(), draws_++, nameOf(vs_.shader).c_str(), nameOf(ps_.shader).c_str(),
                         nameOf(gs_.shader).c_str(), nameOf(layout_).c_str(), static_cast<int>(topology_),
                         bound(rt, 8).c_str(), nameOf(dsv_).c_str(), nameOf(blend_).c_str(),
                         nameOf(depthState_).c_str(), nameOf(raster_).c_str(), viewportCount_,
                         bound(ps_.srv, 128).c_str(), bound(ps_.cb, 14).c_str(), bound(ps_.samp, 16).c_str(),
                         bound(vs_.cb, 14).c_str(), bound(vs_.srv, 128).c_str()));
}

void Recorder::draw(std::uint32_t n, std::uint32_t start) { drawState(fmt("Draw %u %u", n, start)); }

void Recorder::drawIndexed(std::uint32_t n, std::uint32_t start, std::int32_t base) {
    drawState(fmt("DrawIndexed %u %u %d", n, start, base));
}

} // namespace oac::yebis::d3d
