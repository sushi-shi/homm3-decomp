// The translation section and original fingerprints of a map or campaign.
#ifndef HOMM3_MAP_TEXT_MAP_FILE_H
#define HOMM3_MAP_TEXT_MAP_FILE_H

#include <map>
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
    // Translation catalogs identify a text by the bytes on disk. Look the
    // entry up by its UTF-8 fingerprint after importing the map.
    std::map<TMark, TMark> originals;
    void read(utf8::View path, utf8::View name);
    void readData(const std::string& data, utf8::View name);
    // The catalog describes the source bytes. Only the importer needs
    // the non-ASCII fields, and only while opening the file.
    i32 declaredPage = 0;
    struct Field {
        std::string bytes;
        bool sample;
    };
    std::vector<Field> fields;

private:
    void readSection(utf8::View name, std::string& plain);
    void collect(const std::string& plain);
};

}
}

#endif
