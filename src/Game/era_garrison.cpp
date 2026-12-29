#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "herospec.h"
#include "town.h"
#include "artifact.h"
#include "creaturetype.h"
#include "mapcell.h"
#include "text.h"
#include "kb.h"
#include "winmgr.h"
#include "misc.h"
#include "era.h"
#include "era_creatures.h"
#include "army.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "spelldefs.h"
#include "era_sites.h"
#include "era_garrison.h"
#include "era_mastery.h"
#include "era_start_options.h"
#include "resourcemanager.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {

static int s_terrain = -1;

static bool clearLand(const NewmapCell& c)
{
    return c.GroundSet < eTerrainWater && c.Passable && !c.IsBlocked && !c.is_trigger && c.type == NOTHING;
}

// Across the pass, and on either approach. Transpose for a vertical gate.
//    ..+..
//    #+@+#
//    ..+..
static bool pass(NewfullMap& map, int x, int y, int z, int dx, int dy)
{
    for (int step=-1; step<=1; step+=2) {
        const NewmapCell& end = *map.cell(x+step*2*dx,y+step*2*dy,z);
        if ((end.Passable && !end.IsBlocked) ||
            !clearLand(*map.cell(x+step*dx,y+step*dy,z)) ||
            !clearLand(*map.cell(x+step*dy,y+step*dx,z)))
            return false;
    }
    return true;
}

// WoG adds two upright drawings. The battle engine consumes the same
// normal and anti-magic subtypes for either orientation.
void normalizeGate(NewmapCell& cell)
{
    if (cell.objectIndex==2 || cell.objectIndex==3)
        cell.objectIndex-=2;
}

// Recover the entrance from the gate's own drawing in older saves.
// A hero can obscure the gate without changing its drawing or subtype.
void loadGarrisons()
{
    if (!gpGame || !plugins() || gpGame->garrisonPool.empty())
        return;
    NewfullMap& map=gpGame->worldMap;
    for (int i=0; i<map.Objects.size(); ++i) {
        const CObject& object=map.Objects[i];
        if (object.TypeID>=map.ObjectTypes.size() || object.z>=map.GetNumLevels() ||
            object.extraInfo>=gpGame->garrisonPool.size())
            continue;
        const CObjectType& shape=map.ObjectTypes[object.TypeID];
        if (shape.Type!=GARRISON)
            continue;
        const int id=object.extraInfo;
        const type_point p=object.get_trigger();
        if (unsigned(p.x)>=MAP_WIDTH || unsigned(p.y)>=MAP_HEIGHT)
            continue;
        NewmapCell& gate=*map.cell(p);
        if (gate.object_type_index!=i || gate.get_map_object()!=GARRISON || gate.get_map_extraInfo()!=id)
            continue;
        normalizeGate(gate);
        if (!read(FortGuard,id))
            continue;
        garrison& post=gpGame->garrisonPool[id];
        post.mapX=p.x;
        post.mapY=p.y;
        post.mapZ=p.z;
        if (post.playerOwner>=0 && read(FortGuard,id)==1)
            store(FortGuard,id,0);
    }
}

// The pass is centered at the entrance. Only the drawing uses the corner.
//     #@o   @ is the gate, o the corner. Transpose for an upright gate.
static bool buildGate(int x, int y, int z, int dx, int dy, bool antiMagic)
{
    const int row=(dy ? 2 : 0)+(antiMagic ? 1 : 0);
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
    post.playerOwner=-1;
    post.m_removableTroops=1;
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
    store(FortGuard,id,1);
    return true;
}

static void manGate(garrison& post, int terrain)
{
    Garrison e={terrain};
    GarrisonResult r={0};
    if (!emit(e,r) || !unitAvailable(r.center) || !r.line || (r.flanks && !unitAvailable(r.wings)))
        return;
    for (int slot=0; slot<7; ++slot) {
        if (slot>0 && slot<6)
            post.garrisonArmy.Add(TCreatureType(r.center),r.line,slot);
        else if (r.flanks)
            post.garrisonArmy.Add(TCreatureType(r.wings),r.flanks,slot);
    }
}

