#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "herospec.h"
#include "town.h"
#include "townmgr.h"
#include "resourcedisplay.h"
#include "artifact.h"
#include "creaturetype.h"
#include "mapcell.h"
#include "creature_bank_types.h"
#include "sskilltraits.h"
#include "text.h"
#include "kb.h"
#include "winmgr.h"
#include "misc.h"
#include "era.h"
#include "era_relics.h"
#include "era_creatures.h"
#include "era_career.h"
#include "era_engineering.h"
#include "era_skills.h"
#include "era_ranks.h"
#include "era_night.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {

static bool active(const hero* h)
{
    return advancedClasses() && h && unsigned(h->id)<kNumHeroes &&
           unsigned(h->playerOwner)<kNumPlayers && unsigned(h->hero_class)<kNumHeroClasses;
}

static int marketChoice(const hero* who)
{
    int known[kNumSecSkills], n=0;
    for (int position=1; position<=kNumSecSkills; ++position)
        for (int i=0; i<kNumSecSkills; ++i)
            if (who->SSOrder[i]==position && skillRank(who,i))
                known[n++]=i;
    if (!n)
        return -1;

    int first=0;
    for (;;) {
        const char* labels[8];
        char skills[7][108];
        int size=min(7,n-first);
        for (int j=0; j<size; ++j) {
            int id=known[first+j];
            sprintf(skills[j],"%.25s %.72s",rankName(skillRank(who,id)),akSSkillTraits[id].m_name);
            labels[j]=skills[j];
        }
        labels[size]="Next page";
        int answer=choose("{Market of Time}\nChoose a skill to forget.",labels,size+(n>7));
        if (answer<0)
            return -1;
        if (answer<size)
            return known[first+answer];
        first=(first+size)%n;
    }
}

static bool marketAttempt(hero* who,int skill,int attempts,int roll,TimeMarketResult& r)
{
    TimeMarket e={0};
    e.skill=skill;
    e.rank=r.rank=skillRank(who,skill);
    long& gold=gpGame->player[who->playerOwner].resources[GOLD];
    e.gold=max(0L,gold);
    e.attempts=attempts;
    e.roll=roll;
    if (!emit(e,r) || r.cost>e.gold || r.rank>e.rank || r.rank<e.rank-1)
        return false;
    if (roll>=0 && r.cost>0) {
        gold-=r.cost;
        if (r.rank!=e.rank) {
            setRank(who,skill,r.rank);
            reviewCareer(who,false);
        }
    }
    return true;
}

bool timeMarket(town& city)
{
    if (!advancedClasses() || !handles(onTimeMarket) || unsigned(city.occupyingHero)>=kNumHeroes ||
        city.playerOwner!=giCurPlayer)
        return false;
    hero* who=gpGame->GetHero(city.occupyingHero);
    if (!active(who) || who->playerOwner!=giCurPlayer || !gpGame->IsLocalHuman(giCurPlayer))
        return false;
    int id=marketChoice(who);
    if (id<0)
        return true;
    const char* options[]={"Spend 1,000 gold","Done"};
    for (int n=0;; ++n) {
        TimeMarketResult preview={0};
        if (!marketAttempt(who,id,n,-1,preview))
            break;
        if (gpGame->player[giCurPlayer].resources[GOLD]<1000) {
            NormalDialog(preview.prompt,NORMAL_DIALOG_DEFAULT);
            break;
        }
        if (choose(preview.prompt,options,2)!=0)
            break;
        TimeMarketResult result={0};
        if (!marketAttempt(who,id,n,Random(0,2),result) || !result.cost)
            break;
        // Keep the balance visible behind the next offer in sync.
        if (gpTownManager && gpTownManager->currTown == &city && gpTownManager->townBank)
            gpTownManager->townBank->Update(true, true);
        if (!result.rank) {
            NormalDialog(result.prompt,NORMAL_DIALOG_DEFAULT);
            break;
        }
    }
    return true;
}

