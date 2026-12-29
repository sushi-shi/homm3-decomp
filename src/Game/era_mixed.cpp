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
    if ((!handles(onMixSeed) && !handles(onStackGrowth)) || cell.type!=MONSTER || !cell.monster_info.qty)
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

// PerWeek already advanced the map's count and fractional carry. Once
// the whole count exceeds the map cap, advance the stored count here.
void reinforceBand(NewmapCell& cell,const type_point& p,int weeklyCount)
{
    if ((!handles(onStackGrowth) && !handles(onMixSeed)) || !cell.monster_info.qty ||
        !unitAvailable(cell.objectIndex) || cell.IsCustomized() || leftBehind(p) || monsterMood(cell)<=0)
        return;
    armyGroup group;
    const int total=recall(cell,p,group);
    int count=handles(onStackGrowth) ? weeklyCount : cell.monster_info.qty;
    if (total>=4000)
        count=handles(onStackGrowth) ? total+min(INT_MAX-total,total/10) : total;
    if (handles(onStackGrowth)) {
        StackGrowth e={{0}};
        challenge(e.options);
        e.unit=cell.objectIndex;
        e.tier=akCreatureTypeTraits[e.unit].level;
        e.count=count;
        StackGrowthResult r={e.unit,count,0};
        if (emit(e,r) && r.count>0)
            count=max(total,r.count);
    }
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

void setMixRules(const MixRules& rules)
{
    mixTowns(!rules.chosen || (rules.enabled && rules.move));
}

void seedMixes()
{
    if (!handles(onMixSeed))
        return;
    MixSeed e={0};
    for (int i=0;i<kNumCreatureAndSiegeWeaponTypes;++i) {
        if (!unitAvailable(i))
            continue;
        const TCreatureTypeTraits& t=akCreatureTypeTraits[i];
        e.faction[i]=t.townType;
        e.tier[i]=t.level;
        e.fight[i]=t.baseFightValue;
    }
    for (int z=0;z<gpGame->GetNumMapLevels();++z)
        for (int y=0;y<MAP_HEIGHT;++y)
            for (int x=0;x<MAP_WIDTH;++x) {
                NewmapCell& cell=*gpGame->worldMap.cell(x,y,z);
                if (!cell.is_trigger || cell.type!=MONSTER || !unitAvailable(cell.objectIndex) ||
                    cell.IsCustomized() || cell.monster_info.dont_grow || monsterMood(cell)<=0)
                    continue;
                const type_point p(x,y,z);
                if (leftBehind(p) || read(MixedFormation,formation(p)+Origin))
                    continue;
                e.unit=cell.objectIndex;
                e.count=cell.monster_info.qty;
                MixSeedResult r={0};
                if (!emit(e,r) || !r.known || !r.count)
                    continue;
                armyGroup group;
                for (int j=0;j<7;++j) {
                    const MixShare& s=r.slots[j];
                    if (s.weight>0 && unitAvailable(s.unit)) {
                        group.armies[j]=TCreatureType(s.unit);
                        group.numTroops[j]=s.weight;
                    }
                }
                if (group.HasCreatures())
                    cell.monster_info.qty=rememberBand(cell,p,group);
            }
}

void mixDisposition(NewmapCell* cell,bool left)
{
    if (!handles(onAdventureQuery) || cell->IsCustomized() || cell->monster_info.dont_grow)
        return;
    AdventureQuery e={{{0}}};
    e.purpose=QueryPurposeDisposition;
    e.offer.visit.object=MONSTER;
    e.offer.visit.subtype=cell->objectIndex;
    e.offer.visit.x=e.offer.visit.y=e.offer.visit.z=-1;
    e.offer.visit.hero=-1;
    e.band.count=cell->monster_info.qty;
    e.band.left=left;
    e.disposition=monsterMood(*cell);
    AdventureQueryResult r={0};
    if (answerQuery(e,r) && r.stay)
        cell->monster_info.never_flee=1;
}

bool showMix(const NewmapCell* cell,const type_point& p,bool popup)
{
    if (!handles(onMixView) || !cell || cell->type!=MONSTER || !unitAvailable(cell->objectIndex))
        return false;
    armyGroup troops;
    const bool saved=bandRoster(*cell,p,troops);
    const playerData* player=gpGame->GetLocalPlayer();
    const hero* viewer=player && player->currHero>=0 ? gpGame->GetHero(player->currHero) : NULL;
    int scouting=0;
    bool vision=false;
    if (viewer && viewer->mapZ==p.z && viewer->playerOwner==gpGame->GetLocalPlayerGamePos()) {
        vision=viewer->get_identify_level()>eMasteryInvalid && viewer->IsInIdentifyRange(p);
        if (moduleSetting("scouting_reports")>0) {
            const int range=viewer->GetVisibility();
            if (p.DistanceSquared(viewer->get_location())<=range*range)
                scouting=viewer->SSLevel[eSecSkillScouting];
        }
    }
    if (!saved && (!scouting || vision))
        return false;
    MixView e={cell->objectIndex,cell->monster_info.qty};
    e.hint=!popup;
    e.map=namingMap();
    e.rules.exact=vision || scouting>=eMasteryAdvanced;
    e.rules.regular=!saved || (!vision && scouting<eMasteryExpert);
    if (saved) {
        e.count=troops.get_creature_total();
        if (!troops.IsMember(TCreatureType(e.unit)))
            for (int first=0;first<7;++first)
                if (troops.numTroops[first]>0) {
                    e.unit=troops.armies[first];
                    break;
                }
        for (int i=0;i<7;++i) {
            e.units[i]=troops.armies[i];
            e.counts[i]=troops.numTroops[i];
            if (e.counts[i]) {
                if (e.units[i]!=e.unit)
                    e.rules.enabled=1;
                strncpy(e.names[i],GetArmyName(troops.armies[i],e.counts[i]),sizeof(e.names[i])-1);
            }
        }
    }
    strncpy(e.name,GetArmyName(TCreatureType(e.unit)),sizeof(e.name)-1);
    MixViewResult r={{0}};
    if (!emit(e,r) || (!r.text[0] && !r.hide))
        return false;
    if (!r.hide) {
        strcpy(gText,r.text);
        if (popup)
            NormalDialog(gText,NORMAL_DIALOG_POPUP,-1,-1,-1,0,-1,0,-1,0,-1,0);
    }
    return true;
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
