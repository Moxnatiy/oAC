#include "kscommon/file_change_observer.h"

#include <chrono>
#include <filesystem>

namespace oac::ks {

namespace {
// GetTickCount's stand-in: milliseconds, 32 bits.
std::uint32_t tickCount() {
    using namespace std::chrono;
    return static_cast<std::uint32_t>(duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count());
}
} // namespace

FileChangeObserver::FileChangeObserver(const std::string& name) { observe(name); }

void FileChangeObserver::readFileTime() {
    std::error_code ec;
    const auto t = std::filesystem::last_write_time(filename, ec);
    if (!ec) lastFileTime = static_cast<std::uint64_t>(t.time_since_epoch().count());
}

void FileChangeObserver::observe(const std::string& name) {
    filename = name;
    readFileTime();
    lastChanged = tickCount();
}

bool FileChangeObserver::hasChanged() {
    const std::uint32_t now = tickCount();
    if (now - lastChanged > 2000u) {
        lastChanged = now;
        return true;
    }
    return false;
}

void FileChangeObserver::reset() { readFileTime(); }

} // namespace oac::ks