void snapshotStock(int player)
{
    if (!advancedClasses())
        return;
    for (int i=0; i<8; ++i)
        store(PreviousStock,player*8+i,i==7 ? read(Mithril,player) : gpGame->player[player].resources[i]);
}

// A pickup is rolled once, just before the movement charge. Bank treasure
// stays with the guards if the visitor declines the battle.
int adventureStep(hero* who,NewmapCell* cell,int cost)
{
    // HasTriggerableEvent is specific to scripted EVENT tiles. Pickups
    // and guarded objects instead mark the entrance with is_trigger.
    if (!active(who) || !cell || !cell->is_trigger || cost<0 || !handles(onPlunder))
        return cost;
    int path=careerValue(who->id,ActivePath);
    if (path!=4 && path!=5)
        return cost;
    switch (cell->type) {
    case TREASURE_CHEST:
        if (cell->objectIndex!=0)
            return cost;
        break;
    case ARTIFACT: case CAMPFIRE: case CREATURE_BANK: case MINE: case MONSTER: case RESOURCE:
        break;
    default: return cost;
    }
    Plunder e={{0}};
    getCareer(who,e.career);
    e.object=cell->type;
    e.cost=cost;
    e.month=max(1,int(gpGame->month));
    e.chance=Random(0,100);
    e.bonus=Random(0,e.month);
    e.treasure=Random(1,3);
    PlunderResult r={0};
    r.cost=cost;
    if (!emit(e,r))
        return cost;
    if (r.cost<cost)
        return r.cost;
    if (cell->type==CAMPFIRE && cell->GetCampfireSize()<=32767-r.extra)
        cell->extraInfo+=r.extra*16;
    if (cell->type==RESOURCE && r.extra) {
        if (cell->IsCustomized()) {
            // The high bits hold the guard index and custom flag.
            int quantity=cell->custom_resource_info.qty;
            cell->custom_resource_info.qty=min((1<<19)-1,quantity+r.extra);
        } else if (cell->extraInfo<=21474836u-r.extra)
            cell->extraInfo+=r.extra;
    }
    if (cell->type==TREASURE_CHEST && !cell->TreasureIsArtifact())
        cell->treasure_info.gold_amount=min(15,int(cell->treasure_info.gold_amount)+r.extra);
    if (cell->type==CREATURE_BANK && r.gold) {
        type_creature_bank& bank=cell->get_creature_bank();
        if (bank.guards.get_creature_total()>0 && bank.resources[GOLD]<=INT_MAX-r.gold)
            bank.resources[GOLD]+=r.gold;
    }
    return cost;
}

void bankMedal(hero* who,bool human)
{
    if (!active(who) || !handles(onBankMedal))
        return;
    BankMedal e={0};
    adventurer(who,e.leader);
    BankMedalResult r={0};
    if (!emit(e,r) || !r.gold || gpGame->player[who->playerOwner].resources[GOLD]>INT_MAX-r.gold)
        return;
    who->GiveResource(GOLD,r.gold);
    if (human)
        NormalDialog("{Statesman's Medal}\nThe victory has earned you more gold.",NORMAL_DIALOG_DEFAULT,-1,-1,GOLD,r.gold);
}

void claimStudy(hero* who,int object,const int* before,bool announce)
{
    if (!active(who) || !handles(onCareerVisit) || !who->SSLevel[eSecSkillLearning])
        return;
    switch (object) {
    case ARENA: case DEFENSE_TOWER: case GARDEN_OF_REVELATION: case LIBRARY:
    case MAGIC_SCHOOL: case MERC_CAMP: case POWER_SCHOOL: case WAR_SCHOOL:
        break;
    default: return;
    }
    int stat;
    for (stat=0; stat<4; ++stat)
        if (who->GetStoredPrimarySkill(stat)>before[stat])
            break;
    if (stat==4)
        return;
    CareerVisit e={{0}};
    adventurer(who,e.leader);
    e.object=object;
    e.stat=stat;
    e.roll=Random(0,100);
    e.choice=Random(0,3);
    e.medals=careerValue(who->id,ClassMedals)&7;
    CareerVisitResult r={0,e.medals,e.stat};
    if (!emit(e,r))
        return;
    bool allowed=who->GetStoredPrimarySkill(r.stat)<=127-r.extra;
    if (r.extra && allowed)
        who->AdjustPrimarySkill(r.stat,r.extra);
    setCareerValue(who->id,ClassMedals,r.medals);
    if (announce && allowed && *r.text)
        NormalDialog(r.text,NORMAL_DIALOG_DEFAULT,-1,-1,-1,0,-1,0,-1,0,-1,0);
}

