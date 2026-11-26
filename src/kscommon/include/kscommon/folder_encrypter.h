#pragma once

// FolderEncrypter (ksCommon, FolderEncrypter.obj): data.acd
// (docs/functions/ksCommon.md "FolderEncrypter"). The archive's format and
// its decoding are vfs::AcdArchive's (one port of decryptFile's rules,
// checked on all 178 archives by acd_list); this is the class around it,
// reading the file at each call as the original does.

#include "kscommon/string_utility.h"

#include <vector>

namespace oac::ks {

class FolderEncrypter {
public:
    // keys (static std::vector<unsigned int>, 0x14155a5c8): the key ids a
    // -1111 header may name; SteamInit (0x1401a7950) pushes the installed
    // DLCs' (vfs/dlc.h).
    static std::vector<unsigned int> keys;

    // decryptFile(acdPath, name) (0x14023bdd0): the entry's bytes; an
    // archive whose header key is not in `keys` → an empty vector; no
    // archive or no entry of that name → the UTF-8 of L"NOT FOUND".
    std::vector<char> decryptFile(const wstring& acdPath, const wstring& name) const;
    // fileExists(acdPath, name) (0x14023c390): the archive opens, its header
    // key (if any) is in `keys`, and an entry's decoded name equals `name`
    // exactly. A header key not in `keys` → false.
    bool fileExists(const wstring& acdPath, const wstring& name) const;
    // check(acdPath, name, realFile) (0x14023ba90): prints "Checking
    // encryption on data file: %S file:%S agains:%S\n", reads realFile
    // (Path::readAllText) and, when the entry exists, compares it with the
    // decoded entry: equal → "ok\n"; else "CHECK FAILED. Size real: %d
    // encrypted:%d\n" and, at each differing code unit i (stepping on past
    // a reported window), "DIFFERENCE AT:%d\n" with the ±10 windows of both
    // ("REAL:\n%S\n", "ENCR:\n%S\n"). A developer's tool: no caller in a
    // session.
    void check(const wstring& acdPath, const wstring& name, const wstring& realFile) const;
};

} // namespace oac::ks
