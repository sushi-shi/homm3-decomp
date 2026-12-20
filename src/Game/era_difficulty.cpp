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
#include "era_bank.h"
#include "era_ranks.h"
#include "spelldefs.h"
#include "era_creatures.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {

// Zero in the save defers to the launcher's profile. Only explicit
// in-game edits override the profile on a subsequent load of this map.
void challenge(Challenge& options)
{
    options.day=max(1,int(gpGame->get_current_turn()));
    options.ai=read(ChallengeChoice,0)-1;
    options.guards=read(ChallengeChoice,1)-1;
}

bool difficultyMenu()
{
    if (!handles(onDifficultyMenu) || unsigned(giCurPlayer)>=kNumPlayers || !gpGame->IsLocalHuman(giCurPlayer))
        return false;
    DifficultyMenu e={0};
    challenge(e.options);
    e.locked=read(ChallengeChoice,2)==e.options.day;
    e.choice=e.value=-1;
    for (;;) {
        DifficultyMenuResult r={0};
        r.ai=e.options.ai;
        r.guards=e.options.guards;
        if (!emit(e,r))
            break;
        if (r.finish) {
            if (r.apply && !e.locked && unsigned(r.ai)<INT_MAX && unsigned(r.guards)<INT_MAX) {
                store(ChallengeChoice,0,r.ai+1);
                store(ChallengeChoice,1,r.guards+1);
                store(ChallengeChoice,2,e.options.day);
            } else if (e.locked && r.text[0])
                NormalDialog(r.text,NORMAL_DIALOG_DEFAULT);
            break;
        }
        e.options.ai=r.ai;
        e.options.guards=r.guards;
        if (r.high>r.low && r.prompt[0] && e.value<0) {
            e.value=boundedInput("Difficulty Mod",r.prompt,r.low,r.high);
            if (e.value<0)
                e.choice=-1;
            continue;
        }
        e.page=r.page;
        e.value=-1;
        if (r.count==0) {
            if (e.choice<0)
                break;
            e.choice=-1;
            continue;
        }
        const char* labels[8];
        for (int i=0; i<r.count; ++i)
            labels[i]=r.labels[i];
        e.choice=choose(r.text,labels,r.count);
        if (e.choice<0) {
            if (!e.page)
                break;
            e.page=0;
        }
    }
    return true;
}

static bool rival(int player)
{
    return unsigned(player)<kNumPlayers && !gpGame->playerDead[player] && !gpGame->IsHuman(player);
}

static void award(hero* who,int which,int gain)
{
    int points=who->GetStoredPrimarySkill(which);
    if (gain>0 && points<100)
        who->AdjustPrimarySkill(which,min(100-points,gain));
}

void rivalLevel(hero* who)
{
    if (!handles(onRivalLevel) || !who || !rival(who->playerOwner))
        return;
    RivalLevel e={0};
    challenge(e.options);
    e.flip=SRandom(0,1);
    for (int i=0;i<3;++i)
        e.rolls[i]=SRandom(0,3);
    RivalLevelResult r={0};
    if (emit(e,r))
        for (i=0;i<4;++i)
            award(who,i,r.bonus[i]);
}

static void reinforce(hero* h,const RivalTurnResult& r)
{
    armyGroup& group=h->heroArmy;
    for (int i=0;i<7;++i) {
        int type=group.armies[i];
        if (!unitAvailable(type) || group.numTroops[i]<=0)
            continue;
        int tier=akCreatureTypeTraits[type].level;
        int extra=unsigned(tier)<7 ? r.troops[tier] : 0;
        if (unsigned(tier)<2 && group.numTroops[i]<100)
            extra+=r.opening;
        if (group.numTroops[i]<=INT_MAX-extra)
            group.numTroops[i]+=extra;
        if (r.hell) {
            TCreatureType better=gpGame->get_upgraded_creature_type(TCreatureType(type));
            if (unitAvailable(better))
                group.armies[i]=better;
        }
    }
    if (r.hell)
        grantTraining(group,INT_MAX);
    syncRanks(group);
}

