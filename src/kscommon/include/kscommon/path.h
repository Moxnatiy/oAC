#pragma once

// Path (ksCommon, Path.obj): the engine's file-system helpers, all static
// (docs/functions/ksCommon.md "Path"). Paths are the original's wstrings;
// the platform's calls (Win32 / the CRT's _wfind*) have std::filesystem
// stand-ins on ours, named at each function.

#include "kscommon/string_utility.h"

#include <cstdint>
#include <vector>

namespace oac::ks::Path {

// createFolder(p) (0x1402304b0): GetFileAttributesW (an existing folder:
// nothing — the test's result is not used), then CreateDirectoryW(p) —
// one level, failures ignored.
void createFolder(const wstring& p);
// deleteFile(p) (0x140230500): DeleteFileW(p), result ignored.
void deleteFile(const wstring& p);
// doesFilenameContainsIllegalChar(name) (0x140230520): any code unit of
// name in L"\\/:?\"<>|*%$".
bool doesFilenameContainsIllegalChar(const wstring& name);
// fileExists(p, ignoreAcd) (0x1402305e0): q = getPlatformSpecificPath(p);
// unless ignoreAcd, FolderEncrypter::fileExists(getPath(q) + L".acd",
// getFileName(q)) → true; else whether a std::ifstream (narrow, opened
// with the wide path, mode in) opens q.
bool fileExists(const wstring& p, bool ignoreAcd);
// folderExists(p) (0x140230860): GetFileAttributesW(p) is not
// INVALID_FILE_ATTRIBUTES and has FILE_ATTRIBUTE_DIRECTORY (0x10).
bool folderExists(const wstring& p);
// getDocumentPath() (0x140230890): SHGetFolderPathW(CSIDL_PERSONAL 5) into
// 260 wchar_t, as a wstring. Ours: core::documentsPath().
wstring getDocumentPath();
// getFileName(p) (0x140230910): i = (int)find_last_of(L"/\\"); −1 → p;
// else substr(i + 1, size − i − 1).
wstring getFileName(const wstring& p);
// getFileNameWithoutExtension(p) (0x1402309b0): n = getFileName(p); the
// last '.' in it (searched from the end): found → n.substr(0, i); none →
// n.
wstring getFileNameWithoutExtension(const wstring& p);
// getFiles(pattern) (0x140230b00): _wfindfirst64i32(pattern) and
// _wfindnext64i32; every entry without _A_SUBDIR (attrib & 0x10), in the
// find's order. Ours: the pattern's folder listed, the last component
// matched as a wildcard (* and ?), sorted by name (NTFS's order; Wine's is
// not measured).
std::vector<wstring> getFiles(const wstring& pattern);
// getFolders(pattern) (0x140231260): the same with _A_SUBDIR set, "." and
// ".." skipped by name (acs.md, RaceManager::getModelSkins).
std::vector<wstring> getFolders(const wstring& pattern);
// getLastModificationTime(p) (0x140231b40): CreateFileW(GENERIC_READ, no
// sharing, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL), GetFileTime's
// last-write FILETIME as a 64-bit value (100 ns since 1601), handle closed
// (an invalid one too). Ours: the file's mtime converted to FILETIME
// ticks; 0 when it cannot be read (the original's is the stack's old
// bytes).
std::uint64_t getLastModificationTime(const wstring& p);
// getPath(p) (0x140231bc0): i = (int)find_last_of(L"/\\"); −1 → p; else
// substr(0, i).
wstring getPath(const wstring& p);
// getPlatformSpecificPath(p) (0x140231c50): p itself.
wstring getPlatformSpecificPath(const wstring& p);
// readAllText(p) (0x140231c90): a wifstream on getPlatformSpecificPath(p)
// (mode in), imbued with codecvt_utf8<wchar_t> when it opened, rdbuf()
// into a wstringstream, str(); a file that does not open → L"".
wstring readAllText(const wstring& p);

// Ours: the platform path of a ks::wstring (its UTF-8), every
// backslash turned into '/'.
std::string platformPath(const wstring& p);

// Ours: the engine's UTF-8 side — each widens (ksDecodeUtf8), calls the
// function above and narrows back. No rule of its own.
inline std::string getPath(std::string_view p) { return narrow(getPath(widen(p))); }
inline std::string getFileName(std::string_view p) { return narrow(getFileName(widen(p))); }
inline std::string getFileNameWithoutExtension(std::string_view p) {
    return narrow(getFileNameWithoutExtension(widen(p)));
}
inline bool fileExists(std::string_view p, bool ignoreAcd) { return fileExists(widen(p), ignoreAcd); }

} // namespace oac::ks::Path
