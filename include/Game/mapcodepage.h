// What the file of a map or a campaign says about its texts: the translations
// it has with it, and the code page that they are written in
// (docs/map-texts.md). The game and both editors ask here.
#ifndef HOMM3_MAPCODEPAGE_H
#define HOMM3_MAPCODEPAGE_H

#include <set>
#include <string>
#include <vector>

#include "fixed_ints.h"

namespace language {

// How the letters of a map are known.
enum EMapCodePage {
    MAP_CODE_PAGE_NONE,         // it has none above 0x7f
    MAP_CODE_PAGE_NAMED,        // by the map, or by its catalog in the language pack
    MAP_CODE_PAGE_CHOSEN,       // by the player
    MAP_CODE_PAGE_DETECTED,
    MAP_CODE_PAGE_UNKNOWN       // taken as the selected language's
};

// The page of a file that no language pack has a catalog for, or 0 if nothing
// tells it. name is the end of path.
i32 CodePageOfFile(const std::string& path, const std::string& name);

namespace maptext {

typedef u64 TMark;

// 64-bit FNV-1a, as tools/map_text.py has it.
TMark markOf(const char* text, u32 length);

// The player's choices of a code page, by the names of the files.
extern const char* const kChoicesKey;

std::string lowerCase(const std::string& text);
bool startsWith(const std::string& text, const char* beginning);
// A character as the selected language's texts hold it or, where its fonts do
// not draw it, as a letter of another page that an installed language draws
// (charset.h). Nothing where none does.
std::string bytesOf(u32 character);
bool readWhole(const std::string& path, std::string& data);
// Changes when the file does.
std::string stampOf(const std::string& path);
// A line of a .lang text: map<TAB>en<TAB>1252, the language of the map's own
// texts and their code page. False if it has no page that the game knows.
bool readMapLine(const std::string& line, std::string& language, i32& codePage);

struct TMapFile {
    std::string path;
    std::string besidePath;     // NAME.lang
    std::string stamp;          // of both
    bool there;
    std::string section;        // of the file, a .lang text
    std::string beside;         // the text of NAME.lang
    std::set<TMark> originals;  // all that may be a text of the map
    i32 detected;               // the code page, 0 for unknown
    std::string why;
    bool plainLetters;          // no text has a byte above 0x7f
    i32 chosen;                 // by the player

    TMapFile() : there(false), detected(0), plainLetters(true), chosen(0) {}

    // name is the end of path.
    void read(const std::string& path, const std::string& name);
    // Its page, 0 if it needs none: the one that a catalog names, unless that
    // is 0, or otherwise if nothing tells.
    i32 codePage(i32 named, i32 otherwise, EMapCodePage& source) const;

private:
    void readSection(const std::string& name, std::string& plain);
    void collect(const std::string& plain, std::vector<std::string>& foreign);
};

}
}

#endif
