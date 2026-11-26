#pragma once

// FileChangeObserver (ksCommon, FileChangeObserver.obj; acs.pdb 0x30)
// (docs/functions/ksCommon.md "FileChangeObserver"). Users:
// CarBrakeLights, CarColliderManager, DigitalInstruments, DigitalPanels,
// Flames — what each does with hasChanged is theirs.

#include <cstdint>
#include <string>

namespace oac::ks {

class FileChangeObserver {
public:
    // FileChangeObserver(filename) (0x14023b400): an empty filename, then
    // observe(filename).
    explicit FileChangeObserver(const std::string& filename);
    // observe(filename) (0x14023b470): filename assigned; the file opened
    // (CreateFileW GENERIC_READ, no sharing, OPEN_EXISTING) up to 1001
    // times with Sleep(10) while the handle is 0 — but CreateFileW fails
    // with INVALID_HANDLE_VALUE, not 0, so the loop never retries; then
    // GetFileTime's last-write time into lastFileTime (left as it was when
    // the file does not open: the call fails on the invalid handle and the
    // stack slot's old bytes are stored — ours keeps the old value);
    // lastChanged = GetTickCount().
    void observe(const std::string& filename);
    // hasChanged() (0x14023b440): GetTickCount() − lastChanged > 2000
    // (unsigned) → lastChanged = now, true; else false. The file's time is
    // not compared: it says "two seconds have passed".
    bool hasChanged();
    // reset() (0x14023b530): the open-and-read of observe again, without
    // touching lastChanged.
    void reset();

    std::uint64_t lastFileTime = 0; // 0x0: _FILETIME (100 ns ticks); ours: the file's mtime in the platform's ticks
    std::string filename;           // 0x8
    std::uint32_t lastChanged = 0;  // 0x28: GetTickCount ms

private:
    void readFileTime();
};

} // namespace oac::ks
