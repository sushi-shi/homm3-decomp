// The map document: it opens and saves the map's file, keeps a revision
// number with each map in its undo queue, generates random maps and
// autosaves.
//
// The terrain, river and road operations are the random map generator's
// (terrainplacement.h, lineplacement.h); the document adapts its map to
// their map interfaces and reports what they change. The Tools menu's
// repaint runs the terrain operation's editor-only repaint.
#include "Editor/common.h"
#include "Editor/MapDoc.h"
#include "terrain.h"

#include <assert.h>
#include <algorithm>
#include <istream>
#include <ostream>
#include <set>
#include <sstream>
#include <string>

#include "abstractfile.h"
#include "gzinflatebuf.h"
#include "progress_bar.h"
#include "random_object_placer.h"
#include "terrainplacement.h"
#include "lineplacement.h"
#include "Platform/Clock.h"
#include "Platform/Folder.h"
#include "Platform/Utf8.h"
#include "Editor/GameMapMask.h"
#include "Editor/GameObject.h"
#include "Editor/MapFile.h"
#include "Editor/Options.h"
#include "mapformat.h"

namespace {
std::set<TMapDoc*> allMapDocs;

// The terrain of a map layer as the terrain operations' map, for the
// repaint: it is pointed at a layer for each repaint and changes only the
// tiles' frames.
class TRepaintMapOp : private TTerrainPlacementOp::TAbstractMap {
public:
    void operator()(TGameMap* pMap, bool bSecondLayer, u32 specialTileFrequency)
    {
        _m_pMap = pMap;
        _m_bSecondLayer = bSecondLayer;
        TTerrainPlacementOp::repaintMap(this, specialTileFrequency);
        _m_pMap = NULL;
    }

    virtual void setTileInfo(const TTilePoint& loc, const TTileInfo& tile);
    virtual void setTileNum(const TTilePoint& loc, u32 frame);
    virtual TTilePoint getDimensions() const;
    virtual TTileInfo getTileInfo(const TTilePoint& loc) const;
    virtual TTerrainType getTileTerrainType(const TTilePoint& loc) const;
    virtual u32 getTileNum(const TTilePoint& loc) const;

private:
    TGameMap* _m_pMap;
    bool _m_bSecondLayer;
};

// The repaint sets only frames; it never sets a whole tile.
void TRepaintMapOp::setTileInfo(const TTilePoint& loc, const TTileInfo& tile)
{
}

void TRepaintMapOp::setTileNum(const TTilePoint& loc, u32 frame)
{
    TGameMap* pMap = _m_pMap;
    TGameMap::TLayer* pLayer = pMap->getPLayer(_m_bSecondLayer);
    pLayer->getPCell(loc.x(), loc.y())->setTileNum(frame);
}

TTilePoint TRepaintMapOp::getDimensions() const
{
    return TTilePoint(_m_pMap->getWidth(), _m_pMap->getHeight());
}

TTerrainPlacementOp::TAbstractMap::TTileInfo TRepaintMapOp::getTileInfo(const TTilePoint& loc) const
{
    const TGameMap* pMap = _m_pMap;
    const TGameMap::TLayer& layer = pMap->getLayer(_m_bSecondLayer);
    const TGameMap::TLayer::TCell& cell = layer.getCell(loc.x(), loc.y());
    return TTileInfo(cell.getTerrainType(), cell.getTileNum(),
                     cell.getBHFlipped(), cell.getBVFlipped());
}

TTerrainType TRepaintMapOp::getTileTerrainType(const TTilePoint& loc) const
{
    const TGameMap* pMap = _m_pMap;
    const TGameMap::TLayer& layer = pMap->getLayer(_m_bSecondLayer);
    return layer.getCell(loc.x(), loc.y()).getTerrainType();
}

u32 TRepaintMapOp::getTileNum(const TTilePoint& loc) const
{
    const TGameMap* pMap = _m_pMap;
    const TGameMap::TLayer& layer = pMap->getLayer(_m_bSecondLayer);
    return layer.getCell(loc.x(), loc.y()).getTileNum();
}

// The rivers of a map layer as the river operations' map. It keeps the
// extent of the cells it changes for the document's update: the box grows
// over each changed cell, its bottom right corner one past the last cell,
// and reset empties it.
//
//     reset:      top left = (width, height), bottom right = (0, 0)
//     touch 2,1:  top left = (2, 1),          bottom right = (3, 2)
//     touch 4,3:  top left = (2, 1),          bottom right = (5, 4)
//
//         0 1 2 3 4 5
//       0 . . . . . .
//       1 . . # # # .     # the update extent, 3 by 3 at (2, 1)
//       2 . . # # # .
//       3 . . # # # .
//       4 . . . . . .
class TRiverMap : public TRiverOp::TAbstractMap {
public:
    TRiverMap(TGameMap* pMap, bool bSecondLayer) : _m_pMap(pMap), _m_bSecondLayer(bSecondLayer)
    {
        assert(_m_pMap != NULL);
        assert(!_m_bSecondLayer || _m_pMap->isTwoLayer());
        reset();
    }

    virtual void setTileRiverInfo(const TTilePoint& loc, const TTileInfo& tile);
    virtual void setTileRiverType(const TTilePoint& loc, TRiverType type);
    virtual TTilePoint getDimensions() const;
    virtual TTileInfo getTileRiverInfo(const TTilePoint& loc) const;
    virtual TRiverType getTileRiverType(const TTilePoint& loc) const;
    virtual TTerrainType getTileTerrainType(const TTilePoint& loc) const;

    bool getUpdateExtent(TTileExtent* pExtent) const;
    void reset();

protected:
    void _touch(const TTilePoint& loc);

    TGameMap* _m_pMap;
    bool _m_bSecondLayer;
    TTilePoint _m_topLeft;
    TTilePoint _m_bottomRight;
};

// The roads of a map layer as the road operations' map.
class TRoadMap : public TRoadOp::TAbstractMap {
public:
    TRoadMap(TGameMap* pMap, bool bSecondLayer) : _m_pMap(pMap), _m_bSecondLayer(bSecondLayer)
    {
        assert(_m_pMap != NULL);
        assert(!_m_bSecondLayer || _m_pMap->isTwoLayer());
        reset();
    }

    virtual void setTileRoadInfo(const TTilePoint& loc, const TTileInfo& tile);
    virtual void setTileRoadType(const TTilePoint& loc, TRoadType type);
    virtual TTilePoint getDimensions() const;
    virtual TTileInfo getTileRoadInfo(const TTilePoint& loc) const;
    virtual TRoadType getTileRoadType(const TTilePoint& loc) const;
    virtual TTerrainType getTileTerrainType(const TTilePoint& loc) const;

    bool getUpdateExtent(TTileExtent* pExtent) const;
    void reset();

protected:
    void _touch(const TTilePoint& loc);

