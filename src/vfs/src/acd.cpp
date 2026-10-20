#include "vfs/acd.h"

#include "core/byte_reader.h"

#include <cstdio>

namespace oac::vfs {

std::string acdKey(std::string_view s) {
    // Every step is from the disassembly of ksSecurity::keyFromString
    // (0x1402cfe00); the table is in docs/functions/ksSecurity.md. 32-bit
    // signed arithmetic; unsigned wrap-around is used for the multiplications
    // so that the overflow the original has in two's complement is defined here.
    const std::size_t n = s.size();
    auto c = [&](std::size_t i) { return static_cast<std::int32_t>(static_cast<std::int8_t>(s[i])); };
    auto mul = [](std::int32_t a, std::int32_t b) {
        return static_cast<std::int32_t>(static_cast<std::uint32_t>(a) * static_cast<std::uint32_t>(b));
    };
    auto add = [](std::int32_t a, std::int32_t b) {
        return static_cast<std::int32_t>(static_cast<std::uint32_t>(a) + static_cast<std::uint32_t>(b));
    };
    // IDIV: INT_MIN / -1 faults in the original; it cannot happen for the
    // divisors here (c + 27 and c are never -1 for printable names).
    auto div = [](std::int32_t a, std::int32_t b) { return b == 0 ? 0 : a / b; };
    auto rem = [](std::int32_t a, std::int32_t b) { return b == 0 ? 0 : a % b; };

    std::int32_t p[8] = {};

    std::int32_t r = 0; // part 1, [rsp+0x70]
    for (std::size_t i = 0; i < n; ++i) r = add(r, c(i));
    p[0] = r;

    r = 0; // part 2, [rsp+0x74]
    if (n != 1 && n != 0) {
        for (std::size_t i = 0; i < n - 1; i += 2) {
            r = mul(r, c(i));
            r = add(r, -c(i + 1));
        }
    }
    p[1] = r;

    r = 0; // part 3, [rsp+0x78]
    if (n > 4) {
        for (std::size_t i = 1; i < n - 3; i += 3) {
            r = mul(r, c(i));
            r = div(r, c(i + 1) + 27);
            r = add(r, -27 - c(i - 1));
        }
    }
    p[2] = r;

    r = 0x1683; // part 4, [rsp+0x7c]
    for (std::size_t i = 1; i < n; ++i) r = add(r, -c(i));
    p[3] = r;

    r = 0x42; // part 5, [rsp+0x80]
    if (n > 5) {
        for (std::size_t i = 1; i < n - 4; i += 4) {
            r = mul(r, c(i) + 15);
            r = mul(r, c(i - 1) + 15);
            r = add(r, 22);
        }
    }
    p[4] = r;

    r = 0x65; // part 6, [rsp+0x84]
    if (n > 2) {
        for (std::size_t i = 0; i < n - 2; i += 2) r = add(r, -c(i));
    }
    p[5] = r;

    r = 0xab; // part 7, [rsp+0x88]: the IDIV remainder
    if (n > 2) {
        for (std::size_t i = 0; i < n - 2; i += 2) r = rem(r, c(i));
    }
    p[6] = r;

    r = 0xab; // part 8, in a register
    if (n > 1) {
        for (std::size_t i = 0; i < n - 1; ++i) {
            r = div(r, c(i));
            r = add(r, c(i + 1));
        }
    }
    p[7] = r;

    char out[64];
    std::snprintf(out, sizeof out, "%d-%d-%d-%d-%d-%d-%d-%d", p[0] & 0xff, p[1] & 0xff, p[2] & 0xff, p[3] & 0xff,
                  p[4] & 0xff, p[5] & 0xff, p[6] & 0xff, p[7] & 0xff);
    return out;
}

std::optional<AcdArchive> AcdArchive::parse(std::span<const std::uint8_t> data, std::string* error) {
    AcdArchive archive;
    archive.data_ = data;
    core::ByteReader r(data);
    // An int -1111 opens a header with a key id; anything else means no header
    // and the entries start at 0 (decryptFile's seekg(0)).
    if (r.read<std::int32_t>() == -1111) {
        archive.headerKeyId_ = r.read<std::int32_t>();
    } else {
        r = core::ByteReader(data);
    }
    // The original reads entries until the stream fails; a clean archive ends
    // exactly after its last entry.
    while (!r.atEnd()) {
        const auto nameLength = r.read<std::int32_t>();
        if (r.failed() || nameLength < 0 || nameLength > 1024) {
            if (error) *error = "bad entry name length at offset " + std::to_string(r.position());
            return std::nullopt;
        }
        AcdEntry e;
        const auto name = r.bytes(static_cast<std::size_t>(nameLength));
        e.name.assign(reinterpret_cast<const char*>(name.data()), name.size());
        e.count = r.read<std::int32_t>();
        e.offset = r.position();
        if (r.failed() || e.count < 0) {
            if (error) *error = "truncated entry '" + e.name + "'";
            return std::nullopt;
        }
        r.skip(static_cast<std::size_t>(e.count) * 4);
        if (r.failed()) {
            if (error) *error = "entry '" + e.name + "' runs past the end";
            return std::nullopt;
        }
        archive.entries_.push_back(std::move(e));
    }
    return archive;
}

std::optional<std::vector<std::uint8_t>> AcdArchive::decrypt(std::string_view name, std::string_view key) const {
    if (key.empty()) {
        return std::nullopt;
    }
    for (const auto& e : entries_) {
        if (e.name != name) {
            continue;
        }
        std::vector<std::uint8_t> out(static_cast<std::size_t>(e.count));
        for (std::size_t i = 0; i < out.size(); ++i) {
            // (int32[i] & 0xff) - (key[i % len] & 0xff), wrapping in a byte.
            const std::uint8_t low = data_[e.offset + i * 4];
            out[i] = static_cast<std::uint8_t>(low - static_cast<std::uint8_t>(key[i % key.size()]));
        }
        return out;
    }
    return std::nullopt;
}

} // namespace oac::vfs
