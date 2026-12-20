// The obstacle tool's painted area. Each map level keeps two bits per tile
// in blocks of 12 x 12 tiles, shared copy-on-write between the mask's
// copies. The tool paints state 2 where obstacles go and keeps state 1
// clear around them; the map edit window tints the tiles of both states
// blue.
//
// A block row is three bytes of four tiles each, the first tile in the low
// bits:
//
//     block row y:  [ byte 0      ][ byte 1      ][ byte 2      ]
//     tile x:        3  2  1  0     7  6  5  4    11 10  9  8
//     bits:         76 54 32 10    76 54 32 10    76 54 32 10
//
// Evidence: GOG only, h3maped 0x43c133..0x43d0df. Its code is an object of
// its own (the 28-byte static-init thunk at 0x43c117 opens it) between
// GameMap.obj and GameObject.obj in the alphabetical link order, so its
// file name sorts between those two; the class, member, state and file
// names are not recorded. Three copy-on-write levels, each held by a
// TRefCountingPtr (the map view's inline assignment 0x486a37 and the
// releases 0x43cc59, 0x43cd5a and 0x43ce72): the levels and the width in
// blocks, each level's tile count and blocks, and each block's rows. The
// block constructor (0x43d06f) builds row 0's first quad, places the rest
// of the row, then rows 1..11, and its destructor (0x43d0c1) walks the rows
// back down.
#ifndef HOMM3_EDITOR_GAMEMAPMASK_H
#define HOMM3_EDITOR_GAMEMAPMASK_H

#include <vector>

#include "Editor/Array.h"
#include "Editor/RefCountingPtr.h"

class TGameMapMask {
public:
    enum TTileState {
        eTileNone,
        eTileClear,
        eTileObstacle
    };

    TGameMapMask(unsigned int width, unsigned int height, bool bTwoLayer);

    bool isTwoLayer() const { return _m_pImpl->m_layers.size() > 1; }
    bool hasTiles(bool bSecondLayer) const { return _m_pImpl->m_layers[bSecondLayer]->m_numTiles > 0; }
    void setTileState(unsigned int x, unsigned int y, bool bSecondLayer, int state);
    void clear();
    void addSecondLayer();
    void removeSecondLayer();
    int getTileState(unsigned int x, unsigned int y, bool bSecondLayer) const;

    enum { kBlockSize = 12, kTilesPerQuad = 4 };

private:
    // Four tiles' states in one byte.
    //
    // Evidence: The class has no destructor: the nested row arrays are
    // expanded in their copy and default constructors and destructor
    // (0x43cff8..0x43d0df), which a user-declared empty destructor would
    // prevent.
    class _TQuad {
    public:
        _TQuad() : m_bits(0) {}

        int getState(unsigned int i) const { return m_bits >> i * 2 & 3; }
        void setState(unsigned int i, int state)
        {
            unsigned int shift = i * 2;
            m_bits = m_bits & ~(3 << shift) | state << shift;
        }

        unsigned char m_bits;
    };

    struct _TBlock {
        // The state of the block's tile (x, y).
        int getState(unsigned int x, unsigned int y) const
        {
            return m_aaQuads[y][x / kTilesPerQuad].getState(x % kTilesPerQuad);
        }

        TArray<TArray<_TQuad, kBlockSize / kTilesPerQuad>, kBlockSize> m_aaQuads;
    };

    struct _TLayer {
        unsigned int m_numTiles;
        std::vector<TRefCountingPtr<_TBlock> > m_blocks;
    };

    struct _TImpl {
        unsigned int m_numBlockColumns;
        std::vector<TRefCountingPtr<_TLayer> > m_layers;
    };

    TRefCountingPtr<_TImpl> _m_pImpl;
};

#endif  /* HOMM3_EDITOR_GAMEMAPMASK_H */
