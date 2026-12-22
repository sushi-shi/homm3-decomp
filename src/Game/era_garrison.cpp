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
#include "resourcemanager.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {

static int s_terrain = -1;
static GarrisonFightResult s_pass;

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

static void installGuard(const GarrisonResult& r, int x, int y, int z, int dx, int dy)
{
    if (!r.spawn || !hasTemplate(GARRISON,r.subtype) || !unitAvailable(r.center) ||
        !r.line || (r.flanks && !unitAvailable(r.wings)))
        return;
    NewfullMap& map=gpGame->worldMap;
    const CObjectType& shape=*map.get_type(GARRISON,r.subtype);
    if (!shape.TriggerMask[CObjectType::_getBitPos(dx,dy)] ||
        (shape.m_mapTypeId<0 && !ResourceManager::PointToSpriteResource(shape.ImageName.c_str())))
        return;
    garrison post;
    post.playerOwner=-1;
    post.m_removableTroops=1;
    post.mapX=x;
    post.mapY=y;
    post.mapZ=z;
    post.garrisonArmy.Initialize();
    for (int slot=0; slot<7; ++slot) {
        if (slot>0 && slot<6)
            post.garrisonArmy.Add(TCreatureType(r.center),r.line,slot);
        else if (r.flanks)
            post.garrisonArmy.Add(TCreatureType(r.wings),r.flanks,slot);
    }
    int id=gpGame->garrisonPool.size();
    gpGame->garrisonPool.push_back(post);
    gpGame->InsertObject(x+dx,y+dy,z,GARRISON,r.subtype,id);
    store(FortGuard,id,1);
}

void postGuards()
{
    if (!handles(onGarrison))
        return;
    NewfullMap& map=gpGame->worldMap;
    Garrison e={MAP_WIDTH};
    e.expanded=unitAvailable(eCreatureDracolich);
    for (int z=0; z<gpGame->GetNumMapLevels(); ++z)
        for (int y=2; y<MAP_HEIGHT-2; ++y) {
            bool placed[2]={false,false};
            for (int x=2; x<MAP_WIDTH-2; ++x) {
                if (gpGame->garrisonPool.size()>=200)
                    return;
                const NewmapCell& c=*map.cell(x,y,z);
                if (!clearLand(c))
                    continue;
                for (int v=0; v<2; ++v) {
                    if (placed[v] || !pass(map,x,y,z,1-v,v))
                        continue;
                    placed[v]=true;
                    ++e.ordinal;
                    e.terrain=c.GroundSet;
                    e.roll=roll16();
                    e.vertical=v;
                    e.anti=Random(0,2)==2;
                    GarrisonResult r={0};
                    if (!emit(e,r))
                        return;
                    if (r.reset)
                        e.ordinal=0;
                    installGuard(r,x,y,z,1-v,v);
                    break;
                }
            }
        }
}

