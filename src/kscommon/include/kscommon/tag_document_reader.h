#pragma once

// TagDocumentReader.obj (ksCommon): a text file cut into "[TAG]" blocks
// (docs/functions/ksCommon.md "TagDocumentReader"). Users: ACHelp, the
// setup help and the tutorial (their static initialisers).

#include "kscommon/string_utility.h"

#include <map>

namespace oac::ks {

// TagDocumentText (acs.pdb 0x28).
struct TagDocumentText {
    wstring text;                 // 0x0
    unsigned int linesCount = 0;  // 0x20
};

class TagDocumentReader {
public:
    TagDocumentReader() = default; // 0x14044db90; ~TagDocumentReader 0x14044dbc0: the map erased (implicit)
    // TagDocumentReader(file) (0x14044daf0): load(file).
    explicit TagDocumentReader(const wstring& file) { load(file); }
    // load(file) (0x14044e030): Path::fileExists(file, false) false →
    // "TagDocumentReader:: couldn't load %S\n". Else a wifstream (UTF-8)
    // over the file; the map cleared; tag = getline. While the stream is
    // not at eof: line = getline, appended + endl to a wstringstream;
    // count = 0; then while not eof: line[0] == '[' → stop; line = getline;
    // line[0] ≠ '[' → appended + endl, count + 1. document[tag.substr(1,
    // size − 2)] = {text, count}; a non-empty line starting with '[' is the
    // next tag. The first line after a tag is taken without the '[' test
    // and not counted.
    void load(const wstring& file);
    // getText(name) (0x14044df90, name by value): document[name] — a
    // missing name is inserted empty.
    TagDocumentText getText(const wstring& name);

    std::map<wstring, TagDocumentText> document; // 0x0
};

} // namespace oac::ks
