// Text and translation metadata for map and campaign imports.
#ifndef HOMM3_TEXT_IMPORT_MAP_FILE_H
#define HOMM3_TEXT_IMPORT_MAP_FILE_H

#include <map>
#include <string>
#include <vector>

#include "fixed_ints.h"
#include "TextImport/Map.h"

namespace language {

namespace maptext {

typedef u64 TMark;

// 64-bit FNV-1a, as tools/map_text.py has it.
TMark markOf(const char* text, u32 length);

std::string lowerCase(const std::string& text);
bool startsWith(const std::string& text, const char* beginning);
bool readWhole(const std::string& path, std::string& data);
// Changes when the file does.
std::string stampOf(const std::string& path);
// The language of the original recorded in a .lang catalog.
bool readMapLine(const std::string& line, std::string& language);

struct TMapFile {
    std::string path;
    std::string besidePath;     // NAME.lang
    std::string stamp;          // of both
    bool there = false;
    std::string section;        // of the file, a .lang text
    std::string beside;         // the text of NAME.lang
    // Translation catalogs identify a text by the bytes on disk. Look the
    // entry up by its UTF-8 fingerprint after importing the map.
    std::map<TMark, TMark> originals;
    void read(const std::string& path, const std::string& name);
    void readData(const std::string& data, const std::string& name);
    std::string importLabel() const;
    void selectNext(const std::string& name) const;

private:
    friend class textimport::Map;
    i32 page = 0;
    i32 chosen = 0;
    enum class Source { None, Named, Chosen, Detected, Unknown };
    Source source = Source::None;
    void readSection(const std::string& name, std::string& plain);
    void collect(const std::string& plain, std::vector<std::string>& fields,
                 std::vector<std::string>& samples);
};

}
}

#endif
