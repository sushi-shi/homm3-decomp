// The source does not read rmg.h: rmg.h reads terrain.h, and this object runs
// no mask initializers in the game or in the map editor.

#include <algorithm>
#include <math.h>
#include <stdlib.h>
// Written here it stands, as in the other game sources that name it, for
// the header the game's build gave every source.
#include <string>

#include "exceptions.h"
#include "lineplacement.h"
#include "rmg_terrain_tile.h"
#include "TilePoint.h"

TLineTilesetTraits::TLineTilesetTraits(u32 frameCount, const TLineShape* akTileLineShape)
    : _m_numTiles(frameCount), m_framePatterns(NULL)
{
    TLineShape* allocated = new TLineShape[_m_numTiles];
    m_framePatterns = allocated;
    if (!allocated)
        throw TAllocationFailure();
    std::copy(akTileLineShape, akTileLineShape + _m_numTiles, m_framePatterns);
    for (u32 value = LINE_END_S; value < kNumLineShapes; ++value) {
        _m_aLineShapeProps[value].m_firstFrame = 0;
        _m_aLineShapeProps[value].m_numTiles = 0;
    }
    // Each pattern occupies one contiguous frame range.
    TLineShape runPattern = m_framePatterns[0];
    ++_m_aLineShapeProps[runPattern].m_numTiles;
    for (u32 index = 1; index < _m_numTiles; ++index) {
        if (m_framePatterns[index] != runPattern) {
            runPattern = m_framePatterns[index];
            _m_aLineShapeProps[runPattern].m_firstFrame = index;
        }
        ++_m_aLineShapeProps[runPattern].m_numTiles;
    }
}

// The paired constructor owns only the copied pattern-id array at +4; the nine
// index/count pairs are plain integers and need no cleanup.
TLineTilesetTraits::~TLineTilesetTraits()
{
    delete[] m_framePatterns;
}

// Neighbour direction order for each (flipX, flipY) reflection; the same
// values as g_rmgReflectedNeighbours. A pattern's direction d reads neighbour
// order[d]. North is up; each grid puts order[d] at d.
//   none      flipY     flipX     both
//   NW N NE   SW S SE   NE N NW   SE S SW
//   W  .  E   W  .  E   E  .  W   E  .  W
//   SW S SE   NW N NE   SE S SW   NE N NW
static const s32 g_rmgLineReflectedNeighbours[2][2][TILE_DIR_COUNT] = {
    {
        {TILE_DIR_NORTH, TILE_DIR_NORTHEAST, TILE_DIR_EAST, TILE_DIR_SOUTHEAST,
         TILE_DIR_SOUTH, TILE_DIR_SOUTHWEST, TILE_DIR_WEST, TILE_DIR_NORTHWEST}, // none
        {TILE_DIR_SOUTH, TILE_DIR_SOUTHEAST, TILE_DIR_EAST, TILE_DIR_NORTHEAST,
         TILE_DIR_NORTH, TILE_DIR_NORTHWEST, TILE_DIR_WEST, TILE_DIR_SOUTHWEST} // flipY
    },
    {
        {TILE_DIR_NORTH, TILE_DIR_NORTHWEST, TILE_DIR_WEST, TILE_DIR_SOUTHWEST,
         TILE_DIR_SOUTH, TILE_DIR_SOUTHEAST, TILE_DIR_EAST, TILE_DIR_NORTHEAST}, // flipX
        {TILE_DIR_SOUTH, TILE_DIR_SOUTHWEST, TILE_DIR_WEST, TILE_DIR_NORTHWEST,
         TILE_DIR_NORTH, TILE_DIR_NORTHEAST, TILE_DIR_EAST, TILE_DIR_SOUTHEAST} // both
    }
};

static const bool g_rmgLineReflections[4][2] = {
    {false, false}, {false, true}, {true, false}, {true, true}
};

