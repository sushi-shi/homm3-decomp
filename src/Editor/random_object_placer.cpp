// random_object_placer.cpp - the random object placer (h3maped
// 0x4af28f..0x4afb27; GOG only, no Loki counterpart). The obstacle tool
// runs the random map generator's decoration pass over the editor's map:
// t_random_object_placer copies the map's terrain, clear tiles and
// obstacle area into the generator's cells and adds the map's objects as
// generator objects; with bReplaceObjects it first removes the objects that
// lie wholly in the obstacle area, then decorates. Every name here except
// the RTTI class names is provisional. The generator's headers clash with
// MFC's CObject, so this object does without stdafx.h; rmg.h reads
// terrain.h, whose ten terrain masks every editor object initializes.
#include <algorithm>
#include <string.h>
#include <utility>

#include "va.h"
#include "objecttype.h"
#include "objnames.h"
#include "rmg.h"
#include "Editor/random_object_placer.h"

// Retail evaluates the map dimensions before setting up the base-constructor
// arguments. Ordinary accessors recover those loads.
//
// Evidence: the SoD 3.1 jumps to the /Od bodies (0x630170, 0x630150) fit
// get_width and get_height (5409..5412, 5451..5453), as type_random_map's do.
int t_random_object_map::get_width() const
{
    return m_width;
}

int t_random_object_map::get_height() const
{
    return m_height;
}

// Dead in retail (debug build only; SoD 3.1, unconfirmed in Complete): the
// release build compiles the trace out, and nothing here calls it.
// The placer's own copy of the debugger trace (debugTrace's body), which
// nothing here calls: the unoptimized SoD 3.1 game keeps it ahead of the
// placer's constructor (0x62de40). Debug build only, as rmg.cpp's (no
// retail image, game or editor, keeps a trace of it). Name ours.
#ifdef _DEBUG
#include <stdarg.h>
#include <stdio.h>
#include <windows.h>
namespace {
void placerTrace(const char* format, ...)
{
    va_list args;
    char buffer[4096];
    va_start(args, format);
    vsprintf(buffer, format, args);
    va_end(args);
    OutputDebugString(buffer);
    OutputDebugString("\n");
}
}  // namespace
#endif

namespace {

static int getPreferredTerrain(const TObjectType& objType);

class t_random_object_placer : public t_abstract_random_generator {
public:
    t_random_object_placer(t_random_object_map* pMap, type_progress_bar* pProgress, int version);
    virtual ~t_random_object_placer();

    virtual void addObject(type_object* object, TRmgMapPosition position);

    void placeObjects(bool bReplaceObjects);

private:
    TRmgObjectPropertiesRef* _getProperties(const TObjectType& objType);
    bool _isInObstacleArea(type_object* object);

    // A map object and the generator object that stands for it.
    struct t_map_object {
        unsigned int m_id;
        type_object* m_object;
    };

