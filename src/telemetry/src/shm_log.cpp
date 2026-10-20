#include "telemetry/shm_log.h"

#include <cstring>
#include <fstream>
#include <iterator>

namespace oac::telemetry {

std::int32_t ShmRecord::packetId() const {
    std::int32_t id = 0;
    if (bytes.size() >= 4) std::memcpy(&id, bytes.data(), 4);
    return id;
}

std::optional<ShmLog> ShmLog::load(const std::string& path, std::string* error) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        if (error) *error = "cannot open " + path;
        return std::nullopt;
    }
    const std::vector<std::uint8_t> data{std::istreambuf_iterator<char>(in), {}};
    ShmLog log;
    if (data.size() < sizeof(ShmLogHeader)) {
        if (error) *error = "too short for a header";
        return std::nullopt;
    }
    std::memcpy(&log.header, data.data(), sizeof(ShmLogHeader));
    if (std::memcmp(log.header.magic, kShmLogMagic, 8) != 0 || log.header.version != kShmLogVersion) {
        if (error) *error = "not an OACSHM01 log";
        return std::nullopt;
    }
    std::size_t pos = sizeof(ShmLogHeader);
    while (pos + sizeof(ShmLogRecordHeader) <= data.size()) {
        ShmLogRecordHeader h;
        std::memcpy(&h, data.data() + pos, sizeof h);
        pos += sizeof h;
        if (pos + h.size > data.size()) break; // a record cut off by the end: dropped
        ShmRecord r{static_cast<PageKind>(h.page), h.qpc,
                    std::vector<std::uint8_t>(data.begin() + static_cast<std::ptrdiff_t>(pos),
                                              data.begin() + static_cast<std::ptrdiff_t>(pos + h.size))};
        log.records.push_back(std::move(r));
        pos += h.size;
    }
    return log;
}

std::vector<const ShmRecord*> ShmLog::pages(PageKind kind) const {
    std::vector<const ShmRecord*> out;
    for (const auto& r : records) {
        if (r.page == kind) out.push_back(&r);
    }
    return out;
}

std::span<const FieldInfo> fieldsOf(PageKind kind) {
    switch (kind) {
    case PageKind::Physics: return kSPageFilePhysicsFields;
    case PageKind::Graphics: return kSPageFileGraphicFields;
    case PageKind::Static: return kSPageFileStaticFields;
    }
    return {};
}

double fieldValue(const std::vector<std::uint8_t>& page, const FieldInfo& f, int index) {
    const std::size_t width = f.kind == FieldKind::Double ? 8 : f.kind == FieldKind::Char16 ? 2 : 4;
    const std::size_t at = f.offset + static_cast<std::size_t>(index) * width;
    if (at + width > page.size()) return 0.0;
    switch (f.kind) {
    case FieldKind::Int32: {
        std::int32_t v;
        std::memcpy(&v, page.data() + at, 4);
        return v;
    }
    case FieldKind::Float: {
        float v;
        std::memcpy(&v, page.data() + at, 4);
        return v;
    }
    case FieldKind::Double: {
        double v;
        std::memcpy(&v, page.data() + at, 8);
        return v;
    }
    case FieldKind::Char16: {
        std::uint16_t v;
        std::memcpy(&v, page.data() + at, 2);
        return v;
    }
    }
    return 0.0;
}

} // namespace oac::telemetry
