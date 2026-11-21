// The recording D3D11 device of yebis_oracle (fake_d3d11.h).

#include "fake_d3d11.h"

#include "yebis/d3d_log.h"
#include "yebis/d3d_views.h"

#include <cstdarg>
#include <cstring>
#include <map>
#include <unordered_map>

namespace yo {

namespace {

std::FILE* g_log = nullptr;
std::FILE* g_blobs = nullptr;
std::uint32_t g_blobCount = 0;
std::unordered_map<const void*, std::string> g_names;
std::map<std::string, int> g_kindCount;

constexpr HRESULT kNotFound = static_cast<HRESULT>(0x887A0002); // DXGI_ERROR_NOT_FOUND

std::string fmtf(const char* fmt, ...) {
    char b[1024];
    va_list a;
    va_start(a, fmt);
    std::vsnprintf(b, sizeof b, fmt, a);
    va_end(a);
    return b;
}

// A float as its bits and its value, so the log compares bit for bit.
std::string fl(float f) {
    std::uint32_t u;
    std::memcpy(&u, &f, 4);
    return fmtf("%08x(%g)", u, static_cast<double>(f));
}

template <class T> std::string list(UINT n, T* const* p) {
    std::string s = "[";
    for (UINT i = 0; i < n; ++i) s += (i ? "," : "") + nameOf(p ? p[i] : nullptr);
    return s + "]";
}

} // namespace

std::uint64_t fnv1a(const void* data, std::size_t size) { return oac::yebis::d3d::fnv1a(data, size); }

// `stacks`: for every log line, the acs.exe return addresses on the stack
// (innermost first) into "<log>.stacks" as "<line> <va> <va> …" — who made
// each device call (name them with functions.py --stacks).
std::FILE* g_stacks = nullptr;
std::uintptr_t g_imageBase = 0, g_imageEnd = 0;
std::uint32_t g_lineNo = 0;

void enableStacks(const char* logPath, std::uintptr_t base, std::uintptr_t size) {
    g_stacks = std::fopen((std::string(logPath) + ".stacks").c_str(), "w");
    g_imageBase = base;
    g_imageEnd = base + size;
}

void openLog(const char* path) {
    g_log = std::fopen(path, "w");
    g_blobs = std::fopen((std::string(path) + ".blobs").c_str(), "wb");
}

void closeLog() {
    if (g_log) std::fclose(g_log);
    if (g_blobs) std::fclose(g_blobs);
    g_log = g_blobs = nullptr;
}

void logLine(const char* fmt, ...) {
    if (!g_log) return;
    // A runaway loop (a query the fake answers differently from a GPU)
    // stops here instead of filling the disk.
    static std::uint32_t lines = 0;
    if (++lines > 2000000) {
        std::fputs("ABORT: more than 2000000 log lines\n", g_log);
        std::fclose(g_log);
        std::fprintf(stderr, "yebis_oracle: log line limit reached\n");
        ExitProcess(4);
    }
    va_list a;
    va_start(a, fmt);
    std::vfprintf(g_log, fmt, a);
    va_end(a);
    std::fputc('\n', g_log);
    std::fflush(g_log);
    ++g_lineNo;
    if (g_stacks) {
        void* frames[48];
        const USHORT n = CaptureStackBackTrace(1, 48, frames, nullptr);
        std::fprintf(g_stacks, "%u", g_lineNo);
        for (USHORT i = 0; i < n; ++i) {
            const auto a = reinterpret_cast<std::uintptr_t>(frames[i]);
            if (a >= g_imageBase && a < g_imageEnd)
                std::fprintf(g_stacks, " %llx", static_cast<unsigned long long>(a - g_imageBase + 0x140000000ull));
        }
        std::fputc('\n', g_stacks);
    }
}

std::string blob(const void* data, std::size_t size) {
    if (!data) return "nodata";
    const std::uint32_t k = g_blobCount++, n = static_cast<std::uint32_t>(size);
    if (g_blobs) {
        std::fwrite(&k, 4, 1, g_blobs);
        std::fwrite(&n, 4, 1, g_blobs);
        std::fwrite(data, 1, size, g_blobs);
    }
    return oac::yebis::d3d::blobTag(k, data, size);
}

std::string nameOf(const void* p) {
    if (!p) return "null";
    auto it = g_names.find(p);
    return it != g_names.end() ? it->second : fmtf("?%p", p);
}

void name(const void* p, const char* kind) {
    g_names[p] = fmtf("%s#%d", kind, g_kindCount[kind]++);
}

FakeDevice* g_device = nullptr;

} // namespace yo

void stubCall(const char* name) { yo::logLine("UNIMPL %s", name); }

