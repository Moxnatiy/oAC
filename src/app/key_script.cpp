#include "key_script.h"

#include <fstream>
#include <sstream>

namespace oac::app {

std::optional<KeyScript> KeyScript::load(const std::filesystem::path& file, std::string* error) {
    std::ifstream in(file);
    if (!in) {
        if (error) *error = "cannot open " + file.string();
        return std::nullopt;
    }
    KeyScript s;
    std::string line;
    int n = 0;
    while (std::getline(in, line)) {
        ++n;
        if (const auto h = line.find('#'); h != std::string::npos) line.resize(h);
        std::istringstream ls(line);
        KeyScriptEvent e;
        std::string what;
        if (!(ls >> e.ms)) continue; // blank
        ls >> what;
        bool ok = true;
        if (what == "down" || what == "up") {
            std::string v;
            ok = static_cast<bool>(ls >> v);
            if (ok) e.vk = static_cast<int>(std::strtol(v.c_str(), nullptr, 0));
            e.kind = what == "down" ? KeyScriptEvent::Kind::Down : KeyScriptEvent::Kind::Up;
        } else if (what == "click") {
            ok = static_cast<bool>(ls >> e.x >> e.y);
            e.kind = KeyScriptEvent::Kind::Click;
        } else if (what == "front") {
            e.kind = KeyScriptEvent::Kind::Front;
        } else {
            ok = false;
        }
        if (!ok) {
            if (error) *error = file.string() + ":" + std::to_string(n) + ": cannot parse";
            return std::nullopt;
        }
        s.events_.push_back(e);
    }
    return s;
}

std::vector<KeyScriptEvent> KeyScript::advance(double elapsedMs) {
    std::vector<KeyScriptEvent> out;
    while (next_ < events_.size() && events_[next_].ms <= elapsedMs) {
        const KeyScriptEvent& e = events_[next_++];
        if (e.kind == KeyScriptEvent::Kind::Down) held_.insert(e.vk);
        else if (e.kind == KeyScriptEvent::Kind::Up) held_.erase(e.vk);
        out.push_back(e);
    }
    return out;
}

} // namespace oac::app
