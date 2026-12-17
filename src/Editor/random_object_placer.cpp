// random_object_placer.cpp - the random object placer (h3maped
// 0x4af28f..0x4afb27; GOG only, no Loki counterpart). The obstacle tool
// runs the random map generator's decoration pass over the editor's map:
// t_random_object_placer copies the map's terrain, clear tiles and
// obstacle area into the generator's cells and adds the map's objects as
// generator objects; with bReplaceObjects it first removes the objects that
// lie wholly in the obstacle area, then decorates. Every name here except
// the RTTI class names is provisional. The generator's headers clash with
// MFC's CObject, so this object does without stdafx.h. The map geometry
// and request precede the terrain masks in the precompiled header.
#include <algorithm>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <utility>
#include <vector>

#include "va.h"
#include "platform.h"
#include "objnames.h"
#include "rmg_point.h"
#include "rmg_request.h"
#include "terrain.h"
#include "rmg.h"
#include "Editor/random_object_placer.h"

// Dead in retail (debug build only; SoD 3.1, unconfirmed in Complete): the
// release build compiles the trace out, and nothing here calls it.
// The placer's own copy of the debugger trace (debugTrace's body), which
// nothing here calls: the unoptimized SoD 3.1 game keeps it ahead of the
// placer's constructor (0x62de40). Debug build only, as rmg.cpp's (no
// retail image, game or editor, keeps a trace of it).
//
// Evidence: debug_out fits the SoD 3.1 jump table (the placer spelling the
// fit review confirms).
#ifdef _DEBUG
namespace {
void debug_out(const char* format, ...)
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

protected:
    virtual void place_object(type_object* object, type_3d_point position);
public:

    void place_objects(bool bReplaceObjects);

private:
    type_object_type_link* _getProperties(const TObjectType& objType);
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
// (99.98%). That body's map queries take the TTilePoint by value and get_square
// takes two coordinates. Inlining the properties lookup into new (95.02) or reading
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
            type_map_square* pItem = m_map.get_square(loc.x(), loc.y());
            pItem->set_terrain(static_cast<TTerrainType>(pMap->getTerrain(loc)), 0, false, false);
            if (pMap->isClear(loc))
                pItem->setPathClearance(0);
            if (pMap->isObstacleArea(loc))
                pItem->setObstacleFill(1);
        }
    }

    unsigned int objID;
    const TObjectType* pObjType;
    type_object_type_link* pProperties;
    TTilePoint objLoc;
    type_3d_point position;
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
            t_abstract_random_generator::place_object(object, position);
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
    const TObjectType* prototype = object->get_link()->m_prototype;
    unsigned int col = 0;
    unsigned int row = 0;
    type_3d_point position = object->get_location();
    type_3d_point cell;
    type_map_square* item;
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
type_object_type_link* t_random_object_placer::_getProperties(const TObjectType& objType)
{
    int type;
    int extra = objType.getExtra();
    type = akAdvObjectTypeTraits[objType.getType()].m_baseType;
    unsigned int i;
    int terrain = getPreferredTerrain(objType);
    type_obstacle_weight* pRule;
    for (i = 0; i < m_objectPrototypes[type].size(); i++) {
        type_object_type_link* pProperties = m_objectPrototypes[type][i];
        if (pProperties->m_preferredTerrain == terrain && pProperties->m_prototype->getExtra() == extra) {
            pRule = pProperties->m_placementRule;
            if (memcmp(pProperties->m_prototype, &objType, sizeof(TObjectType)) == 0)
                return pProperties;
        }
    }
    TObjectType* pObjType = new TObjectType(objType);
    type_object_type_link* pProperties = new type_object_type_link(pObjType);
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
void t_random_object_placer::place_object(type_object* object, type_3d_point position)
{
    t_abstract_random_generator::place_object(object, position);
    TTilePoint loc(position.m_x, position.m_y);
    m_pMap->placeObject(*object->get_link()->m_prototype, loc);
}

VA(0x004af910, 0x189)
void t_random_object_placer::place_objects(bool bReplaceObjects)
{
    if (bReplaceObjects) {
        unsigned int i = m_aObject.size();
        while (i--) {
            type_object* object = m_aObject[i].m_object;
            const TObjectType* prototype = object->get_link()->m_prototype;
            type_2d_vector cell;
            type_3d_point position;
            type_2d_point mapPoint;
            type_map_square* item;
            if (!prototype->hasTrigger() && _isInObstacleArea(object)) {
                std::vector<type_object*>::iterator found = std::find(m_objects.begin(), m_objects.end(), object);
                if (found != m_objects.end())
                    m_objects.erase(found);
                m_pMap->eraseObject(m_aObject[i].m_id);
                m_aObject.erase(m_aObject.begin() + i);
                position = object->get_location();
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
                        item = m_map.get_square(mapPoint);
                        item->remove(object);
                    }
                }
                delete object;
            }
        }
    }
    place_obstacles();
}

}  // namespace

VA(0x004afa99, 0x51)
void placeRandomObjects(t_random_object_map* pMap, bool bReplaceObjects, type_progress_bar* pProgress,
                        ERmgMapVersion version)
{
    t_random_object_placer placer(pMap, pProgress, version);
    placer.place_objects(bReplaceObjects);
}
