// rmg_support.cpp - retained Complete random-map helper bodies: the line
// pattern table and the river/road line walker. Retail keeps them together at
// 0x4f9be0..0x4fa561, one object in the original link order (Mac also keeps
// selectFrame between the table destructor and the neighbour-mask helper).

// Retail keeps these ordinary helpers out of line in CreateRiver.  Their
// declarations are lineplacement.h's, while placing the definitions in
// this companion translation unit reproduces the natural body-visibility
// boundary without source-false inline controls.
//
// The source does not read rmg.h: rmg.h reads terrain.h, and this object runs
// no mask initializers in the game (nothing in the table between
// levelupwindow's run 0x4f84b0 and mainmenu's 0x4faed0) or in the map editor
// (none between 0x45804c and 0x458fb1, around its code at 0x4587ed).
#include "va.h"

#include <algorithm>
#include <math.h>
#include <stdlib.h>
// Retail's object ends with the <string> guard (0x4fa570); rmg.h used to
// bring the header. Written here it stands, as in the other game sources
// that name it, for the header the game's build gave every source.
#include <string>

#include "exceptions.h"
#include "lineplacement.h"
#include "homm3_bool.h"
#include "homm3_int.h"
#include "TilePoint.h"

VA(0x004f9be0, 0xb7)
MAC_ADDRESS(0x22210c, 0x1ec)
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

// Both table cleanup thunks tail-call this body. The paired constructor owns
// only the copied pattern-id array at +4; the nine index/count pairs are plain
// integers and need no cleanup.
VA(0x004f9ca0, 0x0b)
MAC_ADDRESS(0x2222f8, 0x54)  // cinit cleanups 0x55ed90/0x55f310; Complete-only
VA_AT(h3maped, 0x004587ed, 0x0a)
TLineTilesetTraits::~TLineTilesetTraits()
{
    delete[] m_framePatterns;
}

// This library-side copy is retained separately from the terrain selector's
// 0x642c00 table. Retail 0x4f9df0 indexes it with the two bytes from 0x63ff1c.
// Values and row order are read from the pinned image, not inferred rotations.
// Neighbour direction order for each (flipX, flipY) reflection; the same
// values as g_rmgReflectedNeighbours. A canonical pattern's direction d reads
// neighbour order[d]. North is up; each grid puts order[d] at d.
//   none      flipY     flipX     both
//   NW N NE   SW S SE   NE N NW   SE S SW
//   W  .  E   W  .  E   E  .  W   E  .  W
//   SW S SE   NW N NE   SE S SW   NE N NW
DATA(0x0063fe9c)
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

DATA(0x0063ff1c)
static const bool g_rmgLineReflections[4][2] = {
    {false, false}, {false, true}, {true, false}, {true, true}
};

