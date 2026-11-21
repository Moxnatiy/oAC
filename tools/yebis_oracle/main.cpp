// yebis_oracle.exe — runs acs.exe's own YEBIS (Silicon Studio's PPFX, linked
// into acs.exe) on a recording D3D11 device and writes every call it makes
// to the GPU: the CPU side of the original's post-processing, measured
// without a GPU (docs/functions/yebis.md, "The measure").
//
//   yebis_oracle.exe <acs.exe> <script> <log>
//
// acs.exe is mapped as ode_oracle maps it: LoadLibraryExW with
// DONT_RESOLVE_DLL_REFERENCES — no entry point, no TLS callback, the
// SteamStub (.bind) never runs (CLAUDE.md rule 17; the maintainer allowed
// this mapping 2026-10-21). The imports filled are MSVCR120.dll,
// KERNEL32.dll and D3DCOMPILER_43.dll (YEBIS reflects its own shaders with
// D3DReflect, PPFX::CManualProgramParameterTable::CreateTable 0x14043a5a0);
// the D3D11 device is ours (fake_d3d11.cpp), never a real one.
//
// The script, one command per line ('#' starts a comment):
//   texture <name> <w> <h> <dxgi format> <bind flags> <samples>   an app texture
//   srv <name> <texture> <dxgi format>                              its view
//   rtv <name> <texture>
//   viewport <x> <y> <w> <h> <min> <max>   the application's bound viewport
//   alloc <var> <bytes>                     zeroed memory, named
//   poke <var> <offset> <arg>               write an argument's bytes (i:/u:/f:/b:/p:) there
//   call <label> <va> [arg...] [=> <var>]   call acs.exe at its VA; rax into <var>
//   print <var> <offset> <bytes>            the bytes of a variable, into the log
//   peek <va> <offset> <bytes>              the bytes at (the pointer stored at <va>) + <offset>
//   stacks                                  from here on, each log line's acs.exe call stack into <log>.stacks
//   watch <function> <label> [<arg>:<bytes>]...  log every call's arguments (and bytes behind pointers)
//   trace <functions>                       arm the listed functions (hex VA first on each line)
//   tracedump <file>                        the functions reached so far, first-reached order
// Arguments: i:<int> u:<hex> f:<float> d:<double> b:<0|1> (as an int),
// obj:<name> (an app object or variable), var:<name> (a variable's value),
// dev, ctx (the D3D11 device and immediate context).

#include "fake_d3d11.h"

#include <windows.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <sstream>
#include <string>
#include <vector>

extern "C" std::uint64_t oracle_call(std::uintptr_t fn, const std::uint64_t* args, int n, std::uint64_t* xmm0);

namespace {

constexpr std::uintptr_t kImageBase = 0x140000000;
constexpr DWORD kTimeDateStamp = 1515579304; // acs.exe 1.16.4 (tools/pe_info.py)

std::uintptr_t g_base = 0;
std::uintptr_t at(std::uintptr_t va) { return g_base + (va - kImageBase); }

std::wstring widen(const char* s) {
    const int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, nullptr, 0);
    std::wstring w(static_cast<std::size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s, -1, w.data(), n);
    w.resize(static_cast<std::size_t>(n - 1));
    return w;
}

// Fill acs.exe's import entries for one DLL from that DLL (as the loader
// would). Returns how many were filled, 0 when the DLL is not imported.
int resolveImports(const char* dll) {
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(g_base);
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(g_base + static_cast<std::uintptr_t>(dos->e_lfanew));
    const auto& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    int filled = 0;
    for (auto* d = reinterpret_cast<const IMAGE_IMPORT_DESCRIPTOR*>(g_base + dir.VirtualAddress); d->Name; ++d) {
        if (_stricmp(reinterpret_cast<const char*>(g_base + d->Name), dll) != 0) continue;
        HMODULE h = LoadLibraryA(dll);
        if (!h) return -1;
        DWORD old;
        auto* names = reinterpret_cast<const IMAGE_THUNK_DATA64*>(g_base + d->OriginalFirstThunk);
        auto* iat = reinterpret_cast<IMAGE_THUNK_DATA64*>(g_base + d->FirstThunk);
        for (; names->u1.AddressOfData; ++names, ++iat) {
            FARPROC f = IMAGE_SNAP_BY_ORDINAL64(names->u1.Ordinal)
                            ? GetProcAddress(h, MAKEINTRESOURCEA(IMAGE_ORDINAL64(names->u1.Ordinal)))
                            : GetProcAddress(h, reinterpret_cast<const IMAGE_IMPORT_BY_NAME*>(g_base + names->u1.AddressOfData)->Name);
            if (!f) continue;
            VirtualProtect(&iat->u1.Function, 8, PAGE_READWRITE, &old);
            iat->u1.Function = reinterpret_cast<std::uintptr_t>(f);
            VirtualProtect(&iat->u1.Function, 8, old, &old);
            ++filled;
        }
    }
    return filled;
}

