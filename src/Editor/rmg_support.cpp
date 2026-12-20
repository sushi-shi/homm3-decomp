// Road and river tiles share the same line shapes and drawing operations.
#include "va.h"
#include "lineplacement.h"

#include <algorithm>
#include <assert.h>
#include <math.h>
#include <stdlib.h>
// Evidence: The string initializer follows the line operations at
// 0x4fa570.
#include <string>

#include "exceptions.h"
#include "TilePoint.h"

// Zero means an empty cell in both the road and river layers.
//
// Evidence: Loki LinePlacement.cpp:432 names the shared sentinel.
const unsigned int kLineTypeNone = 0;

// The frames for each shape occupy one contiguous range.
VA(0x004f9be0, 0xb7)
MAC_ADDRESS(0x22210c, 0x1ec)
TLineTilesetTraits::TLineTilesetTraits(unsigned int frameCount, const TLineShape* akTileLineShape)
    : _m_numTiles(frameCount), m_framePatterns(NULL)
{
    unsigned int lineShape;
    unsigned int index;
    assert(_m_numTiles > 0);
    assert(akTileLineShape != NULL);

    if ((m_framePatterns = new TLineShape[_m_numTiles]) == NULL)
        throw TAllocationFailure();
    std::copy(akTileLineShape, akTileLineShape + _m_numTiles, m_framePatterns);
    for (lineShape = LINE_END_S; lineShape < kNumLineShapes; ++lineShape) {
        _m_aLineShapeProps[lineShape].m_firstFrame = 0;
        _m_aLineShapeProps[lineShape].m_numTiles = 0;
    }
    index = 0;
    lineShape = m_framePatterns[0];
    assert(lineShape >= 0 && lineShape < kNumLineShapes);
    for (;;) {
        ++_m_aLineShapeProps[lineShape].m_numTiles;
        ++index;
        if (index >= _m_numTiles)
            break;
        if (m_framePatterns[index] != lineShape) {
            lineShape = m_framePatterns[index];
            assert(lineShape >= 0 && lineShape < kNumLineShapes);
            _m_aLineShapeProps[lineShape].m_firstFrame = index;
        }
    }
}

VA(0x004f9ca0, 0x0b)
MAC_ADDRESS(0x2222f8, 0x54)
VA_AT(h3maped, 0x004587ed, 0x0a)
TLineTilesetTraits::~TLineTilesetTraits()
{
    delete[] m_framePatterns;
}