namespace {
void computeLineShape(
    const bool* neighbours, const TLineTilesetTraits& traits,
    TLineShape* pattern, bool* flipX, bool* flipY)
{
    if (neighbours[TILE_DIR_NORTH] && neighbours[TILE_DIR_EAST]
        && neighbours[TILE_DIR_SOUTH] && neighbours[TILE_DIR_WEST]) {
        *pattern = LINE_CROSS;
        *flipX = false;
        *flipY = false;
        return;
    }
    if (neighbours[TILE_DIR_NORTH] && neighbours[TILE_DIR_SOUTH]) {
        if (neighbours[TILE_DIR_EAST]) {
            *pattern = LINE_NES;
            *flipX = false;
        } else if (neighbours[TILE_DIR_WEST]) {
            *pattern = LINE_NES;
            *flipX = true;
        } else {
            *pattern = LINE_NS;
            *flipX = false;
        }
        *flipY = false;
        return;
    }
    if (neighbours[TILE_DIR_EAST] && neighbours[TILE_DIR_WEST]) {
        if (neighbours[TILE_DIR_SOUTH]) {
            *pattern = LINE_ESW;
            *flipY = false;
        } else if (neighbours[TILE_DIR_NORTH]) {
            *pattern = LINE_ESW;
            *flipY = true;
        } else {
            *pattern = LINE_EW;
            *flipY = false;
        }
        *flipX = false;
        return;
    }
    bool hasCornerVariant = traits.getNumTilesOfLineShape(LINE_SE_VARIANT) > 0;
    for (u32 reflection = 0; reflection < 4; ++reflection) {
        const s32* order = g_rmgLineReflectedNeighbours
            [g_rmgLineReflections[reflection][0]][g_rmgLineReflections[reflection][1]];
        if (neighbours[order[TILE_DIR_EAST]] && neighbours[order[TILE_DIR_SOUTH]]) {
            if (hasCornerVariant && (neighbours[order[TILE_DIR_NORTHEAST]] || neighbours[order[TILE_DIR_SOUTHWEST]]))
                *pattern = LINE_SE_VARIANT;
            else
                *pattern = LINE_SE;
            *flipX = g_rmgLineReflections[reflection][0];
            *flipY = g_rmgLineReflections[reflection][1];
            return;
        }
    }
    if (traits.getNumTilesOfLineShape(LINE_END_S) > 0) {
        if (neighbours[TILE_DIR_WEST] || neighbours[TILE_DIR_EAST]) {
            *pattern = eLS_e;
            *flipX = neighbours[TILE_DIR_WEST];
            *flipY = false;
        } else {
            if (neighbours[TILE_DIR_SOUTH]) {
                *pattern = LINE_END_S;
                *flipX = false;
                *flipY = false;
            } else {
                *pattern = LINE_END_S;
                *flipX = false;
                *flipY = true;
            }
        }
    } else {
        *pattern = neighbours[TILE_DIR_WEST] || neighbours[TILE_DIR_EAST] ? LINE_EW : LINE_NS;
        *flipX = false;
        *flipY = false;
    }
}
} // namespace

// Initializer-list copy of the point: the body assignment costs the
// walker's first neighbour pass its compound add.
TMapLineFilter::TCellRef::TCellRef(
    TMapLineFilter* painter, const TTilePoint& point)
    : m_painter(painter), m_point(point)
{
}

// Receiver/coordinate reference bindings, their order, named results and
// real proxy construction give no gain over the direct query in the clear,
// point and refresh callers.
s32 TMapLineFilter::TCellRef::getType()
{
    return m_painter->getLineType(m_point);
}

void TMapLineFilter::TCellRef::getTile(TRmgTerrainTile& tile)
{
    m_painter->getTile(m_point, tile);
}

void TMapLineFilter::TCellRef::setTile(const TRmgTerrainTile& tile)
{
    m_painter->setTile(m_point, tile);
}

// The point walker tests AL after slot 3.
b8 TMapLineFilter::TCellRef::isBlocked()
{
    return m_painter->isBlocked(m_point);
}

void TMapLineFilter::TCellRef::setType(s32 value)
{
    m_painter->setLineType(m_point, value);
}

// The size is a grid point.
TRmgGridRectangle::TRmgGridRectangle(const TTilePoint& origin, const TTilePoint& size)
    : m_origin(origin), m_size(size)
{
}

