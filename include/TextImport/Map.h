#ifndef HOMM3_TEXT_IMPORT_MAP_H
#define HOMM3_TEXT_IMPORT_MAP_H

#include <string>
#include <utility>

#include "fixed_ints.h"

namespace textimport {

// One reader per input stream. Map and campaign fields are decoded on
// entry. Text from the game itself is already UTF-8.
class Map {
public:
    Map() = default;
    explicit Map(std::string path) : m_path(std::move(path)) {}
    static Map fromData(const std::string& data);
    std::string decode(std::string bytes) const;

private:
    std::string m_path;
    mutable i32 m_source = 0;
};

}

#endif
