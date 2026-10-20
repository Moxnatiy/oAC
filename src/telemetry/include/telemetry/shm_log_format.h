#pragma once

// The binary log ac_shm_log writes (on Windows, next to the original) and the
// mac side reads. One format for the original's pages and for ours, so a
// single reader compares both.
//
//   header (32 bytes): char magic[8] = "OACSHM01"; int64 qpcFrequency (ticks
//           per second of the timestamps); uint32 version = 1;
//           uint32 physicsSize, graphicSize, staticSize (the page sizes)
//   records until the end of the file (16-byte header, then the page):
//           int64 qpc; uint32 size; uint8 page (0 static, 1 graphics,
//           2 physics); 3 bytes zero; size bytes of the page as read
//
// Little-endian, naturally aligned, no packing pragmas (mingw and clang
// agree on this layout).
//
// A record is a page whose packetId changed, read twice and identical both
// times (the writer copies pages non-atomically — docs/functions/acs.md).

#include <cstdint>

namespace oac::telemetry {

inline constexpr char kShmLogMagic[8] = {'O', 'A', 'C', 'S', 'H', 'M', '0', '1'};
inline constexpr std::uint32_t kShmLogVersion = 1;

enum class PageKind : std::uint8_t { Static = 0, Graphics = 1, Physics = 2 };

struct ShmLogHeader {
    char magic[8];
    std::int64_t qpcFrequency;
    std::uint32_t version;
    std::uint32_t physicsSize;
    std::uint32_t graphicSize;
    std::uint32_t staticSize;
};
struct ShmLogRecordHeader {
    std::int64_t qpc;
    std::uint32_t size;
    std::uint8_t page;
    std::uint8_t pad[3];
};

static_assert(sizeof(ShmLogHeader) == 32);
static_assert(sizeof(ShmLogRecordHeader) == 16);

} // namespace oac::telemetry