LONG WINAPI reportCrash(EXCEPTION_POINTERS* e) {
    const EXCEPTION_RECORD* r = e->ExceptionRecord;
    const auto a = reinterpret_cast<std::uintptr_t>(r->ExceptionAddress);
    std::fprintf(stderr, "crash: code 0x%08lx at 0x%llx (acs.exe VA 0x%llx), access 0x%llx\n", r->ExceptionCode,
                 static_cast<unsigned long long>(a), static_cast<unsigned long long>(a - g_base + kImageBase),
                 static_cast<unsigned long long>(r->NumberParameters > 1 ? r->ExceptionInformation[1] : 0));
    yo::logLine("CRASH code 0x%08lx at acs.exe VA 0x%llx", r->ExceptionCode,
                static_cast<unsigned long long>(a - g_base + kImageBase));
    yo::closeLog();
    std::fflush(stderr);
    ExitProcess(3);
}

// `trace <functions>`: an int3 on the first byte of every listed function
// of the mapped image (our private copy — the file and the .bind are not
// touched); the first time one runs, the handler records it, puts the byte
// back and resumes it. `tracedump <file>` writes the functions reached, in
// the order first reached, with the script command that reached them.
struct Trace {
    std::map<std::uintptr_t, unsigned char> armed; // mapped address → original byte
    std::vector<std::pair<std::uintptr_t, int>> hits; // acs.exe VA, script line
    int line = 0;
};
Trace g_trace;

// `watch <function> <label> [<arg>:<bytes>]...`: every call of the
// function logs its first eight integer arguments (rcx, rdx, r8, r9, then
// the stack's), xmm0..3 as floats, and for each <arg>:<bytes> the bytes at
// that pointer argument (arg 1 = rcx). The int3 is put back after each hit
// by single-stepping the first instruction (the trap flag).
struct Watch {
    std::string label;
    unsigned char original = 0;
    std::vector<std::pair<int, int>> dumps; // (argument 1.., bytes)
};
std::map<std::uintptr_t, Watch> g_watches;
std::uintptr_t g_rearm = 0;

void logWatch(const Watch& w, CONTEXT* c) {
    std::uint64_t args[8] = {c->Rcx, c->Rdx, c->R8, c->R9};
    for (int i = 4; i < 8; ++i) args[i] = *reinterpret_cast<std::uint64_t*>(c->Rsp + 8 + 8 * static_cast<std::uintptr_t>(i));
    float xf[4];
    std::memcpy(&xf[0], &c->Xmm0, 4);
    std::memcpy(&xf[1], &c->Xmm1, 4);
    std::memcpy(&xf[2], &c->Xmm2, 4);
    std::memcpy(&xf[3], &c->Xmm3, 4);
    std::string s = "WATCH " + w.label;
    char b[64];
    for (int i = 0; i < 8; ++i) {
        std::snprintf(b, sizeof b, " a%d=%llx", i + 1, static_cast<unsigned long long>(args[i]));
        s += b;
    }
    for (int i = 0; i < 4; ++i) {
        std::uint32_t u;
        std::memcpy(&u, &xf[i], 4);
        std::snprintf(b, sizeof b, " x%d=%08x", i, u);
        s += b;
    }
    for (const auto& [arg, n] : w.dumps) {
        const auto* p = reinterpret_cast<const unsigned char*>(args[arg - 1]);
        std::snprintf(b, sizeof b, " *a%d=", arg);
        s += b;
        for (int i = 0; p && i < n; ++i) {
            std::snprintf(b, sizeof b, "%02x", p[i]);
            s += b;
        }
    }
    yo::logLine("%s", s.c_str());
}

