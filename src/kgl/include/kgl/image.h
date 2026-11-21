#pragma once

// The image files kgl's textures come from (KGLTexture's constructors,
// docs/functions/kgl.md): D3DX11 reads BMP, JPG, PNG and DDS. This decodes
// DDS (its own mip levels, as stored) and PNG (one level; D3DX11 then makes
// the whole chain — the caller does, with SDL_GPU's mipmap generation,
// whose filter is not D3DX11's: not measured). JPG and BMP are not
// decoded yet.

#include <SDL3/SDL_gpu.h>

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace oac::kgl {

struct Image {
    SDL_GPUTextureFormat format = SDL_GPU_TEXTUREFORMAT_INVALID;
    std::uint32_t width = 0, height = 0;
    bool cube = false;               // six faces, each with `levels` levels
    bool generateMips = false;       // one level stored, the chain to be made
    // levels[face * levelCount + level]: the bytes of one level.
    std::vector<std::vector<std::uint8_t>> levels;
    std::uint32_t levelCount = 0;
    // D3DX11_IMAGE_FILE_FORMAT: 0 BMP, 1 JPG, 3 PNG, 4 DDS (KGLTexture::fileFormat).
    int fileFormat = -1;
};

std::optional<Image> decodeImage(const std::uint8_t* data, std::size_t size, std::string* error = nullptr);

// Bytes per block row unit: a BC format's 4×4 block, or one pixel.
std::uint32_t levelBytes(SDL_GPUTextureFormat f, std::uint32_t width, std::uint32_t height);

} // namespace oac::kgl
