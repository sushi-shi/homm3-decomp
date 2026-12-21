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
#include "era_cave.h"
#include "era_landmarks.h"
#include "army.h"
#include "cmbtmgr.h"
#include "path.h"
#include "advmgr.h"
#include "spelldefs.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {

static int notes(int id)
{
    return (id * 100 + 57) * 8;
}

static bool foreignHero(int id, int owner)
{
    if (unsigned(id)>=kNumHeroes)
        return false;
    hero* other = gpGame->GetHero(THeroID(id));
    return unsigned(other->playerOwner)<kNumPlayers && other->playerOwner!=owner &&
        other->mapX>=0 && other->mapX<MAP_WIDTH && other->mapY>=0 && other->mapY<MAP_HEIGHT &&
        other->mapZ>=0 && other->mapZ<gpGame->GetNumMapLevels() && other->heroArmy.HasCreatures();
}

static int wanted(hero* who, int& score)
{
    RogueTarget e = {0};
    for (int i=0; i<kNumArtifactSlots; ++i)
        e.items[i] = who->get_artifact(TArtifactSlot(i)).type;
    RogueTargetResult r = {-1};
    if (!emit(e,r) || r.slot<0 || r.priority<=score || e.items[r.slot]<7)
        return -1;
    score = r.priority;
    return r.slot;
}

void caveOffers(Visit& e)
{
    e.mine = e.victim = e.thief = e.loot = -1;
    if (e.site!=57 || !handles(onRogueTarget))
        return;
    int i;
    for (i=0; i<gpGame->minePool.size(); ++i) {
        const mine& pit = gpGame->minePool[i];
        if (pit.type==GOLD && pit.playerOwner>0 && pit.playerOwner!=e.player)
            e.mine=i;
    }
    int priority=0;
    double lowest=32767;
    for (i=0; i<kNumHeroes; ++i) {
        if (!foreignHero(i,e.player))
            continue;
        hero* target=gpGame->GetHero(THeroID(i));
        if (!read(RoguePlans,2*i)) {
            double strength=0;
            for (int j=0; j<7; ++j) {
                int id=target->heroArmy.armies[j];
                if (unitAvailable(id))
                    strength+=double(akCreatureTypeTraits[id].hitPoints)*target->heroArmy.numTroops[j]/10;
            }
            if (strength<lowest) {
                lowest=strength;
                e.victim=i;
                sprintf(e.victimName,"%.12s",target->name);
            }
        }
        if (!read(RoguePlans,2*i+1)) {
            int slot=wanted(target,priority);
            if (slot>=0) {
                e.thief=i;
                e.loot=target->get_artifact(TArtifactSlot(slot)).type;
                sprintf(e.thiefName,"%.12s",target->name);
            }
        }
    }
}

static CaveJournal journal(int id,int week)
{
    CaveJournal j={{0}};
    for (int i=0; i<8; ++i)
        j.cargo[i]=read(CaveGoods,id*8+i);
    if (read(CaveWeek,id*3)==week) {
        j.pools=read(CaveWeek,id*3+1)&15;
        j.altars=read(CaveWeek,id*3+2)&15;
    }
    return j;
}

void caveJournal(Visit& e, VisitResult& r)
{
    if (e.site==57)
        r.journal=e.journal=journal(e.hero,e.week);
}

static void orb(int owner,int job)
{
    const bool obscure=job>=7;
    const bool towns=job==6 || job==8;
    const int amount=towns ? gpGame->townPool.size() : kNumHeroes;
    for (int i=0; i<amount; ++i) {
        int player=towns ? gpGame->townPool[i].playerOwner : gpGame->GetHero(THeroID(i))->playerOwner;
        if ((player==owner)!=obscure || (!towns && unsigned(player)>=kNumPlayers))
            continue;
        type_point p=towns ? gpGame->townPool[i].get_location() : gpGame->GetHero(THeroID(i))->get_location();
        if (p.x<0 || p.y<0 || p.x>=MAP_WIDTH || p.y>=MAP_HEIGHT || p.z<0 || p.z>=gpGame->GetNumMapLevels())
            continue;
        if (obscure)
            gpGame->ResetVisibility(p.x,p.y,p.z,owner,towns ? 16 : 9);
        else
            gpGame->SetVisibility(p.x,p.y,p.z,owner,towns ? 4 : 3,false);
    }
}

