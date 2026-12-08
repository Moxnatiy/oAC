#include "kscommon/json_writer.h"

#include "kscommon/path.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>

namespace oac::ks::jsonwriter {

namespace {

// "%g" (precision 6) as msvcr120's printf in the bottle writes it, measured
// by the oracle (tools/kscommon_cmp, `jf`): the exact decimal expansion
// rounded at the sixth significant digit with ties away from zero
// (0.001953125 → "0.00195313", 816510.5 → "816511"; C99's printf rounds
// ties to even); %g's choice of fixed or exponent form and its trailing
// zeros removed; an exponent of at least three digits ("1e+006");
// infinities "1.#INF" / "-1.#INF", a quiet NaN "1.#QNAN" (with its sign).
std::string msvcG(double v) {
    constexpr int P = 6;
    // A NaN with the sign set is "-1.#IND" (0xffc00000, 0xffa00000,
    // 0xffffffff measured); without it "1.#QNAN" (0x7fc00000, 0x7fa00000,
    // 0x7fffffff).
    if (std::isnan(v)) return std::signbit(v) ? "-1.#IND" : "1.#QNAN";
    if (std::isinf(v)) return v < 0 ? "-1.#INF" : "1.#INF";
    const bool neg = std::signbit(v);
    if (v == 0.0) return neg ? "-0" : "0";
    // The exact digits: a float widened to double needs at most ~112
    // significant digits; 150 leaves the expansion exact.
    char buf[200];
    std::snprintf(buf, sizeof buf, "%.150e", std::fabs(v));
    std::string digits;
    const char* p = buf;
    for (; *p != 'e'; ++p)
        if (*p >= '0' && *p <= '9') digits.push_back(*p);
    int exp10 = std::atoi(p + 1);
    // Round at P digits, the first discarded digit ≥ 5 rounding up.
    std::string kept = digits.substr(0, P);
    if (digits[P] >= '5') {
        int k = P - 1;
        while (k >= 0 && kept[static_cast<std::size_t>(k)] == '9') kept[static_cast<std::size_t>(k--)] = '0';
        if (k < 0) {
            kept.insert(kept.begin(), '1');
            kept.pop_back();
            ++exp10;
        } else {
            ++kept[static_cast<std::size_t>(k)];
        }
    }
    std::string out = neg ? "-" : "";
    auto stripZeros = [](std::string s) {
        const std::size_t dot = s.find('.');
        if (dot == std::string::npos) return s;
        std::size_t end = s.size();
        while (end > dot + 1 && s[end - 1] == '0') --end;
        if (end == dot + 1) --end;
        return s.substr(0, end);
    };
    if (exp10 < -4 || exp10 >= P) {
        std::string m = kept.substr(0, 1) + "." + kept.substr(1);
        m = stripZeros(m);
        char e[16];
        std::snprintf(e, sizeof e, "e%c%03d", exp10 < 0 ? '-' : '+', exp10 < 0 ? -exp10 : exp10);
        return out + m + e;
    }
    std::string fixed;
    if (exp10 >= 0) {
        fixed = kept.substr(0, static_cast<std::size_t>(exp10) + 1) + "." + kept.substr(static_cast<std::size_t>(exp10) + 1);
    } else {
        fixed = "0." + std::string(static_cast<std::size_t>(-exp10 - 1), '0') + kept;
    }
    return out + stripZeros(fixed);
}

wstring tabs(unsigned n) { return wstring(n, u'\t'); }

} // namespace

void Value::Set(int v) {
    valueStr = string2wstring(std::to_string(v));
    type = VT_NUMBER;
}

void Value::Set(float v) {
    valueStr = string2wstring(msvcG(static_cast<double>(v)));
    type = VT_NUMBER;
}

Array::Array(const Array& o) : Node() {
    for (const Node* c : o.children) children.push_back(c->GetCopy());
}

Array::~Array() {
    for (Node*& c : children) {
        delete c;
        c = nullptr;
    }
}

Object::Object(const Object& o) : Node() {
    for (const auto& [name, c] : o.children) children.emplace_back(name, c->GetCopy());
}

void Object::Clear() {
    for (auto& [name, c] : children) {
        delete c;
        c = nullptr;
    }
    children.clear();
}

void Writer::writeNode(const Node& n, unsigned depth) {
    switch (n.GetType()) {
    case Node::Object_: writeObject(static_cast<const Object&>(n), depth); break;
    case Node::Array_: writeArray(static_cast<const Array&>(n), depth); break;
    case Node::Value_: writeValue(static_cast<const Value&>(n)); break;
    }
}

void Writer::writeObject(const Object& o, unsigned depth) {
    result += u"\n" + tabs(depth) + u"{\n";
    for (std::size_t i = 0; i < o.children.size(); ++i) {
        if (i != 0) result += u",\n";
        result += tabs(depth + 1) + u"\"" + o.children[i].first + u"\"" + u":" + u" ";
        writeNode(*o.children[i].second, depth + 1);
    }
    result += u"\n" + tabs(depth) + u"}";
}

void Writer::writeArray(const Array& a, unsigned depth) {
    result += u"[";
    for (std::size_t i = 0; i < a.children.size(); ++i) {
        if (i != 0) result += u", ";
        writeNode(*a.children[i], depth + 1);
    }
    result += u"]";
}

void Writer::writeValue(const Value& v) {
    if (v.Iswstring()) result += u"\"" + v.Towstring() + u"\"";
    else result += v.Towstring();
}

void FileWriter::Write(const Node& n) {
    Writer w(n);
    w.writeNode(n, 0);
    std::ofstream out(Path::platformPath(filename), std::ios::binary | std::ios::trunc);
    if (!out) return;
    // The wfstream is opened out|trunc without binary: the CRT's text mode
    // writes every '\n' as "\r\n" (measured: the original's race_out.json
    // begins 0d 0a 7b 0d 0a). Ours opens binary and does it here.
    const std::vector<char> bytes = ksEncodeUtf8(w.result);
    std::vector<char> text;
    text.reserve(bytes.size() + bytes.size() / 8);
    for (char c : bytes) {
        if (c == '\n') text.push_back('\r');
        text.push_back(c);
    }
    out.write(text.data(), static_cast<std::streamsize>(text.size()));
}

void FileWriter::WriteFile(const wstring& filename, const Node& n) {
    FileWriter f;
    f.filename = filename;
    f.Write(n);
}

} // namespace oac::ks::jsonwriter