void nobleVisit(hero* who,town& site,bool enemy,bool announce)
{
    if (!active(who) || !handles(onNobility) || unsigned(site.townType)>=9 ||
        who->playerOwner!=site.playerOwner || (!enemy && !who->SSLevel[eSecSkillNavigation]))
        return;
    int week=max(1,(gpGame->month-1)*4+gpGame->week);
    int last=read(NobleGrowth,who->id);
    int day=gpGame->get_current_turn();
    if (enemy ? day<read(PlunderedTown,site.id) : week==last)
        return;
    Nobility e={{0}};
    adventurer(who,e.leader);
    e.week=week;
    e.last=max(last,0);
    e.faction=site.townType;
    e.capital=site.HasBuilding(HALL_CAPITOL_ID,true);
    e.enemy=enemy;
    e.fort=site.HasBuilding(CASTLE_CASTLE_ID,true) ? 3 :
        site.HasBuilding(CASTLE_CITADEL_ID,true) ? 2 : site.HasBuilding(CASTLE_FORT_ID,true);
    int dwelling[7];
    int i;
    for (i=0; i<7; ++i) {
        e.units[i]=-1;
        dwelling[i]=i;
        if (site.HasBuilding(DWELLING_0_UPG_ID+i,true))
            dwelling[i]+=7;
        else if (!site.HasBuilding(DWELLING_0_ID+i,true))
            continue;
        int type=gDwellingType[e.faction][dwelling[i]];
        if (unitAvailable(type)) {
            e.units[i]=type;
            e.growth[i]=min(1000,int(akCreatureTypeTraits[type].growthRate));
        }
    }
    NobilityResult r={{0}};
    if (!emit(e,r) || (enemy && !r.plunder))
        return;
    int count=0;
    for (i=0; i<7; ++i) {
        if (e.units[i]<0)
            continue;
        short& size=site.population[dwelling[i]];
        int added=min(r.bonus[i],SHRT_MAX-size);
        size+=short(added);
        count+=added;
    }
    if (!count && !r.gold)
        return;
    if (enemy)
        store(PlunderedTown,site.id,day+14);
    else
        store(NobleGrowth,who->id,week);
    long& gold=gpGame->player[who->playerOwner].resources[GOLD];
    if (gold<=INT_MAX-r.gold)
        gold+=r.gold;
    if (announce && r.text[0])
        NormalDialog(r.text,NORMAL_DIALOG_DEFAULT,-1,-1,-1,0,-1,0,-1,0,-1,0);
}

void nobleGuests(town& site)
{
    if (!advancedClasses() || unsigned(site.playerOwner)>=kNumPlayers)
        return;
    bool show=gpGame->IsLocalHuman(site.playerOwner);
    if (unsigned(site.occupyingHero)<kNumHeroes)
        nobleVisit(gpGame->GetHero(site.occupyingHero),site,false,show);
    if (unsigned(site.garrisonHero)<kNumHeroes)
        nobleVisit(gpGame->GetHero(site.garrisonHero),site,false,show);
}

