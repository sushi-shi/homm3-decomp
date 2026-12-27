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
#ifndef HOMM3_EDITOR_GAMEMAPMASK_H
#define HOMM3_EDITOR_GAMEMAPMASK_H

#include <vector>

#include "fixed_ints.h"
#include "Editor/Array.h"
#include "Editor/RefCountingPtr.h"
#include "Point.h"

class TGameMapMask {
public:
    enum TTileState {
        eTileNone,
        eTileClear,
        eTileObstacle
    };

    TGameMapMask(u32 width, u32 height, bool bTwoLayer);

    bool isTwoLayer() const { return _m_pImpl->m_layers.size() > 1; }
    bool hasTiles(bool bSecondLayer) const { return _m_pImpl->m_layers[bSecondLayer]->m_numTiles > 0; }
    void setTileState(u32 x, u32 y, bool bSecondLayer, i32 state);
    void clear();
    // The obstacle tool's strokes. The bordered ones keep a margin of clear
    // tiles around what they paint or erase.
    void paintObstacleArea(const TTileExtent& rect, bool bSecondLayer);
    void paintBorderedObstacleArea(const TTileExtent& rect, bool bSecondLayer);
    void eraseObstacleArea(const TTileExtent& rect, bool bSecondLayer);
    void eraseBorderedObstacleArea(const TTileExtent& rect, bool bSecondLayer);
    void addSecondLayer();
    void removeSecondLayer();
    i32 getTileState(u32 x, u32 y, bool bSecondLayer) const;

    enum { kBlockSize = 12, kTilesPerQuad = 4 };

private:
    // Four tiles' states in one byte.
    class _TQuad {
    public:
        _TQuad() : m_bits(0) {}

        i32 getState(u32 i) const { return m_bits >> i * 2 & 3; }
        void setState(u32 i, i32 state)
        {
            u32 shift = i * 2;
            m_bits = (m_bits & ~(3 << shift)) | (state << shift);
        }

        u8 m_bits;
    };

    struct _TBlock {
        // The state of the block's tile (x, y).
        i32 getState(u32 x, u32 y) const
        {
            return m_aaQuads[y][x / kTilesPerQuad].getState(x % kTilesPerQuad);
        }

        TArray<TArray<_TQuad, kBlockSize / kTilesPerQuad>, kBlockSize> m_aaQuads;
    };

    struct _TLayer {
        u32 m_numTiles;
        std::vector<TRefCountingPtr<_TBlock> > m_blocks;
    };

    struct _TImpl {
        u32 m_width;
        u32 m_height;
        u32 m_numBlockColumns;
        std::vector<TRefCountingPtr<_TLayer> > m_layers;
    };

    void _setTileStates(const TTileExtent& rect, bool bSecondLayer, i32 state);
    void _changeRing(const TTileExtent& rect, bool bSecondLayer, i32 oldState, i32 newState);

    TRefCountingPtr<_TImpl> _m_pImpl;
};

#endif