    TGameMap* _m_pMap;
    bool _m_bSecondLayer;
    TTilePoint _m_topLeft;
    TTilePoint _m_bottomRight;
};

TTilePoint TRiverMap::getDimensions() const
{
    return TTilePoint(_m_pMap->getWidth(), _m_pMap->getHeight());
}

// The cells changed since the last reset, false when none were.
bool TRiverMap::getUpdateExtent(TTileExtent* pExtent) const
{
    if (_m_bottomRight.x() > _m_topLeft.x()) {
        assert(_m_bottomRight.y() > _m_topLeft.y());
        *pExtent = TTileExtent(_m_topLeft, _m_bottomRight - _m_topLeft);
        return true;
    }
    return false;
}

void TRiverMap::setTileRiverInfo(const TTilePoint& loc, const TTileInfo& tile)
{
    TGameMap::TLayer* pLayer = _m_pMap->getPLayer(_m_bSecondLayer);
    TGameMap::TLayer::TCell* pCell = pLayer->getPCell(loc.x(), loc.y());
    pCell->setRiverType(tile.m_type);
    pCell->setRiverTileNum(tile.m_frame);
    pCell->setBRiverHFlipped(tile.m_flipX);
    pCell->setBRiverVFlipped(tile.m_flipY);
    _touch(loc);
}

void TRiverMap::setTileRiverType(const TTilePoint& loc, TRiverType type)
{
    TGameMap::TLayer* pLayer = _m_pMap->getPLayer(_m_bSecondLayer);
    pLayer->getPCell(loc.x(), loc.y())->setRiverType(type);
    _touch(loc);
}

TRiverOp::TAbstractMap::TTileInfo TRiverMap::getTileRiverInfo(const TTilePoint& loc) const
{
    const TGameMap* pMap = _m_pMap;
    const TGameMap::TLayer& layer = pMap->getLayer(_m_bSecondLayer);
    const TGameMap::TLayer::TCell& cell = layer.getCell(loc.x(), loc.y());
    TTileInfo tile;
    tile.m_type = static_cast<TRiverType>(cell.getRiverType());
    tile.m_frame = cell.getRiverTileNum();
    tile.m_flipX = cell.getBRiverHFlipped();
    tile.m_flipY = cell.getBRiverVFlipped();
    return tile;
}

TRiverType TRiverMap::getTileRiverType(const TTilePoint& loc) const
{
    const TGameMap* pMap = _m_pMap;
    const TGameMap::TLayer& layer = pMap->getLayer(_m_bSecondLayer);
    return static_cast<TRiverType>(layer.getCell(loc.x(), loc.y()).getRiverType());
}

TTerrainType TRiverMap::getTileTerrainType(const TTilePoint& loc) const
{
    const TGameMap* pMap = _m_pMap;
    const TGameMap::TLayer& layer = pMap->getLayer(_m_bSecondLayer);
    return layer.getCell(loc.x(), loc.y()).getTerrainType();
}

void TRiverMap::reset()
{
    _m_topLeft = TTilePoint(_m_pMap->getWidth(), _m_pMap->getHeight());
    _m_bottomRight = TTilePoint(0, 0);
}

void TRiverMap::_touch(const TTilePoint& loc)
{
    if (loc.x() < _m_topLeft.x())
        _m_topLeft.x(loc.x());
    if (loc.y() < _m_topLeft.y())
        _m_topLeft.y(loc.y());
    if (loc.x() >= _m_bottomRight.x())
        _m_bottomRight.x(loc.x() + 1);
    if (loc.y() >= _m_bottomRight.y())
        _m_bottomRight.y(loc.y() + 1);
}

TTilePoint TRoadMap::getDimensions() const
{
    return TTilePoint(_m_pMap->getWidth(), _m_pMap->getHeight());
}

bool TRoadMap::getUpdateExtent(TTileExtent* pExtent) const
{
    if (_m_bottomRight.x() > _m_topLeft.x()) {
        assert(_m_bottomRight.y() > _m_topLeft.y());
        *pExtent = TTileExtent(_m_topLeft, _m_bottomRight - _m_topLeft);
        return true;
    }
    return false;
}

void TRoadMap::reset()
{
    _m_topLeft = TTilePoint(_m_pMap->getWidth(), _m_pMap->getHeight());
    _m_bottomRight = TTilePoint(0, 0);
}

void TRoadMap::setTileRoadInfo(const TTilePoint& loc, const TTileInfo& tile)
{
    TGameMap::TLayer* pLayer = _m_pMap->getPLayer(_m_bSecondLayer);
    TGameMap::TLayer::TCell* pCell = pLayer->getPCell(loc.x(), loc.y());
    pCell->setRoadType(tile.m_type);
    pCell->setRoadTileNum(tile.m_frame);
    pCell->setBRoadHFlipped(tile.m_flipX);
    pCell->setBRoadVFlipped(tile.m_flipY);
    _touch(loc);
}

void TRoadMap::setTileRoadType(const TTilePoint& loc, TRoadType type)
{
    TGameMap::TLayer* pLayer = _m_pMap->getPLayer(_m_bSecondLayer);
    pLayer->getPCell(loc.x(), loc.y())->setRoadType(type);
    _touch(loc);
}

TRoadOp::TAbstractMap::TTileInfo TRoadMap::getTileRoadInfo(const TTilePoint& loc) const
{
    const TGameMap* pMap = _m_pMap;
    const TGameMap::TLayer& layer = pMap->getLayer(_m_bSecondLayer);
    const TGameMap::TLayer::TCell& cell = layer.getCell(loc.x(), loc.y());
    TTileInfo tile;
    tile.m_type = static_cast<TRoadType>(cell.getRoadType());
    tile.m_frame = cell.getRoadTileNum();
    tile.m_flipX = cell.getBRoadHFlipped();
    tile.m_flipY = cell.getBRoadVFlipped();
    return tile;
}

TRoadType TRoadMap::getTileRoadType(const TTilePoint& loc) const
{
    const TGameMap* pMap = _m_pMap;
    const TGameMap::TLayer& layer = pMap->getLayer(_m_bSecondLayer);
    return static_cast<TRoadType>(layer.getCell(loc.x(), loc.y()).getRoadType());
}

TTerrainType TRoadMap::getTileTerrainType(const TTilePoint& loc) const
{
    const TGameMap* pMap = _m_pMap;
    const TGameMap::TLayer& layer = pMap->getLayer(_m_bSecondLayer);
    return layer.getCell(loc.x(), loc.y()).getTerrainType();
}

void TRoadMap::_touch(const TTilePoint& loc)
{
    if (loc.x() < _m_topLeft.x())
        _m_topLeft.x(loc.x());
    if (loc.y() < _m_topLeft.y())
        _m_topLeft.y(loc.y());
    if (loc.x() >= _m_bottomRight.x())
        _m_bottomRight.x(loc.x() + 1);
    if (loc.y() >= _m_bottomRight.y())
        _m_bottomRight.y(loc.y() + 1);
}

// One layer of the map and the obstacle mask as the random object
// placer's map: the placer reads the layer's objects and terrain and the
// mask's tile states, and places and erases objects on the layer. New
// objects have no owner.
class TObstaclePlacerMap : public t_random_object_map {
public:
    TObstaclePlacerMap(TGameMap* pMap, const TGameMapMask* pMask, bool bSecondLayer);