void growGuards()
{
    if (!handles(onGarrisonWeek))
        return;
    for (int id=0; id<gpGame->garrisonPool.size(); ++id) {
        garrison& post=gpGame->garrisonPool[id];
        if (post.playerOwner>=0 || read(FortGuard,id)!=1)
            continue;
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

void enterPass(int id, int terrain, bool human)
{
    s_terrain=-1;
    if (!human || unsigned(terrain)>=8 || !read(FortGuard,id) || !handles(onGarrisonFight))
        return;
    GarrisonFight e={terrain,0};
    memset(&s_pass,0,sizeof(s_pass));
    if (emit(e,s_pass))
        s_terrain=terrain;
}

void leavePass(int id, hero* victor)
{
    s_terrain=-1;
    if (!victor || victor->playerOwner<0 || read(FortGuard,id)!=1 || !handles(onGarrisonLoot))
        return;
    GarrisonLoot e={0};
    GarrisonLootResult r={{0}};
    r.artifact=-1;
    int i;
    for (i=0; i<9; ++i)
        e.roll[i]=roll16();
    if (!emit(e,r))
        return;
    store(FortGuard,id,2);
    int owner=victor->playerOwner;
    long* res=gpGame->player[owner].resources;
    r.funds[GOLD]=r.gold;
    for (i=0; i<7; ++i)
        if (res[i]<=INT_MAX-r.funds[i])
            res[i]+=r.funds[i];
    int mithril=read(Mithril,owner);
    if (mithril<=INT_MAX-r.funds[7])
        store(Mithril,owner,mithril+r.funds[7]);
    if (r.artifact>=0)
        victor->GiveArtifact(TArtifact(r.artifact),false,false);
}

bool defendingPass()
{
    return s_terrain>=0;
}

int passObstacle(int index, int& hex)
{
    if (s_terrain<0 || unsigned(index)>=19 || !s_pass.rocks[index].hex)
        return -1;
    hex=s_pass.rocks[index].hex;
    return s_pass.rocks[index].id;
}

bool passMine(int index, int& hex)
{
    if (s_terrain<0 || unsigned(index)>=22 || !s_pass.mines[index])
        return false;
    hex=s_pass.mines[index];
    return true;
}

static void barrier(combatManager& b, int hex, SpellID what, TSkillMastery mastery)
{
    for (int row=0; row<(mastery>=2 ? 3 : 2); ++row) {
        int spot=b.GetSpellWallHex(hex,row,1);
        if (!b.ValidHex(spot) || b.InInvisibleColumn(spot) || b.HexIsBlocked(spot) ||
            b.cell[spot].HasArmy() || b.cell[spot].obstacleIndex>=0)
            return;
    }
    b.CastSpell(what,hex,combatManager::eCasterCreature,-1,mastery,3);
}

void defendPass(combatManager& b)
{
    if (s_terrain<0 || b.InPlacementPhase || b.turn_number<1)
        return;
    int caster=0;
    while (caster<b.numArmies[1] && b.Armies[1][caster].numTroops<=0)
        ++caster;
    if (caster>=b.numArmies[1])
        return;
    GarrisonFight e={s_terrain,b.turn_number};
    GarrisonFightResult r={{{0}}};
    if (!emit(e,r))
        return;
    const ECombatSide side=b.currControl,group=b.currArmyGroup;
    int index=b.currArmyIndex;
    b.currControl=b.currArmyGroup=COMBAT_DEFENDER;
    b.currArmyIndex=caster;
    if (r.sand)
        b.CastSpell(eSpellQuicksand,32,combatManager::eCasterCreature,-1,eMasteryExpert,3);
    int i;
    for (i=0; i<10 && r.walls[i]; ++i)
        barrier(b,r.walls[i],eSpellFireWall,(i==2 || i==4 || i==5 || i>=8) ? eMasteryBasic : eMasteryExpert);
    for (i=0; i<3 && r.fields[i]; ++i)
        barrier(b,r.fields[i],eSpellStoneWall,eMasteryExpert);
    for (i=0; i<4 && r.cold[i] && b.Armies[1][caster].numTroops>0; ++i)
        b.CastSpell(eSpellFrostRing,r.cold[i],combatManager::eCasterCreature,-1,i<2 ? eMasteryExpert : eMasteryBasic,3);
    if (r.forget && b.Armies[1][caster].numTroops>0) {
        int count=0,target=-1;
        for (i=0; i<b.numArmies[0]; ++i) {
            army& a=b.Armies[0][i];
            if (a.numTroops>0 && unitAvailable(a.armyType) &&
                (akCreatureTypeTraits[a.armyType].attributes&creatureShootingArmy) &&
                b.SpellCastWorks(eSpellForgetfulness,1,&a,false,combatManager::eCasterCreature) &&
                Random(1,++count)==1)
                target=a.gridIndex;
        }
        if (target>=0)
            b.CastSpell(eSpellForgetfulness,target,combatManager::eCasterCreature,-1,eMasteryBasic,3);
    }
    b.currControl=side;
    b.currArmyGroup=group;
    b.currArmyIndex=index;
}
}
