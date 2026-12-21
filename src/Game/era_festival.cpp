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
#include "era_festival.h"
#include "era_creatures.h"
#include "army.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "spelldefs.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {

// Keep the shuffled roster even when the real-world holiday ends. A
// negative saved seed means only the temporary combat jokes have expired.
struct FestivalTrait {
    int town,speed;
    unsigned attributes;
};
static FestivalTrait s_original[kNumCreatureAndSiegeWeaponTypes];
static TCreatureType s_dwellings[kNumTownTypes][TOWN_DWELLING_SLOTS];
static bool s_shuffled,s_today,s_reverse;
static char s_notice[128];

void endFestival()
{
    if (!s_shuffled)
        return;
    memcpy(gDwellingType,s_dwellings,sizeof(s_dwellings));
    for (int i=0; i<kNumCreatureAndSiegeWeaponTypes; ++i) {
        TCreatureTypeTraits& c=creatureTable[i];
        c.townType=TTownType(s_original[i].town);
        c.speed=s_original[i].speed;
        c.attributes=s_original[i].attributes;
    }
    s_shuffled=s_today=s_reverse=false;
    s_notice[0]=0;
}

bool mixFestival(int seed)
{
    if (!seed || seed==INT_MIN || s_shuffled || !handles(onFestivalMix))
        return false;
    FestivalMix e={seed<0 ? -seed : seed};
    FestivalMixResult r={{0}};
    r.slow=r.disarm=-1;
    if (!emit(e,r))
        return false;
    // Each column must be a permutation. Never duplicate a creature by
    // accepting the same source town twice for a tier.
    int i,t;
    for (i=0;i<2*kNumCreatureTypesPerTown;++i) {
        unsigned used=0;
        for (t=0;t<kNumTownTypes;++t) {
            unsigned bit=1u<<r.sources[i*kNumTownTypes+t];
            if (used&bit)
                return false;
            used|=bit;
        }
    }
    memcpy(s_dwellings,gDwellingType,sizeof(s_dwellings));
    for (i=0;i<kNumCreatureAndSiegeWeaponTypes;++i) {
        TCreatureTypeTraits& c=creatureTable[i];
        s_original[i].town=c.townType;
        s_original[i].speed=c.speed;
        s_original[i].attributes=c.attributes;
        if (unitAvailable(i) && r.undeadDragons && (c.attributes&creatureDragon))
            c.attributes|=creatureUndead;
    }
    for (i=0;i<2*kNumCreatureTypesPerTown;++i)
        for (t=0;t<kNumTownTypes;++t) {
            TCreatureType type=s_dwellings[r.sources[i*kNumTownTypes+t]][i];
            gDwellingType[t][i]=type;
            if (unitAvailable(type))
                creatureTable[type].townType=TTownType(t);
        }
    if (unitAvailable(r.disarm))
        creatureTable[r.disarm].attributes&=~creatureShootingArmy;
    TCreatureType slow=TCreatureType(r.slow);
    for (int step=0;step<6 && unitAvailable(slow) && r.speed>0;++step) {
        creatureTable[slow].speed=r.speed;
        slow=UpgradedCreatureType(slow);
    }
    s_shuffled=true;
    s_today=seed>0;
    s_reverse=r.reverseDiscount!=0;
    store(FestivalSeed,0,seed);
    return true;
}

void festivalDay(bool loading,bool first)
{
    if (!handles(onFestival))
        return;
    SYSTEMTIME time;
    GetLocalTime(&time);
    Festival e={time.wMonth,time.wDay};
    FestivalResult r={0};
    if (!emit(e,r))
        return;
    int seed=read(FestivalSeed,0);
    if (!r.offer[0] && seed>0) {
        s_today=false;
        seed=-seed;
        store(FestivalSeed,0,seed);
    }
    if (loading) {
        mixFestival(seed);
    } else if (first && !seed && r.offer[0] && gpWindowManager) {
        NormalDialog(r.offer,NORMAL_DIALOG_YESNO);
        if (gpWindowManager->dialogReturn==DIALOG_RETURN_ACCEPT)
            mixFestival(SRandom(1,32767));
    }
}

int spellDiscount(int amount)
{
    return s_today && s_reverse ? -amount : amount;
}

static void announce(const char* line)
{
    if (*line && gpCombatManager && !gpCombatManager->IsQuickCombat() && gpCombatManager->mainWindow)
        gpCombatManager->mainWindow->combat_message(line,true,false);
}

static FestivalActionResult joke(int kind,int unit,int targets,int odds,int choices)
{
    FestivalAction e={kind,unit,SRandom(0,odds-1),choices>1 ? SRandom(0,choices-1) : 0,targets};
    FestivalActionResult r={-1,-1};
    emit(e,r);
    return r;
}

void festivalShot(combatManager& b,army* shooter,int& hex)
{
    if (!s_today || !shooter || !b.ValidHex(hex) || unsigned(b.currControl)>=2 ||
        !b.IsLocalHuman[b.currControl])
        return;
    army* target=b.cell[hex].get_army();
    if (!target || unsigned(target->group)>=2)
        return;
    int side=shooter->armyType==eCreatureBallista ? 1-target->group : target->group;
    int candidates[combatManager::MAX_COMBAT_ARMIES+1],n=0;
    for (int i=0;i<b.numArmies[side];++i) {
        army& a=b.Armies[side][i];
        if (a.numTroops>0 && &a!=shooter && a.armyType!=eCreatureArrowTower && b.ValidHex(a.gridIndex))
            candidates[n++]=a.gridIndex;
    }
    if (!n)
        return;
    FestivalActionResult r=joke(0,shooter->armyType,n,4,n);
    if (unsigned(r.index)<unsigned(n) && candidates[r.index]!=hex) {
        hex=candidates[r.index];
        announce(r.notice);
    }
}

void festivalCast(bool casting)
{
    s_notice[0]=0;
    if (casting && s_today) {
        FestivalActionResult r=joke(1,-1,0,15,0);
        if (r.prank)
            strcpy(s_notice,r.notice);
    }
}

void festivalDamage(const army& target,int damage)
{
    if (s_notice[0] && damage>0 && damage>=target.get_total_hit_points(false)) {
        announce(s_notice);
        s_notice[0]=0;
    }
}

int sacrificePower(int hitPoints)
{
    return s_today && joke(2,-1,0,10,0).prank ? 1 : hitPoints;
}

int festivalPortrait(int unit)
{
    if (s_today) {
        int decoy=joke(3,unit,0,10,7).unit;
        if (decoy==eCreatureBallista || unitAvailable(decoy))
            return decoy;
    }
    return unit;
}
}