    virtual bool getFirstObject(u32* pObjID);
    virtual bool getNextObject(u32* pObjID);
    virtual const TObjectType& getObjectType(u32 objID);
    virtual TTilePoint getObjectLoc(u32 objID);
    virtual i32 getTerrain(TTilePoint loc);
    virtual bool isClear(TTilePoint loc);
    virtual bool isObstacleArea(TTilePoint loc);
    virtual void placeObject(const TObjectType& objType, TTilePoint loc);
    virtual void eraseObject(u32 objID);

private:
    TGameMap* _m_pMap;
    const TGameMapMask* _m_pMask;
    bool _m_bSecondLayer;
};

TObstaclePlacerMap::TObstaclePlacerMap(TGameMap* pMap, const TGameMapMask* pMask, bool bSecondLayer)
    : t_random_object_map(pMap->getWidth(), pMap->getHeight()),
      _m_pMap(pMap),
      _m_pMask(pMask),
      _m_bSecondLayer(bSecondLayer)
{
}

bool TObstaclePlacerMap::getFirstObject(u32* pObjID)
{
    TMapLayerObjectID objID = static_cast<const TGameMap*>(_m_pMap)->getLayer(_m_bSecondLayer).getFirstObjectID();
    if (objID == TGameMap::TLayer::s_kInvalidObjID)
        return false;
    *pObjID = objID;
    return true;
}

bool TObstaclePlacerMap::getNextObject(u32* pObjID)
{
    TMapLayerObjectID objID = static_cast<const TGameMap*>(_m_pMap)->getLayer(_m_bSecondLayer).getNextObjectID(*pObjID);
    if (objID == TGameMap::TLayer::s_kInvalidObjID)
        return false;
    *pObjID = objID;
    return true;
}

const TObjectType& TObstaclePlacerMap::getObjectType(u32 objID)
{
    return static_cast<const TGameMap*>(_m_pMap)->getLayer(_m_bSecondLayer).getObject(objID).getObjectType();
}

TTilePoint TObstaclePlacerMap::getObjectLoc(u32 objID)
{
    return static_cast<const TGameMap*>(_m_pMap)->getLayer(_m_bSecondLayer).getObjectLoc(objID);
}

i32 TObstaclePlacerMap::getTerrain(TTilePoint loc)
{
    return static_cast<const TGameMap*>(_m_pMap)->getLayer(_m_bSecondLayer).getCell(loc).getTerrainType();
}

bool TObstaclePlacerMap::isClear(TTilePoint loc)
{
    return _m_pMask->getTileState(loc.x(), loc.y(), _m_bSecondLayer) == TGameMapMask::eTileClear;
}

bool TObstaclePlacerMap::isObstacleArea(TTilePoint loc)
{
    return _m_pMask->getTileState(loc.x(), loc.y(), _m_bSecondLayer) == TGameMapMask::eTileObstacle;
}

void TObstaclePlacerMap::placeObject(const TObjectType& objType, TTilePoint loc)
{
    std::auto_ptr<TGameObject> pObj = _m_pMap->createObject(objType, ePlayerNone);
    _m_pMap->insertObject(_m_bSecondLayer, pObj, loc);
}

void TObstaclePlacerMap::eraseObject(u32 objID)
{
    _m_pMap->eraseObject(_m_bSecondLayer, objID);
}

// The random map generator's name for a map's version.
type_release_version getGeneratorVersion(EGameVersion version)
{
    switch (version) {
    case GAME_VERSION_ROE:
        return RMG_MAP_RESTORATION_OF_ERATHIA;
    case GAME_VERSION_AB:
        return RMG_MAP_ARMAGEDDONS_BLADE;
    default:
        return RMG_MAP_SHADOW_OF_DEATH;
    }
}

// A stream buffer as the random map generator's output file.
class TStreamBufFile : public TAbstractFile {
public:
    TStreamBufFile(std::streambuf* pStreamBuf) : _m_pStreamBuf(pStreamBuf) {}

    virtual u32 read(void* data, u32 size);
    virtual u32 write(const void* data, u32 size);

private:
    std::streambuf* _m_pStreamBuf;
};

u32 TStreamBufFile::read(void* data, u32 size)
{
    return _m_pStreamBuf->sgetn(static_cast<char*>(data), size);
}

u32 TStreamBufFile::write(const void* data, u32 size)
{
    return _m_pStreamBuf->sputn(static_cast<const char*>(data), size);
}

}  // namespace

TMapDoc::TNewMapParams::TNewMapParams(const TNewMapParams& other)
    : m_version(other.m_version),
      m_size(other.m_size),
      m_bTwoLayer(other.m_bTwoLayer)
{
    if (other.m_pRandomMapParams.get() != NULL) {
        m_pRandomMapParams = std::auto_ptr<TRandomMapParams>(new TRandomMapParams(*other.m_pRandomMapParams));
        if (m_pRandomMapParams.get() == NULL)
            throw TAllocationFailure();
    }
}

// The terrain placement operation on one map layer: the operation paints
// through the document's map and reports the changed cells in an update.
class TMapDoc::_TTerrainPlacementOp : private TTerrainPlacementOp::TAbstractMap {
public:
    _TTerrainPlacementOp(TMapDoc* pDoc, bool bSecondLayer, TTerrainType terrainType,
                         u32 specialTileFrequency);
    virtual ~_TTerrainPlacementOp();

    void operator()(u32 left, u32 top, u32 width, u32 height);

    virtual void setTileInfo(const TTilePoint& loc, const TTileInfo& tile);
    virtual void setTileNum(const TTilePoint& loc, u32 frame);
    virtual TTilePoint getDimensions() const;
    virtual TTileInfo getTileInfo(const TTilePoint& loc) const;
    virtual TTerrainType getTileTerrainType(const TTilePoint& loc) const;
    virtual u32 getTileNum(const TTilePoint& loc) const;

private:
    void _reset();
    void _touch(const TTilePoint& loc);

    TMapDoc* _m_pDoc;
    TGameMap* _m_pMap;
    bool _m_bSecondLayer;
    std::auto_ptr<TTerrainPlacementOp> _m_pOp;
    TTilePoint _m_topLeft;
    TTilePoint _m_bottomRight;
};

TMapDoc::_TTerrainPlacementOp::_TTerrainPlacementOp(TMapDoc* pDoc, bool bSecondLayer,
                                                    TTerrainType terrainType,
                                                    u32 specialTileFrequency)
    : _m_pDoc(pDoc),
      _m_pMap(pDoc->_m_pMap),
      _m_bSecondLayer(bSecondLayer)
{
    assert(_m_pMap != NULL);
    assert(!_m_bSecondLayer || _m_pMap->isTwoLayer());
    _m_pOp = std::auto_ptr<TTerrainPlacementOp>(
        new TTerrainPlacementOp(this, terrainType, specialTileFrequency));
    if (_m_pOp.get() == NULL)
        throw TAllocationFailure();
    _reset();
}

void TMapDoc::_TTerrainPlacementOp::_reset()
{
    _m_topLeft = TTilePoint(_m_pMap->getWidth(), _m_pMap->getHeight());
    _m_bottomRight = TTilePoint(0, 0);
}

// Destroying the operation finishes the painting (it repairs the edges of
// the last terrain), so the view gets one last update.
TMapDoc::_TTerrainPlacementOp::~_TTerrainPlacementOp()
{
    delete _m_pOp.release();
    if (_m_bottomRight.x() > _m_topLeft.x()) {
        assert(_m_bottomRight.y() > _m_topLeft.y());
        _m_pDoc->onTerrainUpdated(_m_bSecondLayer, _m_topLeft.x(), _m_topLeft.y(),
                                   _m_bottomRight.x() - _m_topLeft.x(),
                                   _m_bottomRight.y() - _m_topLeft.y());
    }
}

// Paint a rectangle and send the view the cells that changed.
void TMapDoc::_TTerrainPlacementOp::operator()(u32 left, u32 top,
                                               u32 width, u32 height)
{
    (*_m_pOp)(left, top, width, height);
    if (_m_bottomRight.x() > _m_topLeft.x()) {
        _m_pDoc->onTerrainUpdated(_m_bSecondLayer, _m_topLeft.x(), _m_topLeft.y(),
                                   _m_bottomRight.x() - _m_topLeft.x(),
                                   _m_bottomRight.y() - _m_topLeft.y());
        _reset();
    }
}

