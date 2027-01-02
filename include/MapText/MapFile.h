// The translation section and original fingerprints of a map or campaign.
#ifndef HOMM3_MAP_TEXT_MAP_FILE_H
#define HOMM3_MAP_TEXT_MAP_FILE_H

#include <set>
#include <string>
#include <vector>

#include "Platform/Utf8.h"

namespace language {

namespace maptext {

typedef u64 TMark;

// 64-bit FNV-1a, as tools/map_text.py has it.
TMark markOf(const char* text, u32 length);

inline TMark markOf(utf8::View text) { return markOf(text.c_str(), text.size()); }
bool readCatalog(utf8::View path, utf8::Text& data);
// Changes when the file does.
std::string stampOf(utf8::View path);
// The language of the original recorded in a .lang catalog.
bool readMapLine(const utf8::Text& line, utf8::Text& language);

struct TMapFile {
    utf8::Text path;
    utf8::Text besidePath;     // NAME.lang
    std::string stamp;          // of both
    bool there = false;
    utf8::Text section;        // of the file, a .lang text
    utf8::Text beside;         // the text of NAME.lang
    // A translated entry still belongs to this map if its source mark is present.
    std::set<TMark> originals;
    void read(utf8::View path, utf8::View name);
    void readData(const std::string& data, utf8::View name);
    i32 declaredPage = 0;
    // Candidates for the importer's encoding detection. A catalog lookup
    // needs just the set of original marks, even when loading a saved game.
    std::vector<std::string> samples;

private:
    void readSection(utf8::View name, std::string& plain);
    void collect(const std::string& plain);
};

}
}

#endif