// Read a shape's neighbours in the order given by its two mirror flags.
//   none      flipY     flipX     both
//   NW N NE   SW S SE   NE N NW   SE S SW
//   W  .  E   W  .  E   E  .  W   E  .  W
//   SW S SE   NW N NE   SE S SW   NE N NW
DATA(0x0063fe9c)
static const int g_rmgLineReflectedNeighbours[2][2][kNumDirs] = {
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

DATA(0x0063ff1c)
static const bool g_rmgLineReflections[TILE_REFLECTION_COUNT][2] = {
    {false, false}, {false, true}, {true, false}, {true, true}
};

// A random frame of the shape.
MAC_ADDRESS(0x22234c, 0x54)
unsigned int TLineTilesetTraits::pickRandom(TLineShape lineShape) const
{
    assert(lineShape >= 0 && lineShape < kNumLineShapes);
    assert(_m_aLineShapeProps[lineShape].m_numTiles > 0);
    return _m_aLineShapeProps[lineShape].m_firstFrame
        + rand() % _m_aLineShapeProps[lineShape].m_numTiles;
}

VA(0x004fa050, 0x22)
inline TMapLineFilter::TCellRef TMapLineFilter::getCell(const TTilePoint& tilePoint)
{
    assert(tilePoint.x() < m_size.x() && tilePoint.y() < m_size.y());
    return TCellRef(this, tilePoint);
}

inline TMapLineFilter::TCellConstRef TMapLineFilter::getCell(const TTilePoint& tilePoint) const
{
    assert(tilePoint.x() < m_size.x() && tilePoint.y() < m_size.y());
    return TCellConstRef(*this, tilePoint);
}

// Evidence: Loki places the four line helpers in an anonymous namespace
// (0x8163308).
namespace {

// Which of a cell's eight neighbours on the map carry the given kind of
// line.
VA_AT(h3maped, 0x004587f7, 0x9c)
MAC_ADDRESS(0x2223a0, 0xf8)
void computeAdjacentLines(TMapLineFilter* pMapFilter, const TTilePoint& point,
                          unsigned int lineType, bool (&abAdjLine)[kNumDirs])
{
    bool abAdjDir[kNumDirs];
    computeAdjacentDirs(pMapFilter->getWidth(), pMapFilter->getHeight(),
                        point.x(), point.y(), abAdjDir);
    for (unsigned int dir = 0; dir < kNumDirs; ++dir) {
        if (abAdjDir[dir]) {
            TTilePoint adjLoc = TPoint<int>(point) + akAdjOffset[dir];
            abAdjLine[dir] = pMapFilter->getCell(adjLoc).getType() == lineType;
        } else
            abAdjLine[dir] = false;
    }
}

// Chooses a cell's shape and flips from the neighbours that carry its line
// (see TLineShape), in this order: all four sides a cross; north and south
// a straight line or a T; east and west likewise; two sides at a corner a
// bend, the variant when a diagonal beside it also carries the line and
// the tileset has variant frames; one side an end, or for a tileset
// without end frames (rivers) a straight section.
VA(0x004f9cb0, 0x24e)
MAC_ADDRESS(0x222498, 0x2a4)
VA_AT(h3maped, 0x00458893, 0x19c)
void computeLineShape(
    const bool (&neighbours)[kNumDirs], const TLineTilesetTraits& traits,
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
    for (unsigned int reflection = 0; reflection < TILE_REFLECTION_COUNT; ++reflection) {
        const int* order = g_rmgLineReflectedNeighbours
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
    bool hasEndTiles = traits.getNumTilesOfLineShape(LINE_END_S) > 0;
    if (hasEndTiles) {
        assert(traits.getNumTilesOfLineShape(eLS_e) > 0);
        if (neighbours[TILE_DIR_WEST] || neighbours[TILE_DIR_EAST]) {
            *pattern = eLS_e;
            *flipX = neighbours[TILE_DIR_WEST];
            *flipY = false;
            return;
        }
        if (neighbours[TILE_DIR_SOUTH]) {
            *pattern = LINE_END_S;
            *flipX = false;
            *flipY = false;
            return;
        }
        *pattern = LINE_END_S;
        *flipX = false;
        *flipY = true;
        return;
    }
    *pattern = neighbours[TILE_DIR_WEST] || neighbours[TILE_DIR_EAST] ? LINE_EW : LINE_NS;
    *flipX = false;
    *flipY = false;
}

// Keep the current frame if the shape and both reflections still fit.
// Repainting a neighbour need not change the art or consume a random number.
VA(0x004f9f00, 0x146)
MAC_ADDRESS(0x22273c, 0x168)
VA_AT(h3maped, 0x00458a2f, 0xc7)
void recalcLineShape(TMapLineFilter* painter, const TTilePoint& point)
{
    TMapLineFilter::TCellRef tile = painter->getCell(point);
    unsigned int oldType = tile.getType();
    bool matches[kNumDirs];
    computeAdjacentLines(painter, point, oldType, matches);
    const TLineTilesetTraits& traits = painter->getTilesetTraits(oldType);
    TLineShape selected;
    bool flipX, flipY;
    computeLineShape(matches, traits, &selected, &flipX, &flipY);
    TMapLineFilter::TCellInfo current;
    tile.getInfo(&current);
    if (traits.getLineShape(current.m_frame) != selected
        || current.m_flipX != flipX || current.m_flipY != flipY) {
        current.m_frame = traits.pickRandom(selected);
        current.m_flipX = flipX;
        current.m_flipY = flipY;
        tile.setInfo(current);
    }
}

// Clear the rectangle and refresh its four sides in the order shown.
// The right and bottom edges are exclusive.
//   1 3 3 3 2
//   1 # # # 2
//   1 4 4 4 2
VA(0x004fa080, 0x1fb)
MAC_ADDRESS(0x2228b8, 0x388)
VA_AT(h3maped, 0x00458af6, 0x241)
void eraseLines(TMapLineFilter* pMapFilter, const TTileExtent& rectangle)
{
    TTilePoint point;
    for (point.y(rectangle.top());
         point.y() < rectangle.bottom(); point.y(point.y() + 1)) {
        for (point.x(rectangle.left());
             point.x() < rectangle.right(); point.x(point.x() + 1)) {
            TMapLineFilter::TCellRef tile = pMapFilter->getCell(point);
            if (tile.getType() != kLineTypeNone)
                tile.setInfo(TMapLineFilter::TCellInfo(kLineTypeNone, 0, false, false));
        }
    }
    if (rectangle.left() > 0) {
        point.x(rectangle.left() - 1);
        unsigned int first = rectangle.top() > 0 ? rectangle.top() - 1 : 0;
        unsigned int end = rectangle.bottom() < pMapFilter->getHeight()
            ? rectangle.bottom() + 1
            : rectangle.bottom();
        for (point.y(first); point.y() < end; point.y(point.y() + 1)) {
            if (pMapFilter->getCell(point).getType() != kLineTypeNone)
                recalcLineShape(pMapFilter, point);
        }
    }
    if (rectangle.right() < pMapFilter->getWidth()) {
        point.x(rectangle.right());
        unsigned int first = rectangle.top() > 0 ? rectangle.top() - 1 : 0;
        // Retail bug: if one row remains below the rectangle, the right
        // edge skips the tile in that row. The left edge includes it.
        unsigned int end = rectangle.bottom() < pMapFilter->getHeight() - 1
            ? rectangle.bottom() + 1
            : rectangle.bottom();
        for (point.y(first); point.y() < end; point.y(point.y() + 1)) {
            if (pMapFilter->getCell(point).getType() != kLineTypeNone)
                recalcLineShape(pMapFilter, point);
        }
    }
    if (rectangle.top() > 0) {
        point.y(rectangle.top() - 1);
        for (point.x(rectangle.left());
             point.x() < rectangle.right(); point.x(point.x() + 1)) {
            if (pMapFilter->getCell(point).getType() != kLineTypeNone)
                recalcLineShape(pMapFilter, point);
        }
    }
    if (rectangle.bottom() < pMapFilter->getHeight()) {
        point.y(rectangle.bottom());
        for (point.x(rectangle.left());
             point.x() < rectangle.right(); point.x(point.x() + 1)) {
            if (pMapFilter->getCell(point).getType() != kLineTypeNone)
                recalcLineShape(pMapFilter, point);
        }
    }
}

} // namespace

// Starts a line at a cell and draws its first tile.
VA(0x004fa280, 0x30)
MAC_ADDRESS(0x222c40, 0x4c)
TLinePlacementOp::TLinePlacementOp(
    TMapLineFilter* newPainter,
    unsigned int newLineType,
    const TTilePoint& start)
    : _m_pMapFilter(newPainter), _m_lineType(newLineType), m_position(start)
{
    assert(_m_pMapFilter != NULL);
    assert(_m_lineType != kLineTypeNone);
    assert(m_position.x() >= 0 && m_position.x() < _m_pMapFilter->getWidth());
    assert(m_position.y() >= 0 && m_position.y() < _m_pMapFilter->getHeight());

    _placeLine(m_position);
}

// Walk back to the last painted cell. A step on the short axis paints
// an extra cell so that consecutive tiles always share an edge.
VA(0x004fa2b0, 0x110)
MAC_ADDRESS(0x222c8c, 0x190)
void TLinePlacementOp::operator()(const TTilePoint& destination)
{
    assert(destination.x() >= 0 && destination.x() < _m_pMapFilter->getWidth());
    assert(destination.y() >= 0 && destination.y() < _m_pMapFilter->getHeight());

    TRmgLineWalkAxis x;
    x.m_position = destination.x();
    if (destination.x() <= m_position.x()) {
        x.m_distance = m_position.x() - destination.x();
        x.m_step = 1;
    } else {
        x.m_distance = destination.x() - m_position.x();
        x.m_step = -1;
    }
    TRmgLineWalkAxis y;
    y.m_position = destination.y();
    if (destination.y() <= m_position.y()) {
        y.m_distance = m_position.y() - destination.y();
        y.m_step = 1;
    } else {
        y.m_distance = destination.y() - m_position.y();
        y.m_step = -1;
    }
    TRmgLineWalkAxis* major;
    TRmgLineWalkAxis* minor;
    if (x.m_distance >= y.m_distance) {
        major = &x;
        minor = &y;
    } else {
        major = &y;
        minor = &x;
    }
    unsigned int error = 0;
    for (unsigned int count = major->m_distance; count > 0; --count) {
        _placeLine(TTilePoint(x.m_position, y.m_position));
        error += minor->m_distance;
        if (error >= major->m_distance) {
            error -= major->m_distance;
            minor->m_position += minor->m_step;
            _placeLine(TTilePoint(x.m_position, y.m_position));
        }
        major->m_position += major->m_step;
    }
    if (error + minor->m_distance >= major->m_distance)
        _placeLine(TTilePoint(x.m_position, y.m_position));
    m_position = destination;
}

// Draws one tile of the line. A cell that already carries it, or that the
// map blocks, is left alone; another kind of line there is erased first.
// The cell and every neighbour carrying the line get their shapes worked
// out again.
VA(0x004fa3c0, 0x156)
MAC_ADDRESS(0x222e1c, 0x18c)
void TLinePlacementOp::_placeLine(const TTilePoint& point)
{
    TMapLineFilter::TCellRef tile = _m_pMapFilter->getCell(point);
    unsigned int oldType = tile.getType();
    if (oldType == _m_lineType || tile.isBlocked())
        return;
    if (oldType != kLineTypeNone)
        eraseLines(_m_pMapFilter, TTileExtent(point, TTilePoint(1, 1)));
    tile.setType(_m_lineType);
    recalcLineShape(_m_pMapFilter, point);

    bool matches[kNumDirs];
    computeAdjacentLines(_m_pMapFilter, point, _m_lineType, matches);
    unsigned int direction;
    for (direction = 0; direction < kNumDirs; ++direction) {
        if (matches[direction]) {
            TTilePoint adjacent(TPoint<int>(point) + akAdjOffset[direction]);
            recalcLineShape(_m_pMapFilter, adjacent);
        }
    }
}

// The map editor's eraser for roads or rivers: clears the lines in a
// rectangle and mends the ones round it.
VA_AT(h3maped, 0x00458f52, 0x0b)
TLineEraseOp::TLineEraseOp(TMapLineFilter* newPainter)
    : _m_pMapFilter(newPainter)
{
    assert(_m_pMapFilter != NULL);
}

VA_AT(h3maped, 0x00458f5d, 0x33)
void TLineEraseOp::operator()(unsigned int left, unsigned int top, unsigned int width,
                              unsigned int height)
{
    assert(left + width <= _m_pMapFilter->getWidth());
    assert(top + height <= _m_pMapFilter->getHeight());

    eraseLines(_m_pMapFilter, TTileExtent(TTilePoint(left, top), TTilePoint(width, height)));
}

inline TMapLineFilter::TCellRef TMapLineFilter::getCell(unsigned int x, unsigned int y)
{
    return getCell(TTilePoint(x, y));
}

inline TMapLineFilter::TCellConstRef TMapLineFilter::getCell(unsigned int x, unsigned int y) const
{
    return getCell(TTilePoint(x, y));
}
