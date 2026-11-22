// d3dx_probe.exe — the original's texture loading measured in the bottle:
// every active texture of a kn5 file through d3dx11_43.dll exactly as
// KGLTexture(data, size, device) (acs.exe 0x140023970) loads it —
// D3DX11GetImageInfoFromMemory, then D3DX11CreateShaderResourceViewFromMemory
// with the load info the constructor fills — and the resulting texture read
// back through a staging copy. Nothing is written but a text log: per
// texture the image info, the texture's format and mip count, and per mip
// level an FNV-1a 64 hash of its tightly packed rows (plus its first 16
// bytes), so that kgl's decoder can be compared without storing pixels.
//
//   d3dx_probe.exe <file.kn5> <out.log>
//
// Build: tools/d3dx_probe/build.sh (mingw-w64). Runs in the bottle, where
// d3dx11_43.dll is Microsoft's own (native).

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d11.h>
#include <fcntl.h>
#include <io.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "synth_dds.h"
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace {

// D3DX11_IMAGE_INFO and D3DX11_IMAGE_LOAD_INFO (the DirectX SDK's
// D3DX11tex.h, June 2010).
struct ImageInfo {
    UINT Width, Height, Depth, ArraySize, MipLevels, MiscFlags;
    DXGI_FORMAT Format;
    D3D11_RESOURCE_DIMENSION ResourceDimension;
    UINT ImageFileFormat;
};
struct ImageLoadInfo {
    UINT Width, Height, Depth, FirstMipLevel, MipLevels;
    D3D11_USAGE Usage;
    UINT BindFlags, CpuAccessFlags, MiscFlags;
    DXGI_FORMAT Format;
    UINT Filter, MipFilter;
    ImageInfo* pSrcInfo;
};
using GetInfoFn = HRESULT(WINAPI*)(const void*, SIZE_T, void*, ImageInfo*, HRESULT*);
using CreateSrvFn = HRESULT(WINAPI*)(ID3D11Device*, const void*, SIZE_T, ImageLoadInfo*, void*, ID3D11ShaderResourceView**, HRESULT*);

std::int32_t i32(const std::vector<std::uint8_t>& b, std::size_t& at) {
    std::int32_t v;
    std::memcpy(&v, b.data() + at, 4);
    at += 4;
    return v;
}

// Bytes per row and rows of a level, for the formats the install's
// textures become; 0 for a format not listed (logged as such).
bool rowLayout(DXGI_FORMAT f, UINT w, UINT h, UINT& rowBytes, UINT& rows) {
    auto blocks = [&](UINT bytes) {
        rowBytes = ((w + 3) / 4) * bytes;
        rows = (h + 3) / 4;
        return true;
    };
    rows = h;
    switch (f) {
    case DXGI_FORMAT_BC1_UNORM: case DXGI_FORMAT_BC1_UNORM_SRGB: case DXGI_FORMAT_BC4_UNORM: return blocks(8);
    case DXGI_FORMAT_BC2_UNORM: case DXGI_FORMAT_BC2_UNORM_SRGB: case DXGI_FORMAT_BC3_UNORM:
    case DXGI_FORMAT_BC3_UNORM_SRGB: case DXGI_FORMAT_BC5_UNORM: case DXGI_FORMAT_BC7_UNORM: return blocks(16);
    case DXGI_FORMAT_R32G32B32A32_FLOAT: rowBytes = w * 16; return true;
    case DXGI_FORMAT_R16G16B16A16_FLOAT: case DXGI_FORMAT_R16G16B16A16_UNORM: rowBytes = w * 8; return true;
    case DXGI_FORMAT_R8G8B8A8_UNORM: case DXGI_FORMAT_R8G8B8A8_UNORM_SRGB: case DXGI_FORMAT_B8G8R8A8_UNORM:
    case DXGI_FORMAT_B8G8R8X8_UNORM: case DXGI_FORMAT_B8G8R8A8_UNORM_SRGB: case DXGI_FORMAT_R10G10B10A2_UNORM:
        rowBytes = w * 4;
        return true;
    case DXGI_FORMAT_R8G8_UNORM: case DXGI_FORMAT_B5G6R5_UNORM: case DXGI_FORMAT_B5G5R5A1_UNORM:
    case DXGI_FORMAT_B4G4R4A4_UNORM: case DXGI_FORMAT_R16_UNORM: case DXGI_FORMAT_R16_FLOAT:
        rowBytes = w * 2;
        return true;
    case DXGI_FORMAT_R8_UNORM: case DXGI_FORMAT_A8_UNORM: rowBytes = w; return true;
    default: return false;
    }
}

} // namespace

