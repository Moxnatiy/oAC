#include "kscommon/kssystem.h"

#include <cstdio>
#include <cstdlib>
#include <thread>

namespace oac::ks {

void ksGenerateCrash(const std::string& message) {
    std::printf("%s\n", message.c_str());
    std::fflush(nullptr);
    std::abort();
}

void ksGenerateCrash() {
    std::fflush(nullptr);
    std::abort();
}

int ksGetNumberOfProcessors() { return static_cast<int>(std::thread::hardware_concurrency()); }

std::string ksGetOSVersionString() {
    // The platform's version is not queried (no Win32 GetVersionExA): the
    // failure branch's "".
    return {};
}

void ksSetCurrentThreadAffinityMask(std::uint64_t) { std::printf("ERROR: SetThreadAffinityMask failed\n"); }

} // namespace oac::ks
