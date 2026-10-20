#pragma once

// A bounds-checked little-endian reader over a byte buffer.
//
// The original reads its files through std::ifstream::read; a read past the end
// leaves the stream failed and the destination untouched. Here a read past the
// end sets `failed()` and returns a zero value, and every later read fails too,
// so a reader can check once at the end of a record.

#include <cstdint>
#include <cstring>
#include <span>
#include <string>
#include <type_traits>

namespace oac::core {

class ByteReader {
public:
    explicit ByteReader(std::span<const std::uint8_t> data) : data_(data) {}

    template <class T>
    T read() {
        static_assert(std::is_trivially_copyable_v<T>);
        T value{};
        if (!take(sizeof(T))) {
            return value;
        }
        std::memcpy(&value, data_.data() + pos_ - sizeof(T), sizeof(T));
        return value;
    }

    // `n` bytes as a view into the buffer (empty on failure).
    std::span<const std::uint8_t> bytes(std::size_t n) {
        if (!take(n)) {
            return {};
        }
        return data_.subspan(pos_ - n, n);
    }

    void skip(std::size_t n) { take(n); }

    // int32 length, then that many bytes (KN5IO::loadString's layout). A
    // negative length is a failure.
    std::string lengthPrefixedString() {
        const auto length = read<std::int32_t>();
        if (length < 0) {
            failed_ = true;
            return {};
        }
        const auto view = bytes(static_cast<std::size_t>(length));
        return std::string(reinterpret_cast<const char*>(view.data()), view.size());
    }

    std::size_t position() const { return pos_; }
    std::size_t size() const { return data_.size(); }
    std::size_t remaining() const { return data_.size() - pos_; }
    bool failed() const { return failed_; }
    bool atEnd() const { return pos_ == data_.size(); }

private:
    bool take(std::size_t n) {
        if (failed_ || n > data_.size() - pos_) {
            failed_ = true;
            return false;
        }
        pos_ += n;
        return true;
    }

    std::span<const std::uint8_t> data_;
    std::size_t pos_ = 0;
    bool failed_ = false;
};

} // namespace oac::core