// A cell whose terrain type changes is reported to the document, which
// drops what the new terrain does not allow.
void TMapDoc::_TTerrainPlacementOp::setTileInfo(const TTilePoint& loc, const TTileInfo& tile)
{
    _touch(loc);
    TGameMap::TLayer* pLayer = _m_pMap->getPLayer(_m_bSecondLayer);
    TGameMap::TLayer::TCell* pCell = pLayer->getPCell(loc.x(), loc.y());
    TTerrainType oldType = pCell->getTerrainType();
    pCell->setTerrainType(tile.m_terrain);
    pCell->setTileNum(tile.m_frame);
    pCell->setBHFlipped(tile.m_flipX);
    pCell->setBVFlipped(tile.m_flipY);
    if (tile.m_terrain != oldType)
        _m_pDoc->onTerrainTypeChanged(_m_bSecondLayer, loc.x(), loc.y(), oldType);
}

void TMapDoc::_TTerrainPlacementOp::_touch(const TTilePoint& loc)
{
    if (loc.x() < _m_topLeft.x())
        _m_topLeft.x(loc.x());
    if (loc.y() < _m_topLeft.y())
        _m_topLeft.y(loc.y());
    if (loc.x() >= _m_bottomRight.x())
        _m_bottomRight.x(loc.x() + 1);
    if (loc.y() >= _m_bottomRight.y())
        _m_bottomRight.y(loc.y() + 1);
}

void TMapDoc::_TTerrainPlacementOp::setTileNum(const TTilePoint& loc, u32 frame)
{
    _touch(loc);
    TGameMap::TLayer* pLayer = _m_pMap->getPLayer(_m_bSecondLayer);
    pLayer->getPCell(loc.x(), loc.y())->setTileNum(frame);
}

TTilePoint TMapDoc::_TTerrainPlacementOp::getDimensions() const
{
    return TTilePoint(_m_pMap->getWidth(), _m_pMap->getHeight());
}

TTerrainPlacementOp::TAbstractMap::TTileInfo TMapDoc::_TTerrainPlacementOp::getTileInfo(const TTilePoint& loc) const
{
    const TGameMap* pMap = _m_pMap;
    const TGameMap::TLayer& layer = pMap->getLayer(_m_bSecondLayer);
    const TGameMap::TLayer::TCell& cell = layer.getCell(loc.x(), loc.y());
    return TTileInfo(cell.getTerrainType(), cell.getTileNum(),
                     cell.getBHFlipped(), cell.getBVFlipped());
}

TTerrainType TMapDoc::_TTerrainPlacementOp::getTileTerrainType(const TTilePoint& loc) const
{
    const TGameMap* pMap = _m_pMap;
    const TGameMap::TLayer& layer = pMap->getLayer(_m_bSecondLayer);
    return layer.getCell(loc.x(), loc.y()).getTerrainType();
}

u32 TMapDoc::_TTerrainPlacementOp::getTileNum(const TTilePoint& loc) const
{
    const TGameMap* pMap = _m_pMap;
    const TGameMap::TLayer& layer = pMap->getLayer(_m_bSecondLayer);
    return layer.getCell(loc.x(), loc.y()).getTileNum();
}

// A river placement operation on one map layer, drawing from a starting
// cell to each next one. Starting it can already change cells, so the
// constructor sends an update too.
class TMapDoc::_TRiverPlacementOp : private TRiverMap {
public:
    _TRiverPlacementOp(TMapDoc* pDoc, bool bSecondLayer, TRiverType riverType, const TTilePoint& start);

    void operator()(const TTilePoint& loc);

private:
    TMapDoc* _m_pDoc;
    std::auto_ptr<TRiverPlacementOp> _m_pOp;
};

TMapDoc::_TRiverPlacementOp::_TRiverPlacementOp(TMapDoc* pDoc, bool bSecondLayer, TRiverType riverType,
                                                const TTilePoint& start)
    : TRiverMap(pDoc->_m_pMap, bSecondLayer),
      _m_pDoc(pDoc)
{
    _m_pOp = std::auto_ptr<TRiverPlacementOp>(new TRiverPlacementOp(this, riverType, start));
    if (_m_pOp.get() == NULL)
        throw TAllocationFailure();
    TTileExtent extent;
    if (getUpdateExtent(&extent)) {
        _m_pDoc->onRiversUpdated(_m_bSecondLayer, extent.left(), extent.top(), extent.width(),
                                  extent.height());
        reset();
    }
}

void TMapDoc::_TRiverPlacementOp::operator()(const TTilePoint& loc)
{
    (*_m_pOp)(loc);
    TTileExtent extent;
    if (getUpdateExtent(&extent)) {
        _m_pDoc->onRiversUpdated(_m_bSecondLayer, extent.left(), extent.top(), extent.width(),
                                  extent.height());
        reset();
    }
}

// A river erase operation on one map layer.
class TMapDoc::_TRiverEraseOp : private TRiverMap {
public:
    _TRiverEraseOp(TMapDoc* pDoc, bool bSecondLayer);

    void operator()(u32 left, u32 top, u32 width, u32 height);

private:
    TMapDoc* _m_pDoc;
    std::auto_ptr<TRiverEraseOp> _m_pOp;
};

TMapDoc::_TRiverEraseOp::_TRiverEraseOp(TMapDoc* pDoc, bool bSecondLayer)
    : TRiverMap(pDoc->_m_pMap, bSecondLayer),
      _m_pDoc(pDoc)
{
    _m_pOp = std::auto_ptr<TRiverEraseOp>(new TRiverEraseOp(this));
    if (_m_pOp.get() == NULL)
        throw TAllocationFailure();
}

void TMapDoc::_TRiverEraseOp::operator()(u32 left, u32 top, u32 width,
                                         u32 height)
{
    (*_m_pOp)(left, top, width, height);
    TTileExtent extent;
    if (getUpdateExtent(&extent)) {
        _m_pDoc->onRiversUpdated(_m_bSecondLayer, extent.left(), extent.top(), extent.width(),
                                  extent.height());
        reset();
    }
}

// A road placement operation on one map layer, as the river one.
class TMapDoc::_TRoadPlacementOp : private TRoadMap {
public:
    _TRoadPlacementOp(TMapDoc* pDoc, bool bSecondLayer, TRoadType roadType, const TTilePoint& start);

    void operator()(const TTilePoint& loc);

private:
    TMapDoc* _m_pDoc;
    std::auto_ptr<TRoadPlacementOp> _m_pOp;
};

TMapDoc::_TRoadPlacementOp::_TRoadPlacementOp(TMapDoc* pDoc, bool bSecondLayer, TRoadType roadType,
                                              const TTilePoint& start)
    : TRoadMap(pDoc->_m_pMap, bSecondLayer),
      _m_pDoc(pDoc)
{
    _m_pOp = std::auto_ptr<TRoadPlacementOp>(new TRoadPlacementOp(this, roadType, start));
    if (_m_pOp.get() == NULL)
        throw TAllocationFailure();
    TTileExtent extent;
    if (getUpdateExtent(&extent)) {
        _m_pDoc->onRoadsUpdated(_m_bSecondLayer, extent.left(), extent.top(), extent.width(),
                                 extent.height());
        reset();
    }
}

void TMapDoc::_TRoadPlacementOp::operator()(const TTilePoint& loc)
{
    (*_m_pOp)(loc);
    TTileExtent extent;
    if (getUpdateExtent(&extent)) {
        _m_pDoc->onRoadsUpdated(_m_bSecondLayer, extent.left(), extent.top(), extent.width(),
                                 extent.height());
        reset();
    }
}

