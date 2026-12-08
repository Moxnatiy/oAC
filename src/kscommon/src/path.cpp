#include "kscommon/path.h"

#include "core/paths.h"
#include "kscommon/folder_encrypter.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>

namespace oac::ks::Path {

namespace fs = std::filesystem;

std::string platformPath(const wstring& p) {
    // The original's paths are Windows paths: a backslash separates as '/'
    // does (JsonOutputFile::writeOutputFile's race_out.json path). Windows
    // takes '/' too, so every backslash becomes '/'.
    wstring q = p;
    std::replace(q.begin(), q.end(), u'\\', u'/');
    return narrow(q);
}

void createFolder(const wstring& p) {
    std::error_code ec;
    fs::create_directory(platformPath(p), ec);
}

void deleteFile(const wstring& p) {
    std::error_code ec;
    fs::remove(platformPath(p), ec);
}

bool doesFilenameContainsIllegalChar(const wstring& name) {
    static const char16_t kIllegal[] = u"\\/:?\"<>|*%$";
    const std::u16string_view illegal(kIllegal, 11);
    for (const char16_t c : name)
        if (illegal.find(c) != std::u16string_view::npos) return true;
    return false;
}

bool fileExists(const wstring& p, bool ignoreAcd) {
    const wstring q = getPlatformSpecificPath(p);
    if (!ignoreAcd) {
        const FolderEncrypter fe;
        if (fe.fileExists(getPath(q) + u".acd", getFileName(q))) return true;
    }
    std::ifstream in(platformPath(q));
    return static_cast<bool>(in);
}

bool folderExists(const wstring& p) {
    std::error_code ec;
    return fs::is_directory(platformPath(p), ec);
}

wstring getDocumentPath() { return widen(core::documentsPath().string()); }

wstring getFileName(const wstring& p) {
    // find_last_of(L"/\\") truncated to int (MOV ECX,EAX at 0x140230932).
    const int i = static_cast<int>(p.find_last_of(u"/\\"));
    if (i == -1) return p;
    return p.substr(static_cast<std::size_t>(i + 1), p.size() - static_cast<std::size_t>(i) - 1);
}

wstring getFileNameWithoutExtension(const wstring& p) {
    const wstring n = getFileName(p);
    const std::size_t dot = n.find_last_of(u'.');
    if (dot == wstring::npos) return n;
    return n.substr(0, static_cast<std::size_t>(static_cast<int>(dot)));
}

namespace {

// _wfindfirst's wildcard on a name: '*' any run, '?' one code unit (the
// DOS rules beyond these — "*.*" matching names without a dot — are Win32's;
// "*.*" is what every caller passes, matched here as "anything").
bool wildcard(std::u16string_view pat, std::u16string_view name) {
    if (pat == u"*.*" || pat == u"*") return true;
    std::size_t p = 0, n = 0, star = std::u16string_view::npos, mark = 0;
    while (n < name.size()) {
        if (p < pat.size() && (pat[p] == u'?' || pat[p] == name[n])) {
            ++p;
            ++n;
        } else if (p < pat.size() && pat[p] == u'*') {
            star = p++;
            mark = n;
        } else if (star != std::u16string_view::npos) {
            p = star + 1;
            n = ++mark;
        } else {
            return false;
        }
    }
    while (p < pat.size() && pat[p] == u'*') ++p;
    return p == pat.size();
}

std::vector<wstring> find(const wstring& pattern, bool folders) {
    std::vector<wstring> out;
    const wstring dir = getPath(pattern);
    const wstring pat = getFileName(pattern);
    std::error_code ec;
    fs::directory_iterator it(platformPath(dir == pattern ? wstring(u".") : dir), ec);
    if (ec) return out;
    for (const auto& e : it) {
        const wstring name = widen(e.path().filename().string());
        if (!wildcard(pat, name)) continue;
        std::error_code ec2;
        const bool isDir = e.is_directory(ec2);
        if (isDir != folders) continue;
        if (folders && (name == u"." || name == u"..")) continue;
        out.push_back(name);
    }
    std::sort(out.begin(), out.end());
    return out;
}

} // namespace

std::vector<wstring> getFiles(const wstring& pattern) { return find(pattern, false); }

std::vector<wstring> getFolders(const wstring& pattern) { return find(pattern, true); }

std::uint64_t getLastModificationTime(const wstring& p) {
    std::error_code ec;
    const auto t = fs::last_write_time(platformPath(p), ec);
    if (ec) return 0;
    // FILETIME: 100 ns ticks since 1601-01-01 (11644473600 s before 1970).
    const auto sys = std::chrono::file_clock::to_sys(t);
    const auto ns100 = std::chrono::duration_cast<std::chrono::duration<std::int64_t, std::ratio<1, 10000000>>>(sys.time_since_epoch());
    return static_cast<std::uint64_t>(ns100.count() + 116444736000000000LL);
}

wstring getPath(const wstring& p) {
    const int i = static_cast<int>(p.find_last_of(u"/\\"));
    if (i == -1) return p;
    return p.substr(0, static_cast<std::size_t>(i));
}

wstring getPlatformSpecificPath(const wstring& p) { return p; }

wstring readAllText(const wstring& p) {
    std::ifstream in(platformPath(getPlatformSpecificPath(p)), std::ios::binary);
    if (!in) return {};
    const std::string bytes{std::istreambuf_iterator<char>(in), {}};
    // The stream's codecvt_utf8<wchar_t> stops where ksDecodeUtf8 stops.
    return ksDecodeUtf8(bytes);
}

} // namespace oac::ks::Path
