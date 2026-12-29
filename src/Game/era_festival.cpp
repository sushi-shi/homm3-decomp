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
#include "soundmgr.h"
#include "struct.h"
#include "misc.h"
#include "era.h"
#include "era_festival.h"
#include "era_creatures.h"
#include "army.h"
#include "cmbtmgr.h"
#include "spelldefs.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {

// The optional shuffle and combat effects are fixed by the map's rules.
struct FestivalTrait {
    int town,speed;
    unsigned attributes;
};
static FestivalTrait s_original[kNumCreatureAndSiegeWeaponTypes];
static TCreatureType s_dwellings[kNumTownTypes][TOWN_DWELLING_SLOTS];
static bool s_shuffled,s_reverse,s_nani;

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
    s_shuffled=s_reverse=s_nani=false;
}

// Two base-nine rows per town, with all seven tiers in each row.
static bool restoreMix(FestivalMix& e)
{
    for (int row=0; row<2*kNumTownTypes; ++row) {
        int code=read(FestivalSeed,row);
        if (code<=0)
            return false;
        --code;
        for (int i=0; i<kNumCreatureTypesPerTown; ++i,code/=kNumTownTypes)
            e.sources[row*kNumCreatureTypesPerTown+i]=code%kNumTownTypes;
        if (code)
            return false;
    }
    e.mode=1;
    return true;
}

bool mixFestival(bool known)
{
    if (s_shuffled || !handles(onFestivalMix))
        return false;
    FestivalMix e={0};
    FestivalMixResult r={{0}};
    int i,t;
    if (known && !restoreMix(e))
        return false;
    r.slow=r.disarm=-1;
    if (!emit(e,r))
        return false;
    for (i=0;i<TOWN_DWELLING_SLOTS;++i) {
        bool seen[kNumTownTypes]={false};
        for (t=0;t<kNumTownTypes;++t) {
            int source=r.sources[t*TOWN_DWELLING_SLOTS+i];
            if (unsigned(source)>=kNumTownTypes || seen[source])
                return false;
            seen[source]=true;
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
    for (i=0;i<TOWN_DWELLING_SLOTS;++i)
        for (t=0;t<kNumTownTypes;++t) {
            TCreatureType type=s_dwellings[r.sources[t*TOWN_DWELLING_SLOTS+i]][i];
            gDwellingType[t][i]=type;
            if (unitAvailable(type))
                creatureTable[type].townType=TTownType(t);
        }
    if (unitAvailable(r.disarm))
        creatureTable[r.disarm].attributes&=~creatureShootingArmy;
    s_shuffled=true;
    TCreatureType slow=TCreatureType(r.slow);
    for (int step=0;step<6 && unitAvailable(slow) && r.speed>0;++step) {
        creatureTable[slow].speed=r.speed;
        slow=UpgradedCreatureType(slow);
    }
    for (i=0;i<2*kNumTownTypes;++i) {
        int code=0;
        for (t=kNumCreatureTypesPerTown-1;t>=0;--t)
            code=code*kNumTownTypes+r.sources[i*kNumCreatureTypesPerTown+t];
        store(FestivalSeed,i,code+1);
    }
    s_reverse=r.reverseDiscount!=0;
    return true;
}

void festivalDay(bool loading,bool first)
{
    if (first && handles(onFestivalMix))
        mixFestival(loading);
}

int spellDiscount(int amount)
{
    return s_shuffled && s_reverse && amount>0 ? -amount : amount;
}

static FestivalActionResult joke(int kind,int targets)
{
    FestivalAction e={kind,targets};
    FestivalActionResult r={-1};
    emit(e,r);
    return r;
}

void festivalSpell(const army& target,int damage)
{
    if (!s_shuffled || !s_nani || damage<target.get_total_hit_points(false))
        return;
    launch_sample("gemNani.wav",-1,SOUND_CHANNEL_LOAD_PLAY);
}

void endFestivalAction() { s_nani=false; }

// Runs before each action. A person's shot can hit any other stack on the
// side of the target.
void festivalAction(combatManager& b,army* shooter,bool shot,bool cast,int& hex)
{
    if (!s_shuffled)
        return;
    army* target=shot && shooter && b.ValidHex(hex) && unsigned(b.currControl)<2 &&
        b.IsLocalHuman[b.currControl] ? b.cell[hex].get_army() : NULL;
    if (target && unsigned(target->group)<2) {
        int side=shooter->armyType==eCreatureBallista ? 1-target->group : target->group;
        army* candidates[combatManager::MAX_COMBAT_ARMIES+1];
        int n=0;
        for (int i=0;i<b.numArmies[side];++i) {
            army& a=b.Armies[side][i];
            if (a.numTroops>0 && &a!=shooter && a.armyType!=eCreatureArrowTower && b.ValidHex(a.gridIndex))
                candidates[n++]=&a;
        }
        FestivalActionResult r=joke(0,n);
        // BG:E identifies the stack on either half of a wide target.
        if (unsigned(r.index)<unsigned(n) && candidates[r.index]!=target) {
            hex=candidates[r.index]->gridIndex;
            // gem_scripts.erm 637-642 plays a sound in visible combat.
            // Neither of the registrations at 586-587 creates a picture.
            if (!b.IsQuickCombat())
                launch_sample("gemToast.wav");
        }
    }
    if (cast && joke(1,0).prank)
        s_nani=true;
}

int sacrificePower(int hitPoints)
{
    return s_shuffled && joke(2,0).prank ? 1 : hitPoints;
}
}
