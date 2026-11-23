// ai_spline_info — a track's AI spline (`*.ai`) read with physics/ai_spline.h:
// version, points, payloads, lap time and the spline's length as
// computeSplineLength gives it (the original prints the best-lap spline's
// as "TRACK LENGTH: %f" in log.txt).
//
//   ai_spline_info <file.ai>
//   ai_spline_info --all <content/tracks>   every .ai under the folder

#include "physics/ai_spline.h"

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace {

bool one(const fs::path& p, bool quiet) {
    oac::physics::AISpline s;
    std::FILE* saved = nullptr;
    if (quiet) saved = std::freopen("/dev/null", "w", stdout); // the loader's own lines
    const bool ok = s.loadFast(p, p.string());
    if (quiet && saved) std::freopen("/dev/tty", "w", stdout);
    std::error_code ec;
    const auto size = static_cast<std::size_t>(fs::file_size(p, ec));
    std::fprintf(stderr, "%s: version %d, %u points, %zu payloads, lap %u ms, length %f, grid %zu columns, read %zu of %zu bytes%s\n",
                 p.string().c_str(), s.version, s.spline.pointsCount(), s.payloads.size(), s.lapTime,
                 static_cast<double>(s.spline.length()), s.spline.grid.size(), s.bytesRead, size,
                 ok ? "" : " (data ended early)");
    return ok;
}

} // namespace

int main(int argc, char** argv) {
    if (argc == 3 && std::strcmp(argv[1], "--all") == 0) {
        std::vector<fs::path> files;
        for (const auto& e : fs::recursive_directory_iterator(argv[2]))
            if (e.is_regular_file() && e.path().extension() == ".ai") files.push_back(e.path());
        std::sort(files.begin(), files.end());
        int bad = 0;
        for (const auto& f : files) bad += one(f, true) ? 0 : 1;
        std::fprintf(stderr, "%zu files, %d ended early\n", files.size(), bad);
        return bad == 0 ? 0 : 1;
    }
    if (argc != 2) {
        std::fprintf(stderr, "usage: ai_spline_info <file.ai> | ai_spline_info --all <content/tracks>\n");
        return 2;
    }
    return one(argv[1], false) ? 0 : 1;
}
