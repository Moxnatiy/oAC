#pragma once

// Reading an ac_shm_log file (format: shm_log_format.h) and taking channels
// out of its pages by the PDB field tables (pages.h).

#include "telemetry/pages.h"
#include "telemetry/shm_log_format.h"

#include <optional>
#include <span>
#include <string>
#include <vector>

namespace oac::telemetry {

struct ShmRecord {
    PageKind page;
    std::int64_t qpc;
    std::vector<std::uint8_t> bytes;
    std::int32_t packetId() const;
};

struct ShmLog {
    ShmLogHeader header{};
    std::vector<ShmRecord> records;

    static std::optional<ShmLog> load(const std::string& path, std::string* error = nullptr);
    std::vector<const ShmRecord*> pages(PageKind kind) const;
};

// The field table of a page kind.
std::span<const FieldInfo> fieldsOf(PageKind kind);

// Element `index` of a numeric field as double (Int32, Float, Double).
double fieldValue(const std::vector<std::uint8_t>& page, const FieldInfo& f, int index);

} // namespace oac::telemetry
