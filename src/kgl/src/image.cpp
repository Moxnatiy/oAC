#include "kgl/image.h"

#include "kgl/d3dx_mips.h"

#include <SDL3/SDL_iostream.h>
#include <SDL3/SDL_surface.h>

#include <algorithm>
#include <cstring>

namespace oac::kgl {
namespace {

bool isBC(SDL_GPUTextureFormat f) {
    switch (f) {
    case SDL_GPU_TEXTUREFORMAT_BC1_RGBA_UNORM:
    case SDL_GPU_TEXTUREFORMAT_BC2_RGBA_UNORM:
    case SDL_GPU_TEXTUREFORMAT_BC3_RGBA_UNORM:
    case SDL_GPU_TEXTUREFORMAT_BC4_R_UNORM:
    case SDL_GPU_TEXTUREFORMAT_BC5_RG_UNORM:
    case SDL_GPU_TEXTUREFORMAT_BC7_RGBA_UNORM:
        return true;
    default:
        return false;
    }
}

std::uint32_t blockBytes(SDL_GPUTextureFormat f) {
    switch (f) {
    case SDL_GPU_TEXTUREFORMAT_BC1_RGBA_UNORM:
    case SDL_GPU_TEXTUREFORMAT_BC4_R_UNORM:
        return 8;
    default:
        return 16;
    }
}

std::uint32_t pixelBytes(SDL_GPUTextureFormat f) {
    switch (f) {
    case SDL_GPU_TEXTUREFORMAT_R32G32B32A32_FLOAT: return 16;
    case SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT: return 8;
    case SDL_GPU_TEXTUREFORMAT_A8_UNORM:
    case SDL_GPU_TEXTUREFORMAT_R8_UNORM: return 1;
    case SDL_GPU_TEXTUREFORMAT_R8G8_UNORM: return 2;
    default: return 4;
    }
}

std::uint32_t u32(const std::uint8_t* p) {
    std::uint32_t v;
    std::memcpy(&v, p, 4);
    return v;
}

// A DDS file: "DDS ", a 124-byte header, an optional DX10 header, the
// faces' levels in order. The formats the content uses.
std::optional<Image> decodeDds(const std::uint8_t* d, std::size_t size, std::string* error) {
    auto fail = [error](const char* m) -> std::optional<Image> {
        if (error) *error = m;
        return std::nullopt;
    };
    if (size < 128) return fail("DDS too short");
    Image img;
    img.fileFormat = 4;
    img.height = u32(d + 12);
    img.width = u32(d + 16);
    const std::uint32_t mipCount = std::max<std::uint32_t>(1, u32(d + 28));
    const std::uint32_t pfFlags = u32(d + 80);
    const std::uint32_t fourCC = u32(d + 84);
    const std::uint32_t bits = u32(d + 88);
    const std::uint32_t rMask = u32(d + 92), gMask = u32(d + 96), bMask = u32(d + 100), aMask = u32(d + 104);
    const std::uint32_t caps2 = u32(d + 112);
    std::size_t at = 128;
    bool swapRB = false;
    bool expandRGB = false;
    bool masked = false;
    if ((pfFlags & 4) != 0) { // DDPF_FOURCC
        switch (fourCC) {
        case 0x31545844: img.format = SDL_GPU_TEXTUREFORMAT_BC1_RGBA_UNORM; break; // DXT1
        case 0x32545844:                                                          // DXT2
        case 0x33545844: img.format = SDL_GPU_TEXTUREFORMAT_BC2_RGBA_UNORM; break; // DXT3
        case 0x34545844:                                                          // DXT4
        case 0x35545844: img.format = SDL_GPU_TEXTUREFORMAT_BC3_RGBA_UNORM; break; // DXT5
        case 0x31495441:                                                          // ATI1
        case 0x55344342: img.format = SDL_GPU_TEXTUREFORMAT_BC4_R_UNORM; break;    // BC4U
        case 0x32495441:                                                          // ATI2
        case 0x55354342: img.format = SDL_GPU_TEXTUREFORMAT_BC5_RG_UNORM; break;   // BC5U
        case 113: img.format = SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT; break;    // D3DFMT_A16B16G16R16F
        case 116: img.format = SDL_GPU_TEXTUREFORMAT_R32G32B32A32_FLOAT; break;    // D3DFMT_A32B32G32R32F
        case 0x30315844: {                                                         // DX10
            if (size < 148) return fail("DDS DX10 header too short");
            const std::uint32_t dxgi = u32(d + 128);
            at = 148;
            switch (dxgi) {
            case 28: case 29: img.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM; break;
            case 87: case 91: img.format = SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM; break;
            case 71: case 72: img.format = SDL_GPU_TEXTUREFORMAT_BC1_RGBA_UNORM; break;
            case 74: case 75: img.format = SDL_GPU_TEXTUREFORMAT_BC2_RGBA_UNORM; break;
            case 77: case 78: img.format = SDL_GPU_TEXTUREFORMAT_BC3_RGBA_UNORM; break;
            case 80: img.format = SDL_GPU_TEXTUREFORMAT_BC4_R_UNORM; break;
            case 83: img.format = SDL_GPU_TEXTUREFORMAT_BC5_RG_UNORM; break;
            case 98: case 99: img.format = SDL_GPU_TEXTUREFORMAT_BC7_RGBA_UNORM; break;
            case 2: img.format = SDL_GPU_TEXTUREFORMAT_R32G32B32A32_FLOAT; break;
            case 10: img.format = SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT; break;
            default: return fail("DDS DX10 format not handled");
            }
            break;
        }
        default:
            return fail("DDS fourCC not handled");
        }
    } else if (bits == 8 && (pfFlags & 2) != 0 && (pfFlags & 0x20040) == 0) { // alpha only (none in the install)
        img.format = SDL_GPU_TEXTUREFORMAT_A8_UNORM;
    } else if ((pfFlags & 0x20060) != 0 && (bits == 8 || bits == 16 || bits == 24 || bits == 32)) {
        // Every other uncompressed format d3dx11_43 turns into R8G8B8A8_UNORM
        // (measured: tools/d3dx_probe, docs/functions/kgl.md "Textures as
        // D3DX makes them"): RGB (0x40) by the masks, luminance (0x20000)
        // into R, G and B, an 8-bit palette (0x20), alpha by its mask when
        // DDPF_ALPHAPIXELS (1), else 255.
        img.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
        masked = true;
    } else {
        return fail("DDS pixel format not handled");
    }
    (void)swapRB;
    (void)expandRGB;
    img.cube = (caps2 & 0x200) != 0;
    img.levelCount = mipCount;
    // An 8-bit palette: 256 PALETTEENTRY {r, g, b, flags} after the header.
    const std::uint8_t* palette = nullptr;
    if (masked && (pfFlags & 0x20) != 0) {
        if (at + 1024 > size) return fail("DDS palette missing");
        palette = d + at;
        at += 1024;
    }
    // A channel of `mask` widened to 8 bits by bit replication.
    auto channel = [](std::uint32_t px, std::uint32_t mask) -> std::uint8_t {
        if (mask == 0) return 0;
        int shift = 0;
        while (((mask >> shift) & 1u) == 0) ++shift;
        const std::uint32_t m = mask >> shift;
        int n = 0;
        while (((m >> n) & 1u) != 0) ++n;
        std::uint32_t v = (px >> shift) & m;
        if (n >= 8) return static_cast<std::uint8_t>(v >> (n - 8));
        // Through a float: v / max, then · 255 rounded half up.
        const float f = static_cast<float>(v) / static_cast<float>(m);
        return static_cast<std::uint8_t>(f * 255.0f + 0.5f);
    };
    const std::uint32_t pixelBytes = bits / 8;
    const int faces = img.cube ? 6 : 1;
    for (int f = 0; f < faces; ++f) {
        std::uint32_t w = img.width, h = img.height;
        for (std::uint32_t l = 0; l < mipCount; ++l) {
            std::size_t bytes;
            if (masked) bytes = static_cast<std::size_t>(w) * h * pixelBytes;
            else bytes = levelBytes(img.format, w, h);
            if (at + bytes > size) return fail("DDS shorter than its levels");
            std::vector<std::uint8_t> level;
            if (masked) {
                level.resize(static_cast<std::size_t>(w) * h * 4);
                for (std::size_t i = 0; i < static_cast<std::size_t>(w) * h; ++i) {
                    const std::uint8_t* s = d + at + i * pixelBytes;
                    std::uint32_t px = 0;
                    for (std::uint32_t k = 0; k < pixelBytes; ++k) px |= static_cast<std::uint32_t>(s[k]) << (8 * k);
                    std::uint8_t* t = &level[i * 4];
                    if (palette != nullptr) {
                        const std::uint8_t* e = palette + (px & 0xffu) * 4;
                        t[0] = e[0];
                        t[1] = e[1];
                        t[2] = e[2];
                        t[3] = 255;
                        continue;
                    }
                    if ((pfFlags & 0x20000) != 0) {
                        t[0] = t[1] = t[2] = channel(px, rMask);
                    } else {
                        t[0] = channel(px, rMask);
                        t[1] = channel(px, gMask);
                        t[2] = channel(px, bMask);
                    }
                    t[3] = (pfFlags & 1) != 0 ? channel(px, aMask) : 255;
                }
            } else {
                level.assign(d + at, d + at + bytes);
            }
            img.levels.push_back(std::move(level));
            at += bytes;
            w = std::max<std::uint32_t>(1, w / 2);
            h = std::max<std::uint32_t>(1, h / 2);
        }
    }
    // D3DX's full chain (MipLevels default): the missing levels of an
    // R8G8B8A8 or BC1/2/3 texture through its triangle filter, each from
    // the one before (kgl/d3dx_mips.h). Float formats and cube maps: not
    // yet — they keep the file's levels.
    int bc = 0;
    if (img.format == SDL_GPU_TEXTUREFORMAT_BC1_RGBA_UNORM) bc = 1;
    if (img.format == SDL_GPU_TEXTUREFORMAT_BC2_RGBA_UNORM) bc = 2;
    if (img.format == SDL_GPU_TEXTUREFORMAT_BC3_RGBA_UNORM) bc = 3;
    const bool f32 = img.format == SDL_GPU_TEXTUREFORMAT_R32G32B32A32_FLOAT;
    if ((img.format == SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM || bc != 0 || f32) && !img.cube) {
        std::uint32_t full = 1;
        for (std::uint32_t s = std::max(img.width, img.height); s > 1; s /= 2) ++full;
        std::uint32_t lw = std::max<std::uint32_t>(1, img.width >> (img.levels.size() - 1));
        std::uint32_t lh = std::max<std::uint32_t>(1, img.height >> (img.levels.size() - 1));
        while (img.levels.size() < full) {
            const std::uint32_t nw = std::max<std::uint32_t>(1, lw / 2), nh = std::max<std::uint32_t>(1, lh / 2);
            img.levels.push_back(bc != 0 ? triangleDownsampleBC(bc, img.levels.back(), lw, lh, nw, nh)
                                 : f32   ? triangleDownsampleRGBA32F(img.levels.back(), lw, lh, nw, nh)
                                         : triangleDownsampleRGBA8(img.levels.back(), lw, lh, nw, nh));
            lw = nw;
            lh = nh;
        }
        img.levelCount = static_cast<std::uint32_t>(img.levels.size());
    }
    return img;
}

std::optional<Image> decodePng(const std::uint8_t* d, std::size_t size, std::string* error) {
    SDL_IOStream* io = SDL_IOFromConstMem(d, size);
    SDL_Surface* s = io != nullptr ? SDL_LoadPNG_IO(io, true) : nullptr;
    if (s == nullptr) {
        if (error) *error = SDL_GetError();
        return std::nullopt;
    }
    SDL_Surface* rgba = SDL_ConvertSurface(s, SDL_PIXELFORMAT_RGBA32);
    SDL_DestroySurface(s);
    if (rgba == nullptr) {
        if (error) *error = SDL_GetError();
        return std::nullopt;
    }
    Image img;
    img.fileFormat = 3;
    img.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    img.width = static_cast<std::uint32_t>(rgba->w);
    img.height = static_cast<std::uint32_t>(rgba->h);
    img.levelCount = 1;
    img.generateMips = true; // D3DX11's default MipLevels: the whole chain
    std::vector<std::uint8_t> level(static_cast<std::size_t>(img.width) * img.height * 4);
    for (std::uint32_t y = 0; y < img.height; ++y) {
        std::memcpy(&level[static_cast<std::size_t>(y) * img.width * 4], static_cast<const std::uint8_t*>(rgba->pixels) + static_cast<std::size_t>(y) * static_cast<std::size_t>(rgba->pitch),
                    static_cast<std::size_t>(img.width) * 4);
    }
    SDL_DestroySurface(rgba);
    img.levels.push_back(std::move(level));
    return img;
}

} // namespace

std::uint32_t levelBytes(SDL_GPUTextureFormat f, std::uint32_t width, std::uint32_t height) {
    if (isBC(f)) return std::max<std::uint32_t>(1, (width + 3) / 4) * std::max<std::uint32_t>(1, (height + 3) / 4) * blockBytes(f);
    return width * height * pixelBytes(f);
}

std::optional<Image> decodeImage(const std::uint8_t* data, std::size_t size, std::string* error) {
    if (size >= 4 && std::memcmp(data, "DDS ", 4) == 0) return decodeDds(data, size, error);
    if (size >= 8 && std::memcmp(data, "\x89PNG", 4) == 0) return decodePng(data, size, error);
    if (error) *error = size >= 2 && data[0] == 0xff && data[1] == 0xd8 ? "JPG is not decoded yet" : "unknown image format";
    return std::nullopt;
}

} // namespace oac::kgl
