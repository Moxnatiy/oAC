#include "kscommon/md5_checksum.h"

#include "kscommon/path.h"

#include <cstring>
#include <fstream>
#include <iterator>

namespace oac::ks {

namespace {

// MD5CheckSum::padding (static): 0x80 then 63 zeros.
const unsigned char kPadding[64] = {0x80};

inline std::uint32_t rotl(std::uint32_t x, int n) { return (x << n) | (x >> (32 - n)); }
inline std::uint32_t F(std::uint32_t x, std::uint32_t y, std::uint32_t z) { return (x & y) | (~x & z); }
inline std::uint32_t G(std::uint32_t x, std::uint32_t y, std::uint32_t z) { return (x & z) | (y & ~z); }
inline std::uint32_t H(std::uint32_t x, std::uint32_t y, std::uint32_t z) { return x ^ y ^ z; }
inline std::uint32_t I(std::uint32_t x, std::uint32_t y, std::uint32_t z) { return y ^ (x | ~z); }

// RFC 1321's per-round shifts and constants (floor(|sin(i + 1)| · 2³²)) —
// MD5's own; the oracle checks the whole function against acs.exe's.
const int kShift[64] = {7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22, 5, 9,  14, 20, 5, 9,
                        14, 20, 5, 9,  14, 20, 5, 9,  14, 20, 4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23,
                        4, 11, 16, 23, 6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21};
const std::uint32_t kT[64] = {
    0xd76aa478, 0xe8c7b756, 0x242070db, 0xc1bdceee, 0xf57c0faf, 0x4787c62a, 0xa8304613, 0xfd469501,
    0x698098d8, 0x8b44f7af, 0xffff5bb1, 0x895cd7be, 0x6b901122, 0xfd987193, 0xa679438e, 0x49b40821,
    0xf61e2562, 0xc040b340, 0x265e5a51, 0xe9b6c7aa, 0xd62f105d, 0x02441453, 0xd8a1e681, 0xe7d3fbc8,
    0x21e1cde6, 0xc33707d6, 0xf4d50d87, 0x455a14ed, 0xa9e3e905, 0xfcefa3f8, 0x676f02d9, 0x8d2a4c8a,
    0xfffa3942, 0x8771f681, 0x6d9d6122, 0xfde5380c, 0xa4beea44, 0x4bdecfa9, 0xf6bb4b60, 0xbebfbc70,
    0x289b7ec6, 0xeaa127fa, 0xd4ef3085, 0x04881d05, 0xd9d4d039, 0xe6db99e5, 0x1fa27cf8, 0xc4ac5665,
    0xf4292244, 0x432aff97, 0xab9423a7, 0xfc93a039, 0x655b59c3, 0x8f0ccc92, 0xffeff47d, 0x85845dd1,
    0x6fa87e4f, 0xfe2ce6e0, 0xa3014314, 0x4e0811a1, 0xf7537e82, 0xbd3af235, 0x2ad7d2bb, 0xeb86d391};

std::vector<char> readFile(const wstring& p) {
    std::ifstream in(Path::platformPath(p), std::ios::binary);
    if (!in) return {};
    return std::vector<char>(std::istreambuf_iterator<char>(in), {});
}

} // namespace

MD5CheckSum::MD5CheckSum() : state{0x67452301u, 0xefcdab89u, 0x98badcfeu, 0x10325476u} {}

void MD5CheckSum::transform(const unsigned char block[64]) {
    std::uint32_t x[16];
    for (int i = 0; i < 16; ++i)
        x[i] = static_cast<std::uint32_t>(block[4 * i]) | static_cast<std::uint32_t>(block[4 * i + 1]) << 8 |
               static_cast<std::uint32_t>(block[4 * i + 2]) << 16 | static_cast<std::uint32_t>(block[4 * i + 3]) << 24;
    std::uint32_t a = state[0], b = state[1], c = state[2], d = state[3];
    for (int i = 0; i < 64; ++i) {
        std::uint32_t f;
        int g;
        if (i < 16) {
            f = F(b, c, d);
            g = i;
        } else if (i < 32) {
            f = G(b, c, d);
            g = (5 * i + 1) % 16;
        } else if (i < 48) {
            f = H(b, c, d);
            g = (3 * i + 5) % 16;
        } else {
            f = I(b, c, d);
            g = (7 * i) % 16;
        }
        const std::uint32_t t = d;
        d = c;
        c = b;
        b = b + rotl(a + f + x[g] + kT[i], kShift[i]);
        a = t;
    }
    state[0] += a;
    state[1] += b;
    state[2] += c;
    state[3] += d;
}

void MD5CheckSum::update(const unsigned char* input, unsigned int length) {
    std::uint32_t index = count[0] >> 3 & 0x3f;
    const std::uint32_t bits = length * 8u;
    count[0] += bits;
    if (count[0] < bits) count[1] += 1;
    count[1] += length >> 29;
    const std::uint32_t firstpart = 64 - index;
    std::uint32_t i = 0;
    if (length >= firstpart) {
        std::memcpy(buffer + index, input, firstpart);
        transform(buffer);
        for (i = firstpart; i + 64 <= length; i += 64) transform(input + i);
        index = 0;
    }
    std::memcpy(buffer + index, input + i, length - i);
}

MD5CheckSum& MD5CheckSum::finalize() {
    if (!finalized) {
        unsigned char bits[8];
        for (int k = 0; k < 2; ++k)
            for (int j = 0; j < 4; ++j) bits[4 * k + j] = static_cast<unsigned char>(count[k] >> (8 * j));
        const std::uint32_t index = count[0] >> 3 & 0x3f;
        const std::uint32_t padLen = index < 56 ? 56 - index : 120 - index;
        update(kPadding, padLen);
        update(bits, 8);
        for (int k = 0; k < 4; ++k)
            for (int j = 0; j < 4; ++j) digest[4 * k + j] = static_cast<unsigned char>(state[k] >> (8 * j));
        std::memset(buffer, 0, sizeof buffer);
        count[0] = count[1] = 0;
        finalized = true;
    }
    return *this;
}

wstring MD5CheckSum::hexdigest() const {
    if (!finalized) return {};
    static const char16_t kHex[] = u"0123456789abcdef";
    wstring s;
    for (const unsigned char b : digest) {
        s.push_back(kHex[b >> 4]);
        s.push_back(kHex[b & 15]);
    }
    return s;
}

MD5Result md5(const std::vector<char>& bytes) {
    MD5CheckSum m;
    m.update(reinterpret_cast<const unsigned char*>(bytes.data()), static_cast<unsigned int>(static_cast<int>(bytes.size())));
    m.finalize();
    MD5Result r;
    r.hexRepresentation = m.hexdigest();
    std::memcpy(r.result, m.digest, 16);
    return r;
}

std::vector<unsigned char> md5(const wstring& path) {
    const MD5Result r = md5(readFile(path));
    return std::vector<unsigned char>(r.result, r.result + 16);
}

std::vector<unsigned char> md5Folder(const wstring& folder) {
    std::vector<char> all;
    for (const wstring& name : Path::getFiles(folder + u"*.*")) {
        std::ifstream in(Path::platformPath(folder + name), std::ios::binary);
        if (!in) continue;
        all.insert(all.end(), std::istreambuf_iterator<char>(in), {});
    }
    const MD5Result r = md5(all);
    return std::vector<unsigned char>(r.result, r.result + 16);
}

} // namespace oac::ks
