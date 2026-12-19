// The obstacle brush imports one map layer, then runs the same decoration
// pass as a random map. The original objects already belong to the editor.
// Only the new ones go back through the virtual place_object.
//
// Evidence: Chinese SoD keeps this unit although its code is discarded
// in Complete. The editor links it at 0x4af28f..0x4afb27. Its headers
// precede terrain.h and avoid the MFC definition of CObject.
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

// Dead in retail (debug build only; SoD 3.1 /Od 0x62de40, unconfirmed in Complete):
// Send a formatted line to the debugger. This file has no callers.
//
// Evidence: The Chinese SoD jump table supports debug_out here.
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

// The bordered brush adds a one-tile margin. "Clear" means that the
// generator may use the tile. Only the centre asks for an obstacle.
//
//      .......     .  outside the brush, keep passable
//      .+++++.     +  margin, a footprint may extend here
//      .+###+.     #  fill with obstacles
//      .+++++.
//      .......
//
// The base constructor adds 15,300 steps for loading object types.
// The editor supplies the other 261,000 steps here.
//
// Evidence: TMapView::_paintBorderedObstacleArea sets the margin at
// 0x482713. Chinese SoD 0x62deb0 constructs both positions before the
// object walk, reads type before location and fills a named entry.
// A pair temporary reuses the tile cursor's slot too early.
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

// Check the blocked footprint, starting at the bottom right. Ignore
// passable cells and any part outside the map. One blocked cell must
// be on the map and every such cell must be inside the brush or margin.
//
//        col  2 1 0            map x   x-2 x-1 x
//   row   1   . # .              y-1     .   #  .
//         0   # # @                y     #   #  @
//                                   @ = object location
//
// Evidence: The Chinese SoD jumps to 0x62e3c0 and 0x62e560 support
// the two protected pointer methods and their names.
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

// The generator's link for an editor object's type: a byte-identical
// prototype's link, or else a link to a copy of the editor's type that
// borrows the rule of the last prototype with the same base type, terrain
// and subtype.
VA(0x004af785, 0x11a)
type_object_type_link* t_random_object_placer::find_link(const TObjectType* objType)
{
    int type;
    int extra = objType->getExtra();
    type = akAdvObjectTypeTraits[objType->getType()].m_baseType;
    unsigned int i;
    int terrain = getPreferredTerrain(*objType);
    // Retail bug: with no prototype of the same base type, terrain and
    // subtype, the new link's rule is whatever the stack held, and the
    // obstacle scorer reads that pointer when it scores an obstacle next to
    // or over the object.
    //
    // Evidence: h3maped 0x4af7f9 is the only store to the rule's slot
    // ([ebp-0x24]), inside the matching branch.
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

// Prefer the first recommended terrain. An empty mask gives rock.
//
// Evidence: Chinese SoD calls 0x62e790 directly with no linker jump.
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

// Places a new obstacle in the generator and on the editor's layer.
VA(0x004af8d5, 0x3b)
void t_random_object_placer::place_object(type_object* object, type_3d_point position)
{
    t_abstract_random_generator::place_object(object, position);
    TTilePoint loc(position.m_x, position.m_y);
    m_editorMap.placeObject(*object->get_link()->m_prototype, loc);
}

// Fills the brush with scenery (place_obstacles). With replaceObjects the
// editor objects without a trigger cell whose blocked cells all lie in the
// brush or its margin (is_inside_obstacle) are removed first, from the map
// and from the generator's cells.
//
// Erase from the back so the remaining indices stay valid. Each object
// must also leave every generator square that holds a pointer to it.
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
