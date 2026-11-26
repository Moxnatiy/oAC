#pragma once

// MD5CheckSum.obj (ksCommon): RFC 1321's MD5 in the class layout acs.pdb
// gives (docs/functions/ksCommon.md "MD5"). Users: ACClient::getCarMD5,
// ACClient::handshakeTCP (the multiplayer's file checks).

#include "kscommon/string_utility.h"

#include <cstdint>
#include <vector>

namespace oac::ks {

class MD5CheckSum {
public:
    // The ctor (inlined into md5 at 0x14023a180): finalized false, count 0,
    // state 0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476.
    MD5CheckSum();
    // update(input, length) (0x14023b2c0): count += length · 8 (with the
    // carry into count[1], plus length >> 29); the buffer filled, each full
    // 64-byte block through transform.
    void update(const unsigned char* input, unsigned int length);
    // finalize() (0x140239f70): once — the bit count's 8 bytes, the padding
    // (0x80 then zeros) to 56 mod 64, the count, the state's bytes into
    // digest; buffer and count cleared; finalized.
    MD5CheckSum& finalize();
    // hexdigest() (0x14023a090): not finalized → L""; else the 16 digest
    // bytes as swprintf(L"%02x").
    wstring hexdigest() const;

    bool finalized = false;          // 0x0
    unsigned char buffer[64] = {};   // 0x1
    std::uint32_t count[2] = {};     // 0x44
    std::uint32_t state[4] = {};     // 0x4c
    unsigned char digest[16] = {};   // 0x5c

private:
    // transform(block) (0x14023aa10): the 64 rounds.
    void transform(const unsigned char block[64]);
};

// MD5Result (acs.pdb 0x30).
struct MD5Result {
    wstring hexRepresentation;       // 0x0
    unsigned char result[16] = {};   // 0x20
};

// md5(bytes) (0x14023a180): MD5CheckSum over the bytes (length (int)size),
// finalize; hexRepresentation = hexdigest, result = digest.
MD5Result md5(const std::vector<char>& bytes);
// md5(path) (0x14023a290): the file read whole (ifstream binary — mode
// 0x20 — seekg end, tellg, read), md5 of it; the 16 result bytes.
std::vector<unsigned char> md5(const wstring& path);
// md5Folder(folder) (0x14023a450): Path::getFiles(folder + L"*.*"), each
// file (folder + name, binary) appended to one buffer when it opens, md5
// of the whole; the 16 result bytes. `folder` must end with a separator.
std::vector<unsigned char> md5Folder(const wstring& folder);

} // namespace oac::ks
