#ifndef HOMM3_TEXT_IMPORT_MAP_H
#define HOMM3_TEXT_IMPORT_MAP_H

#include "Platform/Utf8.h"

namespace language::maptext {
struct TMapFile;
}

namespace textimport {

struct MapSettings;

// Only map and campaign readers carry an importer. A declaration or
// player choice applies to every field in the file.
class Map {
public:
    Map() = default;
    explicit Map(const utf8::Text& filename);
    static Map fromData(const std::string& data);
    Map(language::maptext::TMapFile& file, utf8::View name, const MapSettings* settings = nullptr);

    utf8::Text decode(std::string bytes) const;
    utf8::Text label() const;
    void selectNext(utf8::View name, MapSettings& settings) const;

private:
    enum class Source { None, Named, Chosen, Detected, Unknown };
    Source source = Source::None;
    i32 page = 0;
};

}

#endif
