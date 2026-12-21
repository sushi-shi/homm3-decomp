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
#include "era_henchmen.h"
#include "era_trainer.h"
#include "era_commanders.h"
#include "era_skills.h"
#include "era_bank.h"
#include "era_night.h"
#include "era_ranks.h"
#include "army.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "path.h"
#include "spelldefs.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {

enum { NoHenchman, Declined, Active, Fallen };

static void recordOptions(const HenchSettings& s)
{
    int values[] = {s.base,s.random,s.battlePercent,s.level,s.daily,s.ai,s.ranks,s.free,s.revive};
    for (int i = 0; i < 9; ++i)
        store(HenchOverride,i,values[i]+1);
}

bool henchSettings(int id,HenchSettings& s)
{
    HenchRules e = {id};
    HenchRulesResult r = {0};
    if (!handles(onHenchRules) || !emit(e,r) || r.settings.minimum > r.settings.maximum)
        return false;
    s = r.settings;
    if (s.enhanced && handles(onHenchOptions)) {
        int* options[] = {&s.base,&s.random,&s.battlePercent,&s.level,&s.daily,&s.ai,&s.ranks,&s.free,&s.revive};
        int maximum[] = {s.maximum,s.maximum,100,1000,1000,1000,1,1,1};
        for (int i = 0; i < 9; ++i) {
            int value = read(HenchOverride,i);
            if (value>0 && value<=maximum[i]+1)
                *options[i] = value-1;
        }
        s.banners = s.ranks;
        if (!s.ranks)
            s.free = 0;
    }
    return true;
}

static void preferences(HenchSettings settings)
{
    int page = 0;
    for (;;) {
        HenchOptions e = {{0}};
        e.settings = settings;
        e.option = e.value = -1;
        HenchOptionsResult r = {{0}};
        r.settings = settings;
        if (!emit(e,r) || !r.labels[0][0])
            return;
        const char* labels[8];
        int n = page ? 3 : 6;
        for (int i = 0; i < n; ++i)
            labels[i] = r.labels[i+page];
        labels[n] = page ? "Experience" : "Ranks and revival";
        labels[n+1] = "Save settings";
        int choice = choose("Enhanced Henchmen. Escape cancels changes.",labels,n+2);
        if (choice < 0)
            return;
        if (choice == n+1) {
            recordOptions(settings);
            return;
        }
        if (choice == n) {
            page = page ? 0 : 6;
            continue;
        }
        e.option = choice+page;
        if (!emit(e,r))
            return;
        if (!page) {
            e.value = boundedInput("Henchmen",r.labels[choice],0,r.maximum);
            if (e.value < 0)
                continue;
            if (!emit(e,r))
                return;
        }
        settings = r.settings;
    }
}

void saveHenchman(int id,const Henchman& n)
{
    store(HenchState,id*8,n.unit+1);
    store(HenchState,id*8+1,n.status);
    store(HenchState,id*8+2,n.experience);
    store(HenchState,id*8+3,n.stackXP);
    store(HenchState,id*8+4,n.banner+1);
}

void resetHench(int id)
{
    for (int i = 0; i < 5; ++i)
        store(HenchState,id*8+i,0);
}

void carryHench(int id,bool load)
{
    HenchSettings s;
    if (!henchSettings(id,s) || !s.campaign)
        return;
    for (int i = 0; i < 5; ++i) {
        int key = id*8+i;
        store(load ? HenchState : CarriedHench,key,read(load ? CarriedHench : HenchState,key));
    }
}

bool henchState(int id,Henchman& n)
{
    if (!handles(onHenchRules) || unsigned(id)>=kNumHeroes)
        return false;
    n.unit = read(HenchState,id*8)-1;
    n.status = read(HenchState,id*8+1);
    n.experience = read(HenchState,id*8+2);
    n.stackXP = read(HenchState,id*8+3);
    n.banner = read(HenchState,id*8+4)-1;
    return unsigned(n.status)<=Fallen && n.experience>=0 && unsigned(n.stackXP)<=1000000 &&
        n.banner>=-1 && n.banner<=8 && (n.status>=Active ? unitAvailable(n.unit) : n.unit==-1);
}