// A road erase operation on one map layer.
class TMapDoc::_TRoadEraseOp : private TRoadMap {
public:
    _TRoadEraseOp(TMapDoc* pDoc, bool bSecondLayer);

    void operator()(u32 left, u32 top, u32 width, u32 height);

private:
    TMapDoc* _m_pDoc;
    std::auto_ptr<TRoadEraseOp> _m_pOp;
};

TMapDoc::_TRoadEraseOp::_TRoadEraseOp(TMapDoc* pDoc, bool bSecondLayer)
    : TRoadMap(pDoc->_m_pMap, bSecondLayer),
      _m_pDoc(pDoc)
{
    _m_pOp = std::auto_ptr<TRoadEraseOp>(new TRoadEraseOp(this));
    if (_m_pOp.get() == NULL)
        throw TAllocationFailure();
}

void TMapDoc::_TRoadEraseOp::operator()(u32 left, u32 top, u32 width,
                                        u32 height)
{
    (*_m_pOp)(left, top, width, height);
    TTileExtent extent;
    if (getUpdateExtent(&extent)) {
        _m_pDoc->onRoadsUpdated(_m_bSecondLayer, extent.left(), extent.top(), extent.width(),
                                 extent.height());
        reset();
    }
}

// By default a new map is a Shadow of Death map, medium (72 by 72), with
// an underground level, and not random.
const TMapDoc::TNewMapParams TMapDoc::s_kDefaultNewMapParams(
    GAME_VERSION_SOD, TGameMap::TSize(MAP_SIZE_MEDIUM), true, std::auto_ptr<TMapDoc::TRandomMapParams>());

// The autosave interval in minutes (0: no autosave), and how often painted
// terrain uses its special tiles (0 to 8).
u32 TMapDoc::_s_autosaveInterval = 0;
u32 TMapDoc::_s_specialTileFrequency = SOptions::kDefaultSpecialTileFrequency;

// Let every open document autosave if its time has come.
void TMapDoc::autosaveAll()
{
    for (std::set<TMapDoc*>::iterator ppDoc = allMapDocs.begin(); ppDoc != allMapDocs.end(); ++ppDoc)
        (*ppDoc)->_autosave();
}

void TMapDoc::setAutosaveInterval(u32 interval)
{
    _s_autosaveInterval = interval;
}

void TMapDoc::setSpecialTileFrequency(u32 newFrequency)
{
    assert(newFrequency <= TTerrainPlacementOp::s_kMaxSpecialTileFrequency);
    _s_specialTileFrequency = newFrequency;
}

// List the document for autosaveAll. The document starts with no map and
// nothing saved in the undo queue.
TMapDoc::TMapDoc(const std::string& autosavePathName)
    : _m_pView(NULL),
      _m_bModified(false),
      _m_pMap(NULL),
      _m_revision(0),
      _m_lastRevision(0),
      _m_currentIndex(0),
      _m_savedIndex(s_kMaxUndoQueueSize),
      _m_newMapParams(s_kDefaultNewMapParams),
      _m_bOfferAutosave(true),
      _m_bCreatingMap(false),
      _m_pTerrainPlacementOp(NULL),
      _m_pRiverPlacementOp(NULL),
      _m_pRiverEraseOp(NULL),
      _m_pRoadPlacementOp(NULL),
      _m_pRoadEraseOp(NULL),
      _m_bEraseUnderground(false),
      _m_bOwnsAutosave(false),
      _m_autosavePathName(autosavePathName),
      _m_lastSaveTime(platform::milliseconds())
{
    allMapDocs.insert(this);
}

// The document was closed in good order.
TMapDoc::~TMapDoc()
{
    DeleteContents();
    allMapDocs.erase(this);
    deleteAutosave();
}

void TMapDoc::deleteAutosave()
{
    if (_m_bOwnsAutosave && platform::fileExists(_m_autosavePathName.c_str()))
        platform::deleteFile(_m_autosavePathName.c_str());
}

// A document offers once.
bool TMapDoc::offerAutosave()
{
    bool bOffer = _m_bOfferAutosave && _m_bOwnsAutosave && platform::fileExists(_m_autosavePathName.c_str());
    _m_bOfferAutosave = false;
    return bOffer;
}

// The new map is a random map when one was asked for and could be made,
// else an empty map of all water, with all rock underground. The painting
// operations' updates are held back while the map is made.
bool TMapDoc::OnNewDocument(type_progress_bar* pProgressBar)
{
    DeleteContents();
    _m_pathName.erase();
    SetModifiedFlag(false);
    _m_bCreatingMap = true;
    _m_lastSaveTime = platform::milliseconds();
    bool bRandomMap = isNewMapRandom();
    bool bGenerated = bRandomMap && _generateRandomMap(pProgressBar);
    if (!bGenerated) {
        _m_pMap = new TGameMap(this, _m_newMapParams.m_version, _m_newMapParams.m_size, _m_newMapParams.m_bTwoLayer);
        _m_revision = 0;
        _m_lastRevision = 1;
        {
            _TTerrainPlacementOp op(this, false, eTerrainWater, _s_specialTileFrequency);
            op(0, 0, _m_pMap->getWidth(), _m_pMap->getHeight());
        }
        if (_m_pMap->isTwoLayer()) {
            _TTerrainPlacementOp op(this, true, eTerrainRock, _s_specialTileFrequency);
            op(0, 0, _m_pMap->getWidth(), _m_pMap->getHeight());
        }
    }
    _m_newMapParams = s_kDefaultNewMapParams;
    _m_bCreatingMap = false;
    return bGenerated == bRandomMap;
}

// The random map parameters are copied, so both sides keep their own.
TMapDoc::TNewMapParams& TMapDoc::TNewMapParams::operator=(const TNewMapParams& other)
{
    TNewMapParams copy(other);
    m_version = copy.m_version;
    m_size = copy.m_size;
    m_bTwoLayer = copy.m_bTwoLayer;
    m_pRandomMapParams = copy.m_pRandomMapParams;
    return *this;
}

// Tell the view the map is going, delete it and empty the undo queue.
void TMapDoc::DeleteContents()
{
    assert(_m_pTerrainPlacementOp == NULL);
    assert(_m_pRiverPlacementOp == NULL);
    assert(_m_pRiverEraseOp == NULL);
    assert(_m_pRoadPlacementOp == NULL);
    assert(_m_pRoadEraseOp == NULL);
    if (_m_pMap != NULL) {
        TNotification notification;
        notification.m_type = TNotification::eClear;
        _updateView(&notification);
        delete _m_pMap;
        _m_pMap = NULL;
    }
    _m_undoQueue.clear();
    _m_currentIndex = 0;
    _m_savedIndex = s_kMaxUndoQueueSize;
}

// Retail bug: The open map goes before the file has turned out to be a map.
void TMapDoc::OnOpenDocument(const std::string& pathName)
{
    std::string data = readFile(pathName);
#if !HOMM3_FIX_BUGS
    DeleteContents();
    _m_pathName.erase();
    SetModifiedFlag(false);
#endif
    std::auto_ptr<TGameMap> pMap = unpackMap(this, data, pathName);
    DeleteContents();
    _m_pMap = pMap.release();
    _m_revision = 0;
    _m_lastRevision = 1;
    _m_pathName = pathName;
    SetModifiedFlag(false);
    _m_lastSaveTime = platform::milliseconds();
}

