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
#include "era_creatures.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {

enum { Base, Scale, Roll, Mood, Stacks };
static const armyGroup* defenders;

static int formation(const type_point& p)
{
    return ((p.z*256+p.y)*256+p.x)*32;
}

static void clear(int key)
{
    for (int i=0; i<Stacks+14; ++i)
        store(MixedFormation,key+i,0);
}

void seedMix(NewmapCell* cell,const type_point& p)
{
    if (!handles(onMixSeed) || !unitAvailable(cell->objectIndex) || !cell->monster_info.qty)
        return;
    MixSeed e={cell->objectIndex,cell->monster_info.qty,p.x,p.y,p.z};
    e.preset=-1;
    e.seed=Random(0,32767)*65536+roll16();
    int i;
    for (i=0;i<kNumCreatureAndSiegeWeaponTypes;++i) {
        if (!unitAvailable(i))
            continue;
        const TCreatureTypeTraits& t=akCreatureTypeTraits[i];
        e.faction[i]=t.townType;
        e.tier[i]=t.level;
        e.fight[i]=t.baseFightValue;
    }
    MixSeedResult r={0};
    for (i=0;i<7;++i) r.slots[i].unit=-1;
    if (!emit(e,r) || !r.count || !r.scale)
        return;
    int key=formation(p);
    clear(key);
    store(MixedFormation,key+Base,e.unit+1);
    store(MixedFormation,key+Scale,r.scale);
    store(MixedFormation,key+Roll,e.seed);
    store(MixedFormation,key+Mood,r.aggression+10+32*r.relentless);
    cell->monster_info.qty=r.count;
    for (i=0;i<7;++i) {
        const MixShare& s=r.slots[i];
        if (!s.weight || !unitAvailable(s.unit))
            continue;
        store(MixedFormation,key+Stacks+i*2,s.unit+1+256*s.spread);
        store(MixedFormation,key+Stacks+i*2+1,s.weight);
    }
}

void mixDisposition(NewmapCell* cell,const type_point& p)
{
    int key=formation(p);
    if (!handles(onMixArmy) || read(MixedFormation,key+Base)!=cell->objectIndex+1)
        return;
    int mood=read(MixedFormation,key+Mood);
    int d=cell->monster_info.disposition+(mood&31)-10;
    cell->monster_info.disposition=limit(-4,d,10);
    if (mood&32)
        cell->monster_info.never_flee=1;
}

static bool compose(const NewmapCell* cell,const type_point& p,MixArmyResult& r)
{
    if (!handles(onMixArmy) || cell->type!=MONSTER || !cell->monster_info.qty ||
        !unitAvailable(cell->objectIndex))
        return false;
    int key=formation(p);
    if (read(MixedFormation,key+Base)!=cell->objectIndex+1)
        return false;
    MixArmy e={cell->objectIndex,cell->monster_info.qty,akCreatureTypeTraits[cell->objectIndex].baseFightValue,
        read(MixedFormation,key+Scale),read(MixedFormation,key+Roll)};
    int i;
    for (i=0;i<7;++i) {
        r.units[i]=e.slots[i].unit=-1;
        int data=read(MixedFormation,key+Stacks+i*2);
        int id=(data&255)-1;
        if (!unitAvailable(id))
            continue;
        e.slots[i].unit=id;
        e.slots[i].spread=data>>8;
        e.slots[i].weight=read(MixedFormation,key+Stacks+i*2+1);
        e.values[i]=akCreatureTypeTraits[id].baseFightValue;
    }
    if (!emit(e,r))
        return false;
    int populated=0;
    for (i=0;i<7;++i)
        if (r.counts[i]) {
            if (!unitAvailable(r.units[i]))
                return false;
            ++populated;
        }
    return populated!=0;
}

bool showMix(const NewmapCell* cell,const type_point& p,bool popup)
{
    if (!handles(onMixView) || read(MixedFormation,formation(p)+Base)!=cell->objectIndex+1 ||
        !unitAvailable(cell->objectIndex))
        return false;
    MixView e={cell->objectIndex,cell->monster_info.qty,read(MixedFormation,formation(p)+Scale),!popup};
    strncpy(e.name,GetArmyName(TCreatureType(e.unit)),sizeof(e.name)-1);
    if (popup) {
        MixArmyResult troops={{0}};
        if (!compose(cell,p,troops))
            return false;
        for (int i=0;i<7;++i) {
            e.units[i]=troops.units[i];
            e.counts[i]=troops.counts[i];
            if (e.counts[i])
                strncpy(e.names[i],GetArmyName(TCreatureType(e.units[i]),e.counts[i]),sizeof(e.names[i])-1);
        }
    }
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

MixedBattle::MixedBattle() : previous(defenders),reserve(0)
{
}

MixedBattle::~MixedBattle()
{
    defenders=previous;
}

bool MixedBattle::begin(const NewmapCell* cell,const type_point& point,armyGroup& group)
{
    MixArmyResult troops={{0}};
    if (!cell || !compose(cell,point,troops))
        return false;
    defenders=&group;
    reserve=troops.reserve;
    int slot=0;
    for (int i=0;i<7;++i) {
        unit[i]=troops.units[i];
        count[i]=troops.counts[i];
        if (count[i]) {
            group.armies[slot]=TCreatureType(unit[i]);
            group.numTroops[slot++]=count[i];
        }
    }
    while (slot<7) {
        group.armies[slot]=eCreatureNone;
        group.numTroops[slot++]=0;
    }
    return true;
}

static void recordStack(MixUnit& row,int id,int amount)
{
    row.unit=amount>0 && unitAvailable(id) ? id : -1;
    if (row.unit>=0) {
        row.count=amount;
        row.fight=akCreatureTypeTraits[id].baseFightValue;
    }
}

int MixedBattle::finish(const NewmapCell* cell,const type_point& p,const armyGroup& group)
{
    defenders=previous;
    MixResult e={cell->objectIndex,cell->monster_info.qty,p.x,p.y,p.z,reserve};
    for (int i=0;i<7;++i) {
        recordStack(e.original[i],unit[i],count[i]);
        recordStack(e.survivors[i],group.armies[i],group.numTroops[i]);
    }
    MixResultResult r={group.HasCreatures() ? e.count : 0};
    if (!emit(e,r))
        return group.HasCreatures() ? e.count : 0;
    if (!r.count)
        clear(formation(p));
    return r.count;
}
} // namespace Era