// Each row of the map takes one gate across and one upright at most.
void postGuards()
{
    if (!handles(onGarrison))
        return;
    const int density = askGarrisons();
    if (!density)
        return;
    const int period = min(7,max(1,MAP_WIDTH/36)) + 5;
    const int first = density == 1 ? period : density == 2 ? period-3 : 1;
    NewfullMap& map=gpGame->worldMap;
    int ordinal=0, built=0;
    for (int z=0; z<gpGame->GetNumMapLevels(); ++z)
        for (int y=2; y<MAP_HEIGHT-2; ++y) {
            bool placed[2]={false,false};
            for (int x=2; x<MAP_WIDTH-2; ++x) {
                if (!clearLand(*map.cell(x,y,z)))
                    continue;
                for (int v=0; v<2; ++v) {
                    if (placed[v] || !pass(map,x,y,z,1-v,v))
                        continue;
                    placed[v]=true;
                    if (++ordinal >= first && buildGate(x,y,z,1-v,v,Random(0,2)==2))
                        ++built;
                    if (built >= 200)
                        return;
                    if (ordinal == period)
                        ordinal=0;
                    break;
                }
            }
        }
}

// 36 wog, lines 231-273. Only empty, marked gates receive troops on day one.
void fillGarrisons()
{
    if (!handles(onGarrison))
        return;
    NewfullMap& map=gpGame->worldMap;
    for (int z=0; z<gpGame->GetNumMapLevels(); ++z)
        for (int y=0; y<MAP_HEIGHT; ++y)
            for (int x=0; x<MAP_WIDTH; ++x) {
                const NewmapCell& cell=*map.cell(x,y,z);
                if (cell.type!=GARRISON || !cell.is_trigger || cell.extraInfo>=gpGame->garrisonPool.size())
                    continue;
                garrison& post=gpGame->garrisonPool[cell.extraInfo];
                if (post.playerOwner<0 && read(FortGuard,cell.extraInfo)==1 && !post.garrisonArmy.HasCreatures())
                    manGate(post,cell.GroundSet);
            }
}

void growGuards()
{
    if (!handles(onGarrisonWeek))
        return;
    for (int id=0; id<gpGame->garrisonPool.size(); ++id) {
        garrison& post=gpGame->garrisonPool[id];
        if (read(FortGuard,id)!=1)
            continue;
        if (post.playerOwner>=0) {
            store(FortGuard,id,0);
            continue;
        }
        GarrisonWeek e={0};
        GarrisonWeekResult r={0};
        int s;
        for (s=0; s<7; ++s)
            if (post.garrisonArmy.armies[s]>=0)
                e.count[s]=post.garrisonArmy.numTroops[s];
        if (emit(e,r))
            for (s=0; s<7; ++s)
                if (e.count[s] && r.add[s]<=INT_MAX-e.count[s])
                    post.garrisonArmy.numTroops[s]+=r.add[s];
    }
}

// 36 wog, lines 53-56 and 624-629. The visit saves the switch before
// option 218 gets a chance to clear it and restores just that bit afterwards.
PassTactics::PassTactics(int id, hero& visitor, const garrison& post)
    : m_visitor(NULL), m_tactics(0)
{
    if (!handles(onGarrisonFight) || !read(FortGuard,id) || !post.garrisonArmy.HasCreatures() ||
        gpGame->OnSameTeam(post.playerOwner,visitor.playerOwner))
        return;
    m_visitor=&visitor;
    m_tactics=visitor.formation & hero::PlacementFormation;
    visitor.formation &= ~hero::PlacementFormation;
}

PassTactics::~PassTactics()
{
    if (m_visitor)
        m_visitor->formation=(m_visitor->formation & ~hero::PlacementFormation) | m_tactics;
}

// The mines and spells wait for a battle with a person on either side.
void enterPass(int id, int terrain, bool human)
{
    s_terrain = human && unsigned(terrain)<8 && read(FortGuard,id) && handles(onGarrisonFight) ? terrain : -1;
}

