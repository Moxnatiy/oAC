// ac_shm_log: logs the original's shared-memory pages, every physics packet.
// A Windows program, run next to acs.exe (in the CrossOver bottle or on
// Windows); it only reads the pages acs.exe publishes.
//
//   ac_shm_log.exe <out.oacshm> [seconds=30]
//
// The physics page changes once per 3 ms step (SharedMemoryWriter::
// updatePhysics, acs.md), so the loop spins on packetId. A page is kept only
// when two consecutive copies are identical — the writer copies 0x250 bytes
// non-atomically. Static is logged once, graphics on every packetId change.
// Format: src/telemetry/include/telemetry/shm_log_format.h.

#include "telemetry/pages.h"
#include "telemetry/shm_log_format.h"

#include <windows.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

using namespace oac::telemetry;

namespace {

struct Mapping {
    HANDLE handle = nullptr;
    const unsigned char* view = nullptr;
};

// The writer creates each section with 0x250 bytes; static is 0x2ac and is
// written past the section end into the same 4 KiB page, so views are mapped
// whole (size 0) and read with the struct's size.
Mapping open(const wchar_t* name) {
    Mapping m;
    m.handle = OpenFileMappingW(FILE_MAP_READ, FALSE, name);
    if (m.handle) m.view = static_cast<const unsigned char*>(MapViewOfFile(m.handle, FILE_MAP_READ, 0, 0, 0));
    return m;
}

// Two identical consecutive copies, or false.
bool stableCopy(const unsigned char* src, unsigned char* dst, unsigned char* scratch, std::size_t n) {
    for (int attempt = 0; attempt < 8; ++attempt) {
        std::memcpy(dst, src, n);
        std::memcpy(scratch, src, n);
        if (std::memcmp(dst, scratch, n) == 0) return true;
    }
    return false;
}

std::int32_t packetIdOf(const unsigned char* page) {
    std::int32_t id;
    std::memcpy(&id, page, sizeof id);
    return id;
}

void writeRecord(FILE* f, PageKind kind, const unsigned char* data, std::uint32_t size) {
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    ShmLogRecordHeader h{now.QuadPart, size, static_cast<std::uint8_t>(kind), {0, 0, 0}};
    std::fwrite(&h, sizeof h, 1, f);
    std::fwrite(data, 1, size, f);
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        std::fprintf(stderr, "usage: ac_shm_log <out.oacshm> [seconds]\n");
        return 2;
    }
    const double seconds = argc > 2 ? std::atof(argv[2]) : 30.0;

    std::printf("waiting for Local\\acpmf_physics ...\n");
    Mapping phys, graph, stat;
    for (int i = 0; i < 600 && !phys.view; ++i) {
        phys = open(L"Local\\acpmf_physics");
        if (!phys.view) Sleep(100);
    }
    if (!phys.view) {
        std::fprintf(stderr, "acpmf_physics not found (is acs.exe running in this session?)\n");
        return 1;
    }
    graph = open(L"Local\\acpmf_graphics");
    stat = open(L"Local\\acpmf_static");

    FILE* f = std::fopen(argv[1], "wb");
    if (!f) {
        std::fprintf(stderr, "cannot write %s\n", argv[1]);
        return 1;
    }
    LARGE_INTEGER freq, start, now;
    QueryPerformanceFrequency(&freq);
    ShmLogHeader header{};
    std::memcpy(header.magic, kShmLogMagic, 8);
    header.version = kShmLogVersion;
    header.physicsSize = sizeof(SPageFilePhysics);
    header.graphicSize = sizeof(SPageFileGraphic);
    header.staticSize = sizeof(SPageFileStatic);
    header.qpcFrequency = freq.QuadPart;
    std::fwrite(&header, sizeof header, 1, f);

    // The first run (captures/orig_rest1) missed 29 of ~10000 packets at
    // normal priority; the reader has to outrun a 3 ms writer.
    SetPriorityClass(GetCurrentProcess(), HIGH_PRIORITY_CLASS);
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);

    std::vector<unsigned char> page(0x400), scratch(0x400);
    std::int32_t lastPhysics = INT32_MIN, lastGraphics = INT32_MIN;
    bool staticDone = false;
    unsigned long long physicsRecords = 0, graphicsRecords = 0, gaps = 0, unstable = 0;

    QueryPerformanceCounter(&start);
    for (;;) {
        QueryPerformanceCounter(&now);
        if (static_cast<double>(now.QuadPart - start.QuadPart) / static_cast<double>(freq.QuadPart) > seconds) break;

        const std::int32_t pid = packetIdOf(phys.view);
        if (pid != lastPhysics) {
            if (stableCopy(phys.view, page.data(), scratch.data(), sizeof(SPageFilePhysics))) {
                const std::int32_t got = packetIdOf(page.data());
                if (lastPhysics != INT32_MIN && got > lastPhysics + 1) gaps += static_cast<unsigned long long>(got - lastPhysics - 1);
                lastPhysics = got;
                writeRecord(f, PageKind::Physics, page.data(), sizeof(SPageFilePhysics));
                ++physicsRecords;
            } else {
                ++unstable;
            }
        }
        if (graph.view) {
            const std::int32_t gid = packetIdOf(graph.view);
            if (gid != lastGraphics && stableCopy(graph.view, page.data(), scratch.data(), sizeof(SPageFileGraphic))) {
                lastGraphics = packetIdOf(page.data());
                writeRecord(f, PageKind::Graphics, page.data(), sizeof(SPageFileGraphic));
                ++graphicsRecords;
            }
        }
        if (!staticDone && stat.view) {
            // smVersion is the page's first field; it is non-empty once written.
            if (stat.view[0] != 0 && stableCopy(stat.view, page.data(), scratch.data(), sizeof(SPageFileStatic))) {
                writeRecord(f, PageKind::Static, page.data(), sizeof(SPageFileStatic));
                staticDone = true;
            }
        }
        YieldProcessor();
    }
    std::fclose(f);
    std::printf("physics records %llu (packet gaps %llu, unstable reads %llu), graphics records %llu, static %s\n",
                physicsRecords, gaps, unstable, graphicsRecords, staticDone ? "yes" : "no");
    return 0;
}