// `d3dx_probe.exe bc <cases> <results>`: the DLL's own block encoders on
// synthetic blocks (tex_cmp --bc-gen makes them): each case is a kind (1
// DXT1, 3 DXT3, 5 DXT5; int32) and 16 RGBA floats; each result the block
// (8 or 16 bytes, padded to 16). The functions are called at their
// addresses in d3dx11_43.dll's public symbols (relative to the image base
// 0x180000000): D3DX11EncodeDXT1 0x2e960, DXT3 0x2ead8, DXT5 0x2ec44 —
// (block, colours, dither = 0).
static int bcOracle(const char* casesPath, const char* outPath) {
    HMODULE dx = LoadLibraryA("d3dx11_43.dll");
    if (dx == nullptr) return 1;
    using EncodeFn = long (*)(unsigned char*, const float*, int);
    auto base = reinterpret_cast<std::uint8_t*>(dx);
    EncodeFn enc1 = reinterpret_cast<EncodeFn>(base + 0x2e960);
    EncodeFn enc3 = reinterpret_cast<EncodeFn>(base + 0x2ead8);
    EncodeFn enc5 = reinterpret_cast<EncodeFn>(base + 0x2ec44);
    // "-" reads stdin / writes stdout (a pipe: blocks derived from the
    // game's textures never touch the disk, rule 5).
    const bool pipeIn = std::strcmp(casesPath, "-") == 0, pipeOut = std::strcmp(outPath, "-") == 0;
    _setmode(_fileno(stdin), _O_BINARY);
    _setmode(_fileno(stdout), _O_BINARY);
    FILE* in = pipeIn ? stdin : std::fopen(casesPath, "rb");
    FILE* out = pipeOut ? stdout : std::fopen(outPath, "wb");
    if (in == nullptr || out == nullptr) return 1;
    std::int32_t kind;
    float px[64];
    while (std::fread(&kind, 4, 1, in) == 1 && std::fread(px, sizeof px, 1, in) == 1) {
        unsigned char block[16] = {};
        // kind + 10: the same with the dither argument 1.
        const int dither = kind > 10 ? 1 : 0;
        const int k = kind > 10 ? kind - 10 : kind;
        if (k == 1) enc1(block, px, dither);
        else if (k == 3) enc3(block, px, dither);
        else enc5(block, px, dither);
        std::fwrite(block, 16, 1, out);
    }
    std::fflush(out);
    if (!pipeIn) std::fclose(in);
    if (!pipeOut) std::fclose(out);
    return 0;
}

