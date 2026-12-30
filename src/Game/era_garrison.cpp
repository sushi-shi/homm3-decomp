#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "herospec.h"
#include "town.h"
#include "mapcell.h"
#include "era.h"
#include "era_sites.h"
#include "era_garrison.h"
#include "resourcemanager.h"

#include <limits.h>

namespace Era {

// WoG adds two upright drawings. The battle engine consumes the same
// normal and anti-magic subtypes for either orientation.
void normalizeGate(NewmapCell& cell)
{
    if (cell.objectIndex==UprightGate || cell.objectIndex==UprightAntiMagicGate)
        cell.objectIndex-=UprightGate;
}

// The drawing names the kind of a gate, also under a hero.
void loadGarrisons()
{
    if (!gpGame || !plugins() || gpGame->garrisonPool.empty())
        return;
    NewfullMap& map=gpGame->worldMap;
    for (int i=0; i<map.Objects.size(); ++i) {
        const CObject& object=map.Objects[i];
        if (object.TypeID>=map.ObjectTypes.size() || object.z>=map.GetNumLevels() ||
            map.ObjectTypes[object.TypeID].Type!=GARRISON)
            continue;
        const type_point p=object.get_trigger();
        if (unsigned(p.x)>=MAP_WIDTH || unsigned(p.y)>=MAP_HEIGHT)
            continue;
        NewmapCell& gate=*map.cell(p);
        if (gate.object_type_index==i && gate.get_map_object()==GARRISON)
            normalizeGate(gate);
    }
}

// The pass is centered at the entrance. Only the drawing uses the corner.
//     #@o   @ is the gate, o the corner. Transpose for an upright gate.
bool buildGate(const type_point& at, bool upright, bool antiMagic)
{
    const int x=at.x, y=at.y, z=at.z, dx=upright ? 0 : 1, dy=upright ? 1 : 0;
    const int row=(dy ? UprightGate : 0)+(antiMagic ? GARRISON_ANTI_MAGIC : GARRISON_NORMAL);
    if (!hasTemplate(GARRISON,row))
        return false;
    NewfullMap& map=gpGame->worldMap;
    const CObjectType& shape=*map.get_type(GARRISON,row);
    if (gpGame->garrisonPool.size() >= USHRT_MAX || map.Objects.size() >= USHRT_MAX ||
        (shape.m_mapTypeId < 0 && map.ObjectTypes.size() >= USHRT_MAX) ||
        !shape.TriggerMask[CObjectType::_getBitPos(dx,dy)] ||
        (shape.m_mapTypeId<0 && !ResourceManager::PointToSpriteResource(shape.ImageName.c_str())))
        return false;
    garrison post;
    post.playerOwner=NO_PLAYER;
    post.m_removableTroops=true;
    post.mapX=x;
    post.mapY=y;
    post.mapZ=z;
    post.garrisonArmy.Initialize();
    int id=gpGame->garrisonPool.size();
    gpGame->garrisonPool.push_back(post);
    const int drawing=map.Objects.size();
    gpGame->InsertObject(x+dx,y+dy,z,GARRISON,row,id);
    if (map.Objects.size()==drawing) {
        gpGame->garrisonPool.pop_back();
        return false;
    }
    return true;
}

} // namespace Era
