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
#include "era_difficulty.h"
#include "era_creatures.h"
#include "era_neutral.h"
#include "era_ranks.h"
#include "era_sites.h"
#include "creature_bank.h"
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

void wildStack(NewmapCell* cell)
{
    if (!wildStacks() || !unitAvailable(cell->objectIndex) || !cell->monster_info.qty ||
        cell->monster_info.disposition<=0)
        return;
    const TCreatureTypeTraits& t=akCreatureTypeTraits[cell->objectIndex];
    bool strong=unitAvailable(eCreatureBloodDragon) ?
        t.baseFightValue>=akCreatureTypeTraits[eCreatureBloodDragon].baseFightValue : t.baseFightValue>=10000;
    WildStack e={cell->objectIndex,t.level,strong,cell->monster_info.dont_grow,
        cell->monster_info.qty,cell->monster_info.disposition,roll16()};
    WildStackResult r={e.count,e.mood};
    if (emit(e,r) && r.count>0) {
        cell->monster_info.qty=r.count;
        cell->monster_info.disposition=r.mood;
    }
}

enum GuardKind { TownGuard, MineGuard, EventGuard, BankGuard };

static void grow(GuardKind kind,int week,armyGroup& group,int faction=-1,
                 type_creature_bank* bank=NULL,bool ai=false)
{
    GuardGrowth e={kind,week,ai};
    GuardGrowthResult r={{{0}}};
    e.expanded=unitAvailable(eCreatureGhost);
    e.commander=-1;
    int i;
    for (i=0; i<7; ++i) {
        Gift& g=e.guards[i];
        g.unit=group.armies[i];
        g.count=g.unit>=0 && group.numTroops[i]>0 ? group.numTroops[i] : 0;
        r.guards[i]=g;
        e.base[i]=e.upgraded[i]=-1;
        if (kind==TownGuard && unsigned(faction)<kNumTownTypes) {
            int tier=g.count && unitAvailable(g.unit) ? akCreatureTypeTraits[g.unit].level : (i<week ? i : week);
            if (unsigned(tier)<7) {
                int unit=gDwellingType[faction][tier];
                e.base[i]=unit;
                if (!g.count || g.unit==unit)
                    e.upgraded[i]=gDwellingType[faction][tier+7];
                e.growth[i]=akCreatureTypeTraits[unit].growthRate;
            }
        }
        if (kind==TownGuard || kind==MineGuard)
            e.roll[i]=roll16();
        if (bank) {
            int funds=bank->resources[i];
            r.rewards[i]=e.rewards[i]=funds>0 ? funds : 0;
            if (i<2 && e.commander<0 && g.count && unitAvailable(g.unit) && handles(onCommanderRules)) {
                int town=akCreatureTypeTraits[g.unit].townType;
                if (unsigned(town)<kNumTownTypes && unitAvailable(eCreatureCommanderDefender+town))
                    e.commander=eCreatureCommanderDefender+town;
            }
        }
    }
    if (bank && bank->reward_creature>=0 && bank->reward_creatures>0)
        r.troops=e.troops=bank->reward_creatures;
    if (!emit(e,r))
        return;
    for (i=0; i<7; ++i)
        if (r.guards[i].count && !unitAvailable(r.guards[i].unit))
            return;
    for (i=0; i<7; ++i) {
        group.armies[i]=r.guards[i].count ? TCreatureType(r.guards[i].unit) : eCreatureNone;
        group.numTroops[i]=r.guards[i].count;
        if (bank)
            bank->resources[i]=r.rewards[i];
    }
    if (bank)
        bank->reward_creatures=char(r.troops);
    if (kind==TownGuard)
        syncRanks(group);
}

void guardMine(mine& shaft,bool computer)
{
    if (guardGrowth() && shaft.is_abandoned && shaft.playerOwner<0)
        grow(MineGuard,(gpGame->get_current_turn()-1)/7+1,shaft.m_guards,-1,NULL,computer);
}