// The recovered map has no name yet, like a new one.
//
// Retail bug: It does not count as modified, although only the autosave file
// has it. The editor closes it without the question whether to save it, and
// deletes that file.
void TMapDoc::recoverAutosave()
{
    OnOpenDocument(_m_autosavePathName);
    _m_pathName.erase();
#if HOMM3_FIX_BUGS
    SetModifiedFlag(true);
#endif
}

void TMapDoc::OnSaveDocument(const std::string& pathName)
{
    assert(_m_pTerrainPlacementOp == NULL);
    assert(_m_pRiverPlacementOp == NULL);
    assert(_m_pRiverEraseOp == NULL);
    assert(_m_pRoadPlacementOp == NULL);
    assert(_m_pRoadEraseOp == NULL);
    saveMap(*_m_pMap, pathName);
    _m_pathName = pathName;
    SetModifiedFlag(false);
    _m_lastSaveTime = platform::milliseconds();
    deleteAutosave();
}

// Swap the map with the newest one undo can restore. The document is
// unmodified again when the map swapped in is the saved one; when the
// saved map is swapped out, the saved index records where it went.
void TMapDoc::undo()
{
    assert(canUndo());
    assert(_m_pMap != NULL);
    assert(_m_undoQueue.size() <= s_kMaxUndoQueueSize);
    assert(_m_currentIndex <= _m_undoQueue.size());
    assert(_m_pTerrainPlacementOp == NULL);
    assert(_m_pRiverPlacementOp == NULL);
    assert(_m_pRiverEraseOp == NULL);
    assert(_m_pRoadPlacementOp == NULL);
    assert(_m_pRoadEraseOp == NULL);
    --_m_currentIndex;
    std::swap(*_m_pMap, _m_undoQueue[_m_currentIndex].second);
    std::swap(_m_revision, _m_undoQueue[_m_currentIndex].first);
    if (!IsModified()) {
        _m_savedIndex = _m_currentIndex;
        SetModifiedFlag(true);
    } else if (_m_savedIndex == _m_currentIndex) {
        _m_savedIndex = s_kMaxUndoQueueSize;
        SetModifiedFlag(false);
    }
    TNotification notification;
    notification.m_type = TNotification::eUndo;
    notification.m_revision = _m_revision;
    _updateView(&notification);
}

// Swap the map with the oldest one redo can restore, as undo does.
void TMapDoc::redo()
{
    assert(canRedo());
    assert(_m_pMap != NULL);
    assert(_m_undoQueue.size() <= s_kMaxUndoQueueSize);
    assert(_m_pTerrainPlacementOp == NULL);
    assert(_m_pRiverPlacementOp == NULL);
    assert(_m_pRiverEraseOp == NULL);
    assert(_m_pRoadPlacementOp == NULL);
    assert(_m_pRoadEraseOp == NULL);
    std::swap(*_m_pMap, _m_undoQueue[_m_currentIndex].second);
    std::swap(_m_revision, _m_undoQueue[_m_currentIndex].first);
    if (!IsModified()) {
        _m_savedIndex = _m_currentIndex;
        SetModifiedFlag(true);
    } else if (_m_savedIndex == _m_currentIndex) {
        _m_savedIndex = s_kMaxUndoQueueSize;
        SetModifiedFlag(false);
    }
    ++_m_currentIndex;
    TNotification notification;
    notification.m_type = TNotification::eRedo;
    notification.m_revision = _m_revision;
    _updateView(&notification);
}

// Keep a copy of the map, with its revision, where undo finds it, and give
// the map a new revision. The maps redo could have restored are dropped
// first, then the oldest map when the queue is full; the view hears of
// each map dropped.
//
//     the undo queue, oldest first, at most 32 maps
//
//        [0]   [1]   [2] | [3]   [4]
//         undo maps      |  redo maps
//                        ^ current index 3
//
//     backup: drop [3] and [4], append the map as [3], current 4
//     undo:   current 2, swap the map with [2]
//     redo:   swap the map with [3], current 4
//
// The saved index is where the saved map is in the queue, 32 when it is
// in none.
void TMapDoc::backupMap()
{
    assert(_m_pMap != NULL);
    assert(_m_undoQueue.size() <= s_kMaxUndoQueueSize);
    assert(_m_currentIndex <= _m_undoQueue.size());
    assert(_m_pTerrainPlacementOp == NULL);
    assert(_m_pRiverPlacementOp == NULL);
    assert(_m_pRiverEraseOp == NULL);
    assert(_m_pRoadPlacementOp == NULL);
    assert(_m_pRoadEraseOp == NULL);
    while (_m_undoQueue.size() > _m_currentIndex) {
        TNotification notification;
        notification.m_type = TNotification::eDiscardBackup;
        notification.m_revision = (_m_undoQueue.end() - 1)->first;
        _updateView(&notification);
        _m_undoQueue.pop_back();
        if (_m_savedIndex >= _m_undoQueue.size())
            _m_savedIndex = s_kMaxUndoQueueSize;
    }
    if (_m_undoQueue.size() == s_kMaxUndoQueueSize) {
        TNotification notification;
        notification.m_type = TNotification::eDiscardBackup;
        notification.m_revision = _m_undoQueue.begin()->first;
        _updateView(&notification);
        _m_undoQueue.pop_front();
        --_m_currentIndex;
        if (_m_savedIndex == 0)
            _m_savedIndex = s_kMaxUndoQueueSize;
        else if (_m_savedIndex < s_kMaxUndoQueueSize)
            --_m_savedIndex;
    }
    if (!IsModified())
        _m_savedIndex = _m_currentIndex;
    _m_undoQueue.push_back(std::make_pair(_m_revision, *_m_pMap));
    ++_m_currentIndex;
    _m_revision = ++_m_lastRevision;
    TNotification notification;
    notification.m_type = TNotification::eBackup;
    notification.m_revision = _m_revision;
    _updateView(&notification);
}

// The object operations change the map and send the view the cells the
// object covers.
TMapLayerObjectID TMapDoc::placeObject(bool bSecondLayer, std::auto_ptr<TGameObject> pObj, const TTilePoint& loc)
{
    assert(_m_pMap != NULL);
    assert(!bSecondLayer || _m_pMap->isTwoLayer());
    TTileExtent extent;
    TMapLayerObjectID objID = _m_pMap->placeObject(bSecondLayer, pObj, loc, &extent);
    if (objID != TGameMap::TLayer::s_kInvalidObjID)
        _sendUpdate(bSecondLayer, extent.left(), extent.top(), extent.width(), extent.height());
    return objID;
}

void TMapDoc::removeObject(bool bSecondLayer, u32 objID)
{
    assert(_m_pMap != NULL);
    assert(!bSecondLayer || _m_pMap->isTwoLayer());
    TTileExtent extent;
    _m_pMap->removeObject(bSecondLayer, objID, &extent);
    _sendUpdate(bSecondLayer, extent.left(), extent.top(), extent.width(), extent.height());
}

void TMapDoc::floatObject(bool bSecondLayer, u32 objID)
{
    assert(_m_pMap != NULL);
    assert(!bSecondLayer || _m_pMap->isTwoLayer());
    TTileExtent extent;
    _m_pMap->floatObject(bSecondLayer, objID, &extent);
    _sendUpdate(bSecondLayer, extent.left(), extent.top(), extent.width(), extent.height());
}

void TMapDoc::unfloatObject(bool bSecondLayer, u32 x, u32 y)
{
    assert(_m_pMap != NULL);
    assert(!bSecondLayer || _m_pMap->isTwoLayer());
    TTileExtent extent;
    _m_pMap->unfloatObject(bSecondLayer, x, y, &extent);
    _sendUpdate(bSecondLayer, extent.left(), extent.top(), extent.width(), extent.height());
}

