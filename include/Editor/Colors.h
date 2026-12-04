// Colors.h - the editor's terrain and player colours (Colors.cpp; Loki
// h3maped object 8).
#ifndef HOMM3_EDITOR_COLORS_H
#define HOMM3_EDITOR_COLORS_H

#include "Editor/Player.h"

// Per ground tileset: palette entries 8 and 9 of its sprite, the mini-map
// colours of open ground and of the terrain obstacles on it.
struct TTerrainColors {
    unsigned short m_color;
    unsigned short m_obstacleColor;
};
extern const TTerrainColors* akTerrainColors;
// The neutral entry, then one per player (akPlayerColor[player + 1]):
// game.pal entries 63..71.
enum { kNumPlayerColors = kNumPlayers + 1 };
extern const unsigned short* akPlayerColor;

void initColors();

#endif  /* HOMM3_EDITOR_COLORS_H */
