// ks::INIReader against INIReader::parse's rules (docs/functions/ksCommon.md):
// sections anywhere in a line, a repeated section emptied, keys not trimmed,
// values right-trimmed, ';' comments, the first non-empty value winning, and
// the getters' conversions and error reports.

#include "check.h"
#include "kscommon/ini_reader.h"

#include <stdexcept>
#include <string>
#include <vector>

using oac::ks::INIReader;

namespace {
struct Recorder : oac::ks::IErrorHandler {
    std::vector<std::string> messages;
    void onError(const oac::ks::wstring& m) override { messages.push_back(oac::ks::narrow(m)); }
};
} // namespace

int main() {
    const char* text =
        "ignored=before any section\r\n"
        "[RACE]\r\n"
        "TRACK=magione\r\n"
        "MODEL= lotus_elise_sc \t\r\n"
        "CARS=1 ; a comment\r\n"
        "; WHOLE=line comment\r\n"
        "AFTER ; = semicolon first\r\n"
        "KEY =spaced key\r\n"
        "DUP=first\r\n"
        "DUP=second\r\n"
        "EMPTY=\r\n"
        "EMPTY=filled\r\n"
        "  junk [LIGHTING] junk\r\n"
        "SUN_ANGLE=-48\r\n"
        "[MODEL_0]\n"
        "POSITION=0, 1.5 ,-2\n"
        "BAD=1,2\n"
        "[REPEATED]\n"
        "A=1\n"
        "[REPEATED]\n"
        "B=2";
    Recorder rec;
    INIReader::errorHandler = &rec;
    INIReader ini = INIReader::fromText(text);
    ini.filename = u"race.ini";
    // The duplicate was reported while parsing (filename not set yet).
    bool sawDup = false;
    for (const auto& m : rec.messages) sawDup |= m.find("ERROR: MULTIPLE KEY FOUND IN FILE") != std::string::npos && m.find("[RACE] DUP") != std::string::npos;
    CHECK(sawDup);

    CHECK(!ini.hasSection(""));
    CHECK(ini.getString("RACE", "TRACK") == "magione");
    CHECK(ini.getString("RACE", "MODEL") == " lotus_elise_sc"); // leading space kept
    CHECK(ini.getString("RACE", "CARS") == "1");
    CHECK(ini.getInt("RACE", "CARS") == 1);
    CHECK(!ini.hasKey("RACE", "; WHOLE"));
    CHECK(!ini.hasKey("RACE", "AFTER "));
    CHECK(ini.hasKey("RACE", "KEY ") && !ini.hasKey("RACE", "KEY"));
    CHECK(ini.getString("RACE", "DUP") == "first");
    CHECK(ini.getString("RACE", "EMPTY") == "filled");
    CHECK(ini.hasSection("LIGHTING"));
    CHECK(ini.getFloat("LIGHTING", "SUN_ANGLE") == -48.0f);

    const auto pos = ini.getFloat3("MODEL_0", "POSITION");
    CHECK(pos.x == 0.0f && pos.y == 1.5f && pos.z == -2.0f);
    rec.messages.clear();
    const auto bad = ini.getFloat3("MODEL_0", "BAD");
    CHECK(bad.x == 0.0f && bad.y == 0.0f && bad.z == 0.0f);
    CHECK(rec.messages.size() == 1 && rec.messages[0] == "INIReader: race.ini > NOT_3_ELEMENTS: [MODEL_0] BAD");

    CHECK(!ini.hasKey("REPEATED", "A") && ini.getString("REPEATED", "B") == "2");

    rec.messages.clear();
    CHECK(ini.getString("RACE", "NOPE").empty());
    CHECK(rec.messages.size() == 1 && rec.messages[0] == "INIReader: race.ini > KEY_NOT_FOUND: [RACE] NOPE");
    CHECK(ini.getInt("RACE", "NOPE") == 0);
    bool threw = false;
    try {
        ini.getInt("RACE", "TRACK");
    } catch (const std::invalid_argument&) {
        threw = true;
    }
    CHECK(threw);
    INIReader::errorHandler = nullptr;
    return CHECK_RESULT();
}