static bool refill(type_creature_bank& bank,const NewmapCell* c,const ReplenishResult& order)
{
    if (!order.loot) {
        int kind=c->type==SHIPWRECK ? const_shipwreck_bank :
            c->type==DERELICT_SHIP ? const_derelict_bank : c->objectIndex;
        if (unsigned(kind)>=const_expanded_creature_bank_types ||
            (kind>=11 && const_creature_bank_traits[kind].m_name.empty()))
            return false;
        bank.artifacts.clear();
        initialize_creature_bank(bank,type_creature_bank_type(kind));
        return true;
    }
    int total=0;
    int i;
    for (i=0; i<7; ++i)
        if (order.guards[i].count>0) {
            if (!unitAvailable(order.guards[i].unit))
                return false;
            ++total;
        }
    if (!total)
        return false;
    bank.guards.Initialize();
    for (i=0; i<7; ++i) {
        const Gift& g=order.guards[i];
        if (g.count)
            bank.guards.Add(TCreatureType(g.unit),g.count,i);
        bank.resources[i]=i==GOLD ? order.loot : 0;
    }
    bank.artifacts.clear();
    bank.reward_creature=eCreatureNone;
    bank.reward_creatures=0;
    for (i=0; i<order.artifacts; ++i) {
        int item=randomArtifact(1<<order.quality,false);
        if (item>=0)
            bank.artifacts.push_back(TArtifact(item));
    }
    return true;
}

void growBank(NewmapCell* c,const type_point& p,int week,bool monday)
{
    int kind=c->type==DRAGON_CITY ? 1 : c->type==SEPULCHER ? 2 : c->type==PYRAMID ? 3 : 0;
    if (kind!=3 && c->creature_bank_info.index>=gpGame->creature_banks.size())
        return;
    int key=tile(p);
    bool empty=kind==3 ? read(LandmarkState,key*8)<0 : c->creature_bank_info.empty!=0;
    Replenish e={kind,empty,read(BankTimer,key),monday,handles(onCreatureBank),unitAvailable(eCreatureDracolich)};
    ReplenishResult r={0};
    r.timer=e.timer;
    if (!emit(e,r))
        return;
    if (r.timer!=e.timer)
        store(BankTimer,key,r.timer);
    if (kind==3) {
        if (r.reset)
            store(LandmarkState,key*8,0);
        return;
    }
    type_creature_bank& bank=c->get_creature_bank();
    if (empty) {
        if (!r.reset || !refill(bank,c,r))
            return;
        bankGrowth(bank.guards);
        c->creature_bank_info.empty=0;
        // A refill catches the guards and rewards up to the current week.
        for (int i=1; i<=week; ++i)
            grow(BankGuard,i,bank.guards,-1,&bank);
    } else if (monday)
        grow(BankGuard,week,bank.guards,-1,&bank);
    else
        return;
    c->creature_bank_info.visited_bits=0;
    if (unsigned(c->object_type_index)<gpGame->worldMap.Objects.size())
        gpGame->worldMap.Objects[c->object_type_index].extraInfo=c->extraInfo;
}

void guardDay()
{
    int day=gpGame->get_current_turn();
    if (day<=1 || !guardGrowth())
        return;
    int week=(day-1)/7+1;
    bool monday=gpGame->day==1;
    int i;
    for (i=0; i<gpGame->minePool.size(); ++i)
        guardMine(gpGame->minePool[i],false);
    if (monday) {
        for (i=0; i<gpGame->townPool.size(); ++i) {
            town& city=gpGame->townPool[i];
            if (city.playerOwner<0)
                grow(TownGuard,week,city.get_army(),city.townType);
        }
    }
    for (int z=0; z<gpGame->GetNumMapLevels(); ++z)
        for (int y=0; y<MAP_HEIGHT; ++y)
            for (int x=0; x<MAP_WIDTH; ++x) {
                NewmapCell* c=gpGame->worldMap.cell(x,y,z);
                if (!c->is_trigger)
                    continue;
                switch (c->type) {
                case EVENT:
                case BLACK_BOX:
                    if (monday) {
                        int index=c->type==EVENT ? c->event_info.index : c->black_box_info.index;
                        if (unsigned(index)<gpGame->worldMap.BlackBoxList.size()) {
                            BlackBoxData& box=gpGame->worldMap.BlackBoxList[index];
                            if (box.HasCustomGuardians)
                                grow(EventGuard,week,box.Guardians);
                        }
                    }
                    break;
                case PYRAMID:
                    if (c->objectIndex==15)
                        growBank(c,type_point(x,y,z),week,monday);
                    break;
                case DRAGON_CITY:
                case CREATURE_BANK:
                case SEPULCHER:
                case DERELICT_SHIP:
                case SHIPWRECK:
                    if (monday || c->creature_bank_info.empty)
                        growBank(c,type_point(x,y,z),week,monday);
                    break;
                default: break;
                }
            }
}

