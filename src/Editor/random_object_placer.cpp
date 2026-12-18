// random_object_placer.cpp - the random object placer (h3maped
// 0x4af28f..0x4afb27; GOG only, no Loki counterpart). The obstacle tool
// runs the random map generator's decoration pass over the editor's map:
// t_random_object_placer copies the map's terrain, clear tiles and
// obstacle area into the generator's cells and adds the map's objects as
// generator objects; with replaceObjects it first removes the objects that
// lie wholly in the obstacle area, then decorates. SoD's jump table identifies
// t_editor_object at namespace scope. Most names here are inferred.
// The generator's headers clash with MFC's CObject, so this object does
// without stdafx.h. The map geometry and request precede the terrain masks
// in the precompiled header.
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

// A map object and the generator object that stands for it.
struct t_editor_object {
    unsigned int m_id;
    type_object* m_object;
};

class t_random_object_placer : public t_abstract_random_generator {
public:
    t_random_object_placer(t_random_object_map& editorMap, type_progress_bar* progress,
                           type_release_version version);
    virtual ~t_random_object_placer();

    void place_objects(bool replaceObjects);

protected:
    virtual void place_object(type_object* object, type_3d_point position);
    type_object_type_link* find_link(const TObjectType* objType);
    bool is_inside_obstacle(type_object* object);

private:
    t_random_object_map& m_editorMap;
    std::vector<TObjectType*> m_ownedTypes;
    std::vector<t_editor_object> m_mapObjects;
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
t_random_object_placer::t_random_object_placer(t_random_object_map& editorMap, type_progress_bar* progress,
                                               type_release_version version)
    : t_abstract_random_generator(editorMap.get_width(), editorMap.get_height(), 1, progress, 261000, version),
      m_editorMap(editorMap)
{
    TTilePoint loc;
    for (loc.y(0); loc.y() < editorMap.get_height(); loc.y(loc.y() + 1)) {
        for (loc.x(0); loc.x() < editorMap.get_width(); loc.x(loc.x() + 1)) {
            type_map_square* item = m_map.get_square(loc.x(), loc.y());
            item->set_terrain(static_cast<TTerrainType>(editorMap.getTerrain(loc)), 0, false, false);
            if (editorMap.isClear(loc))
                item->set_should_be_passable(false);
            if (editorMap.isObstacleArea(loc))
                item->set_should_be_blocked(true);
        }
    }

    unsigned int objID;
    const TObjectType* objectType;
    type_object_type_link* properties;
    TTilePoint objLoc;
    type_3d_point position;
    type_object* object;
    t_editor_object entry;
    if (editorMap.getFirstObject(&objID)) {
        do {
            objectType = &editorMap.getObjectType(objID);
            objLoc = editorMap.getObjectLoc(objID);
            position.m_x = objLoc.x();
            position.m_y = objLoc.y();
            position.m_z = 0;
            properties = find_link(objectType);
            object = new type_object(properties);
            t_abstract_random_generator::place_object(object, position);
            entry.m_id = objID;
            entry.m_object = object;
            m_mapObjects.push_back(entry);
        } while (editorMap.getNextObject(&objID));
    }
}

VA(0x004af65e, 0x7d)
t_random_object_placer::~t_random_object_placer()
{
    for (unsigned int i = 0; i < m_ownedTypes.size(); i++)
        delete m_ownedTypes[i];
}

// Whether every blocked cell of the object inside the map lies outside the
// paths the generator keeps clear, and there is one.
//
// The inferred protected pointer methods follow the generator's other
// obstacle operations. Their names fit the Chinese SoD jumps at 0x62e3c0
// and 0x62e560. The constructor already holds a const TObjectType* for
// the link lookup.
VA(0x004af6db, 0xaa)
bool t_random_object_placer::is_inside_obstacle(type_object* object)
{
    const TObjectType* prototype = object->get_link()->m_prototype;
    unsigned int col = 0;
    unsigned int row = 0;
    type_3d_point position = object->get_location();
    type_3d_point cell;
    type_map_square* item;
    // Dead in retail (never read; SoD 3.1 /Od 0x62e408, unconfirmed in Complete):
    // The first of the two flags is initialized but only the second is queried.
    bool blocked = false;
    bool hasBlockedCell = false;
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
            hasBlockedCell = true;
            item = get_terrain_ptr(cell);
            if (item->get_should_be_passable())
                return false;
        }
    }
    return hasBlockedCell;
}

// The generator's properties for an object type: an existing prototype of
// the same base type, terrain and subtype with identical bytes, or a copy
// of the type added with the placement rule of the last such prototype.
VA(0x004af785, 0x11a)
type_object_type_link* t_random_object_placer::find_link(const TObjectType* objType)
{
    int type;
    int extra = objType->getExtra();
    type = akAdvObjectTypeTraits[objType->getType()].m_baseType;
    unsigned int i;
    int terrain = getPreferredTerrain(*objType);
    // Retail bug: no matching type, terrain and subtype leaves the rule uninitialized.
    type_obstacle_weight* placementRule;
    for (i = 0; i < m_objectPrototypes[type].size(); i++) {
        type_object_type_link* properties = m_objectPrototypes[type][i];
        if (properties->m_preferredTerrain == terrain && properties->m_prototype->getExtra() == extra) {
            placementRule = properties->m_placementRule;
            if (memcmp(properties->m_prototype, objType, sizeof(TObjectType)) == 0)
                return properties;
        }
    }
    TObjectType* objectType = new TObjectType(*objType);
    type_object_type_link* properties = new type_object_type_link(objectType);
    m_ownedTypes.push_back(objectType);
    properties->m_preferredTerrain = terrain;
    properties->m_placementRule = placementRule;
    m_objectPrototypes[type].push_back(properties);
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
    m_editorMap.placeObject(*object->get_link()->m_prototype, loc);
}

VA(0x004af910, 0x189)
void t_random_object_placer::place_objects(bool replaceObjects)
{
    if (replaceObjects) {
        unsigned int i = m_mapObjects.size();
        while (i--) {
            type_object* object = m_mapObjects[i].m_object;
            const TObjectType* prototype = object->get_link()->m_prototype;
            type_2d_vector cell;
            type_3d_point position;
            type_2d_point mapPoint;
            type_map_square* item;
            if (!prototype->hasTrigger() && is_inside_obstacle(object)) {
                std::vector<type_object*>::iterator found = std::find(m_objects.begin(), m_objects.end(), object);
                if (found != m_objects.end())
                    m_objects.erase(found);
                m_editorMap.eraseObject(m_mapObjects[i].m_id);
                m_mapObjects.erase(m_mapObjects.begin() + i);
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
void place_random_objects(t_random_object_map& editorMap, bool replaceObjects,
                          type_progress_bar* progress, type_release_version version)
{
    t_random_object_placer placer(editorMap, progress, version);
    placer.place_objects(replaceObjects);
}