LONG WINAPI traceHandler(EXCEPTION_POINTERS* e) {
    if (e->ExceptionRecord->ExceptionCode == EXCEPTION_SINGLE_STEP && g_rearm) {
        DWORD old;
        auto* p = reinterpret_cast<unsigned char*>(g_rearm);
        VirtualProtect(p, 1, PAGE_EXECUTE_READWRITE, &old);
        *p = 0xcc;
        VirtualProtect(p, 1, old, &old);
        FlushInstructionCache(GetCurrentProcess(), p, 1);
        g_rearm = 0;
        e->ContextRecord->EFlags &= ~0x100u;
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    if (e->ExceptionRecord->ExceptionCode != EXCEPTION_BREAKPOINT) return EXCEPTION_CONTINUE_SEARCH;
    const auto a = reinterpret_cast<std::uintptr_t>(e->ExceptionRecord->ExceptionAddress);
    if (auto w = g_watches.find(a); w != g_watches.end()) {
        logWatch(w->second, e->ContextRecord);
        DWORD old;
        auto* p = reinterpret_cast<unsigned char*>(a);
        VirtualProtect(p, 1, PAGE_EXECUTE_READWRITE, &old);
        *p = w->second.original;
        VirtualProtect(p, 1, old, &old);
        FlushInstructionCache(GetCurrentProcess(), p, 1);
        g_rearm = a;
        e->ContextRecord->Rip = a;
        e->ContextRecord->EFlags |= 0x100u; // trap after one instruction, then re-arm
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    auto it = g_trace.armed.find(a);
    if (it == g_trace.armed.end()) return EXCEPTION_CONTINUE_SEARCH;
    DWORD old;
    auto* p = reinterpret_cast<unsigned char*>(a);
    VirtualProtect(p, 1, PAGE_EXECUTE_READWRITE, &old);
    *p = it->second;
    VirtualProtect(p, 1, old, &old);
    FlushInstructionCache(GetCurrentProcess(), p, 1);
    g_trace.armed.erase(it);
    g_trace.hits.emplace_back(a - g_base + kImageBase, g_trace.line);
    e->ContextRecord->Rip = a;
    return EXCEPTION_CONTINUE_EXECUTION;
}

void armTrace(const char* path) {
    std::FILE* f = std::fopen(path, "r");
    if (!f) {
        std::fprintf(stderr, "cannot read %s\n", path);
        std::exit(1);
    }
    char buf[4096];
    while (std::fgets(buf, sizeof buf, f)) {
        const std::uintptr_t va = std::strtoull(buf, nullptr, 16);
        if (!va) continue;
        auto* p = reinterpret_cast<unsigned char*>(at(va));
        DWORD old;
        VirtualProtect(p, 1, PAGE_EXECUTE_READWRITE, &old);
        g_trace.armed[reinterpret_cast<std::uintptr_t>(p)] = *p;
        *p = 0xcc;
        VirtualProtect(p, 1, old, &old);
    }
    std::fclose(f);
    FlushInstructionCache(GetCurrentProcess(), nullptr, 0);
    AddVectoredExceptionHandler(1, traceHandler);
    std::printf("trace: %zu functions armed\n", g_trace.armed.size());
}

struct Script {
    std::string logPath;
    ID3D11Device* device = nullptr;
    ID3D11DeviceContext* context = nullptr;
    std::map<std::string, void*> objects;            // app objects
    std::map<std::string, std::vector<std::uint64_t>> memory; // alloc'ed variables (8-aligned)
    std::map<std::string, std::uint64_t> values;     // call results

    void* addressOf(const std::string& n) {
        if (auto it = memory.find(n); it != memory.end()) return it->second.data();
        if (auto it = objects.find(n); it != objects.end()) return it->second;
        if (auto it = values.find(n); it != values.end()) return reinterpret_cast<void*>(it->second);
        std::fprintf(stderr, "unknown name %s\n", n.c_str());
        std::exit(1);
    }

    // An argument as the 64 bits passed; `size` is how many of them poke writes.
    std::uint64_t arg(const std::string& a, int* size) {
        *size = 8;
        if (a == "dev") return reinterpret_cast<std::uint64_t>(device);
        if (a == "ctx") return reinterpret_cast<std::uint64_t>(context);
        const auto colon = a.find(':');
        const std::string k = a.substr(0, colon), v = colon == std::string::npos ? "" : a.substr(colon + 1);
        if (k == "i") return static_cast<std::uint64_t>(std::strtoll(v.c_str(), nullptr, 0));
        if (k == "i4") {
            *size = 4;
            return static_cast<std::uint32_t>(std::strtol(v.c_str(), nullptr, 0));
        }
        if (k == "u") return std::strtoull(v.c_str(), nullptr, 16);
        if (k == "b") {
            *size = 1;
            return std::strtoul(v.c_str(), nullptr, 0) & 1;
        }
        if (k == "f") {
            *size = 4;
            const float f = std::strtof(v.c_str(), nullptr);
            std::uint32_t u;
            std::memcpy(&u, &f, 4);
            return u;
        }
        if (k == "fx") { // a float by its bits
            *size = 4;
            return std::strtoul(v.c_str(), nullptr, 16);
        }
        if (k == "d") {
            const double d = std::strtod(v.c_str(), nullptr);
            std::uint64_t u;
            std::memcpy(&u, &d, 8);
            return u;
        }
        if (k == "obj") return reinterpret_cast<std::uint64_t>(addressOf(v));
        if (k == "var") {
            if (auto it = values.find(v); it != values.end()) return it->second;
            return reinterpret_cast<std::uint64_t>(addressOf(v));
        }
        std::fprintf(stderr, "bad argument %s\n", a.c_str());
        std::exit(1);
    }

    void run(const std::string& line) {
        std::istringstream in(line);
        std::string cmd;
        if (!(in >> cmd) || cmd[0] == '#') return;
        if (cmd == "texture") {
            std::string n;
            UINT w, h, f, bind, samples;
            in >> n >> w >> h >> f >> std::hex >> bind >> std::dec >> samples;
            objects[n] = yo::appTexture(n.c_str(), w, h, static_cast<DXGI_FORMAT>(f), bind, samples);
        } else if (cmd == "srv") {
            std::string n, t;
            UINT f;
            in >> n >> t >> f;
            objects[n] = yo::appSRV(n.c_str(), static_cast<ID3D11Texture2D*>(addressOf(t)), static_cast<DXGI_FORMAT>(f));
        } else if (cmd == "rtv") {
            std::string n, t;
            in >> n >> t;
            objects[n] = yo::appRTV(n.c_str(), static_cast<ID3D11Texture2D*>(addressOf(t)));
        } else if (cmd == "viewport") {
            // The application's viewport, as Kunos leaves it bound when it
            // initialises YEBIS (IGPUDevice reads it with RSGetViewports).
            D3D11_VIEWPORT v{};
            in >> v.TopLeftX >> v.TopLeftY >> v.Width >> v.Height >> v.MinDepth >> v.MaxDepth;
            context->RSSetViewports(1, &v);
        } else if (cmd == "alloc") {
            std::string n;
            std::size_t size;
            in >> n >> size;
            memory[n].assign((size + 7) / 8 + 1, 0);
        } else if (cmd == "poke") {
            std::string n, a;
            std::size_t off;
            in >> n >> std::hex >> off >> std::dec >> a;
            int size;
            const std::uint64_t v = arg(a, &size);
            std::memcpy(static_cast<unsigned char*>(addressOf(n)) + off, &v, static_cast<std::size_t>(size));
        } else if (cmd == "peek") {
            // peek <va> <offset> <bytes>: the pointer stored at acs.exe's
            // <va> (a global), then <bytes> at that pointer + <offset>
            // (an object's fields; e.g. CPostEffect at 0x14155d670).
            std::string va;
            std::size_t off, size;
            in >> va >> std::hex >> off >> std::dec >> size;
            const auto* ptr = *reinterpret_cast<unsigned char* const*>(at(std::strtoull(va.c_str(), nullptr, 16)));
            std::string hex;
            char b[4];
            for (std::size_t i = 0; ptr && i < size; ++i) {
                std::snprintf(b, sizeof b, "%02x", ptr[off + i]);
                hex += b;
            }
            yo::logLine("PEEK %s+0x%zx %s", va.c_str(), off, ptr ? hex.c_str() : "null");
        } else if (cmd == "stacks") {
            const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(g_base);
            const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(g_base + static_cast<std::uintptr_t>(dos->e_lfanew));
            yo::enableStacks(logPath.c_str(), g_base, nt->OptionalHeader.SizeOfImage);
        } else if (cmd == "watch") {
            std::string va, label, d;
            in >> va >> label;
            Watch w;
            w.label = label;
            while (in >> d) {
                const auto c = d.find(':');
                w.dumps.emplace_back(std::atoi(d.substr(0, c).c_str()), std::atoi(d.substr(c + 1).c_str()));
            }
            auto* p = reinterpret_cast<unsigned char*>(at(std::strtoull(va.c_str(), nullptr, 16)));
            DWORD old;
            VirtualProtect(p, 1, PAGE_EXECUTE_READWRITE, &old);
            w.original = *p;
            *p = 0xcc;
            VirtualProtect(p, 1, old, &old);
            FlushInstructionCache(GetCurrentProcess(), p, 1);
            g_watches[reinterpret_cast<std::uintptr_t>(p)] = w;
            static bool handler = false;
            if (!handler) {
                AddVectoredExceptionHandler(1, traceHandler);
                handler = true;
            }
        } else if (cmd == "trace") {
            std::string p;
            in >> p;
            armTrace(p.c_str());
        } else if (cmd == "tracedump") {
            std::string p;
            in >> p;
            std::FILE* f = std::fopen(p.c_str(), "w");
            for (const auto& [va, l] : g_trace.hits)
                std::fprintf(f, "%llx %d\n", static_cast<unsigned long long>(va), l);
            std::fclose(f);
            std::printf("trace: %zu functions reached\n", g_trace.hits.size());
        } else if (cmd == "print") {
            std::string n;
            std::size_t off, size;
            in >> n >> std::hex >> off >> std::dec >> size;
            const auto* p = static_cast<const unsigned char*>(addressOf(n)) + off;
            std::string hex;
            char b[4];
            for (std::size_t i = 0; i < size; ++i) {
                std::snprintf(b, sizeof b, "%02x", p[i]);
                hex += b;
            }
            yo::logLine("PRINT %s+0x%zx %s", n.c_str(), off, hex.c_str());
        } else if (cmd == "call") {
            std::string label, va, a, into;
            in >> label >> va;
            std::vector<std::uint64_t> args;
            while (in >> a) {
                if (a == "=>") {
                    in >> into;
                    break;
                }
                int size;
                args.push_back(arg(a, &size));
            }
            const int n = static_cast<int>(args.size());
            args.resize(args.size() < 4 ? 4 : args.size(), 0);
            yo::logLine("CALL %s", label.c_str());
            std::uint64_t x0 = 0;
            const std::uint64_t rax = oracle_call(at(std::strtoull(va.c_str(), nullptr, 16)), args.data(), n, &x0);
            float xf;
            std::memcpy(&xf, &x0, 4);
            yo::logLine("RET %s rax=0x%llx xmm0=%08x(%g)", label.c_str(), static_cast<unsigned long long>(rax),
                        static_cast<unsigned>(x0 & 0xffffffffu), static_cast<double>(xf));
            if (!into.empty()) values[into] = rax;
        } else {
            std::fprintf(stderr, "unknown command %s\n", cmd.c_str());
            std::exit(1);
        }
    }
};

} // namespace

int main(int argc, char** argv) {
    SetUnhandledExceptionFilter(reportCrash);
    if (argc != 4) {
        std::fprintf(stderr, "usage: yebis_oracle.exe <acs.exe> <script> <log>\n");
        return 2;
    }
    HMODULE m = LoadLibraryExW(widen(argv[1]).c_str(), nullptr, DONT_RESOLVE_DLL_REFERENCES);
    if (!m) {
        std::fprintf(stderr, "cannot map %s (error %lu)\n", argv[1], GetLastError());
        return 1;
    }
    g_base = reinterpret_cast<std::uintptr_t>(m);
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(g_base);
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(g_base + static_cast<std::uintptr_t>(dos->e_lfanew));
    if (nt->FileHeader.TimeDateStamp != kTimeDateStamp) {
        std::fprintf(stderr, "not acs.exe 1.16.4: PE timestamp %lu\n", static_cast<unsigned long>(nt->FileHeader.TimeDateStamp));
        return 1;
    }
    const int crt = resolveImports("MSVCR120.dll"), kernel = resolveImports("KERNEL32.dll"),
              comp = resolveImports("D3DCOMPILER_43.dll");
    std::printf("acs.exe at 0x%llx; imports filled: MSVCR120 %d, KERNEL32 %d, D3DCOMPILER_43 %d\n",
                static_cast<unsigned long long>(g_base), crt, kernel, comp);
    if (crt <= 0 || kernel <= 0 || comp <= 0) return 1;

    yo::openLog(argv[3]);
    Script s;
    s.logPath = argv[3];
    s.device = yo::createDevice();
    s.context = yo::immediateContext();
    std::FILE* f = std::fopen(argv[2], "r");
    if (!f) {
        std::fprintf(stderr, "cannot read %s\n", argv[2]);
        return 1;
    }
    char line[4096];
    int n = 0;
    while (std::fgets(line, sizeof line, f)) {
        g_trace.line = ++n;
        s.run(line);
    }
    std::fclose(f);
    yo::logLine("END %d lines", n);
    yo::closeLog();
    std::printf("done: %d script lines\n", n);
    return 0;
}
