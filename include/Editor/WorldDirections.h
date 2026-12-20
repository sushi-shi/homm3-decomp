// The nine compass names of ArrayTxt.txt's cDirections group, and the part
// of the map a location lies in: the map's thirds across and down, north
// first, the centre last. The game names a quest's monster the same way
// (seerhut.cpp's type_monster_quest::update).
//
// Evidence: The file name is inferred: the image's last project object,
// after WitchHutPropsDlg.cpp; GOG only.
#ifndef HOMM3_EDITOR_WORLDDIRECTIONS_H
#define HOMM3_EDITOR_WORLDDIRECTIONS_H

#include "TilePoint.h"

enum TWorldDirection {
    eDirectionNorth = TILE_DIR_NORTH,
    eDirectionNorthEast = TILE_DIR_NORTHEAST,
    eDirectionEast = TILE_DIR_EAST,
    eDirectionSouthEast = TILE_DIR_SOUTHEAST,
    eDirectionSouth = TILE_DIR_SOUTH,
    eDirectionSouthWest = TILE_DIR_SOUTHWEST,
    eDirectionWest = TILE_DIR_WEST,
    eDirectionNorthWest = TILE_DIR_NORTHWEST,
    eDirectionCentre = kNumDirs,
    kNumWorldDirections
};

extern const char** akWorldDirectionNames;

void InitializeWorldDirectionNamesTable();
TWorldDirection getWorldDirection(const TTilePoint& loc, const TTilePoint& worldSize);

#endif  /* HOMM3_EDITOR_WORLDDIRECTIONS_H */
