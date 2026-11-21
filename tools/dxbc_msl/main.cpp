// dxbc_msl: every shader of the install — system/shaders/win/*.fxo and the
// DXBC blobs inside acs.exe — read with kgl/dxbc.h and translated with
// kgl/msl.h; with --compile each translation is also compiled by Metal
// through SDL_GPU (no window). Prints the counts and the first failures.
//
//   dxbc_msl <install root> [--compile] [--dump <name or #index>] [--fail N]
//
// Nothing is written to disk: the shaders are read in place (rule 5).

#include "kgl/dxbc.h"
#include "kgl/msl.h"

#include <SDL3/SDL.h>

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using namespace oac::kgl;

namespace {

struct Blob {
    std::string name; // the file, or acs.exe@0x<offset>
    std::vector<std::uint8_t> bytes;
};

std::vector<std::uint8_t> readFile(const fs::path& p) {
    std::ifstream f(p, std::ios::binary);
    return std::vector<std::uint8_t>(std::istreambuf_iterator<char>(f), {});
}

// DXBC containers inside a file: the magic, then a size that fits.
void scanEmbedded(const fs::path& p, std::vector<Blob>& out) {
    const std::vector<std::uint8_t> d = readFile(p);
    for (std::size_t off = 0; off + 32 <= d.size(); ++off) {
        if (std::memcmp(&d[off], "DXBC", 4) != 0) continue;
        std::uint32_t size = 0, chunks = 0;
        std::memcpy(&size, &d[off + 24], 4);
        std::memcpy(&chunks, &d[off + 28], 4);
        if (size < 32 || chunks > 64 || off + size > d.size()) continue;
        char name[64];
        std::snprintf(name, sizeof name, "acs.exe@0x%zx", off);
        out.push_back({name, std::vector<std::uint8_t>(d.begin() + static_cast<long>(off), d.begin() + static_cast<long>(off + size))});
        off += size - 1;
    }
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        std::fprintf(stderr, "usage: dxbc_msl <install root> [--compile] [--dump <name or #index>] [--fail N]\n");
        return 2;
    }
    const fs::path root = argv[1];
    bool compile = false;
    std::string dump;
    int showFailures = 10;
    for (int i = 2; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--compile") compile = true;
        else if (a == "--dump" && i + 1 < argc) dump = argv[++i];
        else if (a == "--fail" && i + 1 < argc) showFailures = std::atoi(argv[++i]);
    }

    std::vector<Blob> blobs;
    std::error_code ec;
    std::vector<fs::path> files;
    for (const auto& e : fs::directory_iterator(root / "system" / "shaders" / "win", ec)) {
        if (e.path().extension() == ".fxo") files.push_back(e.path());
    }
    std::sort(files.begin(), files.end());
    for (const fs::path& f : files) blobs.push_back({f.filename().string(), readFile(f)});
    scanEmbedded(root / "acs.exe", blobs);

    SDL_GPUDevice* gpu = nullptr;
    if (compile) {
        if (!SDL_Init(SDL_INIT_VIDEO)) {
            std::fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
            return 1;
        }
        gpu = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_MSL, false, nullptr);
        if (gpu == nullptr) {
            std::fprintf(stderr, "SDL_CreateGPUDevice: %s\n", SDL_GetError());
            return 1;
        }
    }

    int parsed = 0, translated = 0, compiled = 0, failures = 0;
    std::map<std::string, int> reasons;
    for (std::size_t i = 0; i < blobs.size(); ++i) {
        const Blob& b = blobs[i];
        const bool dumpThis = !dump.empty() && (dump == b.name || dump == "#" + std::to_string(i));
        std::string why;
        auto shader = dxbc::parse(b.bytes.data(), b.bytes.size(), &why);
        if (!shader) {
            ++reasons["parse: " + why];
            if (failures++ < showFailures) std::printf("PARSE %s: %s\n", b.name.c_str(), why.c_str());
            continue;
        }
        ++parsed;
        auto t = msl::translate(*shader, &why);
        if (!t) {
            ++reasons["translate: " + why];
            if (failures++ < showFailures) std::printf("TRANSLATE %s: %s\n", b.name.c_str(), why.c_str());
            continue;
        }
        ++translated;
        if (dumpThis) std::printf("// %s\n%s\n", b.name.c_str(), t->source.c_str());
        if (gpu != nullptr) {
            SDL_GPUShaderCreateInfo info{};
            info.code = reinterpret_cast<const Uint8*>(t->source.c_str());
            info.code_size = t->source.size();
            info.entrypoint = t->entry.c_str();
            info.format = SDL_GPU_SHADERFORMAT_MSL;
            info.stage = shader->program.type == dxbc::ProgramType::Vertex ? SDL_GPU_SHADERSTAGE_VERTEX : SDL_GPU_SHADERSTAGE_FRAGMENT;
            info.num_samplers = static_cast<Uint32>(t->samplerPairs.size());
            info.num_uniform_buffers = t->constantBuffers.empty() ? 0u : 1u;
            SDL_GPUShader* s = SDL_CreateGPUShader(gpu, &info);
            if (s == nullptr) {
                std::string err = SDL_GetError();
                const std::size_t nl = err.find("error:");
                ++reasons["compile: " + (nl != std::string::npos ? err.substr(nl, 120) : err.substr(0, 120))];
                if (failures++ < showFailures) std::printf("COMPILE %s: %s\n", b.name.c_str(), err.substr(0, 600).c_str());
                if (dumpThis) std::printf("%s\n", err.c_str());
                continue;
            }
            SDL_ReleaseGPUShader(gpu, s);
            ++compiled;
        }
    }
    std::printf("shaders %zu: parsed %d, translated %d", blobs.size(), parsed, translated);
    if (gpu != nullptr) std::printf(", compiled %d", compiled);
    std::printf("\n");
    for (const auto& [why, n] : reasons) std::printf("  %5d  %s\n", n, why.c_str());
    if (gpu != nullptr) SDL_DestroyGPUDevice(gpu);
    return failures == 0 ? 0 : 1;
}