static void invite(hero& h,const SkillLootResult& r,bool show)
{
    armyGroup& party=h.heroArmy;
    int slot=r.recruit, n=r.count;
    if (slot<0 || !n || !r.cost[GOLD] || party.numTroops[slot]<2 ||
        party.numTroops[slot]>INT_MAX-n || !unitAvailable(party.armies[slot]))
        return;
    int id=party.armies[slot];
    const TCreatureTypeTraits& t=akCreatureTypeTraits[id];
    long* resources=gpGame->player[h.playerOwner].resources;
    const int* cost=r.cost;
    int i;
    if (show) {
        static const char* names[]={"wood","mercury","ore","sulfur","crystal","gems","gold"};
        char line[236];
        sprintf(line,"{Diplomacy}\nRecruit %d %.100s?",n,n==1 ? t.m_name : t.m_plural_name);
        std::string text=line;
        for (i=0; i<NUM_RESOURCES; ++i)
            if (cost[i]) {
                sprintf(line,"\n%d %s",cost[i],names[i]);
                text+=line;
            }
        NormalDialog(text.c_str(),NORMAL_DIALOG_YESNO,-1,-1,RES_MONSTER,id,-1,0,-1,0,-1,0);
        if (gpWindowManager->dialogReturn!=DIALOG_RETURN_ACCEPT)
            return;
    }
    // The original requires a positive balance after each payment.
    for (i=0; i<NUM_RESOURCES; ++i)
        if (cost[i] && cost[i]>=resources[i]) {
            if (show && r.compensation && resources[GOLD]<=INT_MAX-r.compensation) {
                resources[GOLD]+=r.compensation;
                NormalDialog("{Diplomacy}\nYou cannot afford the recruits. They leave some gold behind.",
                             NORMAL_DIALOG_DEFAULT,-1,-1,GOLD,r.compensation);
            }
            return;
        }
    if (party.Add(TCreatureType(id),n,slot))
        for (i=0; i<NUM_RESOURCES; ++i)
            resources[i]-=cost[i];
}

void skillLoot(hero* who,armyGroup* troops,const int* units,const int* counts,bool attack,bool enemy)
{
    if (!active(who) || !handles(onSkillLoot) || troops!=&who->heroArmy)
        return;
    SkillLoot e={{0}};
    adventurer(who,e.leader);
    engineering(who,e.plan);
    e.victory=1;
    e.attacking=attack;
    e.enemy=enemy;
    e.mithril=hasMithril();
    int owner=who->playerOwner;
    bool show=gpGame->IsLocalHuman(owner);
    int i;
    for (i=0; i<12; ++i)
        e.roll[i]=roll16();
    for (i=0; i<7; ++i) {
        readCompany(e.troops[i],who,i);
        int unit=e.troops[i].unit;
        if (unit<0)
            continue;
        // Diplomacy uses the last non-gold cost found in the traits table.
        for (int j=0; j<GOLD; ++j)
            if (akCreatureTypeTraits[unit].cost[j]>0) {
                e.materials[i].resource=j;
                e.materials[i].units=akCreatureTypeTraits[unit].cost[j];
            }
        if (units[i]==unit && counts[i]>e.troops[i].count) {
            e.lost[i]=counts[i]-e.troops[i].count;
            e.vitality[i]=max(1,e.troops[i].hp);
        }
    }
    SkillLootResult r={{0}};
    r.recruit=-1;
    if (!emit(e,r))
        return;
    int restored=0;
    for (i=0; i<7; ++i) {
        int n=min(e.lost[i],r.restore[i]);
        if (n) {
            troops->numTroops[i]+=n;
            restored+=n;
        }
        long& stock=gpGame->player[owner].resources[i];
        if (stock<=INT_MAX-r.goods[i])
            stock+=r.goods[i];
    }
    if (restored)
        syncRanks(*troops);
    int current=read(Mithril,owner);
    if (e.mithril && r.goods[7] && current<=INT_MAX-r.goods[7])
        store(Mithril,owner,current+r.goods[7]);
    if (show && r.text[0])
        NormalDialog(r.text,NORMAL_DIALOG_DEFAULT,-1,-1,-1,0,-1,0,-1,0,-1,0);
    if (attack) {
        int wins=careerValue(who->id,BattlesWon);
        if (wins<INT_MAX)
            setCareerValue(who->id,BattlesWon,wins+1);
        int kills=careerValue(who->id,HeroesDefeated);
        if (enemy && kills<INT_MAX)
            setCareerValue(who->id,HeroesDefeated,kills+1);
        relicReward(who);
    }
    invite(*who,r,show);
}
}