namespace yo {

// --- children -----------------------------------------------------------

#define FAKE_CHILD                                                                                         \
    void STDMETHODCALLTYPE GetDevice(ID3D11Device** d) override {                                          \
        *d = reinterpret_cast<ID3D11Device*>(g_device);                                                    \
    }                                                                                                      \
    HRESULT STDMETHODCALLTYPE GetPrivateData(REFGUID, UINT* s, void*) override {                           \
        if (s) *s = 0;                                                                                     \
        return kNotFound;                                                                                  \
    }                                                                                                      \
    HRESULT STDMETHODCALLTYPE SetPrivateData(REFGUID, UINT n, const void* d) override {                    \
        logLine("SetPrivateData %s %u %s", nameOf(this).c_str(), n, blob(d, n).c_str());                   \
        return S_OK;                                                                                       \
    }                                                                                                      \
    HRESULT STDMETHODCALLTYPE SetPrivateDataInterface(REFGUID, const IUnknown*) override { return S_OK; }

#define FAKE_RESOURCE(dim)                                                                                 \
    FAKE_CHILD                                                                                             \
    void STDMETHODCALLTYPE GetType(D3D11_RESOURCE_DIMENSION* t) override { *t = dim; }                     \
    void STDMETHODCALLTYPE SetEvictionPriority(UINT) override {}                                           \
    UINT STDMETHODCALLTYPE GetEvictionPriority() override { return 0; }

struct FakeBuffer : Stub_ID3D11Buffer<ID3D11Buffer> {
    FAKE_RESOURCE(D3D11_RESOURCE_DIMENSION_BUFFER)
    D3D11_BUFFER_DESC desc{};
    std::vector<unsigned char> bytes;
    void STDMETHODCALLTYPE GetDesc(D3D11_BUFFER_DESC* d) override { *d = desc; }
};

struct FakeTexture1D : Stub_ID3D11Texture1D<ID3D11Texture1D> {
    FAKE_RESOURCE(D3D11_RESOURCE_DIMENSION_TEXTURE1D)
    D3D11_TEXTURE1D_DESC desc{};
    std::vector<unsigned char> bytes;
    void STDMETHODCALLTYPE GetDesc(D3D11_TEXTURE1D_DESC* d) override { *d = desc; }
};

struct FakeTexture2D : Stub_ID3D11Texture2D<ID3D11Texture2D> {
    FAKE_RESOURCE(D3D11_RESOURCE_DIMENSION_TEXTURE2D)
    D3D11_TEXTURE2D_DESC desc{};
    std::vector<unsigned char> bytes;
    void STDMETHODCALLTYPE GetDesc(D3D11_TEXTURE2D_DESC* d) override { *d = desc; }
};

struct FakeTexture3D : Stub_ID3D11Texture3D<ID3D11Texture3D> {
    FAKE_RESOURCE(D3D11_RESOURCE_DIMENSION_TEXTURE3D)
    D3D11_TEXTURE3D_DESC desc{};
    std::vector<unsigned char> bytes;
    void STDMETHODCALLTYPE GetDesc(D3D11_TEXTURE3D_DESC* d) override { *d = desc; }
};

#define FAKE_VIEW(Iface, Desc)                                                                             \
    struct Fake##Iface : Stub_##Iface<Iface> {                                                             \
        FAKE_CHILD                                                                                         \
        ID3D11Resource* resource = nullptr;                                                                \
        Desc desc{};                                                                                       \
        void STDMETHODCALLTYPE GetResource(ID3D11Resource** r) override {                                  \
            *r = resource;                                                                                 \
            if (resource) resource->AddRef();                                                              \
        }                                                                                                  \
        void STDMETHODCALLTYPE GetDesc(Desc* d) override { *d = desc; }                                    \
    };
FAKE_VIEW(ID3D11ShaderResourceView, D3D11_SHADER_RESOURCE_VIEW_DESC)
FAKE_VIEW(ID3D11RenderTargetView, D3D11_RENDER_TARGET_VIEW_DESC)
FAKE_VIEW(ID3D11DepthStencilView, D3D11_DEPTH_STENCIL_VIEW_DESC)
FAKE_VIEW(ID3D11UnorderedAccessView, D3D11_UNORDERED_ACCESS_VIEW_DESC)

#define FAKE_PLAIN(Iface)                                                                                  \
    struct Fake##Iface : Stub_##Iface<Iface> {                                                             \
        FAKE_CHILD                                                                                         \
    };
FAKE_PLAIN(ID3D11VertexShader)
FAKE_PLAIN(ID3D11PixelShader)
FAKE_PLAIN(ID3D11GeometryShader)
FAKE_PLAIN(ID3D11ComputeShader)
FAKE_PLAIN(ID3D11InputLayout)

#define FAKE_STATE(Iface, Desc)                                                                            \
    struct Fake##Iface : Stub_##Iface<Iface> {                                                             \
        FAKE_CHILD                                                                                         \
        Desc desc{};                                                                                       \
        void STDMETHODCALLTYPE GetDesc(Desc* d) override { *d = desc; }                                    \
    };
FAKE_STATE(ID3D11BlendState, D3D11_BLEND_DESC)
FAKE_STATE(ID3D11DepthStencilState, D3D11_DEPTH_STENCIL_DESC)
FAKE_STATE(ID3D11RasterizerState, D3D11_RASTERIZER_DESC)
FAKE_STATE(ID3D11SamplerState, D3D11_SAMPLER_DESC)

struct FakeID3D11Query : Stub_ID3D11Query<ID3D11Query> {
    FAKE_CHILD
    D3D11_QUERY_DESC desc{};
    void STDMETHODCALLTYPE GetDesc(D3D11_QUERY_DESC* d) override { *d = desc; }
    UINT STDMETHODCALLTYPE GetDataSize() override {
        switch (desc.Query) {
        case D3D11_QUERY_OCCLUSION:
        case D3D11_QUERY_TIMESTAMP: return 8;
        case D3D11_QUERY_TIMESTAMP_DISJOINT: return sizeof(D3D11_QUERY_DATA_TIMESTAMP_DISJOINT);
        case D3D11_QUERY_PIPELINE_STATISTICS: return sizeof(D3D11_QUERY_DATA_PIPELINE_STATISTICS);
        case D3D11_QUERY_SO_STATISTICS: return sizeof(D3D11_QUERY_DATA_SO_STATISTICS);
        default: return 4;
        }
    }
};

template <class T> T* made(T* t, const char* kind) {
    name(static_cast<const void*>(t), kind);
    return t;
}

// --- descriptions in the log ------------------------------------------------

// The descriptions are written by src/yebis's formatter (yebis/d3d_log.h),
// the one our Recorder uses: D3D11's structures and ours have one layout.
namespace yd = oac::yebis::d3d;
static_assert(sizeof(D3D11_TEXTURE2D_DESC) == sizeof(yd::Texture2DDesc));
static_assert(sizeof(D3D11_SAMPLER_DESC) == sizeof(yd::SamplerDesc));
static_assert(sizeof(D3D11_BLEND_DESC) == sizeof(yd::BlendDesc));
static_assert(sizeof(D3D11_DEPTH_STENCIL_DESC) == sizeof(yd::DepthStencilDesc));
static_assert(sizeof(D3D11_RASTERIZER_DESC) == sizeof(yd::RasterizerDesc));
std::string desc(const D3D11_TEXTURE2D_DESC& d) { return yd::describe(reinterpret_cast<const yd::Texture2DDesc&>(d)); }
std::string desc(const D3D11_SAMPLER_DESC& d) { return yd::describe(reinterpret_cast<const yd::SamplerDesc&>(d)); }
std::string desc(const D3D11_BLEND_DESC& d) { return yd::describe(reinterpret_cast<const yd::BlendDesc&>(d)); }
std::string desc(const D3D11_DEPTH_STENCIL_DESC& d) {
    return yd::describe(reinterpret_cast<const yd::DepthStencilDesc&>(d));
}
std::string desc(const D3D11_RASTERIZER_DESC& d) {
    return yd::describe(reinterpret_cast<const yd::RasterizerDesc&>(d));
}