void leavePass(int id, int terrain, hero* victor)
{
    s_terrain=-1;
    if (!victor || victor->playerOwner<0 || read(FortGuard,id)!=1 || !handles(onGarrisonLoot))
        return;
    GarrisonLoot e={terrain};
    GarrisonLootResult r={0};
    r.second=r.artifact=-1;
    if (!emit(e,r))
        return;
    if (r.artifact >= 0 && (unsigned(r.artifact) >= kNumArtifacts ||
        akArtifactTraits[r.artifact].m_disabled || gpGame->reservedArtifactInfo[r.artifact])) {
        r.artifact = -1;
        r.gold *= 2;
    }
    store(FortGuard,id,2);
    const int owner=victor->playerOwner;
    if (gpGame->IsHuman(owner) && r.message[0]) {
        const bool more=r.second>=0 || r.artifact>=0;
        NormalDialog(r.message,NORMAL_DIALOG_DEFAULT,-1,-1,GOLD,r.gold,r.first,r.firstCount,-1,0,
                     r.artifact>=0 ? RES_ARTIFACT : r.second,
                     r.artifact>=0 ? r.artifact : more ? r.secondCount : 0);
    }
    const int kinds[3]={r.first,r.second,GOLD}, counts[3]={r.firstCount,r.secondCount,r.gold};
    i32* res=gpGame->player[owner].resources;
    for (int i=0; i<3; ++i) {
        if (kinds[i]<0)
            continue;
        if (kinds[i]==NUM_RESOURCES) {
            const int bars=read(Mithril,owner);
            store(Mithril,owner,bars > INT_MAX-counts[i] ? INT_MAX : bars+counts[i]);
        } else if (kinds[i]<NUM_RESOURCES) {
            i32& held=res[kinds[i]];
            held=held > INT_MAX-counts[i] ? INT_MAX : held+counts[i];
        }
    }
    if (r.artifact>=0)
        victor->GiveArtifact(TArtifact(r.artifact),false,false);
}

bool defendingPass()
{
    return s_terrain>=0;
}

int passObstacle(int index, int& hex)
{
    if (s_terrain<0 || unsigned(index)>=19)
        return -1;
    static GarrisonFieldResult field;
    if (!index) {
        GarrisonField e={s_terrain};
        memset(&field,0,sizeof(field));
        if (!emit(e,field))
            return -1;
    }
    hex=field.rocks[index].hex;
    return hex ? field.rocks[index].id : -1;
}

// Creature spells run under the caster's control, even between turns.
// Check every wall cell on that side before placing the first segment.
static bool clearFlames(combatManager& b, const army& caster, const HexSpell& wall)
{
    const int height = wall.mastery >= eMasteryAdvanced ? 3 : 2;
    for (int row = 0; row < height; ++row) {
        const int hex = b.GetSpellWallHex(wall.hex,row,caster.get_controlling_side());
        if (!combatManager::ValidHex(hex) || combatManager::InInvisibleColumn(hex) ||
            b.cell[hex].HasArmy() || (b.cell[hex].attributes & hexcell::IS_OBSTACLIZED))
            return false;
    }
    return true;
}

void defendPass(combatManager& b, int round)
{
    if (s_terrain<0)
        return;
    int slot=0;
    while (slot<b.numArmies[1] && b.Armies[1][slot].numTroops<=0)
        ++slot;
    if (slot>=b.numArmies[1])
        return;
    army& caster=b.Armies[1][slot];
    GarrisonFight e={s_terrain,round};
    GarrisonFightResult r={{0}};
    if (!emit(e,r))
        return;
    int i;
    for (i=0; i<22; ++i)
        if (r.mines[i])
            layTrap(b,&caster,eSpellLandMine,r.mines[i],false);
    if (r.sand)
        castAs(caster,eSpellQuicksand,r.sand,eMasteryExpert,3,false);
    for (i=0; i<10; ++i)
        if (r.walls[i].hex && clearFlames(b,caster,r.walls[i]))
            castAs(caster,eSpellFireWall,r.walls[i].hex,r.walls[i].mastery,3,false);
    for (i=0; i<9; i+=3)
        if (r.fields[i] && b.ValidSpellTarget(eSpellStoneWall,eMasteryExpert,r.fields[i],
                                             COMBAT_DEFENDER,true,combatManager::eCasterCreature))
            castAs(caster,eSpellStoneWall,r.fields[i],eMasteryExpert,3,false);
    for (i=0; i<4; ++i)
        if (r.cold[i].hex)
            castAs(caster,eSpellFrostRing,r.cold[i].hex,r.cold[i].mastery,3,false);
    if (!r.forget || caster.numTroops<=0)
        return;
    const army* shooters[combatManager::MAX_COMBAT_ARMIES];
    int count=0;
    for (i=0; i<b.numArmies[0]; ++i) {
        const army& a=b.Armies[0][i];
        if (a.numTroops>0 && ordinaryUnit(a.armyType) && a.Is(creatureShootingArmy) &&
            b.ValidSpellTargetArmy(eSpellForgetfulness,COMBAT_DEFENDER,&a,true,combatManager::eCasterCreature))
            shooters[count++]=&a;
    }
    if (count)
        castAs(caster,eSpellForgetfulness,shooters[Random(0,count-1)]->gridIndex,eMasteryBasic,3,false);
}
}
