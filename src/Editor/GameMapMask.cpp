// The obstacle tool's painted area. The mask keeps two bits per tile in
// blocks of 12 x 12 tiles per map level (see GameMapMask.h); the levels,
// their blocks and the mask itself are copy-on-write handles, so the map
// view's undo history shares every block a step did not paint.
#include "Editor/common.h"

#include "Editor/GameMapMask.h"

TGameMapMask::TGameMapMask(u32 width, u32 height, bool bTwoLayer)
{
    u32 numBlockColumns = (width + kBlockSize - 1) / kBlockSize;
    u32 numBlockRows = (height + kBlockSize - 1) / kBlockSize;
    _TImpl& impl = *_m_pImpl;
    impl.m_layers.resize(bTwoLayer ? 2 : 1, TRefCountingPtr<_TLayer>());
    impl.m_layers[0]->m_numTiles = 0;
    impl.m_layers[0]->m_blocks.resize(numBlockColumns * numBlockRows, TRefCountingPtr<_TBlock>());
    if (bTwoLayer) {
        impl.m_layers[1]->m_numTiles = 0;
        impl.m_layers[1]->m_blocks.resize(numBlockColumns * numBlockRows, TRefCountingPtr<_TBlock>());
    }
    impl.m_width = width;
    impl.m_height = height;
    impl.m_numBlockColumns = numBlockColumns;
}

void TGameMapMask::setTileState(u32 x, u32 y, bool bSecondLayer, i32 state)
{
    i32 oldState = getTileState(x, y, bSecondLayer);
    if (state == oldState)
        return;
    _TImpl& impl = *_m_pImpl;
    _TQuad& quad = impl.m_layers[bSecondLayer]->m_blocks[y / kBlockSize * impl.m_numBlockColumns
                                                         + x / kBlockSize]
                       ->m_aaQuads[y % kBlockSize][x % kBlockSize / kTilesPerQuad];
    if (state != eTileNone) {
        if (oldState == eTileNone)
            ++impl.m_layers[bSecondLayer]->m_numTiles;
    } else
        --impl.m_layers[bSecondLayer]->m_numTiles;
    quad.setState(x % kBlockSize % kTilesPerQuad, state);
}

void TGameMapMask::clear()
{
    _TImpl& impl = *_m_pImpl.get();
    const _TImpl& constImpl = impl;
    u32 numBlocks = constImpl.m_layers[0]->m_blocks.size();
    if (constImpl.m_layers[0]->m_numTiles > 0) {
        _TLayer& layer = *impl.m_layers[0];
        layer.m_numTiles = 0;
        layer.m_blocks.clear();
        layer.m_blocks.resize(numBlocks, TRefCountingPtr<_TBlock>());
    }
    if (constImpl.m_layers.size() > 1 && constImpl.m_layers[1]->m_numTiles > 0) {
        _TLayer& layer = *impl.m_layers[1];
        layer.m_numTiles = 0;
        layer.m_blocks.clear();
        layer.m_blocks.resize(numBlocks, TRefCountingPtr<_TBlock>());
    }
}

void TGameMapMask::addSecondLayer()
{
    _m_pImpl->m_layers.resize(2, TRefCountingPtr<_TLayer>());
    _m_pImpl->m_layers[1]->m_numTiles = 0;
    _m_pImpl->m_layers[1]->m_blocks.resize(_m_pImpl->m_layers[0]->m_blocks.size(),
                                           TRefCountingPtr<_TBlock>());
}

void TGameMapMask::removeSecondLayer()
{
    _m_pImpl->m_layers.resize(1, TRefCountingPtr<_TLayer>());
}

i32 TGameMapMask::getTileState(u32 x, u32 y, bool bSecondLayer) const
{
    const _TBlock& block =
        *_m_pImpl->m_layers[bSecondLayer]->m_blocks[y / kBlockSize * _m_pImpl->m_numBlockColumns + x / kBlockSize];
    x %= kBlockSize;
    y %= kBlockSize;
    return block.getState(x, y);
}

void TGameMapMask::_setTileStates(const TTileExtent& rect, bool bSecondLayer, i32 state)
{
    for (u32 y = rect.top(); y < rect.bottom(); ++y)
        for (u32 x = rect.left(); x < rect.right(); ++x)
            setTileState(x, y, bSecondLayer, state);
}

// Change the tiles of one state in the ring around the rectangle, corners
// included, as far as the map goes.
void TGameMapMask::_changeRing(const TTileExtent& rect, bool bSecondLayer, i32 oldState, i32 newState)
{
    const _TImpl& impl = *_m_pImpl;
    u32 left = rect.left() > 0 ? rect.left() - 1 : 0;
    u32 top = rect.top() > 0 ? rect.top() - 1 : 0;
    u32 right = rect.right() < impl.m_width ? rect.right() + 1 : impl.m_width;
    u32 bottom = rect.bottom() < impl.m_height ? rect.bottom() + 1 : impl.m_height;
    for (u32 y = top; y < bottom; ++y)
        for (u32 x = left; x < right; ++x) {
            bool bInside = x >= rect.left() && x < rect.right() && y >= rect.top() && y < rect.bottom();
            if (!bInside && getTileState(x, y, bSecondLayer) == oldState)
                setTileState(x, y, bSecondLayer, newState);
        }
}

// Mark a rectangle as obstacle area.
void TGameMapMask::paintObstacleArea(const TTileExtent& rect, bool bSecondLayer)
{
    _setTileStates(rect, bSecondLayer, eTileObstacle);
}

// Mark a rectangle as obstacle area and the ring of tiles around it, as far
// as the map goes, as margin where nothing was painted. An obstacle's
// footprint may reach into the margin, but none is asked for there.
//
//     . . . . . .     # the rectangle: obstacle area
//     . # # # # .     . the ring, corners included: margin, unless
//     . # # # # .       the tile is already obstacle area or margin
//     . . . . . .
void TGameMapMask::paintBorderedObstacleArea(const TTileExtent& rect, bool bSecondLayer)
{
    _changeRing(rect, bSecondLayer, eTileNone, eTileClear);
    _setTileStates(rect, bSecondLayer, eTileObstacle);
}

// Unmark a rectangle.
void TGameMapMask::eraseObstacleArea(const TTileExtent& rect, bool bSecondLayer)
{
    _setTileStates(rect, bSecondLayer, eTileNone);
}

// Unmark a rectangle and turn the obstacle area in the ring around it into
// margin, so that obstacles placed around the hole may reach into the ring
// but not into the hole.
//
//     before          after
//     # # # # # #     # # # # # #     # obstacle area
//     # # # # # #     # . . . . #     . margin
//     # # # # # #     # . _ _ . #     _ nothing painted
//     # # # # # #     # . _ _ . #
//     # # # # # #     # . . . . #
//     # # # # # #     # # # # # #
void TGameMapMask::eraseBorderedObstacleArea(const TTileExtent& rect, bool bSecondLayer)
{
    _changeRing(rect, bSecondLayer, eTileObstacle, eTileClear);
    _setTileStates(rect, bSecondLayer, eTileNone);
}