// Its Windows expansion is local to this TU, so keep an ordinary source body
// visible to that caller.
u32 TLineTilesetTraits::pickRandom(TLineShape lineShape) const
{
    return _m_aLineShapeProps[lineShape].m_firstFrame
        + rand() % _m_aLineShapeProps[lineShape].m_numTiles;
}

namespace {
void computeAdjacentLines(TMapLineFilter* pMapFilter, const TTilePoint& point,
                          s32 lineType, bool* abAdjLine)
{
    bool abAdjDir[TILE_DIR_COUNT];
    computeAdjacentDirs(pMapFilter->getWidth(), pMapFilter->getHeight(),
                        point.x(), point.y(), abAdjDir);
    for (u32 dir = 0; dir < TILE_DIR_COUNT; ++dir) {
        if (abAdjDir[dir]) {
            TTilePoint adjLoc = TPoint<int>(point) + akAdjOffset[dir];
            abAdjLine[dir] = pMapFilter->getCell(adjLoc).getType() == lineType;
        } else
            abAdjLine[dir] = false;
    }
}

void recalcLineShape(TMapLineFilter* painter, const TTilePoint& point)
{
    TMapLineFilter::TCellRef tile = painter->getCell(point);
    s32 oldType = tile.getType();
    bool matches[TILE_DIR_COUNT];
    computeAdjacentLines(painter, point, oldType, matches);
    const TLineTilesetTraits& traits = painter->getTilesetTraits(oldType);
    TLineShape selected;
    bool flipX, flipY;
    computeLineShape(matches, traits, &selected, &flipX, &flipY);
    TRmgTerrainTile current;
    tile.getTile(current);
    if (traits.getLineShape(current.m_frame) != selected
        || current.m_flipX != flipX || current.m_flipY != flipY) {
        u32 frame = traits.pickRandom(selected);
        current.m_frame = frame;
        current.m_flipX = flipX;
        current.m_flipY = flipY;
        tile.setTile(current);
    }
}
} // namespace

TMapLineFilter::TCellRef TMapLineFilter::getCell(const TTilePoint& point)
{
    return TCellRef(this, point);
}

namespace {
// The first pass uses the filter factory. Clears the rectangle, then
// refreshes the line tiles around it. North is up; # is the rectangle, digits
// the order in which its sides are refreshed.
//   1 3 3 3 2
//   1 # # # 2
//   1 4 4 4 2
void clearRmgLineRectangle(TMapLineFilter* painter, const TRmgGridRectangle& rectangle)
{
    TTilePoint point;
    for (point.m_y = rectangle.m_origin.m_y;
         point.m_y < rectangle.m_origin.m_y + rectangle.m_size.m_y; ++point.m_y) {
        for (point.m_x = rectangle.m_origin.m_x;
             point.m_x < rectangle.m_origin.m_x + rectangle.m_size.m_x; ++point.m_x) {
            TMapLineFilter::TCellRef tile = painter->getCell(point);
            if (tile.getType())
                tile.setTile(TRmgTerrainTile(0, 0));
        }
    }
    if (rectangle.m_origin.m_x > 0) {
        point.m_x = rectangle.m_origin.m_x - 1;
        u32 first = rectangle.m_origin.m_y > 0 ? rectangle.m_origin.m_y - 1 : 0;
        u32 end = rectangle.m_origin.m_y + rectangle.m_size.m_y < painter->m_size.m_y
            ? rectangle.m_origin.m_y + rectangle.m_size.m_y + 1
            : rectangle.m_origin.m_y + rectangle.m_size.m_y;
        for (point.m_y = first; point.m_y < end; ++point.m_y) {
            if (painter->getCell(point).getType())
                recalcLineShape(painter, point);
        }
    }
    if (rectangle.m_origin.m_x + rectangle.m_size.m_x < painter->m_size.m_x) {
        point.m_x = rectangle.m_origin.m_x + rectangle.m_size.m_x;
        u32 first = rectangle.m_origin.m_y > 0 ? rectangle.m_origin.m_y - 1 : 0;
        // Quirk: this side tests against the height less one where the left
        // side tests against the height, so the cell below the right column
        // is not refreshed when the rectangle ends one row above the bottom.
        u32 end = rectangle.m_origin.m_y + rectangle.m_size.m_y < painter->m_size.m_y - 1
            ? rectangle.m_origin.m_y + rectangle.m_size.m_y + 1
            : rectangle.m_origin.m_y + rectangle.m_size.m_y;
        for (point.m_y = first; point.m_y < end; ++point.m_y) {
            if (painter->getCell(point).getType())
                recalcLineShape(painter, point);
        }
    }
    if (rectangle.m_origin.m_y > 0) {
        point.m_y = rectangle.m_origin.m_y - 1;
        for (point.m_x = rectangle.m_origin.m_x;
             point.m_x < rectangle.m_origin.m_x + rectangle.m_size.m_x; ++point.m_x) {
            if (painter->getCell(point).getType())
                recalcLineShape(painter, point);
        }
    }
    if (rectangle.m_origin.m_y + rectangle.m_size.m_y < painter->m_size.m_y) {
        point.m_y = rectangle.m_origin.m_y + rectangle.m_size.m_y;
        for (point.m_x = rectangle.m_origin.m_x;
             point.m_x < rectangle.m_origin.m_x + rectangle.m_size.m_x; ++point.m_x) {
            if (painter->getCell(point).getType())
                recalcLineShape(painter, point);
        }
    }
}
} // namespace