// Loki's LinePlacement.cpp defines computeAdjacentLines, computeLineShape,
// recalcLineShape and eraseLines in its anonymous namespace (h3maped
// 0x8163308..0x8163904, `..._GLOBAL_.N.__18TLineTilesetTraits...` names). No
// other translation unit of Complete calls them, so they stay file-private.
namespace {

// Loki 0x816341c names the tileset reference and all three output pointers.
VA(0x004f9cb0, 0x24e)
MAC_ADDRESS(0x222498, 0x2a4)
VA_AT(h3maped, 0x00458893, 0x19c)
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
// walker's first neighbour pass its retained compound add; the factory and
// rectangle clear are byte-identical either way.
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

void TMapLineFilter::TCellRef::getInfo(TMapLineFilter::TCellInfo* tile) const
{
    m_painter->_getCellInfo(m_point, tile);
}

void TMapLineFilter::TCellRef::setInfo(const TMapLineFilter::TCellInfo& tile) const
{
    m_painter->_setCellInfo(m_point, tile);
}

// The point walker tests AL after slot 3 (0x4fa400..0x4fa405). Keep that
// low-byte gate while preserving the retained virtual's integer-return ABI.
b8 TMapLineFilter::TCellRef::isBlocked()
{
    return m_painter->isBlocked(m_point);
}

void TMapLineFilter::TCellRef::setType(s32 value)
{
    m_painter->setLineType(m_point, value);
}

// The size is a grid point: the walker's one-cell rectangle then constructs
// a unit size the way retail 0x4fa3c0 materializes it (see paintPoint).
TRmgGridRectangle::TRmgGridRectangle(const TTilePoint& origin, const TTilePoint& size)
    : m_origin(origin), m_size(size)
{
}

// Mac retains this between the line-pattern table destructor and neighbour
// mask helper; recalcLineShape calls it at 0x222850. Its Windows expansion
// is local to this TU, so keep an ordinary source body visible to that caller.
MAC_ADDRESS(0x22234c, 0x54)
u32 TLineTilesetTraits::pickRandom(TLineShape lineShape) const
{
    return _m_aLineShapeProps[lineShape].m_firstFrame
        + rand() % _m_aLineShapeProps[lineShape].m_numTiles;
}

namespace {

// Complete retains this four-argument neighbour query in the editor and expands
// it in the game. Mac 0x2223a0 and Loki computeAdjacentLines identify the whole
// loop boundary; the former per-neighbour wrapper was only a budget hypothesis.
VA_AT(h3maped, 0x004587f7, 0x9c)
MAC_ADDRESS(0x2223a0, 0xf8)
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

// Shared fastcall refresh reached by the rectangle clear and point walker
// (Loki's recalcLineShape also returns whether the cell changed).
// Windows and Mac keep the selected pattern separate from the old tile type.
// Loki 0x816387e calls getLineShape with the frame from TCellInfo, then
// compares its two flip fields directly.
VA(0x004f9f00, 0x146)
MAC_ADDRESS(0x22273c, 0x168) // anchor-caller 0x4fa080/0x4fa3c0; fastcall, no stack args
VA_AT(h3maped, 0x00458a2f, 0xc7)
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
    TMapLineFilter::TCellInfo current;
    tile.getInfo(&current);
    if (traits.getLineShape(current.m_frame) != selected
        || current.m_flipX != flipX || current.m_flipY != flipY) {
        u32 frame = traits.pickRandom(selected);
        current.m_frame = frame;
        current.m_flipX = flipX;
        current.m_flipY = flipY;
        tile.setInfo(current);
    }
}

} // namespace

VA(0x004fa050, 0x22) // anchor-callee 0x4f9f86; thiscall hidden value return
TMapLineFilter::TCellRef TMapLineFilter::getCell(const TTilePoint& point)
{
    return TCellRef(this, point);
}