int main(int argc, char** argv) {
    if (argc >= 4 && std::strcmp(argv[1], "bc") == 0) return bcOracle(argv[2], argv[3]);
    if (argc < 3) {
        std::fprintf(stderr, "usage: d3dx_probe.exe <file.kn5> <out.log> | bc <cases> <results>\n");
        return 2;
    }
    // `synth <kind> <size> <seed> <out.log>`: one synthetic DDS (synth_dds.h)
    // wrapped as the texture list of a kn5 (magic, version 5, one texture
    // "synth"), logged as any kn5's.
    std::vector<std::uint8_t> b;
    const char* outPath = argv[2];
    if (std::strcmp(argv[1], "synth") == 0 && argc >= 6) {
        const std::uint32_t n = static_cast<std::uint32_t>(std::atoi(argv[3]));
        const std::vector<std::uint8_t> dds =
            makeSyntheticDds(std::atoi(argv[2]), n, n, static_cast<std::uint32_t>(std::atoi(argv[4])));
        auto put = [&](std::int32_t v) {
            const auto* p = reinterpret_cast<const std::uint8_t*>(&v);
            b.insert(b.end(), p, p + 4);
        };
        b.insert(b.end(), {'s', 'c', '6', '9', '6', '9'});
        put(5);
        put(1);
        put(1);
        put(5);
        b.insert(b.end(), {'s', 'y', 'n', 't', 'h'});
        put(static_cast<std::int32_t>(dds.size()));
        b.insert(b.end(), dds.begin(), dds.end());
        outPath = argv[5];
    } else {
        std::ifstream in(argv[1], std::ios::binary);
        b.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    }
    if (b.size() < 14) return 1;
    HMODULE dx = LoadLibraryA("d3dx11_43.dll");
    if (dx == nullptr) return 1;
    auto getInfo = reinterpret_cast<GetInfoFn>(GetProcAddress(dx, "D3DX11GetImageInfoFromMemory"));
    auto createSrv = reinterpret_cast<CreateSrvFn>(GetProcAddress(dx, "D3DX11CreateShaderResourceViewFromMemory"));
    ID3D11Device* dev = nullptr;
    ID3D11DeviceContext* ctx = nullptr;
    if (getInfo == nullptr || createSrv == nullptr ||
        FAILED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, nullptr, 0, D3D11_SDK_VERSION, &dev, nullptr, &ctx))) {
        std::fprintf(stderr, "no device or no d3dx11\n");
        return 1;
    }
    FILE* out = std::fopen(outPath, "w");
    if (out == nullptr) return 1;
    std::size_t at = 6;
    const std::int32_t version = i32(b, at);
    if (version >= 6) at += 4;
    const std::int32_t count = i32(b, at);
    for (std::int32_t t = 0; t < count; ++t) {
        if (i32(b, at) == 0) continue;
        const std::int32_t nameLen = i32(b, at);
        const std::string name(reinterpret_cast<const char*>(b.data() + at), static_cast<std::size_t>(nameLen));
        at += static_cast<std::size_t>(nameLen);
        const std::int32_t size = i32(b, at);
        const std::uint8_t* data = b.data() + at;
        at += static_cast<std::size_t>(size);
        ImageInfo info{};
        if (FAILED(getInfo(data, static_cast<SIZE_T>(size), nullptr, &info, nullptr))) {
            std::fprintf(out, "%s: no image info\n", name.c_str());
            continue;
        }
        // KGLTexture(data, size, device)'s load info (0x140023970..).
        ImageLoadInfo li{};
        li.Width = li.Height = li.Depth = li.FirstMipLevel = li.MipLevels = 0xffffffffu;
        li.Usage = D3D11_USAGE_IMMUTABLE;
        li.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        li.CpuAccessFlags = 0;
        li.MiscFlags = 0;
        li.Format = info.Format;
        li.Filter = 0xffffffffu;
        li.MipFilter = 4;
        li.pSrcInfo = nullptr;
        ID3D11ShaderResourceView* srv = nullptr;
        // `<kn5> <log> defaults`: no load info — what kglCreateTextureFromFile
        // (0x1400190e0 → KGLTexture(path) 0x140023820) passes to
        // D3DX11CreateShaderResourceViewFromFileW, whose defaults are the
        // same for memory.
        ImageLoadInfo* pli = (argc >= 4 && std::strcmp(argv[3], "defaults") == 0) ? nullptr : &li;
        if (FAILED(createSrv(dev, data, static_cast<SIZE_T>(size), pli, nullptr, &srv, nullptr)) || srv == nullptr) {
            std::fprintf(out, "%s: info %ux%u fmt %d mips %u file %u — create failed\n", name.c_str(), info.Width, info.Height,
                         info.Format, info.MipLevels, info.ImageFileFormat);
            continue;
        }
        ID3D11Resource* res = nullptr;
        srv->GetResource(&res);
        ID3D11Texture2D* tex = nullptr;
        res->QueryInterface(__uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&tex));
        D3D11_TEXTURE2D_DESC d{};
        tex->GetDesc(&d);
        std::fprintf(out, "%s: info %ux%u fmt %d mips %u misc %u file %u; texture %ux%u fmt %d mips %u array %u\n", name.c_str(),
                     info.Width, info.Height, info.Format, info.MipLevels, info.MiscFlags, info.ImageFileFormat, d.Width, d.Height,
                     d.Format, d.MipLevels, d.ArraySize);
        D3D11_TEXTURE2D_DESC sd = d;
        sd.Usage = D3D11_USAGE_STAGING;
        sd.BindFlags = 0;
        sd.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        sd.MiscFlags = 0;
        ID3D11Texture2D* staging = nullptr;
        if (SUCCEEDED(dev->CreateTexture2D(&sd, nullptr, &staging))) {
            ctx->CopyResource(staging, tex);
            for (UINT a = 0; a < d.ArraySize; ++a) {
                for (UINT m = 0; m < d.MipLevels; ++m) {
                    const UINT w = d.Width >> m ? d.Width >> m : 1, h = d.Height >> m ? d.Height >> m : 1;
                    UINT rowBytes = 0, rows = 0;
                    const UINT sub = D3D11CalcSubresource(m, a, d.MipLevels);
                    D3D11_MAPPED_SUBRESOURCE map{};
                    if (!rowLayout(d.Format, w, h, rowBytes, rows)) {
                        std::fprintf(out, "  level %u: format %d not listed\n", m, d.Format);
                        continue;
                    }
                    if (FAILED(ctx->Map(staging, sub, D3D11_MAP_READ, 0, &map))) continue;
                    std::uint64_t hash = 1469598103934665603ull;
                    for (UINT r = 0; r < rows; ++r) {
                        const auto* row = static_cast<const std::uint8_t*>(map.pData) + static_cast<std::size_t>(r) * map.RowPitch;
                        for (UINT k = 0; k < rowBytes; ++k) {
                            hash ^= row[k];
                            hash *= 1099511628211ull;
                        }
                    }
                    const auto* p = static_cast<const std::uint8_t*>(map.pData);
                    std::fprintf(out, "  face %u level %u %ux%u hash %016llx first", a, m, w, h, static_cast<unsigned long long>(hash));
                    for (UINT k = 0; k < 16 && k < rowBytes; ++k) std::fprintf(out, " %02x", p[k]);
                    std::fprintf(out, "\n");
                    ctx->Unmap(staging, sub);
                }
            }
            staging->Release();
        }
        tex->Release();
        res->Release();
        srv->Release();
    }
    std::fclose(out);
    return 0;
}
