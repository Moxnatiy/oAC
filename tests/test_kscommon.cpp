// ksCommon (src/kscommon) on cases whose original results were measured by
// the oracle (tools/kscommon_cmp against acs.exe's own functions in the
// bottle, docs/functions/ksCommon.md "Measured"): the rules that differ
// from what a C99 library or a first reading would give.

#include "check.h"

#include "core/crt_wcstod.h"
#include "kscommon/ini_reader.h"
#include "kscommon/json_writer.h"
#include "kscommon/md5_checksum.h"
#include "kscommon/path.h"
#include "kscommon/pid_controller.h"
#include "kscommon/speed.h"
#include "kscommon/string_utility.h"

#include <cmath>
#include <cstring>

using namespace oac;

namespace {
float bitsToFloat(std::uint32_t u) {
    float f;
    std::memcpy(&f, &u, 4);
    return f;
}
struct Recorder : ks::IErrorHandler {
    ks::wstring last;
    void onError(const ks::wstring& m) override { last = m; }
};
} // namespace

int main() {
    // jsonwriter::Value(float): msvcr120's "%g" — ties away from zero, a
    // three-digit exponent, MSVC's infinity and NaN spellings.
    using ks::jsonwriter::Value;
    CHECK(Value(0.001953125f).valueStr == u"0.00195313");
    CHECK(Value(816510.5f).valueStr == u"816511");
    CHECK(Value(-58714.25f).valueStr == u"-58714.3");
    CHECK(Value(1e6f).valueStr == u"1e+006");
    CHECK(Value(1.5e-7f).valueStr == u"1.5e-007");
    CHECK(Value(INFINITY).valueStr == u"1.#INF");
    CHECK(Value(-INFINITY).valueStr == u"-1.#INF");
    CHECK(Value(bitsToFloat(0x7fc00000u)).valueStr == u"1.#QNAN");
    CHECK(Value(bitsToFloat(0xffc00000u)).valueStr == u"-1.#IND");
    CHECK(Value(-0.0f).valueStr == u"-0");
    CHECK(Value(12).valueStr == u"12");

    // msvcr120's wcstod: no inf/nan/hex; ERANGE on overflow and on underflow
    // to zero, not on a subnormal.
    bool erange = false;
    const char* end = nullptr;
    const char* s1 = "4.9e-324";
    CHECK(core::crt::wcstod(s1, &end, erange) > 0.0 && !erange && end == s1 + 8);
    const char* s2 = "1e-400";
    CHECK(core::crt::wcstod(s2, &end, erange) == 0.0 && erange);
    const char* s3 = "inf";
    core::crt::wcstod(s3, &end, erange);
    CHECK(end == s3);
    const char* s4 = "0x1p3";
    CHECK(core::crt::wcstod(s4, &end, erange) == 0.0 && end == s4 + 1);
    const char* s5 = "2147483648";
    CHECK(core::crt::wcstol32(s5, &end, erange) == 2147483647 && erange);

    // INIReader: getVector3's third token and getVector4's fourth are the
    // rest of the value; getKeyes inserts the section it is asked about.
    ks::INIReader r = ks::INIReader::fromText(u"[S]\nV3=1,2,3,4\nV4=1,2,3,4,5\nA=  2.5 \t\r\n[T]\nX=\n");
    const core::vec3f v3 = r.getFloat3(u"S", u"V3");
    CHECK(v3.x == 1.0f && v3.y == 2.0f && v3.z == 3.0f);
    const core::vec4f v4 = r.getFloat4(u"S", u"V4");
    CHECK(v4.x == 1.0f && v4.w == 4.0f);
    CHECK(r.getString(u"S", u"A") == u"  2.5"); // trailing " \t\r" only
    CHECK(r.getFloat(u"S", u"A") == 2.5f);
    CHECK(r.getFloat(u"T", u"X") == 0.0f);
    CHECK(!r.hasSection(u"U"));
    std::vector<ks::wstring> keys;
    r.getKeyes(u"U", keys);
    CHECK(keys.empty() && r.hasSection(u"U"));
    Recorder rec;
    ks::INIReader::errorHandler = &rec;
    r.filename = u"f.ini";
    CHECK(r.getString(u"S", u"NONE").empty());
    CHECK(rec.last == u"INIReader: f.ini > KEY_NOT_FOUND: [S] NONE");
    ks::INIReader::errorHandler = nullptr;

    // Strings: string2wstring sign-extends; ksSplitString drops empty
    // tokens; ksTrim; Path's int-truncated find_last_of.
    CHECK(ks::string2wstring("\xe9") == ks::wstring(1, char16_t(0xffe9)));
    CHECK(ks::wstring2string(u"€") == std::string(1, '\xac'));
    CHECK((ks::ksSplitString(u"a,,b,", u",") == std::vector<ks::wstring>{u"a", u"b"}));
    CHECK(ks::ksTrim(u" \t a b\v\f\r\n") == u"a b");
    CHECK(ks::Path::getFileName(u"a/b\\c.ini") == u"c.ini");
    CHECK(ks::Path::getPath(u"a/b\\c.ini") == u"a/b");
    CHECK(ks::Path::getFileNameWithoutExtension(u"a/b.c.ini") == u"b.c");
    CHECK(ks::Path::getPath(u"noslash") == u"noslash");

    // MD5 (RFC 1321's test vectors; the oracle's 400 random inputs agree).
    CHECK(ks::md5(std::vector<char>{}).hexRepresentation == u"d41d8cd98f00b204e9800998ecf8427e");
    CHECK(ks::md5(std::vector<char>{'a', 'b', 'c'}).hexRepresentation == u"900150983cd24fb0d6963f7d28e17f72");

    // PIDController: a non-finite error, output or integral resets both
    // state fields and returns 0.
    ks::PIDController pid;
    pid.setPID(1.0f, 0.5f, 0.25f);
    CHECK(pid.eval(2.0f, 1.0f, 0.1f) == 1.0f * 1.0f + 0.1f * 0.5f + (1.0f / 0.1f) * 0.25f);
    CHECK(pid.eval(2.0f, 1.0f, 0.0f) == 0.0f && pid.integral == 0.0f && pid.currentError == 0.0f);

    // Speed.
    CHECK(ks::Speed::fromKMH(36.0f).value == 36.0f * 0.277777791f);
    CHECK(ks::Speed(10.0f).kmh() == 10.0f * 3.5999999f);
    return CHECK_RESULT();
}