bool caveJob(hero* who,const Visit& e,const VisitResult& r)
{
    switch (r.job) {
    case 1: {
        if (e.mine<0 || e.mine>=gpGame->minePool.size())
            return false;
        mine& m=gpGame->minePool[e.mine];
        if (m.type!=GOLD || m.playerOwner==e.player || m.playerOwner<=0)
            return false;
        m.m_guards.Initialize();
        gpGame->ClaimMine(e.mine,e.player,const_normal_action);
        gpGame->SetVisibility(m.mapX,m.mapY,m.mapZ,e.player,3,false);
        break;
    }
    case 2:
        if (!foreignHero(e.victim,e.player) || read(RoguePlans,e.victim*2))
            return false;
        store(RoguePlans,e.victim*2,e.hero+1);
        break;
    case 3: {
        if (!foreignHero(e.thief,e.player) || read(RoguePlans,e.thief*2+1))
            return false;
        hero* target=gpGame->GetHero(THeroID(e.thief));
        int score=0, slot=wanted(target,score);
        if (slot<0 || target->get_artifact(TArtifactSlot(slot)).type!=e.loot ||
            !who->GiveArtifact(TArtifact(e.loot),false,false))
            return false;
        target->remove_artifact(TArtifactSlot(slot));
        store(RoguePlans,e.thief*2+1,e.loot);
        break;
    }
    case 4:
        if (e.found && e.search==4)
            store(RogueLead,tile(type_point(e.targetX,e.targetY,e.targetZ))*8+e.player,1);
        break;
    case 5: case 6: case 7: case 8:
        orb(e.player,r.job);
        break;
    }
    for (int i=0; i<8; ++i)
        store(CaveGoods,e.hero*8+i,r.journal.cargo[i]);
    store(CaveWeek,e.hero*3,e.week);
    store(CaveWeek,e.hero*3+1,r.journal.pools);
    store(CaveWeek,e.hero*3+2,r.journal.altars);
    store(HermitWealth,e.hero,r.personal[0]);
    return true;
}

bool caveOffer(hero* who,const NewmapCell* cell,const type_point& point,
               CaveSale& e,CaveSaleResult& r)
{
    if (!handles(onCaveSale) || !who || unsigned(who->playerOwner)>=kNumPlayers)
        return false;
    int key=tile(point)*8+who->playerOwner;
    e.object=cell->type;
    e.trail=cell->type==OBELISK && read(RogueLead,key);
    bool any=e.trail!=0;
    int i;
    for (i=0; i<8; ++i) {
        e.cargo[i]=read(CaveGoods,who->id*8+i);
        if (e.cargo[i]>0) any=true;
    }
    if (!any)
        return false;
    if (cell->type==TOWN && unsigned(cell->extraInfo)<gpGame->townPool.size())
        e.market=gpGame->GetTown(cell->extraInfo)->HasBuilding(MARKETPLACE_ID,true);
    if (e.trail)
        for (i=0; i<4; ++i)
            e.roll[i]=roll16();
    r.item=r.prizes[0]=r.prizes[1]=-1;
    return emit(e,r);
}

void caveSale(hero* who,const NewmapCell* cell,const type_point& point,bool human)
{
    CaveSale e={0};
    CaveSaleResult r={0};
    if (!human || !caveOffer(who,cell,point,e,r))
        return;
    long& gold=gpGame->player[who->playerOwner].resources[GOLD];
    if (e.trail) {
        store(RogueLead,tile(point)*8+who->playerOwner,0);
        for (int i=0; i<2; ++i) {
            int id=r.prizes[i];
            if (id>=7 && akArtifactTraits[id].m_name && !akArtifactTraits[id].m_disabled &&
                (id>=kNumArtifacts || !gpGame->reservedArtifactInfo[id]))
                who->GiveArtifact(TArtifact(id),true,false);
        }
        if (r.prompt[0])
            NormalDialog(r.prompt,NORMAL_DIALOG_DEFAULT,-1,-1,-1,0,-1,0,-1,0,-1,0);
    } else {
        if (r.item<0 || !e.cargo[r.item] || !r.gold || gold>INT_MAX-r.gold)
            return;
        NormalDialog(r.prompt,NORMAL_DIALOG_YESNO,-1,-1,-1,0,-1,0,-1,0,-1,0);
        if (gpWindowManager->dialogReturn!=DIALOG_RETURN_ACCEPT)
            return;
        store(CaveGoods,who->id*8+r.item,0);
    }
    if (gold<=INT_MAX-r.gold)
        gold+=r.gold;
}