    t_random_object_map* m_pMap;
    std::vector<TObjectType*> m_apObjectType;
    std::vector<t_map_object> m_aObject;
};

// The dimension and TPoint accessor calls recover the native instruction
// sequence. The second half is the /Od SoD 3.1 game's (0x62deb0, after the
// trace): the object walk's locals are declared together ahead of
// getFirstObject (its frame has them in this order, and the point and the
// position are constructed before the test), the returned point is assigned
// to its own point, m_z is set inside the loop, and the list entry is a
// plain structure filled member by member (no constructor call there). The
// named entry does not share the dead tile cursor's home (-0x18), which the
// returned point then takes, as retail has it; a pair temporary took it
// (99.98%). That body's map queries take the TTilePoint by value (the
// interface's two unsigned ints are the same pushes) and its getMapItem two
// coordinates. Inlining the properties lookup into new (95.02) or reading
// the location before the type (93.68) reorders the calls.
VA(0x004af463, 0x1df)
t_random_object_placer::t_random_object_placer(t_random_object_map* pMap, type_progress_bar* pProgress,
                                               int version)
    : t_abstract_random_generator(pMap->get_width(), pMap->get_height(), 1, pProgress, 261000, version),
      m_pMap(pMap)
{
    TTilePoint loc;
    for (loc.y(0); loc.y() < pMap->get_height(); loc.y(loc.y() + 1)) {
        for (loc.x(0); loc.x() < pMap->get_width(); loc.x(loc.x() + 1)) {
            TRmgMapItem* pItem = m_map.getMapItem(loc.x(), loc.y(), 0);
            pItem->setTerrain(pMap->getTerrain(loc.x(), loc.y()), 0, 0, 0);
            if (pMap->isClear(loc.x(), loc.y()))
                pItem->setPathClearance(0);
            if (pMap->isObstacleArea(loc.x(), loc.y()))
                pItem->setObstacleFill(1);
        }
    }

    unsigned int objID;
    const TObjectType* pObjType;
    TRmgObjectPropertiesRef* pProperties;
    TTilePoint objLoc;
    TRmgMapPosition position;
    type_object* object;
    t_map_object entry;
    if (pMap->getFirstObject(&objID)) {
        do {
            pObjType = &pMap->getObjectType(objID);
            objLoc = pMap->getObjectLoc(objID);
            position.m_x = objLoc.x();
            position.m_y = objLoc.y();
            position.m_z = 0;
            pProperties = _getProperties(*pObjType);
            object = new type_object(pProperties);
            t_abstract_random_generator::addObject(object, position);
            entry.m_id = objID;
            entry.m_object = object;
            m_aObject.push_back(entry);
        } while (pMap->getNextObject(&objID));
    }
}

VA(0x004af65e, 0x7d)
t_random_object_placer::~t_random_object_placer()
{
    for (unsigned int i = 0; i < m_apObjectType.size(); i++)
        delete m_apObjectType[i];
}

// Whether every blocked cell of the object inside the map lies outside the
// paths the generator keeps clear, and there is one.
VA(0x004af6db, 0xaa)
bool t_random_object_placer::_isInObstacleArea(type_object* object)
{
    const TObjectType* prototype = object->getProperties()->m_prototype;
    unsigned int col = 0;
    unsigned int row = 0;
    TRmgMapPosition position = object->getPosition();
    TRmgMapPosition cell;
    TRmgMapItem* item;
    bool bBlocked = false;
    bool bInArea = false;
    cell.m_z = 0;
    for (row = 0; row < prototype->getHeight(); row++) {
        cell.m_y = position.m_y - row;
        if (cell.m_y < 0 || cell.m_y >= m_map.get_height())
            continue;
        for (col = 0; col < prototype->getWidth(); col++) {
            cell.m_x = position.m_x - col;
            if (cell.m_x < 0 || cell.m_x >= m_map.get_width())
                continue;
            if (prototype->getBCellPassable(col, row))
                continue;
            bInArea = true;
            item = getMapItem(cell);
            if (item->hasPathClearance())
                return false;
        }
    }
    return bInArea;
}

// The generator's properties for an object type: an existing prototype of
// the same base type, terrain and subtype with identical bytes, or a copy
// of the type added with the placement rule of the last such prototype.
VA(0x004af785, 0x11a)
TRmgObjectPropertiesRef* t_random_object_placer::_getProperties(const TObjectType& objType)
{
    int type;
    int extra = objType.getExtra();
    type = akAdvObjectTypeTraits[objType.getType()].m_baseType;
    unsigned int i;
    int terrain = getPreferredTerrain(objType);
    TRmgObjectPlacementRule* pRule;
    for (i = 0; i < m_objectPrototypes[type].size(); i++) {
        TRmgObjectPropertiesRef* pProperties = m_objectPrototypes[type][i];
        if (pProperties->m_preferredTerrain == terrain && pProperties->m_prototype->getExtra() == extra) {
            pRule = pProperties->m_placementRule;
            if (memcmp(pProperties->m_prototype, &objType, sizeof(TObjectType)) == 0)
                return pProperties;
        }
    }
    TObjectType* pObjType = new TObjectType(objType);
    TRmgObjectPropertiesRef* pProperties = new TRmgObjectPropertiesRef(pObjType);
    m_apObjectType.push_back(pObjType);
    pProperties->m_preferredTerrain = terrain;
    pProperties->m_placementRule = pRule;
    m_objectPrototypes[type].push_back(pProperties);
    return m_objectPrototypes[type].back();
}

// The first terrain the object type recommends; eTerrainRock when none.
// File-local: the /Od SoD 3.1 game calls its body (0x62e790) directly, with
// no incremental-link jump.
VA(0x004af89f, 0x36)
static int getPreferredTerrain(const TObjectType& objType)
{
    int terrain;
    for (terrain = eTerrainDirt; terrain < eTerrainRock; terrain++) {
        if (objType.getRecommendedTerrainMask()[terrain])
            break;
    }
    return terrain;
}

VA(0x004af8d5, 0x3b)
void t_random_object_placer::addObject(type_object* object, TRmgMapPosition position)
{
    t_abstract_random_generator::addObject(object, position);
    TTilePoint loc(position.m_x, position.m_y);
    m_pMap->placeObject(*object->getProperties()->m_prototype, loc);
}

VA(0x004af910, 0x189)
void t_random_object_placer::placeObjects(bool bReplaceObjects)
{
    if (bReplaceObjects) {
        unsigned int i = m_aObject.size();
        while (i--) {
            type_object* object = m_aObject[i].m_object;
            const TObjectType* prototype = object->getProperties()->m_prototype;
            TRmgVector cell;
            TRmgMapPosition position;
            TRmgPoint mapPoint;
            TRmgMapItem* item;
            if (!prototype->hasTrigger() && _isInObstacleArea(object)) {
                std::vector<type_object*>::iterator found = std::find(m_objects.begin(), m_objects.end(), object);
                if (found != m_objects.end())
                    m_objects.erase(found);
                m_pMap->eraseObject(m_aObject[i].m_id);
                m_aObject.erase(m_aObject.begin() + i);
                position = object->getPosition();
                for (cell.m_y = 0; cell.m_y < prototype->getHeight(); ++cell.m_y) {
                    mapPoint.m_y = position.m_y - cell.m_y;
                    if (mapPoint.m_y < 0 || mapPoint.m_y >= m_map.get_height())
                        continue;
                    for (cell.m_x = 0; cell.m_x < prototype->getWidth(); ++cell.m_x) {
                        mapPoint.m_x = position.m_x - cell.m_x;
                        if (mapPoint.m_x < 0 || mapPoint.m_x >= m_map.get_width())
                            continue;
                        if (prototype->getBCellPassable(cell.m_x, cell.m_y) && !prototype->getBCellTrigger(cell.m_x, cell.m_y))
                            continue;
                        item = m_map.getMapItem(mapPoint);
                        item->removeObject(object);
                    }
                }
                delete object;
            }
        }
    }
    decorateMap();
}

}  // namespace

VA(0x004afa99, 0x51)
void placeRandomObjects(t_random_object_map* pMap, bool bReplaceObjects, type_progress_bar* pProgress,
                        ERmgMapVersion version)
{
    t_random_object_placer placer(pMap, pProgress, version);
    placer.placeObjects(bReplaceObjects);
}
