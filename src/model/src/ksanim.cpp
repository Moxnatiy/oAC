#include "model/ksanim.h"

#include <cstring>

namespace oac::model {

namespace {

struct Reader {
    std::span<const std::uint8_t> data;
    std::size_t at = 0;
    bool read(void* out, std::size_t n) {
        if (data.size() - at < n) return false;
        std::memcpy(out, data.data() + at, n);
        at += n;
        return true;
    }
};

} // namespace

KsAnimResult parseKsAnim(std::span<const std::uint8_t> data) {
    KsAnimResult r;
    Reader in{data};
    KsAnimFile f;
    std::int32_t setCount = 0;
    if (!in.read(&f.version, 4) || !in.read(&setCount, 4)) {
        r.error = "short header";
        r.endOffset = in.at;
        return r;
    }
    if (setCount < 0) {
        r.error = "negative set count";
        r.endOffset = in.at;
        return r;
    }
    for (std::int32_t i = 0; i < setCount; ++i) {
        KsAnimSet s;
        std::int32_t nameLength = 0;
        if (!in.read(&nameLength, 4) || nameLength < 0) {
            r.error = "set " + std::to_string(i) + ": bad name length";
            r.endOffset = in.at;
            return r;
        }
        s.targetName.resize(static_cast<std::size_t>(nameLength));
        std::int32_t frameCount = 0;
        if (!in.read(s.targetName.data(), s.targetName.size()) || !in.read(&frameCount, 4) || frameCount < 0) {
            r.error = "set " + std::to_string(i) + ": short name or bad frame count";
            r.endOffset = in.at;
            return r;
        }
        const auto n = static_cast<std::size_t>(frameCount);
        bool ok = false;
        // Animation::load's branch: (int)version < 2 → mat44f frames.
        if (static_cast<std::int32_t>(f.version) < 2) {
            s.matrices.resize(n);
            ok = in.read(s.matrices.data(), n * sizeof(core::mat44f));
        } else {
            s.frames.resize(n);
            ok = in.read(s.frames.data(), n * sizeof(KsAnimQuatPos));
        }
        if (!ok) {
            r.error = "set " + std::to_string(i) + ": short frames";
            r.endOffset = in.at;
            return r;
        }
        f.sets.push_back(std::move(s));
    }
    r.endOffset = in.at;
    r.file = std::move(f);
    return r;
}

} // namespace oac::model