static int banner(hero* who)
{
    for (int i = 0; i < HERO_BACKPACK_CAPACITY; ++i)
        if (who->get_backpack(i).type==eArtifactWarlordsBanner)
            return i;
    return -1;
}

static bool candidates(hero* who,int selected,bool human,HenchSelect& e,HenchSelectResult& r)
{
    if (!who || unsigned(who->playerOwner)>=kNumPlayers || !henchState(who->id,e.npc) ||
        !henchSettings(who->id,e.settings))
        return false;
    e.human = human;
    e.slot = selected;
    e.hasBanner = banner(who)>=0;
    e.roll = human ? 0 : roll16();
    for (int i = 0; i < 7; ++i) {
        readCompany(e.troops[i],who,i);
        if (e.troops[i].unit>=0)
            e.shots[i] = akCreatureTypeTraits[e.troops[i].unit].numShots;
    }
    r.npc = e.npc;
    r.remove = r.give = -1;
    return emit(e,r);
}

bool selectHench(hero* who,int slot,bool human)
{
    HenchSelect e = {{0}};
    HenchSelectResult r = {{0}};
    if (!candidates(who,slot,human,e,r))
        return false;
    if (slot==-2) {
        if (e.npc.banner>=0 && !e.settings.free &&
            !who->add_to_backpack(type_artifact(eArtifactWarlordsBanner),-1))
            return false;
        saveHenchman(who->id,r.npc);
        return true;
    }
    if (!unitAvailable(r.npc.unit) || r.npc.status!=Active)
        return false;
    armyGroup& group = who->heroArmy;
    if (human) {
        if (slot<0 || r.remove!=slot || !r.slots[slot] || e.troops[slot].unit!=r.npc.unit)
            return false;
        int target = -1;
        if (r.give>=0) {
            if (e.npc.status!=Active || r.give!=e.npc.unit)
                return false;
            int i;
            for (i = 0; i < 7; ++i)
                if (group.armies[i]==r.give && group.numTroops[i]<INT_MAX)
                    target = i;
            if (target<0)
                for (i = 0; i < 7; ++i)
                    if (group.armies[i]==eCreatureNone || (i==slot && group.numTroops[i]==1)) {
                        target = i;
                        break;
                    }
            if (target<0)
                return false;
        }
        if (group.numTroops[slot]==1) {
            if (!releaseBanners(who,slot))
                return false;
            group.Dismiss(slot);
        } else if (group.numTroops[slot]>1) {
            --group.numTroops[slot];
            syncRanks(group);
        } else
            return false;
        if (target>=0) {
            group.Add(TCreatureType(r.give),1,target);
            returnTraining(group,target,e.npc.stackXP);
        }
    }
    if (r.banner && e.hasBanner)
        who->remove_backpack_artifact(short(banner(who)));
    saveHenchman(who->id,r.npc);
    return true;
}

bool henchStats(hero* who,HenchStatsResult& r,bool human)
{
    HenchStats e = {{0}};
    if (!who || !henchState(who->id,e.npc) || e.npc.status<Active || !henchSettings(who->id,e.settings))
        return false;
    const TCreatureTypeTraits& t = akCreatureTypeTraits[e.npc.unit];
    int day = gpGame->get_current_turn();
    e.day = day>0 ? day : 1;
    e.level = who->Level;
    e.spells = t.m_numSpells;
    e.power = who->GetPrimarySkill(ePriSkillPower);
    e.knowledge = who->GetPrimarySkill(ePriSkillKnowledge);
    e.attack = t.attackSkill;
    e.defense = t.defenseSkill;
    e.speed = t.speed;
    e.low = t.damageLowBound;
    e.high = t.damageHighBound;
    e.health = t.hitPoints;
    e.fight = t.baseFightValue;
    e.ai = t.AI_value;
    e.gold = t.cost[GOLD];
    e.difficulty = gpGame->sSetup.difficulty;
    e.human = human;
    e.faction = unsigned(who->hero_class)<kNumHeroClasses ? who->hero_class/2 : 0;
    e.tier = t.level;
    memset(&r,0,sizeof(r));
    r.guard = -1;
    return emit(e,r) && r.requirement>0;
}