// Bytes per element of the formats YEBIS uses; 0 when not listed (the
// initial data of such a texture is logged per subresource row pitch).
UINT formatBytes(DXGI_FORMAT f) {
    switch (f) {
    case DXGI_FORMAT_R32G32B32A32_FLOAT: case DXGI_FORMAT_R32G32B32A32_UINT: return 16;
    case DXGI_FORMAT_R16G16B16A16_FLOAT: case DXGI_FORMAT_R16G16B16A16_UNORM: case DXGI_FORMAT_R32G32_FLOAT:
    case DXGI_FORMAT_R16G16B16A16_TYPELESS: return 8;
    case DXGI_FORMAT_R8G8B8A8_UNORM: case DXGI_FORMAT_R8G8B8A8_UNORM_SRGB: case DXGI_FORMAT_B8G8R8A8_UNORM:
    case DXGI_FORMAT_R32_FLOAT: case DXGI_FORMAT_R16G16_FLOAT: case DXGI_FORMAT_R10G10B10A2_UNORM:
    case DXGI_FORMAT_R11G11B10_FLOAT: case DXGI_FORMAT_R32_TYPELESS: case DXGI_FORMAT_R8G8B8A8_TYPELESS:
    case DXGI_FORMAT_D24_UNORM_S8_UINT: case DXGI_FORMAT_R16G16_UNORM: case DXGI_FORMAT_D32_FLOAT: return 4;
    case DXGI_FORMAT_R16_FLOAT: case DXGI_FORMAT_R8G8_UNORM: case DXGI_FORMAT_R16_UNORM: return 2;
    case DXGI_FORMAT_R8_UNORM: case DXGI_FORMAT_A8_UNORM: return 1;
    default: return 0;
    }
}

std::string initData(const D3D11_SUBRESOURCE_DATA* init, UINT subresources, UINT rowsPerSub, UINT depth) {
    if (!init) return "init=none";
    std::string s = "init=";
    for (UINT i = 0; i < subresources; ++i) {
        const std::size_t n = depth > 1 ? static_cast<std::size_t>(init[i].SysMemSlicePitch) * depth
                                        : static_cast<std::size_t>(init[i].SysMemPitch) * (rowsPerSub ? rowsPerSub : 1);
        s += fmtf("%s{pitch=%u,%u %s}", i ? "," : "", init[i].SysMemPitch, init[i].SysMemSlicePitch,
                  blob(init[i].pSysMem, n).c_str());
    }
    return s;
}

// --- the device ---------------------------------------------------------------

struct FakeContext;

struct FakeDevice : Stub_ID3D11Device<ID3D11Device> {
    FakeContext* context = nullptr;