static void support(hero* h,const RivalTurnResult& r)
{
    if (r.primaryCap)
        for (int i=0;i<4;++i) {
            int points=h->GetStoredPrimarySkill(i);
            if (points>r.primaryCap && points<=r.primaryCap+20)
                h->AdjustPrimarySkill(i,r.primaryCap-points);
        }
    if (r.replaceDoor && h->is_in_spellbook(eSpellDimensionWalk)) {
        h->ForgetSpell(eSpellDimensionWalk);
        h->SetSpellAccess(eSpellFlight,true,true);
    }
    if (r.spells) {
        if (!h->IsWieldingArtifact(eArtifactSpellbook))
            h->GiveArtifact(eArtifactSpellbook,false,false);
        const SpellID spells[]={eSpellMuckAndMire,eSpellCure,eSpellCurse,eSpellTailWind};
        for (int i=0;i<4;++i)
            h->SetSpellAccess(spells[i],true,true);
    }
    if (r.equipment)
        rivalEquipment(h,r.priority);
    if (r.opening || r.hell || r.troops[0])
        reinforce(h,r);
    if (r.mana)
        h->mana=short(min(999,h->mana+r.mana));
    int gain=r.experience;
    int distance=r.movement;
    if (r.hell) {
        distance+=400;
        award(h,SRandom(0,3),1);
        gain+=min(15000000,max(0,int(h->experience)))/10;
    }
    if (h->currMobility<=INT_MAX-distance)
        h->currMobility+=distance;
    int limit=gpGame->sMapHeader.m_maxHeroLevel;
    if (limit<=0 || limit>74)
        limit=74;
    if (gain>0 && h->Level<limit && h->experience>=0 && h->experience<hero::GetExperience(limit))
        h->GiveExperience(min(gain,hero::GetExperience(limit)-int(h->experience)),true,false);
}

void rivalTurn(int owner)
{
    if (!handles(onRivalTurn) || !rival(owner))
        return;
    RivalTurn e={0};
    challenge(e.options);
    RivalTurnResult r={0};
    if (read(ChallengeChoice,owner+3)==e.options.day || !emit(e,r))
        return;
    store(ChallengeChoice,owner+3,e.options.day);
    playerData& p=gpGame->player[owner];
    for (int resource=0;resource<NUM_RESOURCES;++resource) {
        int gain=resource==GOLD ? r.gold : r.common;
        if (p.resources[resource]<=INT_MAX-gain)
            p.resources[resource]+=gain;
    }
    if (r.recruits[0])
        for (int i=0;i<gpGame->townPool.size();++i) {
            town& city=gpGame->townPool[i];
            if (city.playerOwner!=owner)
                continue;
            for (int tier=0;tier<3;++tier) {
                int slot=tier;
                if (city.HasBuilding(DWELLING_0_UPG_ID+tier,true))
                    slot+=kNumCreatureTypesPerTown;
                else if (!city.HasBuilding(DWELLING_0_ID+tier,true))
                    continue;
                city.population[slot]=short(min(SHRT_MAX,city.population[slot]+r.recruits[tier]));
            }
        }
    for (int j=0;j<kNumHeroes;++j) {
        hero* h=gpGame->GetHero(j);
        if (h->id==j && h->playerOwner==owner)
            support(h,r);
    }
}

void rivalRecovery(hero* who,const armyGroup& before)
{
    if (!handles(onRivalRecovery) || !who || !rival(who->playerOwner))
        return;
    RivalRecovery e={0};
    challenge(e.options);
    armyGroup& after=who->heroArmy;
    for (int i=0;i<7;++i) {
        e.before[i].unit=before.armies[i];
        e.before[i].count=max(0,int(before.numTroops[i]));
        e.after[i].unit=after.armies[i];
        e.after[i].count=max(0,int(after.numTroops[i]));
    }
    RivalRecoveryResult r={0};
    if (!emit(e,r))
        return;
    for (i=0;i<7;++i)
        if (before.armies[i]==after.armies[i] && after.numTroops[i]>0 &&
            before.numTroops[i]-after.numTroops[i]>=r.restore[i])
            after.numTroops[i]+=r.restore[i];
    syncRanks(after);
}

int battleExperience(const hero* who,int experience)
{
    if (!handles(onDifficultyExperience) || !who || unsigned(who->playerOwner)>=kNumPlayers || experience<=0)
        return experience;
    DifficultyExperience e={0};
    challenge(e.options);
    e.computer=!gpGame->IsHuman(who->playerOwner);
    e.experience=experience;
    DifficultyExperienceResult r={experience};
    if (!emit(e,r))
        return experience;
    int headroom=hero::GetExperience(74)-max(0,int(who->experience));
    return min(r.experience,max(0,headroom));
}
}