static void report(const char* message,int id)
{
    NormalDialog(message,NORMAL_DIALOG_DEFAULT,-1,-1,id>=0 ? RES_MONSTER : -1,id,-1,0,-1,0,-1,0);
}

bool raiseHench(hero* who,bool human)
{
    Henchman n;
    HenchStatsResult r;
    if (!who || unsigned(who->playerOwner)>=kNumPlayers || !henchState(who->id,n) ||
        n.status!=Fallen || !henchStats(who,r,human))
        return false;
    playerData& p = gpGame->player[who->playerOwner];
    if (human) {
        NormalDialog("Revive your henchman?",NORMAL_DIALOG_YESNO,-1,-1,RES_MONSTER,n.unit,GOLD,r.price,-1,0,-1,0);
        if (gpWindowManager->dialogReturn!=DIALOG_RETURN_ACCEPT)
            return false;
    }
    if (p.resources[GOLD]<r.price) {
        if (human)
            report("There is not enough gold.",n.unit);
        return false;
    }
    p.resources[GOLD] -= r.price;
    n.status = Active;
    saveHenchman(who->id,n);
    return true;
}

static void enlist(hero* who)
{
    HenchSelect e = {{0}};
    HenchSelectResult r = {{0}};
    if (!candidates(who,-1,true,e,r))
        return;
    const char* names[8];
    int slots[7],n = 0;
    for (int i = 0; i < 7; ++i) {
        if (r.slots[i]) {
            names[n] = akCreatureTypeTraits[e.troops[i].unit].m_name;
            slots[n++] = i;
        }
    }
    if (!n) {
        report("Keep at least one other creature in your army. Emissaries cannot become henchmen.",-1);
        return;
    }
    names[n] = "Dismiss and stop asking";
    int selected = choose("Choose one creature as your henchman.",names,n+1);
    if (selected>=0 && !selectHench(who,selected==n ? -2 : slots[selected],true))
        report("Make room in your army or backpack first.",-1);
}

void askHench(hero* who,bool human)
{
    HenchSelect e = {{0}};
    HenchSelectResult r = {{0}};
    if (!human || !candidates(who,-1,true,e,r) || e.npc.status!=NoHenchman)
        return;
    for (int i=0; i<7; ++i)
        if (r.slots[i]) {
            NormalDialog("Choose a henchman before battle?",NORMAL_DIALOG_YESNO,-1,-1,
                         -1,0,-1,0,-1,0,-1,0);
            if (gpWindowManager->dialogReturn==DIALOG_RETURN_ACCEPT)
                enlist(who);
            else
                selectHench(who,-2,true);
            return;
        }
}

static void setBanner(hero* who,Henchman& n,const HenchSettings& s)
{
    int pack = banner(who);
    if (n.banner<0 && !s.free && pack<0) {
        report("Put a Warlord's Banner in the backpack first.",n.unit);
        return;
    }
    const char* first[] = {"Health","Attack","Defense","Damage","Speed","Experience","More"};
    const char* more[] = {"Reduce damage","Block damage","Retaliation","Remove"};
    int choice = choose("Choose the henchman's banner effect.",first,7);
    if (choice==6) {
        choice = choose("Choose the henchman's banner effect.",more,s.free || n.banner<0 ? 3 : 4);
        if (choice>=0) choice+=6;
    }
    if (choice<0)
        return;
    if (choice==9) {
        if (!who->add_to_backpack(type_artifact(eArtifactWarlordsBanner),-1))
            return;
        n.banner = -1;
    } else {
        if (n.banner<0 && !s.free)
            who->remove_backpack_artifact(short(pack));
        n.banner = choice;
    }
    saveHenchman(who->id,n);
}