    HRESULT STDMETHODCALLTYPE CreateBuffer(const D3D11_BUFFER_DESC* d, const D3D11_SUBRESOURCE_DATA* init,
                                           ID3D11Buffer** out) override {
        auto* b = made(new FakeBuffer, "BUF");
        b->desc = *d;
        b->bytes.assign(d->ByteWidth, 0);
        if (init && init->pSysMem) std::memcpy(b->bytes.data(), init->pSysMem, d->ByteWidth);
        static_assert(sizeof(D3D11_BUFFER_DESC) == sizeof(yd::BufferDesc));
        logLine("CreateBuffer %s %s %s", nameOf(b).c_str(), yd::describe(*reinterpret_cast<const yd::BufferDesc*>(d)).c_str(),
                init ? ("init=" + blob(init->pSysMem, d->ByteWidth)).c_str() : "init=none");
        if (out) *out = b;
        return S_OK;
    }
    // MipLevels 0 asks for the full chain; a real device's GetDesc then
    // reports the count it made (yebis/d3d_views.h, fullMipChain).
    HRESULT STDMETHODCALLTYPE CreateTexture1D(const D3D11_TEXTURE1D_DESC* d, const D3D11_SUBRESOURCE_DATA* init,
                                              ID3D11Texture1D** out) override {
        auto* t = made(new FakeTexture1D, "T1D");
        t->desc = *d;
        if (!t->desc.MipLevels) t->desc.MipLevels = yd::fullMipChain(d->Width);
        const UINT subs = (d->MipLevels ? d->MipLevels : 1) * d->ArraySize;
        logLine("CreateTexture1D %s %u mips=%u arr=%u fmt=%d usage=%d bind=0x%x cpu=0x%x misc=0x%x %s",
                nameOf(t).c_str(), d->Width, d->MipLevels, d->ArraySize, d->Format, d->Usage, d->BindFlags,
                d->CPUAccessFlags, d->MiscFlags, initData(init, subs, 1, 1).c_str());
        if (out) *out = t;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE CreateTexture2D(const D3D11_TEXTURE2D_DESC* d, const D3D11_SUBRESOURCE_DATA* init,
                                              ID3D11Texture2D** out) override {
        auto* t = made(new FakeTexture2D, "T2D");
        t->desc = *d;
        if (!t->desc.MipLevels) t->desc.MipLevels = yd::fullMipChain(d->Width, d->Height);
        const UINT subs = (d->MipLevels ? d->MipLevels : 1) * d->ArraySize;
        logLine("CreateTexture2D %s %s %s", nameOf(t).c_str(), desc(*d).c_str(),
                initData(init, subs, d->Height, 1).c_str());
        if (out) *out = t;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE CreateTexture3D(const D3D11_TEXTURE3D_DESC* d, const D3D11_SUBRESOURCE_DATA* init,
                                              ID3D11Texture3D** out) override {
        auto* t = made(new FakeTexture3D, "T3D");
        t->desc = *d;
        if (!t->desc.MipLevels) t->desc.MipLevels = yd::fullMipChain(d->Width, d->Height, d->Depth);
        logLine("CreateTexture3D %s %ux%ux%u mips=%u fmt=%d usage=%d bind=0x%x cpu=0x%x misc=0x%x %s",
                nameOf(t).c_str(), d->Width, d->Height, d->Depth, d->MipLevels, d->Format, d->Usage, d->BindFlags,
                d->CPUAccessFlags, d->MiscFlags, initData(init, d->MipLevels ? d->MipLevels : 1, d->Height, d->Depth).c_str());
        if (out) *out = t;
        return S_OK;
    }
    // What a view's GetDesc reports: src/yebis's normalisation
    // (yebis/d3d_views.h), the same our Recorder uses.
    static yd::ResourceInfo info(ID3D11Resource* r) {
        D3D11_RESOURCE_DIMENSION dim;
        r->GetType(&dim);
        yd::ResourceInfo i;
        i.dimension = static_cast<std::uint32_t>(dim);
        if (dim == D3D11_RESOURCE_DIMENSION_TEXTURE2D) {
            D3D11_TEXTURE2D_DESC d;
            static_cast<ID3D11Texture2D*>(r)->GetDesc(&d);
            i.format = d.Format, i.mips = d.MipLevels, i.arraySize = d.ArraySize, i.samples = d.SampleDesc.Count;
        } else if (dim == D3D11_RESOURCE_DIMENSION_TEXTURE1D) {
            D3D11_TEXTURE1D_DESC d;
            static_cast<ID3D11Texture1D*>(r)->GetDesc(&d);
            i.format = d.Format, i.mips = d.MipLevels, i.arraySize = d.ArraySize;
        } else if (dim == D3D11_RESOURCE_DIMENSION_TEXTURE3D) {
            D3D11_TEXTURE3D_DESC d;
            static_cast<ID3D11Texture3D*>(r)->GetDesc(&d);
            i.format = d.Format, i.mips = d.MipLevels, i.depth = d.Depth;
        }
        return i;
    }

    HRESULT STDMETHODCALLTYPE CreateShaderResourceView(ID3D11Resource* r, const D3D11_SHADER_RESOURCE_VIEW_DESC* d,
                                                       ID3D11ShaderResourceView** out) override {
        auto* v = made(new FakeID3D11ShaderResourceView, "SRV");
        v->resource = r;
        static_assert(sizeof(D3D11_SHADER_RESOURCE_VIEW_DESC) == sizeof(yd::SrvDesc));
        const yd::SrvDesc n = yd::normalise(reinterpret_cast<const yd::SrvDesc*>(d), info(r));
        std::memcpy(&v->desc, &n, sizeof n);
        logLine("CreateShaderResourceView %s of %s %s%s", nameOf(v).c_str(), nameOf(r).c_str(),
                yd::describe(n).c_str(), d ? "" : " (desc=null)");
        if (out) *out = v;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE CreateUnorderedAccessView(ID3D11Resource* r, const D3D11_UNORDERED_ACCESS_VIEW_DESC* d,
                                                        ID3D11UnorderedAccessView** out) override {
        auto* v = made(new FakeID3D11UnorderedAccessView, "UAV");
        v->resource = r;
        if (d) v->desc = *d;
        logLine("CreateUnorderedAccessView %s of %s", nameOf(v).c_str(), nameOf(r).c_str());
        if (out) *out = v;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE CreateRenderTargetView(ID3D11Resource* r, const D3D11_RENDER_TARGET_VIEW_DESC* d,
                                                     ID3D11RenderTargetView** out) override {
        auto* v = made(new FakeID3D11RenderTargetView, "RTV");
        v->resource = r;
        static_assert(sizeof(D3D11_RENDER_TARGET_VIEW_DESC) == sizeof(yd::RtvDesc));
        const yd::RtvDesc n = yd::normalise(reinterpret_cast<const yd::RtvDesc*>(d), info(r));
        std::memcpy(&v->desc, &n, sizeof n);
        logLine("CreateRenderTargetView %s of %s %s%s", nameOf(v).c_str(), nameOf(r).c_str(),
                yd::describe(n).c_str(), d ? "" : " (desc=null)");
        if (out) *out = v;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE CreateDepthStencilView(ID3D11Resource* r, const D3D11_DEPTH_STENCIL_VIEW_DESC* d,
                                                     ID3D11DepthStencilView** out) override {
        auto* v = made(new FakeID3D11DepthStencilView, "DSV");
        v->resource = r;
        if (d) v->desc = *d;
        static_assert(sizeof(D3D11_DEPTH_STENCIL_VIEW_DESC) == sizeof(yd::DsvDesc));
        logLine("CreateDepthStencilView %s of %s %s", nameOf(v).c_str(), nameOf(r).c_str(),
                d ? yd::describe(*reinterpret_cast<const yd::DsvDesc*>(d)).c_str() : "desc=null");
        if (out) *out = v;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE CreateInputLayout(const D3D11_INPUT_ELEMENT_DESC* e, UINT n, const void* code,
                                                SIZE_T size, ID3D11InputLayout** out) override {
        auto* l = made(new FakeID3D11InputLayout, "IL");
        std::string s;
        for (UINT i = 0; i < n; ++i)
            s += fmtf(" %s%u:%d@%u/%u", e[i].SemanticName, e[i].SemanticIndex, e[i].Format, e[i].AlignedByteOffset,
                      e[i].InputSlot);
        logLine("CreateInputLayout %s vs=%016llx%s", nameOf(l).c_str(),
                static_cast<unsigned long long>(fnv1a(code, size)), s.c_str());
        if (out) *out = l;
        return S_OK;
    }
#define CREATE_SHADER(Method, Iface, kind)                                                                     \
    HRESULT STDMETHODCALLTYPE Method(const void* code, SIZE_T size, ID3D11ClassLinkage*, Iface** out) override { \
        auto* s = made(new Fake##Iface, kind);                                                                 \
        logLine(#Method " %s %zu %016llx", nameOf(s).c_str(), static_cast<std::size_t>(size),                 \
                static_cast<unsigned long long>(fnv1a(code, size)));                                           \
        if (out) *out = s;                                                                                     \
        return S_OK;                                                                                           \
    }
    CREATE_SHADER(CreateVertexShader, ID3D11VertexShader, "VS")
    CREATE_SHADER(CreatePixelShader, ID3D11PixelShader, "PS")
    CREATE_SHADER(CreateComputeShader, ID3D11ComputeShader, "CS")
    HRESULT STDMETHODCALLTYPE CreateGeometryShader(const void* code, SIZE_T size, ID3D11ClassLinkage*,
                                                   ID3D11GeometryShader** out) override {
        auto* s = made(new FakeID3D11GeometryShader, "GS");
        logLine("CreateGeometryShader %s %zu %016llx", nameOf(s).c_str(), static_cast<std::size_t>(size),
                static_cast<unsigned long long>(fnv1a(code, size)));
        if (out) *out = s;
        return S_OK;
    }
#define CREATE_STATE(Method, Iface, Desc, kind)                                                                \
    HRESULT STDMETHODCALLTYPE Method(const Desc* d, Iface** out) override {                                    \
        auto* s = made(new Fake##Iface, kind);                                                                 \
        s->desc = *d;                                                                                          \
        logLine(#Method " %s %s", nameOf(s).c_str(), desc(*d).c_str());                                       \
        if (out) *out = s;                                                                                     \
        return S_OK;                                                                                           \
    }
    CREATE_STATE(CreateBlendState, ID3D11BlendState, D3D11_BLEND_DESC, "BS")
    CREATE_STATE(CreateDepthStencilState, ID3D11DepthStencilState, D3D11_DEPTH_STENCIL_DESC, "DSS")
    CREATE_STATE(CreateRasterizerState, ID3D11RasterizerState, D3D11_RASTERIZER_DESC, "RS")
    CREATE_STATE(CreateSamplerState, ID3D11SamplerState, D3D11_SAMPLER_DESC, "SS")
    HRESULT STDMETHODCALLTYPE CreateQuery(const D3D11_QUERY_DESC* d, ID3D11Query** out) override {
        auto* q = made(new FakeID3D11Query, "Q");
        q->desc = *d;
        logLine("CreateQuery %s type=%d flags=0x%x", nameOf(q).c_str(), d->Query, d->MiscFlags);
        if (out) *out = q;
        return S_OK;
    }
    // Capability queries: every format supports everything, 1..8 samples
    // have one quality level (a choice of the fake, logged so the queries
    // are visible).
    HRESULT STDMETHODCALLTYPE CheckFormatSupport(DXGI_FORMAT f, UINT* s) override {
        *s = 0xffffffffu;
        logLine("CheckFormatSupport fmt=%d -> 0x%x", f, *s);
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE CheckMultisampleQualityLevels(DXGI_FORMAT f, UINT n, UINT* q) override {
        *q = n >= 1 && n <= 8 ? 1 : 0;
        logLine("CheckMultisampleQualityLevels fmt=%d n=%u -> %u", f, n, *q);
        return S_OK;
    }
    D3D_FEATURE_LEVEL STDMETHODCALLTYPE GetFeatureLevel() override { return D3D_FEATURE_LEVEL_11_0; }
    UINT STDMETHODCALLTYPE GetCreationFlags() override { return 0; }
    HRESULT STDMETHODCALLTYPE GetDeviceRemovedReason() override { return S_OK; }
    void STDMETHODCALLTYPE GetImmediateContext(ID3D11DeviceContext** c) override;
};

// --- the context ----------------------------------------------------------------

struct Stage {
    void* shader = nullptr;
    void* srv[128] = {};
    void* cb[14] = {};
    void* samp[16] = {};
};

struct FakeContext : Stub_ID3D11DeviceContext<ID3D11DeviceContext> {
    FAKE_CHILD
    Stage vs, ps, gs, cs;
    void* layout = nullptr;
    D3D11_PRIMITIVE_TOPOLOGY topology = D3D11_PRIMITIVE_TOPOLOGY_UNDEFINED;
    void* vb[16] = {};
    UINT vbStride[16] = {}, vbOffset[16] = {};
    void* ib = nullptr;
    DXGI_FORMAT ibFormat = DXGI_FORMAT_UNKNOWN;
    UINT ibOffset = 0;
    void* rtv[8] = {};
    void* dsv = nullptr;
    void* blend = nullptr;
    FLOAT blendFactor[4] = {1, 1, 1, 1};
    UINT sampleMask = 0xffffffffu;
    void* depth = nullptr;
    UINT stencilRef = 0;
    void* raster = nullptr;
    D3D11_VIEWPORT vp[16] = {};
    UINT nvp = 0;
    D3D11_RECT sc[16] = {};
    UINT nsc = 0;
    std::uint32_t draws = 0;

    D3D11_DEVICE_CONTEXT_TYPE STDMETHODCALLTYPE GetType() override { return D3D11_DEVICE_CONTEXT_IMMEDIATE; }
    UINT STDMETHODCALLTYPE GetContextFlags() override { return 0; }

    template <class T> void set(const char* what, void** dst, UINT start, UINT n, T* const* src, UINT cap) {
        for (UINT i = 0; i < n && start + i < cap; ++i) dst[start + i] = src ? src[i] : nullptr;
        logLine("%s %u %s", what, start, list(n, src).c_str());
    }
    template <class T> void get(void* const* src, UINT start, UINT n, T** dst, UINT cap) {
        for (UINT i = 0; i < n; ++i) {
            dst[i] = start + i < cap ? static_cast<T*>(src[start + i]) : nullptr;
            if (dst[i]) dst[i]->AddRef();
        }
    }

#define STAGE_METHODS(P, st, ShaderIface)                                                                      \
    void STDMETHODCALLTYPE P##SetShaderResources(UINT s, UINT n, ID3D11ShaderResourceView* const* v) override { \
        set(#P "SetShaderResources", st.srv, s, n, v, 128);                                                    \
    }                                                                                                          \
    void STDMETHODCALLTYPE P##SetConstantBuffers(UINT s, UINT n, ID3D11Buffer* const* b) override {            \
        set(#P "SetConstantBuffers", st.cb, s, n, b, 14);                                                      \
    }                                                                                                          \
    void STDMETHODCALLTYPE P##SetSamplers(UINT s, UINT n, ID3D11SamplerState* const* v) override {             \
        set(#P "SetSamplers", st.samp, s, n, v, 16);                                                           \
    }                                                                                                          \
    void STDMETHODCALLTYPE P##SetShader(ShaderIface* sh, ID3D11ClassInstance* const*, UINT) override {         \
        st.shader = sh;                                                                                        \
        logLine(#P "SetShader %s", nameOf(sh).c_str());                                                        \
    }                                                                                                          \
    void STDMETHODCALLTYPE P##GetShaderResources(UINT s, UINT n, ID3D11ShaderResourceView** v) override {     \
        get(st.srv, s, n, v, 128);                                                                             \
    }                                                                                                          \
    void STDMETHODCALLTYPE P##GetConstantBuffers(UINT s, UINT n, ID3D11Buffer** b) override {                  \
        get(st.cb, s, n, b, 14);                                                                               \
    }                                                                                                          \
    void STDMETHODCALLTYPE P##GetSamplers(UINT s, UINT n, ID3D11SamplerState** v) override {                   \
        get(st.samp, s, n, v, 16);                                                                             \
    }                                                                                                          \
    void STDMETHODCALLTYPE P##GetShader(ShaderIface** sh, ID3D11ClassInstance**, UINT* n) override {           \
        *sh = static_cast<ShaderIface*>(st.shader);                                                            \
        if (*sh) (*sh)->AddRef();                                                                              \
        if (n) *n = 0;                                                                                         \
    }
    STAGE_METHODS(VS, vs, ID3D11VertexShader)
    STAGE_METHODS(PS, ps, ID3D11PixelShader)
    STAGE_METHODS(GS, gs, ID3D11GeometryShader)
    STAGE_METHODS(CS, cs, ID3D11ComputeShader)

    // Stages YEBIS only ever clears (it unbinds them before each pass).
    void STDMETHODCALLTYPE HSSetShader(ID3D11HullShader* s, ID3D11ClassInstance* const*, UINT) override {
        logLine("HSSetShader %s", nameOf(s).c_str());
    }
    void STDMETHODCALLTYPE DSSetShader(ID3D11DomainShader* s, ID3D11ClassInstance* const*, UINT) override {
        logLine("DSSetShader %s", nameOf(s).c_str());
    }
    void STDMETHODCALLTYPE SOSetTargets(UINT n, ID3D11Buffer* const* b, const UINT*) override {
        logLine("SOSetTargets %s", list(n, b).c_str());
    }

    void STDMETHODCALLTYPE IASetInputLayout(ID3D11InputLayout* l) override {
        layout = l;
        logLine("IASetInputLayout %s", nameOf(l).c_str());
    }
    void STDMETHODCALLTYPE IAGetInputLayout(ID3D11InputLayout** l) override {
        *l = static_cast<ID3D11InputLayout*>(layout);
        if (*l) (*l)->AddRef();
    }
    void STDMETHODCALLTYPE IASetVertexBuffers(UINT s, UINT n, ID3D11Buffer* const* b, const UINT* st,
                                              const UINT* off) override {
        std::string x;
        for (UINT i = 0; i < n && s + i < 16; ++i) {
            vb[s + i] = b ? b[i] : nullptr;
            vbStride[s + i] = st ? st[i] : 0;
            vbOffset[s + i] = off ? off[i] : 0;
            x += fmtf(" %s/%u/%u", nameOf(vb[s + i]).c_str(), vbStride[s + i], vbOffset[s + i]);
        }
        logLine("IASetVertexBuffers %u%s", s, x.c_str());
    }
    void STDMETHODCALLTYPE IAGetVertexBuffers(UINT s, UINT n, ID3D11Buffer** b, UINT* st, UINT* off) override {
        for (UINT i = 0; i < n; ++i) {
            if (b) {
                b[i] = s + i < 16 ? static_cast<ID3D11Buffer*>(vb[s + i]) : nullptr;
                if (b[i]) b[i]->AddRef();
            }
            if (st) st[i] = s + i < 16 ? vbStride[s + i] : 0;
            if (off) off[i] = s + i < 16 ? vbOffset[s + i] : 0;
        }
    }
    void STDMETHODCALLTYPE IASetIndexBuffer(ID3D11Buffer* b, DXGI_FORMAT f, UINT o) override {
        ib = b;
        ibFormat = f;
        ibOffset = o;
        logLine("IASetIndexBuffer %s fmt=%d off=%u", nameOf(b).c_str(), f, o);
    }
    void STDMETHODCALLTYPE IAGetIndexBuffer(ID3D11Buffer** b, DXGI_FORMAT* f, UINT* o) override {
        if (b) {
            *b = static_cast<ID3D11Buffer*>(ib);
            if (*b) (*b)->AddRef();
        }
        if (f) *f = ibFormat;
        if (o) *o = ibOffset;
    }
    void STDMETHODCALLTYPE IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY t) override {
        topology = t;
        logLine("IASetPrimitiveTopology %d", t);
    }
    void STDMETHODCALLTYPE IAGetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY* t) override { *t = topology; }

    void STDMETHODCALLTYPE OMSetRenderTargets(UINT n, ID3D11RenderTargetView* const* r,
                                              ID3D11DepthStencilView* d) override {
        for (UINT i = 0; i < 8; ++i) rtv[i] = i < n && r ? r[i] : nullptr;
        dsv = d;
        logLine("OMSetRenderTargets %s %s", list(n, r).c_str(), nameOf(d).c_str());
    }
    void STDMETHODCALLTYPE OMGetRenderTargets(UINT n, ID3D11RenderTargetView** r, ID3D11DepthStencilView** d) override {
        if (r) get(rtv, 0, n, r, 8);
        if (d) {
            *d = static_cast<ID3D11DepthStencilView*>(dsv);
            if (*d) (*d)->AddRef();
        }
    }
    void STDMETHODCALLTYPE OMSetBlendState(ID3D11BlendState* b, const FLOAT f[4], UINT m) override {
        blend = b;
        if (f) std::memcpy(blendFactor, f, sizeof blendFactor);
        sampleMask = m;
        logLine("OMSetBlendState %s %s mask=0x%x", nameOf(b).c_str(),
                f ? (fl(f[0]) + "," + fl(f[1]) + "," + fl(f[2]) + "," + fl(f[3])).c_str() : "factor=null", m);
    }
    void STDMETHODCALLTYPE OMGetBlendState(ID3D11BlendState** b, FLOAT f[4], UINT* m) override {
        if (b) {
            *b = static_cast<ID3D11BlendState*>(blend);
            if (*b) (*b)->AddRef();
        }
        if (f) std::memcpy(f, blendFactor, sizeof blendFactor);
        if (m) *m = sampleMask;
    }
    void STDMETHODCALLTYPE OMSetDepthStencilState(ID3D11DepthStencilState* s, UINT ref) override {
        depth = s;
        stencilRef = ref;
        logLine("OMSetDepthStencilState %s ref=%u", nameOf(s).c_str(), ref);
    }
    void STDMETHODCALLTYPE OMGetDepthStencilState(ID3D11DepthStencilState** s, UINT* ref) override {
        if (s) {
            *s = static_cast<ID3D11DepthStencilState*>(depth);
            if (*s) (*s)->AddRef();
        }
        if (ref) *ref = stencilRef;
    }
    void STDMETHODCALLTYPE RSSetState(ID3D11RasterizerState* s) override {
        raster = s;
        logLine("RSSetState %s", nameOf(s).c_str());
    }
    void STDMETHODCALLTYPE RSGetState(ID3D11RasterizerState** s) override {
        *s = static_cast<ID3D11RasterizerState*>(raster);
        if (*s) (*s)->AddRef();
    }
    void STDMETHODCALLTYPE RSSetViewports(UINT n, const D3D11_VIEWPORT* v) override {
        nvp = n < 16 ? n : 16;
        for (UINT i = 0; i < nvp; ++i) vp[i] = v[i];
        static_assert(sizeof(D3D11_VIEWPORT) == sizeof(yd::Viewport));
        logLine("RSSetViewports %u%s", n, yd::describe(nvp, reinterpret_cast<const yd::Viewport*>(v)).c_str());
    }
    void STDMETHODCALLTYPE RSGetViewports(UINT* n, D3D11_VIEWPORT* v) override {
        if (v)
            for (UINT i = 0; i < *n && i < nvp; ++i) v[i] = vp[i];
        *n = nvp;
    }
    void STDMETHODCALLTYPE RSSetScissorRects(UINT n, const D3D11_RECT* r) override {
        nsc = n < 16 ? n : 16;
        std::string s;
        for (UINT i = 0; i < nsc; ++i) {
            sc[i] = r[i];
            s += fmtf(" %ld,%ld,%ld,%ld", r[i].left, r[i].top, r[i].right, r[i].bottom);
        }
        logLine("RSSetScissorRects %u%s", n, s.c_str());
    }
    void STDMETHODCALLTYPE RSGetScissorRects(UINT* n, D3D11_RECT* r) override {
        if (r)
            for (UINT i = 0; i < *n && i < nsc; ++i) r[i] = sc[i];
        *n = nsc;
    }

    // A draw names the whole state it draws with, so two logs compare by
    // draws even where the set calls differ in order.
    void drawState(const char* what) {
        auto bound = [](void* const* a, UINT cap) {
            std::string s;
            for (UINT i = 0; i < cap; ++i)
                if (a[i]) s += fmtf(" %u:%s", i, nameOf(a[i]).c_str());
            return s;
        };
        logLine("%s #%u vs=%s ps=%s gs=%s il=%s topo=%d rt=[%s] ds=%s bs=%s dss=%s rs=%s vp=%u | ps.srv%s | ps.cb%s | "
                "ps.samp%s | vs.cb%s | vs.srv%s",
                what, draws++, nameOf(vs.shader).c_str(), nameOf(ps.shader).c_str(), nameOf(gs.shader).c_str(),
                nameOf(layout).c_str(), topology, bound(rtv, 8).c_str(), nameOf(dsv).c_str(), nameOf(blend).c_str(),
                nameOf(depth).c_str(), nameOf(raster).c_str(), nvp, bound(ps.srv, 128).c_str(), bound(ps.cb, 14).c_str(),
                bound(ps.samp, 16).c_str(), bound(vs.cb, 14).c_str(), bound(vs.srv, 128).c_str());
    }
    void STDMETHODCALLTYPE Draw(UINT n, UINT start) override {
        drawState(fmtf("Draw %u %u", n, start).c_str());
    }
    void STDMETHODCALLTYPE DrawIndexed(UINT n, UINT start, INT base) override {
        drawState(fmtf("DrawIndexed %u %u %d", n, start, base).c_str());
    }
    void STDMETHODCALLTYPE DrawInstanced(UINT n, UINT inst, UINT start, UINT startInst) override {
        drawState(fmtf("DrawInstanced %u %u %u %u", n, inst, start, startInst).c_str());
    }
    void STDMETHODCALLTYPE DrawIndexedInstanced(UINT n, UINT inst, UINT start, INT base, UINT startInst) override {
        drawState(fmtf("DrawIndexedInstanced %u %u %u %d %u", n, inst, start, base, startInst).c_str());
    }

    // Map: a buffer gives its own bytes; a texture a zeroed area of its top
    // level (a readback reads zeros — logged). Unmap logs what was written.
    std::vector<unsigned char> scratch;
    HRESULT STDMETHODCALLTYPE Map(ID3D11Resource* r, UINT sub, D3D11_MAP type, UINT flags,
                                  D3D11_MAPPED_SUBRESOURCE* m) override {
        D3D11_RESOURCE_DIMENSION dim;
        r->GetType(&dim);
        if (dim == D3D11_RESOURCE_DIMENSION_BUFFER) {
            auto* b = static_cast<FakeBuffer*>(static_cast<ID3D11Buffer*>(r));
            m->pData = b->bytes.data();
            m->RowPitch = m->DepthPitch = static_cast<UINT>(b->bytes.size());
        } else if (dim == D3D11_RESOURCE_DIMENSION_TEXTURE2D) {
            auto* t = static_cast<FakeTexture2D*>(static_cast<ID3D11Texture2D*>(r));
            const UINT bpe = formatBytes(t->desc.Format) ? formatBytes(t->desc.Format) : 16;
            m->RowPitch = t->desc.Width * bpe;
            m->DepthPitch = m->RowPitch * t->desc.Height;
            t->bytes.assign(m->DepthPitch, 0);
            m->pData = t->bytes.data();
        } else {
            scratch.assign(1 << 20, 0);
            m->pData = scratch.data();
            m->RowPitch = m->DepthPitch = 0;
        }
        logLine("Map %s sub=%u type=%d flags=0x%x", nameOf(r).c_str(), sub, type, flags);
        return S_OK;
    }
    void STDMETHODCALLTYPE Unmap(ID3D11Resource* r, UINT sub) override {
        D3D11_RESOURCE_DIMENSION dim;
        r->GetType(&dim);
        if (dim == D3D11_RESOURCE_DIMENSION_BUFFER) {
            auto* b = static_cast<FakeBuffer*>(static_cast<ID3D11Buffer*>(r));
            logLine("Unmap %s sub=%u %s", nameOf(r).c_str(), sub, blob(b->bytes.data(), b->bytes.size()).c_str());
        } else {
            logLine("Unmap %s sub=%u", nameOf(r).c_str(), sub);
        }
    }
    void STDMETHODCALLTYPE UpdateSubresource(ID3D11Resource* r, UINT sub, const D3D11_BOX* box, const void* data,
                                             UINT row, UINT depthPitch) override {
        D3D11_RESOURCE_DIMENSION dim;
        r->GetType(&dim);
        std::size_t n = row;
        if (dim == D3D11_RESOURCE_DIMENSION_BUFFER) {
            auto* b = static_cast<FakeBuffer*>(static_cast<ID3D11Buffer*>(r));
            const UINT from = box ? box->left : 0, to = box ? box->right : static_cast<UINT>(b->bytes.size());
            n = to - from;
            std::memcpy(b->bytes.data() + from, data, n);
        } else if (dim == D3D11_RESOURCE_DIMENSION_TEXTURE2D) {
            auto* t = static_cast<FakeTexture2D*>(static_cast<ID3D11Texture2D*>(r));
            const UINT mip = sub % (t->desc.MipLevels ? t->desc.MipLevels : 1);
            const UINT h = box ? box->bottom - box->top : (t->desc.Height >> mip ? t->desc.Height >> mip : 1);
            n = static_cast<std::size_t>(row) * h;
        } else if (dim == D3D11_RESOURCE_DIMENSION_TEXTURE3D) {
            auto* t = static_cast<FakeTexture3D*>(static_cast<ID3D11Texture3D*>(r));
            n = static_cast<std::size_t>(depthPitch) * (box ? box->back - box->front : t->desc.Depth);
        }
        logLine("UpdateSubresource %s sub=%u box=%s row=%u depth=%u %s", nameOf(r).c_str(), sub,
                box ? fmtf("%u,%u,%u-%u,%u,%u", box->left, box->top, box->front, box->right, box->bottom, box->back).c_str()
                    : "null",
                row, depthPitch, blob(data, n).c_str());
    }
    void STDMETHODCALLTYPE CopyResource(ID3D11Resource* d, ID3D11Resource* s) override {
        logLine("CopyResource %s <- %s", nameOf(d).c_str(), nameOf(s).c_str());
    }
    void STDMETHODCALLTYPE CopySubresourceRegion(ID3D11Resource* d, UINT ds, UINT x, UINT y, UINT z, ID3D11Resource* s,
                                                 UINT ss, const D3D11_BOX* b) override {
        logLine("CopySubresourceRegion %s/%u @%u,%u,%u <- %s/%u box=%s", nameOf(d).c_str(), ds, x, y, z,
                nameOf(s).c_str(), ss,
                b ? fmtf("%u,%u,%u-%u,%u,%u", b->left, b->top, b->front, b->right, b->bottom, b->back).c_str() : "null");
    }
    void STDMETHODCALLTYPE ResolveSubresource(ID3D11Resource* d, UINT ds, ID3D11Resource* s, UINT ss,
                                              DXGI_FORMAT f) override {
        logLine("ResolveSubresource %s/%u <- %s/%u fmt=%d", nameOf(d).c_str(), ds, nameOf(s).c_str(), ss, f);
    }
    void STDMETHODCALLTYPE ClearRenderTargetView(ID3D11RenderTargetView* v, const FLOAT c[4]) override {
        logLine("ClearRenderTargetView %s %s,%s,%s,%s", nameOf(v).c_str(), fl(c[0]).c_str(), fl(c[1]).c_str(),
                fl(c[2]).c_str(), fl(c[3]).c_str());
    }
    void STDMETHODCALLTYPE ClearDepthStencilView(ID3D11DepthStencilView* v, UINT f, FLOAT d, UINT8 s) override {
        logLine("ClearDepthStencilView %s flags=%u %s %u", nameOf(v).c_str(), f, fl(d).c_str(), s);
    }
    void STDMETHODCALLTYPE GenerateMips(ID3D11ShaderResourceView* v) override {
        logLine("GenerateMips %s", nameOf(v).c_str());
    }
    void STDMETHODCALLTYPE Begin(ID3D11Asynchronous* a) override { logLine("Begin %s", nameOf(a).c_str()); }
    void STDMETHODCALLTYPE End(ID3D11Asynchronous* a) override { logLine("End %s", nameOf(a).c_str()); }
    HRESULT STDMETHODCALLTYPE GetData(ID3D11Asynchronous* a, void* d, UINT n, UINT f) override {
        if (d && n) std::memset(d, 0, n);
        logLine("GetData %s %u flags=0x%x -> zeros", nameOf(a).c_str(), n, f);
        return S_OK;
    }
    void STDMETHODCALLTYPE ClearState() override { logLine("ClearState"); }
    void STDMETHODCALLTYPE Flush() override { logLine("Flush"); }
};

void FakeDevice::GetImmediateContext(ID3D11DeviceContext** c) {
    *c = context;
    context->AddRef();
}

ID3D11Device* createDevice() {
    auto* d = new FakeDevice;
    name(static_cast<ID3D11Device*>(d), "DEVICE");
    d->context = new FakeContext;
    name(static_cast<ID3D11DeviceContext*>(d->context), "CONTEXT");
    g_device = d;
    return d;
}

ID3D11DeviceContext* immediateContext() { return g_device->context; }

ID3D11Texture2D* appTexture(const char* nm, UINT w, UINT h, DXGI_FORMAT fmt, UINT bind, UINT samples) {
    auto* t = new FakeTexture2D;
    g_names[static_cast<ID3D11Texture2D*>(t)] = nm;
    t->desc.Width = w;
    t->desc.Height = h;
    t->desc.MipLevels = 1;
    t->desc.ArraySize = 1;
    t->desc.Format = fmt;
    t->desc.SampleDesc.Count = samples;
    t->desc.BindFlags = bind;
    logLine("app texture %s %s", nm, desc(t->desc).c_str());
    return t;
}

ID3D11ShaderResourceView* appSRV(const char* nm, ID3D11Texture2D* t, DXGI_FORMAT fmt) {
    auto* v = new FakeID3D11ShaderResourceView;
    g_names[static_cast<ID3D11ShaderResourceView*>(v)] = nm;
    v->resource = t;
    v->desc.Format = fmt;
    v->desc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    v->desc.Texture2D.MipLevels = 1;
    return v;
}

ID3D11RenderTargetView* appRTV(const char* nm, ID3D11Texture2D* t) {
    auto* v = new FakeID3D11RenderTargetView;
    g_names[static_cast<ID3D11RenderTargetView*>(v)] = nm;
    v->resource = t;
    D3D11_TEXTURE2D_DESC d;
    t->GetDesc(&d);
    v->desc.Format = d.Format;
    v->desc.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D;
    return v;
}

} // namespace yo