void TMapDoc::onObjectPropertiesChanged(bool bSecondLayer, u32 objID)
{
    assert(_m_pMap != NULL);
    assert(!bSecondLayer || _m_pMap->isTwoLayer());
    TGameMap::TLayer* pLayer = _m_pMap->getPLayer(bSecondLayer);
    TTileExtent extent = pLayer->getObjectExtent(objID);
    _sendUpdate(bSecondLayer, extent.left(), extent.top(), extent.width(), extent.height());
}

// Each operation backs up the map for undo when it starts. Its brush then
// calls the operation for each rectangle or cell until it ends.
void TMapDoc::startTerrainPlacementOp(bool bSecondLayer, TTerrainType terrainType)
{
    assert(_m_pMap != NULL);
    assert(_m_pTerrainPlacementOp == NULL);
    assert(!bSecondLayer || _m_pMap->isTwoLayer());
    backupMap();
    _m_pTerrainPlacementOp = new _TTerrainPlacementOp(this, bSecondLayer, terrainType,
                                                      _s_specialTileFrequency);
    if (_m_pTerrainPlacementOp == NULL)
        throw TAllocationFailure();
}

void TMapDoc::endTerrainPlacementOp()
{
    assert(_m_pMap != NULL);
    assert(_m_pTerrainPlacementOp != NULL);
    delete _m_pTerrainPlacementOp;
    _m_pTerrainPlacementOp = NULL;
}

void TMapDoc::terrainFill(u32 left, u32 top, u32 width, u32 height)
{
    assert(_m_pMap != NULL);
    assert(_m_pTerrainPlacementOp != NULL);
    (*_m_pTerrainPlacementOp)(left, top, width, height);
}

void TMapDoc::startRiverPlacementOp(bool bSecondLayer, TRiverType riverType, u32 x, u32 y)
{
    assert(_m_pMap != NULL);
    assert(_m_pRiverPlacementOp == NULL);
    assert(!bSecondLayer || _m_pMap->isTwoLayer());
    backupMap();
    _m_pRiverPlacementOp = new _TRiverPlacementOp(this, bSecondLayer, riverType, TTilePoint(x, y));
    if (_m_pRiverPlacementOp == NULL)
        throw TAllocationFailure();
}

void TMapDoc::endRiverPlacementOp()
{
    assert(_m_pMap != NULL);
    assert(_m_pRiverPlacementOp != NULL);
    delete _m_pRiverPlacementOp;
    _m_pRiverPlacementOp = NULL;
}

void TMapDoc::placeRiver(u32 x, u32 y)
{
    assert(_m_pMap != NULL);
    assert(_m_pRiverPlacementOp != NULL);
    (*_m_pRiverPlacementOp)(TTilePoint(x, y));
}

void TMapDoc::startRoadPlacementOp(bool bSecondLayer, TRoadType roadType, u32 x, u32 y)
{
    assert(_m_pMap != NULL);
    assert(_m_pRoadPlacementOp == NULL);
    assert(!bSecondLayer || _m_pMap->isTwoLayer());
    backupMap();
    _m_pRoadPlacementOp = new _TRoadPlacementOp(this, bSecondLayer, roadType, TTilePoint(x, y));
    if (_m_pRoadPlacementOp == NULL)
        throw TAllocationFailure();
}

void TMapDoc::endRoadPlacementOp()
{
    assert(_m_pMap != NULL);
    assert(_m_pRoadPlacementOp != NULL);
    delete _m_pRoadPlacementOp;
    _m_pRoadPlacementOp = NULL;
}

void TMapDoc::placeRoad(u32 x, u32 y)
{
    assert(_m_pMap != NULL);
    assert(_m_pRoadPlacementOp != NULL);
    (*_m_pRoadPlacementOp)(TTilePoint(x, y));
}

// Erasing clears the rivers, the roads and the objects of a rectangle. If
// the road operation cannot be made, the river one is dropped again.
void TMapDoc::startEraseOp(bool bSecondLayer)
{
    assert(_m_pMap != NULL);
    assert(_m_pRiverEraseOp == NULL);
    assert(_m_pRoadEraseOp == NULL);
    assert(!bSecondLayer || _m_pMap->isTwoLayer());
    backupMap();
    _m_bEraseUnderground = bSecondLayer;
    _m_pRiverEraseOp = new _TRiverEraseOp(this, bSecondLayer);
    if (_m_pRiverEraseOp == NULL)
        throw TAllocationFailure();
    try {
        _m_pRoadEraseOp = new _TRoadEraseOp(this, bSecondLayer);
        if (_m_pRoadEraseOp == NULL)
            throw TAllocationFailure();
    } catch (...) {
        delete _m_pRiverEraseOp;
        _m_pRiverEraseOp = NULL;
        throw;
    }
}

void TMapDoc::endEraseOp()
{
    assert(_m_pMap != NULL);
    assert(_m_pRiverEraseOp != NULL);
    assert(_m_pRoadEraseOp != NULL);
    delete _m_pRoadEraseOp;
    _m_pRoadEraseOp = NULL;
    delete _m_pRiverEraseOp;
    _m_pRiverEraseOp = NULL;
}

// Erase the rivers and roads of the rectangle, then every object at one
// of its cells.
void TMapDoc::erase(u32 left, u32 top, u32 width, u32 height)
{
    assert(_m_pMap != NULL);
    assert(_m_pRiverEraseOp != NULL);
    assert(_m_pRoadEraseOp != NULL);
    (*_m_pRiverEraseOp)(left, top, width, height);
    (*_m_pRoadEraseOp)(left, top, width, height);
    TGameMap::TLayer* pLayer = _m_pMap->getPLayer(_m_bEraseUnderground);
    for (u32 y = top; y < top + height; y++) {
        for (u32 x = left; x < left + width; x++) {
            while (pLayer->getNumObjectIDsAtCell(x, y) > 0)
                removeObject(_m_bEraseUnderground, pLayer->getObjectIDAtCell(x, y, 0));
        }
    }
}

// The river and road erasers take one cell at a time.
void TMapDoc::startRiverEraseOp(bool bSecondLayer)
{
    backupMap();
    _m_pRiverEraseOp = new _TRiverEraseOp(this, bSecondLayer);
    if (_m_pRiverEraseOp == NULL)
        throw TAllocationFailure();
}

void TMapDoc::endRiverEraseOp()
{
    delete _m_pRiverEraseOp;
    _m_pRiverEraseOp = NULL;
}

void TMapDoc::eraseRiver(u32 x, u32 y)
{
    (*_m_pRiverEraseOp)(x, y, 1, 1);
}

void TMapDoc::startRoadEraseOp(bool bSecondLayer)
{
    backupMap();
    _m_pRoadEraseOp = new _TRoadEraseOp(this, bSecondLayer);
    if (_m_pRoadEraseOp == NULL)
        throw TAllocationFailure();
}

void TMapDoc::endRoadEraseOp()
{
    delete _m_pRoadEraseOp;
    _m_pRoadEraseOp = NULL;
}

void TMapDoc::eraseRoad(u32 x, u32 y)
{
    (*_m_pRoadEraseOp)(x, y, 1, 1);
}