static bool describe(hero* who,bool canChange)
{
    Henchman n;
    HenchStatsResult r;
    if (!henchState(who->id,n) || !henchStats(who,r,true))
        return false;
    const TCreatureTypeTraits& t = akCreatureTypeTraits[n.unit];
    char info[520];
    sprintf(info,"{%s   Level %d}%s\nExperience %d   Next level in %d\n"
                 "Attack %d   Defense %d   Health %d\nDamage %d-%d   Speed %d\nStack experience %d",
        t.m_name,r.level,n.status==Fallen ? "  Fallen" : "",r.experience,
        r.requirement-r.experience%r.requirement,t.attackSkill+r.attack,t.defenseSkill+r.defense,
        t.hitPoints+r.health,t.damageLowBound+r.low,t.damageHighBound+r.high,t.speed+r.speed,n.stackXP);
    if (canChange) {
        const char* labels[] = {"Replace","Dismiss"};
        int choice = choose(info,labels,2);
        if (choice==0)
            enlist(who);
        else if (choice==1)
            selectHench(who,-2,true);
    } else
        report(info,n.unit);
    return true;
}

bool henchPanel(hero* who,bool right,bool shift)
{
    Henchman n;
    HenchSettings s;
    if (!who || !henchState(who->id,n) || !henchSettings(who->id,s))
        return false;
    if (who->playerOwner!=gpGame->GetLocalPlayerGamePos())
        return describe(who,false);
    if (shift && s.enhanced && handles(onHenchOptions))
        preferences(s);
    else if (n.unit<0)
        enlist(who);
    else if (right && s.revive && n.status==Fallen)
        raiseHench(who,true);
    else if (right && s.banners && n.status==Active)
        setBanner(who,n,s);
    else
        describe(who,!right);
    return true;
}

struct Retainer {
    hero* who;
    army* stack;
    int type,initial,damage;
    bool human;
};
static Retainer s_hired[2];

bool isHench(const army* stack)
{
    if (!stack || unsigned(stack->group)>=2)
        return false;
    const Retainer& v = s_hired[stack->group];
    return v.stack == stack && v.type == stack->armyType;
}

bool henchHint(const army* stack)
{
    return isHench(stack) && describe(s_hired[stack->group].who,false);
}

static void guards(combatManager& battle,army& a,const HenchStatsResult& r)
{
    if (!r.count || !unitAvailable(r.guard))
        return;
    int guard = r.guard;
    int rank = currentRank(a);
    if (rank>=5 && unitAvailable(UpgradedCreatureType(TCreatureType(guard))))
        guard = UpgradedCreatureType(TCreatureType(guard));
    int count = r.count+r.count*(rank<=4 ? 10*rank : 10*(rank-5))/100;
    for (int i = 0; i < 6 && battle.numArmies[a.group]<combatManager::MAX_COMBAT_ARMIES; ++i) {
        int p = GetAdjacentCellIndexNoArmy(a.gridIndex,ECombatDirection(i));
        if (!combatManager::ValidHex(p) || combatManager::InInvisibleColumn(p) ||
            battle.cell[p].HasArmy() || battle.HexIsBlocked(p))
            continue;
        if (akCreatureTypeTraits[guard].attributes & creatureDoubleWide) {
            int rear = p+(a.group ? 1 : -1);
            if (!combatManager::ValidHex(rear) || combatManager::InInvisibleColumn(rear) ||
                battle.cell[rear].HasArmy() || battle.HexIsBlocked(rear))
                continue;
        }
        battle.AddArmy(a.group,TCreatureType(guard),count,p,creatureSummoned,0);
    }
}

