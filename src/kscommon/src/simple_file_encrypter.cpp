#include "kscommon/simple_file_encrypter.h"

#include "kscommon/path.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>

namespace oac::ks {

std::vector<char> SimpleFileEncrypter::decryptFile(const wstring& path, const wstring& key) {
    if (!Path::fileExists(path, false)) {
        std::printf("FILE NOT FOUND\n");
        return ksEncodeUtf8(wstring(u"NOT FOUND"));
    }
    std::vector<char> out;
    std::ifstream in(Path::platformPath(path), std::ios::binary);
    if (!in) return out;
    std::int32_t nameLength = 0, count = 0;
    in.read(reinterpret_cast<char*>(&nameLength), 4);
    if (nameLength > 0) in.ignore(nameLength);
    in.read(reinterpret_cast<char*>(&count), 4);
    if (!in || count <= 0 || key.empty()) return out;
    std::vector<std::int32_t> data(static_cast<std::size_t>(count));
    in.read(reinterpret_cast<char*>(data.data()), static_cast<std::streamsize>(count) * 4);
    for (std::int32_t i = 0; i < count; ++i) {
        // (ulonglong)(longlong)(int)i % key.size() — the key's code unit's
        // low byte (a byte load at +i·2).
        const auto k = static_cast<unsigned char>(key[static_cast<std::size_t>(static_cast<long long>(i)) % key.size()] & 0xff);
        out.push_back(static_cast<char>(static_cast<unsigned char>(data[static_cast<std::size_t>(i)] & 0xff) - k));
    }
    return out;
}

} // namespace oac::ks