void guardBattle(combatManager& battle,const type_point& p)
{
    if (!handles(onGuardForce) || unsigned(p.x)>=MAP_WIDTH || unsigned(p.y)>=MAP_HEIGHT ||
        unsigned(p.z)>=gpGame->GetNumMapLevels())
        return;
    const NewmapCell* c=gpGame->worldMap.cell(p.x,p.y,p.z);
    GuardForce e={gpGame->get_current_turn(),gpGame->sSetup.difficulty,
        battle.Heroes[0] ? battle.Heroes[0]->Level : 1,
        battle.combatTown ? TOWN : c->type,c->objectIndex};
    challenge(e.options);
    e.human=battle.IsHuman[0] || battle.IsHuman[1];
    for (int side=0; side<2; ++side) {
        e.side=side;
        e.neutral=side==1 && !battle.Heroes[1] && battle.iPlayer[1]<0 &&
            (!battle.combatTown || battle.combatTown->playerOwner<0);
        e.ai=battle.iPlayer[side]>=0 && !battle.IsHuman[side];
        if (!e.neutral && !e.ai)
            continue;
        for (int i=0; i<battle.numArmies[side]; ++i) {
            army& actor=battle.Armies[side][i];
            if (actor.numTroops<=0 || actor.Is(creatureSummoned) ||
                unsigned(actor.armyType)>=kNumCreatureAndSiegeWeaponTypes)
                continue;
            TCreatureTypeTraits& t=actor.sMonInfo;
            e.unit=actor.armyType;
            e.tier=t.level;
            e.faction=t.townType;
            e.health=t.hitPoints;
            e.shooter=actor.Is(creatureShootingArmy);
            e.living=actor.Is(creatureAlive);
            GuardForceResult r={0};
            r.extra=-1;
            r.health=e.health;
            if (!emit(e,r) || r.health<1)
                continue;
            if (r.commander && e.unit>=183 && e.unit<=191 && r.low<=r.high) {
                t.attackSkill=r.attack;
                t.defenseSkill=r.defense;
                t.damageLowBound=r.low;
                t.damageHighBound=r.high;
                t.speed=actor.origSpeed=r.speed;
                t.hitPoints=actor.origHitPoints=r.health;
                guardOfficer(actor,(e.day-1)/7,r.abilities);
                continue;
            }
            t.attackSkill+=r.attack;
            t.defenseSkill+=r.defense;
            t.speed+=r.speed;
            actor.origSpeed+=r.speed;
            t.hitPoints=r.health;
            actor.origHitPoints+=r.health-e.health;
            if (r.rank)
                guardRank(actor,r.rank);
            if (r.mind) t.attributes|=creatureImmuneToMindSpells;
            if (r.fire) t.attributes|=creatureImmuneToFireSpells;
            if (r.bless)
                actor.SetSpellInfluence(eSpellBless,100,eMasteryExpert,NULL);
            if (r.precision)
                actor.SetSpellInfluence(eSpellPrecision,100,eMasteryExpert,NULL);
            if (r.extra>=0)
                actor.SetSpellInfluence(r.extra,100,TSkillMastery(r.mastery),NULL);
        }
    }
}

} // namespace Era
