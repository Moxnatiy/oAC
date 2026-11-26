#include "kscommon/folder_encrypter.h"

#include "kscommon/path.h"
#include "vfs/acd.h"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <optional>

namespace oac::ks {

std::vector<unsigned int> FolderEncrypter::keys;

namespace {

std::optional<std::vector<std::uint8_t>> readBytes(const wstring& p) {
    std::ifstream in(Path::platformPath(p), std::ios::binary);
    if (!in) return std::nullopt;
    return std::vector<std::uint8_t>(std::istreambuf_iterator<char>(in), {});
}

bool keyRegistered(const vfs::AcdArchive& a) {
    if (!a.headerKeyId()) return true;
    const auto id = static_cast<unsigned int>(*a.headerKeyId());
    return std::find(FolderEncrypter::keys.begin(), FolderEncrypter::keys.end(), id) != FolderEncrypter::keys.end();
}

std::vector<char> notFound() { return ksEncodeUtf8(wstring(u"NOT FOUND")); }

} // namespace

std::vector<char> FolderEncrypter::decryptFile(const wstring& acdPath, const wstring& name) const {
    // The key: ksSecurity::keyFromString(Path::getFileName(Path::getPath(acdPath))).
    const std::string folder = narrow(Path::getFileName(Path::getPath(acdPath)));
    const auto bytes = readBytes(acdPath);
    if (!bytes) return notFound();
    const auto archive = vfs::AcdArchive::parse(*bytes);
    if (!archive) return notFound();
    if (!keyRegistered(*archive)) return {};
    const auto data = archive->decrypt(narrow(name), vfs::acdKey(folder));
    if (!data) return notFound();
    return std::vector<char>(data->begin(), data->end());
}

bool FolderEncrypter::fileExists(const wstring& acdPath, const wstring& name) const {
    const auto bytes = readBytes(acdPath);
    if (!bytes) return false;
    const auto archive = vfs::AcdArchive::parse(*bytes);
    if (!archive || !keyRegistered(*archive)) return false;
    for (const vfs::AcdEntry& e : archive->entries())
        if (ksDecodeUtf8(e.name) == name) return true;
    return false;
}

void FolderEncrypter::check(const wstring& acdPath, const wstring& name, const wstring& realFile) const {
    std::printf("Checking encryption on data file: %s file:%s agains:%s\n", narrow(acdPath).c_str(), narrow(name).c_str(),
                narrow(realFile).c_str());
    const wstring real = Path::readAllText(realFile);
    if (!fileExists(acdPath, name)) {
        std::printf("FILE DOES NOT EXISTS IN DATA\n");
        return;
    }
    const wstring enc = ksDecodeUtf8(decryptFile(acdPath, name));
    if (real == enc) {
        std::printf("ok\n");
        return;
    }
    std::printf("CHECK FAILED. Size real: %d  encrypted:%d\n", static_cast<int>(real.size()), static_cast<int>(enc.size()));
    if (real.empty()) return;
    // Two counters (0x14023bc00..): k walks both strings one code unit per
    // pass; i is what is printed and compared against the sizes, and jumps
    // past a reported window — so after the first difference k and i part.
    std::size_t k = 0;
    int i = 0;
    while (static_cast<std::size_t>(i) < enc.size()) {
        if (real[k] != enc[k]) {
            std::printf("DIFFERENCE AT:%d\n", i);
            const int lo = i - 10 < 1 ? 0 : i - 10;
            const int m = static_cast<int>(std::min(real.size(), enc.size()));
            const int hi = i + 10 <= m ? i + 10 : m;
            std::printf("REAL:\n%s\n", narrow(real.substr(static_cast<std::size_t>(lo), static_cast<std::size_t>(hi - lo))).c_str());
            std::printf("ENCR:\n%s\n", narrow(enc.substr(static_cast<std::size_t>(lo), static_cast<std::size_t>(hi - lo))).c_str());
            i = hi;
        }
        i = i + 1;
        k = k + 1;
        if (real.size() <= static_cast<std::size_t>(i)) break;
    }
}

} // namespace oac::ks
