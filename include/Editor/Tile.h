// Tile.h - the editor's tilesets. Tile.cpp loads the ground, river and road
// tileset sprites into the traits tables below.
#ifndef HOMM3_EDITOR_TILE_H
#define HOMM3_EDITOR_TILE_H

#include "Editor/stdafx.h"
#include "Editor/common.h"

class CSprite;

struct TGroundTilesetTraits {
    struct TTileTraits {
        bool m_bAnimated;
    };

    TGroundTilesetTraits(bool bAnimated, unsigned int numTiles,
                         const TTileTraits* pTileTraits)
        : m_pSprite(NULL),
          m_bAnimated(bAnimated),
          m_numTiles(numTiles),
          m_pTileTraits(pTileTraits)
    {
    }

    CSprite* m_pSprite;
    bool m_bAnimated;
    unsigned int m_numTiles;
    const TTileTraits* m_pTileTraits;
};

// A river tileset (8 bytes) and a road tileset (4 bytes); the map edit
// window's animation reads the river bool at +4.
struct TRiverTilesetTraits {
    CSprite* m_pSprite;
    bool m_bAnimated;
};

struct TRoadTilesetTraits {
    CSprite* m_pSprite;
};

// Indexed by TTerrainType; the river and road traits by type - 1.
extern const TGroundTilesetTraits* akGroundTilesetTraits;
extern const TRiverTilesetTraits* akRiverTilesetTraits;
extern const TRoadTilesetTraits* akRoadTilesetTraits;

// The map views' zoom levels: full size, half and quarter.
enum TZoom {
    eZoom100,
    eZoom50,
    eZoom25,
    kNumZooms
};

// A zoom level's tile size and scale and the functions that draw a tile and
// an adventure object at it (three 24-byte rows, {32, 1, 0}, {16, 2, 1} and
// {8, 4, 2}, with Tile.cpp's drawing functions).
struct TZoomTraits {
    typedef void (*TDrawTileFunc)(const CSprite* pSprite, unsigned int frameNum, int x, int y, uword* pBuffer,
                                  unsigned int width, unsigned int height, unsigned int pitch, bool bHFlip,
                                  bool bVFlip);
    typedef void (*TDrawAdvObjFunc)(const CSprite* pSprite, unsigned int frameNum, int srcX, int srcY,
                                    unsigned int srcWidth, unsigned int srcHeight, int x, int y, uword* pBuffer,
                                    unsigned int width, unsigned int height, unsigned int pitch,
                                    unsigned short flagColor);
    typedef void (*TDrawAdvObjShadowFunc)(const CSprite* pSprite, unsigned int frameNum, int srcX, int srcY,
                                          unsigned int srcWidth, unsigned int srcHeight, int x, int y,
                                          uword* pBuffer, unsigned int width, unsigned int height,
                                          unsigned int pitch);

    unsigned int m_tileSize;
    unsigned int m_scale;
    unsigned int m_scaleShift;
    TDrawTileFunc m_pDrawTile;
    TDrawAdvObjFunc m_pDrawAdvObj;
    TDrawAdvObjShadowFunc m_pDrawAdvObjShadow;
};

extern const TZoomTraits akZoomTraits[kNumZooms];

// Loads the tileset sprites into the traits tables; cycles the animated
// tilesets' palettes for an animation frame.
void loadTilesets();
void animateTilesets(unsigned int frameNum);

#endif
