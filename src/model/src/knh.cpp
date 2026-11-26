#include "model/knh.h"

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

// The byte offset of every code point's start, counting the way `codePoints`
// does below: a byte that is not a UTF-8 continuation begins a code point. The
// original gets its count from `std::wstring::length()` after ksDecodeUtf8
// (kscommon/string_utility.h); none of the install's 178 `.knh` files has a non-ASCII name
// (knh_info --all prints how many do), so the two only differ — if at all — on
// names no car uses.
std::vector<std::size_t> codePointStarts(std::string_view s) {
    std::vector<std::size_t> starts;
    for (std::size_t i = 0; i < s.size(); ++i)
        if ((static_cast<std::uint8_t>(s[i]) & 0xc0) != 0x80) starts.push_back(i);
    return starts;
}

} // namespace

std::string knhTargetName(std::string_view name, bool isHR) {
    static constexpr std::string_view kPrefix = "MODEL:";
    // loadDriverBasePos (0x1400fb0a0): `if (!isHR && name.find(L"MODEL:", 0, 6)
    // == 0) name.insert(name.length() - 4, L"_B", 2);` (the insert's position
    // and count are at 0x1400fb139: `ADD RDX,-0x4`, `LEA R9D,[RAX+0x2]`). The
    // install's names carry a 4-character extension — "MODEL: steer.fbx" — so
    // the insert lands before it: "MODEL: steer_B.fbx".
    if (isHR || name.size() < kPrefix.size() || name.compare(0, kPrefix.size(), kPrefix) != 0)
        return std::string{name};
    const std::vector<std::size_t> starts = codePointStarts(name);
    // `insert` with a position past the end throws std::out_of_range; a name of
    // fewer than 4 code points has none of the install, and is left alone here.
    if (starts.size() < 4) return std::string{name};
    const std::size_t cut = starts[starts.size() - 4];
    return std::string{name.substr(0, cut)} + "_B" + std::string{name.substr(cut)};
}

KnhResult parseKnh(std::span<const std::uint8_t> data) {
    KnhResult res;
    Reader in{data};
    KnhFile f;

    // The original recurses; the same walk with an explicit stack of the child
    // counts still to read, so a deep file cannot overflow the stack here.
    struct Frame {
        std::int32_t childrenLeft;
        std::uint32_t childDepth;
    };
    std::vector<Frame> stack;

    // The first call reads exactly one record, the whole rest being its subtree.
    auto readOne = [&](std::uint32_t depth, std::int32_t& childCount) -> bool {
        const std::size_t start = in.at;
        std::int32_t nameLength = 0;
        if (!in.read(&nameLength, 4) || nameLength < 0) {
            res.error = "record at offset " + std::to_string(start) + ": bad name length";
            return false;
        }
        KnhEntry e;
        e.depth = depth;
        e.name.resize(static_cast<std::size_t>(nameLength));
        if (!in.read(e.name.data(), e.name.size())) {
            res.error = "record " + std::to_string(f.entries.size()) + ": short name";
            return false;
        }
        if (!in.read(&e.matrix, sizeof(e.matrix))) {
            res.error = "record " + std::to_string(f.entries.size()) + " (" + e.name +
                        "): short matrix";
            return false;
        }
        if (!in.read(&childCount, 4) || childCount < 0) {
            res.error = "record " + std::to_string(f.entries.size()) + " (" + e.name +
                        "): bad child count";
            return false;
        }
        f.entries.push_back(std::move(e));
        return true;
    };

    std::int32_t rootChildren = 0;
    if (!readOne(0, rootChildren)) {
        res.endOffset = in.at;
        return res;
    }
    stack.push_back({rootChildren, 1});
    while (!stack.empty()) {
        if (stack.back().childrenLeft == 0) {
            stack.pop_back();
            continue;
        }
        const std::uint32_t depth = stack.back().childDepth;
        --stack.back().childrenLeft;
        std::int32_t children = 0;
        if (!readOne(depth, children)) {
            res.endOffset = in.at;
            return res;
        }
        stack.push_back({children, depth + 1});
    }

    res.file = std::move(f);
    res.endOffset = in.at;
    return res;
}

} // namespace oac::model