// Fill the painted areas with obstacles: back the map up for undo and run
// the random map generator's decoration pass, at the map's version, over
// each layer with painted tiles, replacing the objects that lie wholly in
// the area. The caller repaints the map.
//
// Retail bug: The document does not count as modified. A map that was just
// saved can be closed without the question whether to save the obstacles.
void TMapDoc::placeObstacles(const TGameMapMask& mask)
{
    assert(_m_pMap != NULL);
    backupMap();
    type_release_version mapVersion = getGeneratorVersion(_m_pMap->getVersion());
    for (u32 layerNum = 0; layerNum < (_m_pMap->isTwoLayer() ? 2 : 1); layerNum++) {
        bool bSecondLayer = layerNum != 0;
        if (mask.hasTiles(bSecondLayer)) {
            TObstaclePlacerMap placerMap(_m_pMap, &mask, bSecondLayer);
            place_random_objects(placerMap, true, NULL, mapVersion);
        }
    }
#if HOMM3_FIX_BUGS
    SetModifiedFlag(true);
#endif
}

// The map reports each object it removes; the view hears of it.
void TMapDoc::onMapObjectRemoved(bool bSecondLayer, TMapLayerObjectID objID)
{
    assert(!bSecondLayer || _m_pMap->isTwoLayer());
    TObjectRemovedParams params;
    params.m_bSecondLayer = bSecondLayer;
    params.m_objID = objID;
    TNotification notification;
    notification.m_type = TNotification::eObjectRemoved;
    notification.m_pObjectRemovedParams = &params;
    _updateView(&notification);
}

// Generate a random map of the new map's version, size and levels into a
// gzip stream in memory, which moves the progress bar on, then read it back
// as a map file. The deflater closes before the data is read. When the
// generator fails the caller makes an empty map instead.
bool TMapDoc::_generateRandomMap(type_progress_bar* pProgressBar)
{
    const TRandomMapParams* pParams = _m_newMapParams.m_pRandomMapParams.get();
    std::string mapData;
    type_map_generator request(TGameMap::getDimension(_m_newMapParams.m_size),
                               TGameMap::getDimension(_m_newMapParams.m_size),
                               _m_newMapParams.m_bTwoLayer ? 2 : 1);
    request.m_mapVersion = getGeneratorVersion(_m_newMapParams.m_version);
    i32 humanTeamCount = pParams->m_humanTeamCount;
    i32 humanPlayerCount = pParams->m_humanPlayerCount;
    request.m_humanTeamCount = humanTeamCount;
    i32 computerTeamCount = pParams->m_computerTeamCount;
    request.m_humanPlayerCount = humanPlayerCount;
    i32 computerPlayerCount = pParams->m_computerPlayerCount;
    request.m_computerTeamCount = computerTeamCount;
    type_map_water waterContent = pParams->m_waterContent;
    i32 monsterStrength = pParams->m_monsterStrength;
    request.m_computerPlayerCount = computerPlayerCount;
    request.m_waterContent = waterContent;
    request.m_monsterStrength = monsterStrength;
    {
        std::stringbuf buf(std::ios_base::out);
        type_map_generator_error result;
        {
            TGzDeflateBuf deflateBuf(&buf);
            TStreamBufFile file(&deflateBuf);
            result = request.make_map(&file, pProgressBar);
        }
        if (result != RANDOM_MAP_OK)
            return false;
        mapData = buf.str();
    }
    {
        _m_pMap = unpackMap(this, mapData).release();
        _m_revision = 0;
        _m_lastRevision = 1;
        SetModifiedFlag(true);
    }
    return true;
}

// A cell turned to water or rock loses its river and road; the map then
// removes the objects the cell's new terrain no longer allows.
void TMapDoc::onTerrainTypeChanged(bool bSecondLayer, u32 x, u32 y,
                                    TTerrainType oldType)
{
    TTileExtent extent;
    {
        TRiverMap riverMap(_m_pMap, bSecondLayer);
        TRiverEraseOp::onTerrainTypeChanged(&riverMap, TTilePoint(x, y));
        if (riverMap.getUpdateExtent(&extent))
            _sendUpdate(bSecondLayer, extent.left(), extent.top(), extent.width(), extent.height());
    }
    {
        TRoadMap roadMap(_m_pMap, bSecondLayer);
        TRoadEraseOp::onTerrainTypeChanged(&roadMap, TTilePoint(x, y));
        if (roadMap.getUpdateExtent(&extent))
            _sendUpdate(bSecondLayer, extent.left(), extent.top(), extent.width(), extent.height());
    }
    if (_m_pMap->onTerrainTypeChanged(bSecondLayer, x, y, oldType, &extent))
        _sendUpdate(bSecondLayer, extent.left(), extent.top(), extent.width(), extent.height());
}

// Mark the document modified and send the view a rectangle of changed
// cells.
void TMapDoc::_sendUpdate(bool bSecondLayer, u32 left, u32 top, u32 width,
                          u32 height)
{
    assert(!bSecondLayer || _m_pMap->isTwoLayer());
    SetModifiedFlag(true);
    TUpdateParams params(TTileExtent(TTilePoint(left, top), TTilePoint(width, height)), bSecondLayer);
    TNotification notification;
    notification.m_type = TNotification::eUpdate;
    notification.m_pUpdateParams = &params;
    _updateView(&notification);
}

// Save the map to the autosave file once the autosave interval (in minutes)
// has passed and no terrain, river or road operation is under way. The
// save time moves on by whole intervals, also when another document owns
// the autosave file, and the document stays modified.
void TMapDoc::_autosave()
{
    if (_s_autosaveInterval > 0 && _m_pMap != NULL && _m_pTerrainPlacementOp == NULL
        && _m_pRiverPlacementOp == NULL && _m_pRiverEraseOp == NULL && _m_pRoadPlacementOp == NULL
        && _m_pRoadEraseOp == NULL) {
        u32 time = platform::milliseconds();
        u32 interval = _s_autosaveInterval * 60000;
        u32 elapsed = time - _m_lastSaveTime;
        if (elapsed >= interval) {
            _m_lastSaveTime += elapsed - elapsed % interval;
            if (_m_bOwnsAutosave)
                saveMap(*_m_pMap, _m_autosavePathName);
        }
    }
}

// Write the map's text form. Its lines end as Windows ends them, for the
// translators' editors and for the original editor.
void TMapDoc::exportText(const std::string& pathName) const
{
    std::ostringstream stream;
    _m_pMap->exportText(&stream);
    const std::string text = stream.str();
    std::string data;
    for (std::string::const_iterator pChar = text.begin(); pChar != text.end(); ++pChar) {
        if (*pChar == '\n')
            data += '\r';
        data += *pChar;
    }
    writeFile(pathName, data);
}

// Read a text form into a copy of the map, so a failed import leaves the
// map as it was; a good one is backed up for undo and replaces the map.
void TMapDoc::importText(const std::string& pathName)
{
    std::string text = readFile(pathName);
    if (!utf8::valid(text.c_str()))
        throw TGameMap::TImportTextFailure();
    std::string::size_type pos = 0;
    while ((pos = text.find("\r\n", pos)) != std::string::npos)
        text.erase(pos, 1);
    std::istringstream stream(text);
    TGameMap map(*_m_pMap);
    map.importText(&stream);
    backupMap();
    *_m_pMap = map;
    SetModifiedFlag(true);
}

// Reroll the full tiles of both levels, with undo.
void TMapDoc::OnToolsRepaintMap()
{
    backupMap();
    TRepaintMapOp repaintOp;
    repaintOp(_m_pMap, false, _s_specialTileFrequency);
    if (_m_pMap->isTwoLayer())
        repaintOp(_m_pMap, true, _s_specialTileFrequency);
    SetModifiedFlag(true);
    _updateView(NULL);
}