TRmgLineWalker::TRmgLineWalker(
    TMapLineFilter* newPainter,
    s32 newLineType,
    const TTilePoint& start)
    : m_painter(newPainter), m_lineType(newLineType), m_position(start)
{
    paintPoint(m_position);
}

void TRmgLineWalker::drawTo(const TTilePoint& destination)
{
    TRmgLineWalkAxis x(destination.m_x, m_position.m_x);
    TRmgLineWalkAxis y(destination.m_y, m_position.m_y);
    TRmgLineWalkAxis* major;
    TRmgLineWalkAxis* minor;
    if (x.m_distance >= y.m_distance) {
        major = &x;
        minor = &y;
    } else {
        major = &y;
        minor = &x;
    }
    u32 error = 0;
    u32 distance = major->m_distance;
    for (u32 index = 0; index < distance; ++index) {
        paintPoint(TTilePoint(x.m_position, y.m_position));
        error += minor->m_distance;
        if (error >= major->m_distance) {
            error -= major->m_distance;
            minor->m_position += minor->m_step;
            paintPoint(TTilePoint(x.m_position, y.m_position));
        }
        major->m_position += major->m_step;
    }
    if (error + minor->m_distance >= major->m_distance)
        paintPoint(TTilePoint(x.m_position, y.m_position));
    m_position = destination;
}

void TRmgLineWalker::paintPoint(const TTilePoint& point)
{
    TMapLineFilter::TCellRef tile = m_painter->getCell(point);
    s32 oldType = tile.getType();
    if (oldType == m_lineType || tile.isBlocked())
        return;
    if (oldType)
        clearRmgLineRectangle(m_painter, TRmgGridRectangle(point, TTilePoint(1, 1)));
    tile.setType(m_lineType);
    recalcLineShape(m_painter, point);

    bool matches[TILE_DIR_COUNT];
    computeAdjacentLines(m_painter, point, m_lineType, matches);
    u32 direction;
    for (direction = 0; direction < TILE_DIR_COUNT; ++direction) {
        if (matches[direction])
            recalcLineShape(m_painter, TPoint<int>(point) + akAdjOffset[direction]);
    }
}

TLineEraseOp::TLineEraseOp(TMapLineFilter* newPainter)
    : m_painter(newPainter)
{
}

void TLineEraseOp::operator()(unsigned int left, unsigned int top, unsigned int width,
                              unsigned int height)
{
    clearRmgLineRectangle(m_painter, TRmgGridRectangle(TTilePoint(left, top),
                                                       TTilePoint(width, height)));
}