void caveMorning(int owner)
{
    if (!handles(onRogueTarget) || !gpAdvManager)
        return;
    for (int i=0; i<kNumHeroes; ++i) {
        hero* victim=gpGame->GetHero(THeroID(i));
        if (victim->playerOwner!=owner)
            continue;
        int lost=read(RoguePlans,2*i+1);
        if (lost>0 && lost<kNumArtifactTypes && gpGame->IsHuman(owner)) {
            char text[164];
            sprintf(text,"Rogues stole %.90s from %.12s.",akArtifactTraits[lost].m_name,victim->name);
            NormalDialog(text,NORMAL_DIALOG_DEFAULT,-1,-1,-1,0,-1,0,-1,0,-1,0);
        }
        store(RoguePlans,2*i+1,0);
        if (read(RoguePlans,2*i)) {
            store(RoguePlans,2*i,0);
            if (foreignHero(i,-1)) {
                armyGroup attackers;
                attackers.Initialize();
                attackers.Add(eCreatureRogue,210,0);
                gpAdvManager->DoCombat(victim->get_location(),victim,&victim->heroArmy,-1,
                                       NULL,NULL,&attackers,-1,true,false);
            }
        }
    }
}

static CavePowersResult s_powers[2];

void caveRound(combatManager& battle)
{
    memset(s_powers,0,sizeof(s_powers));
    if (!handles(onCavePowers) || battle.InPlacementPhase || battle.turn_number<1)
        return;
    for (int side=0; side<2; ++side) {
        hero* who=battle.Heroes[side];
        if (!who || unsigned(who->id)>=kNumHeroes)
            continue;
        CaveJournal j=journal(who->id,(gpGame->get_current_turn()-1)/7+1);
        CavePowers e={{0}};
        int i;
        for (i=0; i<4; ++i)
            e.lessons[i]=read(PersonalState,notes(who->id)+i);
        e.pools=j.pools;
        e.altars=j.altars;
        e.round=battle.turn_number-1;
        CavePowersResult& r=s_powers[side];
        if (!emit(e,r))
            continue;
        for (i=0; i<battle.numArmies[side]; ++i) {
            army& a=battle.Armies[side][i];
            if (a.numTroops<1 || !unitAvailable(a.armyType))
                continue;
            TCreatureTypeTraits& t=a.sMonInfo;
            for (int k=0; k<4; ++k)
                if (r.enchant[k])
                    a.SetSpellInfluence(r.enchant[k],255,eMasteryExpert,NULL);
            if (r.vitality && t.level==0 && t.hitPoints<=INT_MAX/2)
                a.origHitPoints=t.hitPoints*=2;
            if (r.gain) {
                t.attackSkill+=r.gain;
                t.defenseSkill+=r.gain;
                t.speed+=r.gain;
                a.origSpeed+=r.gain;
            }
        }
    }
}

void caveStrike(army* attacker, army* defender)
{
    if (!handles(onCavePowers) || !attacker || !defender || defender->numTroops<=0 ||
        unsigned(attacker->group)>1 || unsigned(defender->group)>1)
        return;
    if (s_powers[attacker->group].steal)
        defender->sMonInfo.attributes &= ~(creatureFlyingArmy | creatureShootingArmy);
    if (s_powers[defender->group].retaliate && !defender->Is(creatureSiegeWeapon) &&
        defender->retaliationCount<5000)
        defender->retaliationCount++;
}

void caveSpell(combatManager& b, int spell, int hex)
{
    int side=b.currControl;
    if (!handles(onCavePowers) || unsigned(side)>1 || !b.bSpellsCast[side])
        return;
    CavePowersResult& effect=s_powers[side];
    if (effect.extraSpell) {
        b.bSpellsCast[side]=false;
        effect.extraSpell=false;
    }
    if (!effect.fork || spell!=eSpellMagicBolt || !b.ValidHex(hex))
        return;
    army* hit=b.cell[hex].get_army();
    for (int i=0; i<b.numArmies[1-side]; ++i) {
        army& a=b.Armies[1-side][i];
        if (&a!=hit && a.gridIndex!=hex && a.numTroops>0 &&
            b.ValidSpellTarget(eSpellMagicBolt,eMasteryAdvanced,a.gridIndex,side,true,combatManager::eCasterScroll))
            b.CastSpell(eSpellMagicBolt,a.gridIndex,combatManager::eCasterScroll,-1,eMasteryAdvanced,1);
    }
}

void cavePoison(combatManager& b,int hex)
{
    if (handles(onCavePowers) && unsigned(b.currControl)<2 && s_powers[b.currControl].venom && b.ValidHex(hex)) {
        army* victim=b.cell[hex].get_army();
        if (victim && victim->numTroops>0 && victim->Is(creatureAlive))
            victim->SetSpellInfluence(eSpellPoison,3,eMasteryBasic,NULL);
    }
}
} // namespace Era
