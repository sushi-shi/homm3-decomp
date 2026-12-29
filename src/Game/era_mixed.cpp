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
#include "era_mixed.h"
#include "era_hooks.h"
#include "era_visits.h"
#include "era_beasts.h"
#include "era_map_names.h"
#include "era_difficulty.h"
#include "army.h"
#include "cmbtmgr.h"
#include "creature_flags.h"
#include "era_creatures.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {

// One record per map band. The original sprite identifies the object.
// Each of the seven slots stores a real creature and a whole count,
// including a remaining force larger than the map's 12-bit quantity.
enum { Origin, Stacks, Fields=Stacks+14 };
static const armyGroup* defenders;

static int formation(const type_point& p)
{
    return ((p.z*256+p.y)*256+p.x)*32;
}

void removeMix(const type_point& p,const type_point* movedTo)
{
    const int key=formation(p);
    if (!read(MixedFormation,key+Origin))
        return;
    for (int i=0;i<Fields;++i) {
        if (movedTo)
            store(MixedFormation,formation(*movedTo)+i,read(MixedFormation,key+i));
        store(MixedFormation,key+i,0);
    }
}

int rememberBand(const NewmapCell& cell,const type_point& p,const armyGroup& group)
{
    const int key=formation(p);
    int total=0;
    for (int i=0;i<7;++i) {
        const int unit=group.armies[i];
        const int n=unitAvailable(unit)?max(0,group.numTroops[i]):0;
        store(MixedFormation,key+Stacks+2*i,n ? unit+1 : 0);
        store(MixedFormation,key+Stacks+2*i+1,n);
        total+=min(INT_MAX-total,n);
    }
    store(MixedFormation,key+Origin,total ? cell.objectIndex+1 : 0);
    return min(total,4000);
}

static int recall(const NewmapCell& cell,const type_point& p,armyGroup& group)
{
    if (cell.type!=MONSTER || !cell.monster_info.qty)
        return 0;
    const int key=formation(p);
    if (read(MixedFormation,key+Origin)!=cell.objectIndex+1)
        return 0;
    int total=0;
    for (int i=0;i<7;++i) {
        const int unit=read(MixedFormation,key+Stacks+2*i)-1;
        const int n=read(MixedFormation,key+Stacks+2*i+1);
        if (n<0 || n>INT_MAX-total || (n && !unitAvailable(unit)))
            return 0;
        group.armies[i]=n ? TCreatureType(unit) : eCreatureNone;
        group.numTroops[i]=n;
        total+=n;
    }
    return total;
}

// Divide a real population change across living slots. Carry fractions
// to the next stack so a casualty never returns as a different creature.
static void resizeBand(armyGroup& group,int total,int next)
{
    if (total==next || total<1)
        return;
    __int64 carry=0;
    for (int i=0;i<7;++i) {
        carry+=__int64(group.numTroops[i])*next;
        group.numTroops[i]=int(carry/total);
        carry%=total;
        if (!group.numTroops[i])
            group.armies[i]=eCreatureNone;
    }
}

bool bandRoster(const NewmapCell& cell,const type_point& p,armyGroup& group)
{
    const int total=recall(cell,p,group);
    if (!total)
        return false;
    // Another population rule can edit the on-map count. Reading a
    // forecast must not mutate the roster or draw new troops.
    const int shown=cell.monster_info.qty;
    if (shown!=min(total,4000))
        resizeBand(group,total,shown);
    return true;
}

int bandValue(const armyGroup& group,bool gold)
{
    int total=0;
    for (int i=0;i<7;++i) {
        if (!unitAvailable(group.armies[i]) || group.numTroops[i]<=0)
            continue;
        const TCreatureTypeTraits& t=akCreatureTypeTraits[group.armies[i]];
        const int price=gold ? t.cost[GOLD] : t.AI_value;
        const __int64 worth=__int64(max(0,price))*group.numTroops[i];
        if (worth>INT_MAX-total)
            return INT_MAX;
        total+=int(worth);
    }
    return total;
}

int bandSize(const NewmapCell& cell,const type_point& p)
{
    armyGroup group;
    return bandRoster(cell,p,group) ? group.get_creature_total() : int(cell.monster_info.qty);
}

// The map counts to 4,000. A larger band keeps its real number in the
// saved formation, in seven even stacks if it had none before.
void setBandSize(NewmapCell& cell,const type_point& p,int count)
{
    armyGroup group;
    const int total=recall(cell,p,group);
    if (!total && count<=4000) {
        cell.monster_info.qty=count;
        return;
    }
    if (total) {
        resizeBand(group,total,count);
    } else {
        for (int i=0;i<7;++i) {
            group.armies[i]=cell.GetCreatureType();
            group.numTroops[i]=count/7+(i<count%7);
        }
    }
    cell.monster_info.qty=rememberBand(cell,p,group);
}

// PerWeek already advanced the map's count and fractional carry. Once
// the whole count exceeds the map cap, advance the stored count here.
void reinforceBand(NewmapCell& cell,const type_point& p,int weeklyCount)
{
    if (!plugins() || !cell.monster_info.qty || !unitAvailable(cell.objectIndex))
        return;
    armyGroup group;
    const int total=recall(cell,p,group);
    const int count=total>=4000 ? total : cell.monster_info.qty;
    const int grown=total<4000 ? max(0,weeklyCount) : total>INT_MAX-total/10 ? INT_MAX : total+total/10;
    const int next=max(total,bandGrowth(p,cell.objectIndex,grown,count));
    if (next!=cell.monster_info.qty || total)
        setBandSize(cell,p,next);
}

void mixDisposition(NewmapCell* cell,const type_point& p)
{
    if (!handles(onAdventureQuery) || cell->IsCustomized() || cell->monster_info.dont_grow)
        return;
    AdventureQuery e={{{0}}};
    e.purpose=QueryPurposeDisposition;
    e.offer.visit.object=MONSTER;
    e.offer.visit.subtype=cell->objectIndex;
    e.offer.visit.x=p.x;
    e.offer.visit.y=p.y;
    e.offer.visit.z=p.z;
    e.offer.visit.hero=-1;
    e.band.count=cell->monster_info.qty;
    e.disposition=monsterMood(*cell);
    AdventureQueryResult r={0};
    if (answerQuery(e,r) && r.stay)
        cell->monster_info.never_flee=1;
}

bool mixedArmy(const armyGroup* army)
{
    return army && army==defenders;
}

MixedBattle::MixedBattle() : previous(defenders) {}
MixedBattle::~MixedBattle() { defenders=previous; }

bool MixedBattle::begin(const NewmapCell* cell,const type_point& p,armyGroup& group)
{
    armyGroup roster;
    if (!cell || !bandRoster(*cell,p,roster))
        return false;
    group=roster;
    defenders=&group;
    return true;
}

int MixedBattle::finish(const NewmapCell* cell,const type_point& p,const armyGroup& group)
{
    defenders=previous;
    return rememberBand(*cell,p,group);
}
} // namespace Era
