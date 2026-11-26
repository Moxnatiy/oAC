#include "kscommon/tag_document_reader.h"

#include "kscommon/path.h"

#include <cstdio>

namespace oac::ks {

namespace {

// A wistream over decoded text: getline(…, L'\n') and its eof bit (set when
// a getline reaches the end of the text, whether or not it read a line).
struct Lines {
    wstring text;
    std::size_t pos = 0;
    bool eof = false;
    wstring getline() {
        if (pos >= text.size()) {
            eof = true;
            return {};
        }
        const std::size_t nl = text.find(u'\n', pos);
        if (nl == wstring::npos) {
            wstring l = text.substr(pos);
            pos = text.size();
            eof = true;
            return l;
        }
        wstring l = text.substr(pos, nl - pos);
        pos = nl + 1;
        return l;
    }
};

} // namespace

void TagDocumentReader::load(const wstring& file) {
    if (!Path::fileExists(file, false)) {
        std::printf("TagDocumentReader:: couldn't load %s\n", narrow(file).c_str());
        return;
    }
    Lines in{Path::readAllText(file)};
    document.clear();
    wstring tag = in.getline();
    while (!in.eof) {
        wstring ss;
        wstring line = in.getline();
        ss += line + u"\n";
        unsigned int count = 0;
        while (!in.eof) {
            if (!line.empty() && line[0] == u'[') break;
            line = in.getline();
            if (line.empty() || line[0] != u'[') {
                ss += line + u"\n";
                ++count;
            }
        }
        // tag.substr(1, size − 2): "[NAME]" → "NAME" (a "\r" ending keeps
        // the "]").
        const std::size_t n = tag.size() >= 2 ? tag.size() - 2 : 0;
        TagDocumentText& t = document[tag.size() >= 1 ? tag.substr(1, n) : wstring()];
        t.text = ss;
        t.linesCount = count;
        if (!line.empty() && line[0] == u'[') tag = line;
    }
}

TagDocumentText TagDocumentReader::getText(const wstring& name) { return document[name]; }

} // namespace oac::ks
