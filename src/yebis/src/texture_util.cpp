#include "yebis/texture_util.h"

#include "yebis/gpu_format.h"

#include "core/crt.h"

#include <cmath>
#include <cstring>

namespace oac::yebis {

namespace {

// GPUUTIL::GPUUtil_TexLevelDimension (0x1403cff40): max(1, size >> level).
std::uint32_t levelDimension(std::uint32_t size, std::uint32_t level) {
    const std::uint32_t v = size >> (level & 0x1f);
    return v < 2 ? 1 : v;
}

} // namespace

std::vector<std::vector<std::uint8_t>> build2DMipmaps(GPUTexture& texture, const std::uint8_t* pixels, float,
                                                      bool ditherColour, bool ditherAlpha) {
    static constexpr float kDither[4][4] = {
        {0.0f, 2.0f, 0.5f, 2.5f}, {3.0f, 1.0f, 3.5f, 1.5f}, {0.75f, 2.75f, 0.25f, 2.25f}, {3.75f, 1.75f, 3.25f, 1.25f}};
    constexpr float kBias = 2.0f;    // 0x40000000
    constexpr float kQuarter = 0.25f; // 0x3e800000
    const std::uint32_t w0 = texture.pixelDesc().width, h0 = texture.pixelDesc().height;
    const std::uint32_t ps = pixelFormatSize(texture.pixelDesc().format);
    const std::uint32_t count = texture.levelCount();
    std::vector<std::vector<std::uint8_t>> levels(count);
    for (std::uint32_t n = 0; n < count; ++n) {
        const std::uint32_t w = levelDimension(w0, n), h = levelDimension(h0, n);
        levels[n].assign(static_cast<std::size_t>(w) * ps * h, 0);
        if (n == 0) {
            std::memcpy(levels[0].data(), pixels, static_cast<std::size_t>(ps) * w0 * h0);
            continue;
        }
        const std::uint32_t pw = levelDimension(w0, n - 1), ph = levelDimension(h0, n - 1);
        const std::uint32_t larger = w > h ? w : h;
        const bool dc = ditherColour && larger >= 4, da = ditherAlpha && larger >= 4;
        const std::uint8_t* src = levels[n - 1].data();
        for (std::uint32_t y = 0; y < h; ++y) {
            const std::uint32_t y0 = h < ph ? 2 * y : y, y1 = h < ph ? 2 * y + 1 : y;
            for (std::uint32_t x = 0; x < w; ++x) {
                const std::uint32_t x0 = w < pw ? 2 * x : x, x1 = w < pw ? 2 * x + 1 : x;
                const std::uint8_t* a = src + static_cast<std::size_t>(y0) * pw * ps + x0 * ps;
                const std::uint8_t* b = src + static_cast<std::size_t>(y0) * pw * ps + x1 * ps;
                const std::uint8_t* c = src + static_cast<std::size_t>(y1) * pw * ps + x0 * ps;
                const std::uint8_t* d = src + static_cast<std::size_t>(y1) * pw * ps + x1 * ps;
                const float bc = dc ? kDither[x & 3][y & 3] : kBias;
                const float ba = da ? kDither[x & 3][y & 3] : kBias;
                std::uint8_t* o = levels[n].data() + static_cast<std::size_t>(y) * w * ps + x * ps;
                for (int ch = 0; ch < 4; ++ch) {
                    const int sum = d[ch] + c[ch] + b[ch] + a[ch];
                    const float bias = ch == 3 ? ba : bc;
                    o[ch] = static_cast<std::uint8_t>(static_cast<std::int64_t>((bias + static_cast<float>(sum)) * kQuarter));
                }
            }
        }
    }
    for (std::uint32_t n = 0; n < count; ++n) texture.setImage2D(levels[n].data(), n, 0, false);
    return levels;
}

GPUTexture* createGaussianNoiseTexture(GPUDevice& device, const std::uint8_t* noise) {
    GPUTexture* t = device.createTexture(256, 256, 0, 0, 28, 0, 0, 4);
    if (!t) return nullptr;
    constexpr float kGamma = 2.20000005f; // 0x400ccccd (0x14051da88)
    build2DMipmaps(*t, noise, kGamma, true, true);
    t->setSamplerStateMode(0xf);
    return t;
}

std::vector<std::uint8_t> falloffLevel(std::uint32_t level) {
    constexpr float kHalf = 0.5f;            // 0x3f000000 (0x1414196ec)
    constexpr float kTwo = 2.0f;             // 0x40000000 (0x1404a6864)
    constexpr float kFour = 4.0f;            // 0x40800000 (0x1404a6868)
    constexpr float kWidth = -0.346020728f;  // 0xbeb129a1 (0x140529164)
    constexpr float kKnee = 0.75f;           // 0x3f400000 (0x1404b5a24)
    const std::uint32_t w = levelDimension(64, level), h = levelDimension(64, level);
    const float fw = static_cast<float>(w), fh = static_cast<float>(h);
    const float pw = 1.0f / fw, ph = 1.0f / fh;
    std::vector<std::uint8_t> out(static_cast<std::size_t>(w) * h);
    for (std::uint32_t y = 0; y < h; ++y) {
        const float ty = (static_cast<float>(y) + kHalf) / fh;
        for (std::uint32_t x = 0; x < w; ++x) {
            const float tx = (static_cast<float>(x) + kHalf) / fw;
            float g = 0.0f;
            if (pw < 1.0f && ph < 1.0f) {
                const float iw = 1.0f / pw, ih = 1.0f / ph;
                float u = ((tx - pw * kHalf) * iw) / (iw - 1.0f);
                float v = ((ty - ph * kHalf) * ih) / (ih - 1.0f);
                u = u * kTwo - 1.0f;
                v = v * kTwo - 1.0f;
                float d = v * v + u * u;
                if (d != 0.0f && d != 1.0f) d = std::sqrt(d);
                g = crt::expf((d * d) / kWidth);
                if (d > kKnee) g = 1.0f > d ? g * ((1.0f - d) * kFour) : 0.0f;
            }
            out[static_cast<std::size_t>(y) * w + x] = static_cast<std::uint8_t>(argb8({g, g, g, g}) >> 24);
        }
    }
    return out;
}

GPUTexture* createFalloffTexture(GPUDevice& device) {
    // GPUUtil_LevelsFromDimension(64, 0, 0) = 7 (0x1403e7015), minus 2.
    GPUTexture* t = device.createTexture(64, 64, 5, 0, 65, 0, 0, 4);
    if (!t) return nullptr;
    for (std::uint32_t n = 0; n < t->levelCount(); ++n) {
        const auto level = falloffLevel(n);
        t->setImage2D(level.data(), n, 0, true);
    }
    t->setSamplerStateMode(3);
    return t;
}

GPUTexture* createSolidTexture(GPUDevice& device, std::uint8_t fill) {
    GPUTexture* t = device.createTexture(1, 1, 1, 0, 28, 0, 0, 0);
    if (!t) return nullptr;
    std::uint8_t texel[4];
    std::memset(texel, fill, sizeof texel);
    t->setImage2D(texel, 0, 0, false);
    t->setSamplerStateMode(5);
    return t;
}

GPUTexture* createRampTexture(GPUDevice& device) {
    GPUTexture* t = device.createTexture(16, 16, 1, 0, 28, 0, 0, 0);
    if (!t) return nullptr;
    std::vector<std::uint8_t> texels(256 * 4);
    for (std::size_t i = 0; i < 256; ++i) std::memset(&texels[i * 4], static_cast<int>(i), 4);
    t->setImage2D(texels.data(), 0, 0, false);
    t->setSamplerStateMode(5);
    return t;
}

bool initializeTextureUtil(GPUDevice& device, const AcsImage& acs, TextureUtilResources& out) {
    out.small = std::make_unique<RenderTexture>();
    out.small->initialize({0, 16, 16, 28, 1, 0, 0, 0});
    if (!out.small->initializeDevice(device)) return false;
    out.dither = createDitherTexture(device);
    const std::uint8_t* noise = acs.at(kGaussianNoiseVA, kGaussianNoiseBytes);
    SpectrumTables spectrum;
    const std::uint8_t* strip = acs.at(kStripIndicesVA, 8);
    if (!noise || !strip || !spectrum.load(acs)) return false;
    out.noise = createGaussianNoiseTexture(device, noise);
    out.spectrum = createSpectrumTexture(device, spectrum);
    out.falloff = createFalloffTexture(device);
    out.black = createSolidTexture(device, 0x00);
    out.grey = createSolidTexture(device, 0x7f);
    out.white = createSolidTexture(device, 0xff);
    const GPUViewport& v0 = out.small->levelViewports()[0];
    out.depth = device.createDepthStencilSurface(v0.width, v0.height, 0x2d, 0, 0, 0);
    out.ramp = createRampTexture(device);
    out.buffers = createDrawBuffers(device, strip);
    return true;
}

DrawBuffers createDrawBuffers(GPUDevice& device, const std::uint8_t* stripIndices) {
    DrawBuffers b;
    b.rectVertices = device.createVertexBuffer(0xc0, 0x300, 0x200, 0, nullptr);
    b.stripIndices = device.createIndexBuffer(8, 1, 0x39, 0x800, 0, stripIndices);
    b.dynamicIndices = device.createIndexBuffer(0x20, 0x300, 0x39, 0x200, 0, nullptr);
    return b;
}

GPUTexture* createSpectrumTexture(GPUDevice& device, const SpectrumTables& tables) {
    GPUTexture* t = device.createTexture(256, 1, 0, 0, 28, 0, 0, 4);
    if (!t) return nullptr;
    constexpr float kNmPerTexel = 1.49019611f; // 0x3fbebebf (0x140529130)
    constexpr float kFirstNm = 350.0f;          // 0x43af0000 (0x1404d4c30)
    constexpr float kSoftness = 0.200000003f;   // 0x3e4ccccd (0x1404ada48)
    constexpr float kGamma = 2.20000005f;       // 0x400ccccd (0x14051da88)
    std::vector<std::uint8_t> texels(256 * 4);
    for (std::uint32_t i = 0; i < 256; ++i) {
        Colour c = tables.toRGB(static_cast<float>(i) * kNmPerTexel + kFirstNm, true, kGamma, true, true, kSoftness);
        if (i == 0 || i == 0xff) c = Colour{};
        const std::uint32_t v = abgr8(c);
        std::memcpy(&texels[static_cast<std::size_t>(i) * 4], &v, 4);
    }
    build2DMipmaps(*t, texels.data(), kGamma, true, true);
    t->setSamplerStateMode(3);
    return t;
}

std::array<std::uint8_t, 64> ditherTexels() {
    // CTextureUtil::InitializeDevice 0x1403e6b4f..0x1403e6cf0.
    static constexpr float kBayer[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
    constexpr float kScale = 0.0625f;      // 0x3d800000 (0x1404b9e1c)
    constexpr float kOffset = 0.03125f;    // 0x3d000000 (0x140529120)
    constexpr float kToByte = 255.999893f; // 0x437ffff9 (0x140529150)
    std::array<float, 64> f{};
    for (int r = 0; r < 4; ++r) {
        const float a = kBayer[r][0] * kScale + kOffset;
        for (int j = 0; j < 4; ++j) {
            const float v = kBayer[r][j] * kScale + kOffset;
            float* t = &f[static_cast<std::size_t>((r * 4 + j) * 4)];
            t[0] = v;
            t[1] = a;
            t[2] = a;
            t[3] = v;
        }
    }
    std::array<std::uint8_t, 64> out{};
    for (std::size_t i = 0; i < 64; ++i) out[i] = static_cast<std::uint8_t>(static_cast<std::int64_t>(f[i] * kToByte));
    return out;
}

GPUTexture* createDitherTexture(GPUDevice& device) {
    GPUTexture* t = device.createTexture(4, 4, 1, 0, 28, 0, 0, 0);
    if (!t) return nullptr;
    const auto texels = ditherTexels();
    t->setImage2D(texels.data(), 0, 0, false);
    t->setSamplerStateMode(0xd);
    return t;
}

} // namespace oac::yebis