static army* position(combatManager& b,int side,int type)
{
    bool wide = (akCreatureTypeTraits[type].attributes & creatureDoubleWide)!=0;
    int pos = side ? (b.combatTown && wide ? 31 : 30) : (b.cell[2].armyGroup<=0 ? 20 : 25);
    int tail = pos+(side ? 1 : -1);
    if (b.numArmies[side]<combatManager::MAX_COMBAT_ARMIES &&
        !b.cell[pos].HasArmy() && !b.HexIsBlocked(pos) &&
        (!wide || (!b.cell[tail].HasArmy() && !b.HexIsBlocked(tail))))
        return b.AddArmy(ECombatSide(side),TCreatureType(type),1,pos,creatureSummoned,0);
    return placeCompanion(b,side,type);
}

void putHenchmen(combatManager& battle)
{
    memset(s_hired,0,sizeof(s_hired));
    if (!handles(onHenchRules))
        return;
    for (int side = 0; side < 2; ++side) {
        hero* who = battle.Heroes[side];
        if (!who || unsigned(who->playerOwner)>=kNumPlayers || unsigned(who->id)>=kNumHeroes ||
            gpGame->GetHero(who->id)!=who)
            continue;
        Retainer& v = s_hired[side];
        v.human = gpGame->IsHuman(who->playerOwner);
        if (!v.human)
            selectHench(who,-1,false);
        Henchman n;
        HenchSettings s;
        HenchStatsResult r;
        if (!henchState(who->id,n) || n.status!=Active || !henchSettings(who->id,s) ||
            !henchStats(who,r,v.human))
            continue;
        army* a = position(battle,side,n.unit);
        if (!a)
            continue;
        v.who = who;
        v.stack = a;
        v.type = n.unit;
        v.initial = who->experience;
        v.damage = r.bonusDamage;
        TCreatureTypeTraits& t = a->sMonInfo;
        t.attackSkill += r.attack;
        t.defenseSkill += r.defense;
        t.damageLowBound += r.low;
        t.damageHighBound += r.high;
        t.speed += r.speed;
        t.hitPoints += r.health;
        a->origHitPoints = t.hitPoints;
        a->origSpeed = t.speed;
        t.m_numSpells += r.bonusCasts;
        if (s.ranks)
            henchRank(*a,r.stackXP,s.banners ? n.banner : -1);
        if (!t.numShots)
            t.attributes &= ~creatureShootingArmy;
        guards(battle,*a,r);
    }
}

int henchDamage(const combatManager& battle,int damage)
{
    if (damage<=0 || battle.giNextAction!=COMBAT_ACTION_ARMY_CAST_SPELL ||
        unsigned(battle.currArmyGroup)>=2 || unsigned(battle.currArmyIndex)>=combatManager::MAX_COMBAT_ARMIES ||
        !isHench(battle.get_current_army()))
        return damage;
    int bonus = s_hired[battle.currArmyGroup].damage;
    if (bonus<0)
        return damage+bonus > 0 ? damage+bonus : 0;
    return damage>INT_MAX-bonus ? INT_MAX : damage+bonus;
}

void finishHenchmen(combatManager& battle)
{
    for (int side = 0; side < 2; ++side) {
        Retainer& v = s_hired[side];
        HenchReward e = {{0}};
        if (!v.stack || v.who!=battle.Heroes[side] || !henchState(v.who->id,e.npc) ||
            !henchSettings(v.who->id,e.settings))
            continue;
        e.human = v.human;
        e.level = v.who->Level;
        e.tier = akCreatureTypeTraits[v.type].level;
        e.alive = isHench(v.stack) && v.stack->numTroops>0;
        e.gain = v.who->experience > v.initial ? v.who->experience-v.initial : 0;
        e.roll = roll16();
        HenchRewardResult r = {0};
        r.npc = e.npc;
        if (emit(e,r))
            saveHenchman(v.who->id,r.npc);
    }
    memset(s_hired,0,sizeof(s_hired));
}
} // namespace Era
