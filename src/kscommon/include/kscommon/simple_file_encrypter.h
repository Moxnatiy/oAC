#pragma once

// SimpleFileEncrypter.obj (ksCommon) (docs/functions/ksCommon.md
// "SimpleFileEncrypter"). Caller: RaceManager::initOffline (0x14013aca2),
// its result through ksDecodeUtf8.

#include "kscommon/string_utility.h"

#include <vector>

namespace oac::ks {

class SimpleFileEncrypter {
public:
    // decryptFile(path, key) (0x14023b650, static): Path::fileExists(path,
    // false) false → "FILE NOT FOUND\n" and the UTF-8 of L"NOT FOUND". Else
    // an ifstream (binary): int nameLength, nameLength bytes (into 1024, no
    // check), int count, count × int32; byte i = (int32[i] & 0xff) −
    // (key[i % key.size()] & 0xff) (8-bit wrap). One entry, its name not
    // compared. A stream that does not open (fileExists true through an
    // archive) reads nothing: the counts stay 0 — ours, an empty vector.
    static std::vector<char> decryptFile(const wstring& path, const wstring& key);
};

} // namespace oac::ks