namespace {

// Loki's eraseLines, without the client and its dirty-rectangle outputs.
// The first pass uses the filter factory, as Loki's does. Complete
// retains the resulting proxy copy in the editor and expands it in the game;
// both Windows bodies are exact with the ordinary factory call.
// Clears the rectangle, then refreshes the line tiles around it. North is up;
// # is the rectangle, digits the order in which its sides are refreshed.
//   1 3 3 3 2
//   1 # # # 2
//   1 4 4 4 2
VA(0x004fa080, 0x1fb)
MAC_ADDRESS(0x2228b8, 0x388) // anchor-callee 0x4fa42c; fastcall, no stack args
VA_AT(h3maped, 0x00458af6, 0x241)
void eraseLines(TMapLineFilter* pMapFilter, const TRmgGridRectangle& rectangle)
{
    TTilePoint point;
    for (point.m_y = rectangle.m_origin.m_y;
         point.m_y < rectangle.m_origin.m_y + rectangle.m_size.m_y; ++point.m_y) {
        for (point.m_x = rectangle.m_origin.m_x;
             point.m_x < rectangle.m_origin.m_x + rectangle.m_size.m_x; ++point.m_x) {
            TMapLineFilter::TCellRef tile = pMapFilter->getCell(point);
            if (tile.getType())
                tile.setInfo(TMapLineFilter::TCellInfo(0, 0, false, false));
        }
    }
    if (rectangle.m_origin.m_x > 0) {
        point.m_x = rectangle.m_origin.m_x - 1;
        u32 first = rectangle.m_origin.m_y > 0 ? rectangle.m_origin.m_y - 1 : 0;
        u32 end = rectangle.m_origin.m_y + rectangle.m_size.m_y < pMapFilter->m_size.m_y
            ? rectangle.m_origin.m_y + rectangle.m_size.m_y + 1
            : rectangle.m_origin.m_y + rectangle.m_size.m_y;
        for (point.m_y = first; point.m_y < end; ++point.m_y) {
            if (pMapFilter->getCell(point).getType())
                recalcLineShape(pMapFilter, point);
        }
    }
    if (rectangle.m_origin.m_x + rectangle.m_size.m_x < pMapFilter->m_size.m_x) {
        point.m_x = rectangle.m_origin.m_x + rectangle.m_size.m_x;
        u32 first = rectangle.m_origin.m_y > 0 ? rectangle.m_origin.m_y - 1 : 0;
        // Quirk: this side tests against the height less one where the left
        // side tests against the height, so the cell below the right column
        // is not refreshed when the rectangle ends one row above the bottom.
        u32 end = rectangle.m_origin.m_y + rectangle.m_size.m_y < pMapFilter->m_size.m_y - 1
            ? rectangle.m_origin.m_y + rectangle.m_size.m_y + 1
            : rectangle.m_origin.m_y + rectangle.m_size.m_y;
        for (point.m_y = first; point.m_y < end; ++point.m_y) {
            if (pMapFilter->getCell(point).getType())
                recalcLineShape(pMapFilter, point);
        }
    }
    if (rectangle.m_origin.m_y > 0) {
        point.m_y = rectangle.m_origin.m_y - 1;
        for (point.m_x = rectangle.m_origin.m_x;
             point.m_x < rectangle.m_origin.m_x + rectangle.m_size.m_x; ++point.m_x) {
            if (pMapFilter->getCell(point).getType())
                recalcLineShape(pMapFilter, point);
        }
    }
    if (rectangle.m_origin.m_y + rectangle.m_size.m_y < pMapFilter->m_size.m_y) {
        point.m_y = rectangle.m_origin.m_y + rectangle.m_size.m_y;
        for (point.m_x = rectangle.m_origin.m_x;
             point.m_x < rectangle.m_origin.m_x + rectangle.m_size.m_x; ++point.m_x) {
            if (pMapFilter->getCell(point).getType())
                recalcLineShape(pMapFilter, point);
        }
    }
}

} // namespace

VA(0x004fa280, 0x30)
MAC_ADDRESS(0x222c40, 0x4c) // anchor-caller 0x55ee50/0x55f3b0; thiscall ret 0xc
TRmgLineWalker::TRmgLineWalker(
    TMapLineFilter* newPainter,
    s32 newLineType,
    const TTilePoint& start)
    : m_painter(newPainter), m_lineType(newLineType), m_position(start)
{
    paintPoint(m_position);
}

// SoD 3.1 /Od 0x59d900 form: each axis record filled in place through the
// point's accessors, and the walk counting its major distance down.
VA(0x004fa2b0, 0x110)
MAC_ADDRESS(0x222c8c, 0x190) // anchor-caller 0x548040 and createRiver; thiscall ret 4
void TRmgLineWalker::drawTo(const TTilePoint& destination)
{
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
    u32 error = 0;
    for (u32 count = major->m_distance; count > 0; --count) {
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

VA(0x004fa3c0, 0x156)
MAC_ADDRESS(0x222e1c, 0x18c) // anchor-caller 0x4fa280/0x4fa2b0; thiscall, ret 4
void TRmgLineWalker::paintPoint(const TTilePoint& point)
{
    TMapLineFilter::TCellRef tile = m_painter->getCell(point);
    s32 oldType = tile.getType();
    if (oldType == m_lineType || tile.isBlocked())
        return;
    if (oldType)
        eraseLines(m_painter, TRmgGridRectangle(point, TTilePoint(1, 1)));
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

VA_AT(h3maped, 0x00458f52, 0x0b)
TLineEraseOp::TLineEraseOp(TMapLineFilter* newPainter)
    : m_painter(newPainter)
{
}

VA_AT(h3maped, 0x00458f5d, 0x33)
void TLineEraseOp::operator()(unsigned int left, unsigned int top, unsigned int width,
                              unsigned int height)
{
    eraseLines(m_painter, TRmgGridRectangle(TTilePoint(left, top),
                                                       TTilePoint(width, height)));
}
