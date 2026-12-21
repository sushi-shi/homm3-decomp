#ifndef HOMM3_MAPDIMENSIONS_H
#define HOMM3_MAPDIMENSIONS_H

#include "mapformat.h"

class TAbstractFile;

// A square map with one or two levels. Files store an underground flag,
// while the setup message carries a level count. Neither encoding is
// used to size a buffer until the whole pair has been read.
class TMapDimensions {
    int m_side;
    int m_levels;

public:
    // The initial random map selection is a medium map with underground.
    TMapDimensions() : m_side(MAP_DIMENSION_MEDIUM), m_levels(2) {}

    static bool parse(int side, int levels, TMapDimensions& result);
    static bool read(TAbstractFile* file, TMapDimensions& result);
    bool write(TAbstractFile* file) const;

    void selectSize(EMapDimension size) { m_side = size; }
    void toggleUnderground() { m_levels = 3 - m_levels; }

    int side() const { return m_side; }
    int levels() const { return m_levels; }
    int cellsPerLevel() const { return m_side * m_side; }
    int cellCount() const { return levels() * cellsPerLevel(); }

    // Rows run west to east, with the underground after the surface.
    // The caller supplies a point on the map.
    int index(int x, int y, int z) const
    {
        return x + y * m_side + z * cellsPerLevel();
    }
};

#endif
