// The ini reader against INIReader::parse's rules (docs/functions/ksCommon.md):
// sections anywhere in a line, a repeated section emptied, keys not trimmed,
// values right-trimmed, ';' comments, the first non-empty value winning, and
// the getters' conversions.

#include "check.h"
#include "config/ini.h"

using oac::config::Ini;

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
    const Ini ini = Ini::parse(text, "race.ini");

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

    const auto pos = ini.getVector3("MODEL_0", "POSITION");
    CHECK(pos && pos->x == 0.0f && pos->y == 1.5f && pos->z == -2.0f);
    CHECK(!ini.getVector3("MODEL_0", "BAD"));

    CHECK(!ini.hasKey("REPEATED", "A") && ini.getString("REPEATED", "B") == "2");

    CHECK(ini.getString("RACE", "NOPE").empty());
    CHECK(!ini.getInt("RACE", "TRACK"));
    bool sawDup = false, sawMissing = false;
    for (const auto& d : ini.diagnostics()) {
        sawDup |= d.message.rfind("ERROR: MULTIPLE KEY FOUND IN FILE race.ini [RACE] DUP", 0) == 0;
        sawMissing |= d.message == "KEY_NOT_FOUND: [RACE] NOPE";
    }
    CHECK(sawDup && sawMissing);
    return CHECK_RESULT();
}
