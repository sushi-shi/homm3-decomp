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
#include "era_commanders.h"
#include "era_classes.h"
#include "era_career.h"
#include "era_field_training.h"
#include "era_officers.h"
#include "era_site_battle.h"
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

static bool localOfficer(hero* h)
{
    return h && unsigned(h->playerOwner)<kNumPlayers && gpGame->IsLocalHuman(h->playerOwner);
}

void forgetOfficer(int id)
{
    if (!advancedClasses())
        return;
    for (int j=0; j<70; ++j)
        setCareerValue(id,SpellPurchase+j,0);
    setCareerValue(id,CommanderKills,0);
    setCareerValue(id,CommanderPath,0);
    for (int i=AncientTraining; i<=SecondPassive; ++i)
        setCareerValue(id,i,0);
}

static bool officerEvent(hero* h,const Commander& npc,OfficerCareer& e)
{
    if (!advancedClasses() || !handles(onOfficerCareer) || !h ||
        unsigned(h->id)>=kNumHeroes || unsigned(h->hero_class)>=kNumHeroClasses || !npc.status)
        return false;
    adventurer(h,e.leader);
    e.npc=npc;
    e.answer=-1;
    e.unlock=read(OfficerUnlock,0)&3;
    e.riddle=read(OfficerUnlock,1);
    if (unsigned(e.riddle)>8)
        e.riddle=0;
    for (int i=0; i<8; ++i)
        e.ancient[i]=min(50000,max(0,careerValue(h->id,AncientTraining+i)));
    return true;
}

static void message(const char* text)
{
    if (text && *text)
        NormalDialog(text,NORMAL_DIALOG_DEFAULT,-1,-1,-1,0,-1,0,-1,0,-1,0);
}

// Offer up to nine base roles. A second page only appears if both
// Necromancy and the Fire Mage unlock make all nine available.
static int selection(const OfficerCareerResult& r,bool puzzle)
{
    int ids[30],count=0;
    int i;
    for (i=1; i<30; ++i)
        if ((puzzle ? i<=9 : r.candidates[i]!=0) && r.name[i][0])
            ids[count++]=i;
    for (int first=0; first<count; first+=7) {
        const char* names[8];
        const char* help[8];
        bool more=count-first>8;
        int n=more ? 7 : count-first;
        for (i=0; i<n; ++i) {
            names[i]=r.name[ids[first+i]];
            help[i]=r.details[ids[first+i]];
        }
        if (more) {
            names[n]="More";
            help[n]="View the remaining classes.";
        }
        int choice=chooseDetails(puzzle ? "Which class comes next in the obelisk riddle?" : r.prompt,
                                 names,n+(more ? 1 : 0),help);
        if (choice<0)
            break;
        if (choice<n)
            return ids[first+choice];
    }
    return -1;
}

static void recordOfficer(hero* h,const OfficerCareer& e,const OfficerCareerResult& r,bool show)
{
    int id=h->id;
    if (r.path==29 && e.leader.commander!=29)
        setCareerValue(id,InheritedPath,e.leader.commander);
    setCareerValue(id,CommanderPath,r.path);
    setCareerValue(id,CommanderKills,r.kills);
    for (int i=0; i<8; ++i)
        if (e.ancient[i]!=r.ancient[i])
            setCareerValue(id,AncientTraining+i,r.ancient[i]);
    if (show) {
        store(OfficerUnlock,0,r.unlock);
        store(OfficerUnlock,1,r.riddle);
        message(r.message);
    }
    if (e.leader.commander!=r.path || r.kills/25!=e.leader.kills/25)
        reviewCareer(h,false);
}

static void advanceOfficer(hero* who,bool ask)
{
    Commander c;
    OfficerCareer e={{0}};
    OfficerCareerResult r={0};
    if (!commanderState(who,c) || !officerEvent(who,c,e))
        return;
    e.advance=1;
    e.roll=roll16();
    if (!emit(e,r) || r.kills==e.leader.kills)
        return;
    if (ask && r.prompt[0]) {
        e.answer=selection(r,false);
        if (e.answer>0) {
            memset(&r,0,sizeof(r));
            if (!emit(e,r))
                return;
        }
    }
    recordOfficer(who,e,r,ask);
}

void officerClue(hero* who,int number)
{
    Commander c;
    OfficerCareer e={{0}};
    OfficerCareerResult r={0};
    if (!advancedClasses() || !localOfficer(who) || unsigned(number)>=9 ||
        !commanderState(who,c) || !officerEvent(who,c,e) || (e.unlock&2))
        return;
    e.clue=number+1;
    e.roll=roll16();
    if (emit(e,r))
        message(r.message);
}

static bool studySpell(hero* who, const OfficerCareerResult& state);

bool officerPanel(hero* who)
{
    Commander c;
    OfficerCareer e={{0}};
    OfficerCareerResult r={0};
    if (!commanderState(who,c) || !officerEvent(who,c,e) || !emit(e,r))
        return false;
    const char* actions[6];
    int n=0, upgrade=-1, puzzle=-1, school=-1, support=-1;
    actions[n++]="Mastery";
    actions[n++]="Equipment";
    int i;
    for (i=1; i<30; ++i)
        if (r.candidates[i]) {
            upgrade=n;
            actions[n++]="Choose class";
            break;
        }
    if ((r.unlock&2)==0) {
        puzzle=n;
        actions[n++]="Obelisk riddle";
    }
    if (r.path==14 || r.path==24) {
        school=n;
        actions[n++]="Choose spell";
    }
    if (r.path==25) {
        support=n;
        actions[n++]="Second passive";
    }
    CommanderStatsResult s;
    if (!commanderStats(who,s))
        return false;
    int a=choose(s.description,actions,n);
    if (a<0)
        return true;
    if (!a)
        message(r.path ? r.details[r.path] : "Defeat an enemy stack to earn a Commander class.");
    else if (a==1)
        commanderPanel(who);
    else if (a==upgrade) {
        e.answer=selection(r,false);
        if (e.answer>0) {
            memset(&r,0,sizeof(r));
            if (emit(e,r))
                recordOfficer(who,e,r,true);
        }
    } else if (a==puzzle) {
        while (!(e.unlock&2)) {
            e.guess=selection(r,true);
            if (e.guess<=0)
                break;
            memset(&r,0,sizeof(r));
            if (!emit(e,r))
                break;
            recordOfficer(who,e,r,true);
            if (!r.riddle)
                break;
            e.riddle=r.riddle;
        }
    } else if (a==school)
        studySpell(who,r);
    else if (a==support) {
        const char* names[]={"Experience","First Aid Tent","Mana","Charm","Skeletons","Gold","Ballista","Cripple","Pacifist"};
        const char* options[8];
        int map[8],count=0;
        for (i=0; i<9; ++i)
            if (i!=c.faction) {
                map[count]=i;
                options[count++]=names[i];
            }
        int choice=choose("Choose a second passive for the Arcanist.",options,count);
        if (choice>=0)
            setCareerValue(who->id,SecondPassive,1+map[choice]);
    }
    return true;
}

struct StackEffect {
    int type, block, bloodlust, attack, defense, speed;
};

struct OfficerBattle {
    hero* owner;
    army* stack;
    int type;
    Officer officer;
    OfficerTrainingResult training;
    int credited, gold, experience, distance, lastHex;
    bool survived;
    StackEffect effects[combatManager::MAX_COMBAT_ARMIES+1];
};
static OfficerBattle s_force[2];

static bool active(const OfficerBattle& f)
{
    return f.owner && f.stack && f.type==f.stack->armyType && f.stack->numTroops>0;
}

static OfficerBattle* identify(const army* a)
{
    if (!a || unsigned(a->group)>1)
        return NULL;
    OfficerBattle& f=s_force[a->group];
    return active(f) && f.stack==a ? &f : NULL;
}

int officerRegen(const army* a)
{
    OfficerBattle* f=identify(a);
    return f ? int(__int64(f->training.regenerate)*a->sMonInfo.hitPoints/100) : 0;
}

void beginOfficers()
{
    memset(s_force,0,sizeof(s_force));
}

void officerTraits(hero* who,const Commander& npc, CommanderStatsResult& stats,bool deploy)
{
    OfficerCareer e={{0}};
    OfficerCareerResult r={0};
    if (!officerEvent(who,npc,e) || !emit(e,r))
        return;
    OfficerTraining input={{0}};
    OfficerTrainingResult result={{0}};
    input.leader=e.leader;
    input.npc=npc;
    input.speed=r.speed;
    input.resistance=r.resistance;
    input.cap=r.maximum;
    strcpy(input.title,r.title);
    Officer& o=input.officer;
    o.path=r.path;
    o.kills=r.kills;
    o.master=r.master;
    o.level=npc.level+1;
    o.hero=who->id;
    o.experienceLevel=who->Level;
    o.magic=npc.skills[4];
    o.faction=npc.faction;
    o.spell=careerValue(who->id,OfficerSpellId)-1;
    o.second=careerValue(who->id,SecondPassive)-1;
    o.inherited=careerValue(who->id,InheritedPath);
    memcpy(o.traits,r.traits,sizeof(o.traits));
    result.stats=stats;
    if (!emit(input,result))
        return;
    stats=result.stats;
    if (deploy && gpCombatManager)
        for (int side=0; side<2; ++side)
            if (gpCombatManager->Heroes[side]==who) {
                OfficerBattle& f=s_force[side];
                f.owner=who;
                f.officer=o;
                f.training=result;
            }
}

void joinOfficer(army* stack,hero* who)
{
    OfficerBattle& f=s_force[stack->group];
    if (f.owner!=who)
        return;
    f.stack=stack;
    f.type=stack->armyType;
    f.lastHex=stack->gridIndex;
    if (f.training.shots)
        stack->sMonInfo.numShots=f.training.shots;
    if (f.training.bless)
        stack->SetSpellInfluence(eSpellBless,1000,eMasteryExpert,NULL);
    if (f.training.prayer)
        stack->SetSpellInfluence(eSpellPrayer,1000,eMasteryExpert,NULL);
    if (f.training.slayer)
        stack->SetSpellInfluence(eSpellSlayer,1000,eMasteryExpert,NULL);
}

void finishOfficer(hero* who,int side)
{
    OfficerBattle& f=s_force[side];
    if (who && f.owner==who && f.stack && unsigned(who->playerOwner)<kNumPlayers) {
        if (f.gold)
            who->GiveResource(GOLD,f.gold);
        if (f.experience)
            who->GiveExperience(f.experience,false,false);
    }
    memset(&f,0,sizeof(f));
}

static bool studySpell(hero* who,const OfficerCareerResult& state)
{
    Commander c;
    if (!commanderState(who,c) || unsigned(who->playerOwner)>=kNumPlayers)
        return false;
    OfficerStudy e={0};
    OfficerStudyResult r={{0}};
    long& gold=gpGame->player[who->playerOwner].resources[GOLD];
    e.gold=gold;
    e.path=state.path;
    e.kills=state.kills;
    e.faction=c.faction;
    e.choice=-1;
    r.selected=-1;
    int i;
    for (i=0; i<70; ++i) {
        e.owned[i]=careerValue(who->id,SpellPurchase+i)!=0;
        e.levels[i]=min(5,max(0,int(akSpellTraits[i].m_level)));
    }
    for (i=0; i<16; ++i)
        r.spells[i]=-1;
    if (!emit(e,r))
        return false;
    int count=0;
    while (count<16 && r.spells[count]>=0)
        ++count;
    for (int start=0; start<count; start+=7) {
        const char* labels[8];
        char captions[8][80];
        bool more=count-start>8;
        int n=more ? 7 : count-start;
        for (i=0; i<n; ++i) {
            int slot=start+i;
            const char* name=akSpellTraits[r.spells[slot]].m_name;
            if (r.price[slot])
                sprintf(captions[i],"%.28s (%d gold, %d kills)",name,r.price[slot],r.required[slot]);
            else
                sprintf(captions[i],"%.54s",name);
            labels[i]=captions[i];
        }
        if (more)
            labels[n]="More";
        int choice=choose("Select or buy a Commander spell.",labels,n+(more ? 1 : 0));
        if (choice<0)
            return false;
        if (choice==n)
            continue;
        e.choice=start+choice;
        int previous=r.spells[e.choice];
        if (!emit(e,r))
            return false;
        message(r.message);
        if (r.selected<0 || r.selected!=previous || r.cost>gold)
            return false;
        gold-=r.cost;
        if (r.cost)
            setCareerValue(who->id,SpellPurchase+r.selected,1);
        setCareerValue(who->id,OfficerSpellId,1+r.selected);
        return true;
    }
    return false;
}

static int health(const army* a)
{
    if (!a || a->numTroops<=0 || a->sMonInfo.hitPoints<=0)
        return 0;
    __int64 hp=__int64(a->numTroops)*a->sMonInfo.hitPoints-a->residualDamage;
    return hp>INT_MAX ? INT_MAX : max(0,int(hp));
}

static int addLife(int value,int bonus)
{
    return bonus>INT_MAX-value ? INT_MAX : value+bonus;
}

static int reduced(int value,int percent)
{
    return max(1,int(__int64(value)*(100-percent)/100));
}

void officerForces(combatManager& battle,int side,BattleTrainingResult& field)
{
    OfficerBattle& f=s_force[side];
    if (!active(f) || f.owner!=battle.Heroes[side])
        return;
    const OfficerTrainingResult& r=f.training;
    field.spellCrit=min(100,field.spellCrit+r.critical);
    field.strength+=r.magic;
    field.heal+=r.tentHeal;
    field.machineLife+=r.machine;
    int i;
    for (i=0; i<battle.numArmies[side]; ++i) {
        army& a=battle.Armies[side][i];
        TCreatureTypeTraits& t=a.sMonInfo;
        if (a.armyType==eCreatureBallista) {
            t.hitPoints=addLife(t.hitPoints,r.ballistaHP);
            t.damageLowBound+=r.ballistaDamage;
            t.damageHighBound+=r.ballistaDamage;
        } else if (a.armyType==eCreatureFirstAidTent)
            t.hitPoints=addLife(t.hitPoints,r.tentHP);
    }
    if (r.pacifist)
        for (i=0; i<battle.numArmies[1-side]; ++i) {
            army& a=battle.Armies[1-side][i];
            if (a.numTroops<1 || a.Is(creatureSiegeWeapon))
                continue;
            TCreatureTypeTraits& t=a.sMonInfo;
            if (t.hitPoints>3)
                a.origHitPoints=t.hitPoints=reduced(t.hitPoints,r.pacifist);
            if (t.damageLowBound>2)
                t.damageLowBound=reduced(t.damageLowBound,r.pacifist);
            if (t.damageHighBound>3)
                t.damageHighBound=max(t.damageLowBound,reduced(t.damageHighBound,r.pacifist));
        }
}

int officerTent(int side)
{
    return active(s_force[side]) ? s_force[side].training.tentPool : 0;
}

static StackEffect* slotEffect(const army* a)
{
    if (!a || unsigned(a->group)>1 || unsigned(a->index)>combatManager::MAX_COMBAT_ARMIES)
        return NULL;
    OfficerBattle& f=s_force[a->group];
    if (!f.owner)
        return NULL;
    StackEffect& s=f.effects[a->index];
    if (s.type!=a->armyType) {
        memset(&s,0,sizeof(s));
        s.type=a->armyType;
    }
    return &s;
}

static int distance(const army* a,const army* b)
{
    if (!a || !b || !combatManager::ValidHex(a->gridIndex) || !combatManager::ValidHex(b->gridIndex))
        return 100;
    return combatManager::get_distance(a->gridIndex,b->gridIndex);
}

void officerAuras(combatManager& battle,bool newRound)
{
    for (int side=0; side<2; ++side) {
        OfficerBattle& f=s_force[side];
        if (!f.stack || f.owner!=battle.Heroes[side])
            continue;
        bool live=active(f);
        const OfficerTrainingResult& r=f.training;
        if (live && f.stack->gridIndex!=f.lastHex) {
            if (combatManager::ValidHex(f.lastHex) && combatManager::ValidHex(f.stack->gridIndex))
                f.distance=addLife(f.distance,combatManager::get_distance(f.lastHex,f.stack->gridIndex));
            f.lastHex=f.stack->gridIndex;
        }
        if (newRound && live && battle.turn_number>1 && r.shots==1 && f.stack->sMonInfo.numShots<99)
            ++f.stack->sMonInfo.numShots;
        if (!r.radius)
            continue;
        for (int i=0; i<battle.numArmies[side]; ++i) {
            army& a=battle.Armies[side][i];
            StackEffect* prev=slotEffect(&a);
            if (!prev || a.numTroops<1 || a.Is(creatureSiegeWeapon) || &a==f.stack)
                continue;
            bool within=live && distance(&a,f.stack)<=r.radius;
            int attack=within ? r.auraAttack : 0;
            int defense=within ? r.auraDefense : 0;
            int speed=within ? r.auraSpeed : 0;
            a.sMonInfo.attackSkill+=attack-prev->attack;
            a.sMonInfo.defenseSkill+=defense-prev->defense;
            a.sMonInfo.speed+=speed-prev->speed;
            prev->attack=attack;
            prev->defense=defense;
            prev->speed=speed;
        }
    }
}

bool officerHostile(const army* a)
{
    OfficerBattle* f=identify(a);
    return f && f->training.hostile;
}

bool officerCloseShot(const army* a)
{
    OfficerBattle* f=identify(a);
    return f && f->training.closeShot;
}

bool officerFear(const army* enemy)
{
    if (!enemy || unsigned(enemy->group)>1)
        return false;
    OfficerBattle& f=s_force[1-enemy->group];
    return active(f) && f.training.fear && distance(enemy,f.stack)<=f.training.radius &&
        SRandom(1,100)<=f.training.fear;
}

static bool strike(const OfficerBattle& f,const army* victim,bool shot,int previous,int amount,
                   bool preview,OfficerStrikeResult& r)
{
    OfficerStrike e={{0}};
    const army* source=f.stack;
    e.officer=f.officer;
    e.shooting=shot;
    e.counter=gpCombatManager && (gpCombatManager->currArmyGroup!=source->group ||
                                  gpCombatManager->currArmyIndex!=source->index);
    e.speed=max(0,min(1000,int(source->sMonInfo.speed)));
    e.hp=health(source);
    e.capacity=source->sMonInfo.hitPoints;
    e.damage=amount;
    e.health=victim->sMonInfo.hitPoints;
    e.targetHP=health(victim);
    e.before=previous;
    e.tier=victim->sMonInfo.level;
    e.dragon=victim->Is(creatureDragon);
    e.living=victim->Is(creatureAlive);
    e.undead=victim->Is(creatureUndead);
    e.adjacent=source->Is(creatureMultiHeaded);
    e.kill=!e.targetHP && e.before>0;
    e.other=victim->armyType>=174 && victim->armyType<=191;
    e.distance=f.distance;
    if (combatManager::ValidHex(f.lastHex) && combatManager::ValidHex(source->gridIndex))
        e.distance=addLife(f.distance,combatManager::get_distance(f.lastHex,source->gridIndex));
    for (int i=0; i<8; ++i)
        e.rolls[i]=preview ? 99 : SRandom(0,99);
    r.raised=-1;
    return emit(e,r);
}

static int defend(OfficerBattle& f,const army* attacker,int damage,bool ranged,bool shared,bool simulated)
{
    OfficerDefense e={{0}};
    OfficerDefenseResult r={damage};
    e.officer=f.officer;
    e.hp=health(f.stack);
    e.capacity=f.stack->sMonInfo.hitPoints;
    e.speed=max(0,min(1000,int(f.stack->sMonInfo.speed)));
    e.tier=attacker->sMonInfo.level;
    e.ranged=ranged;
    e.surround=shared;
    e.spent=f.survived;
    e.damage=damage;
    e.roll=simulated ? 99 : SRandom(0,99);
    if (!emit(e,r))
        return damage;
    if (r.spent && !simulated) {
        f.survived=true;
        if (f.officer.path==8 && e.hp<e.capacity/4)
            f.stack->residualDamage=e.capacity-e.capacity/4;
    }
    return r.damage;
}

int officerDamage(const army* attacker,const army* defender,int damage,bool ranged,bool simulated)
{
    if (!advancedClasses() || damage<=0 || !attacker || !defender || unsigned(defender->group)>1)
        return damage;
    OfficerBattle* source=identify(attacker);
    if (source && attacker->group!=defender->group) {
        OfficerStrikeResult r={0};
        if (strike(*source,defender,ranged,health(defender),damage,simulated,r))
            damage=addLife(damage,r.extra);
        for (int i=0; i<source->training.attacks; ++i)
            damage=addLife(damage,damage/(i+1));
    }
    StackEffect* a=slotEffect(attacker);
    StackEffect* d=slotEffect(defender);
    if (a && a->bloodlust) {
        damage=addLife(damage,a->bloodlust);
        if (!simulated)
            a->bloodlust=0;
    }
    if (d && d->block) {
        damage=max(0,damage-d->block);
        if (!simulated)
            d->block=0;
    }
    OfficerBattle& f=s_force[defender->group];
    if (!active(f) || !damage)
        return damage;
    if (f.stack==defender)
        return defend(f,attacker,damage,ranged,false,simulated);
    if (f.officer.path==23 && distance(defender,f.stack)<=2 && !defender->Is(creatureSiegeWeapon)) {
        int absorbed=min(damage,health(f.stack));
        int loss=defend(f,attacker,absorbed,ranged,true,simulated);
        if (!simulated && loss)
            f.stack->Damage(loss);
        damage-=absorbed;
    }
    return damage;
}

static void credit(OfficerBattle& f)
{
    if (f.credited>=4)
        return;
    ++f.credited;
    advanceOfficer(f.owner,localOfficer(f.owner) && gpCombatManager && !gpCombatManager->IsQuickCombat());
}

static void summonOfficerTroops(OfficerBattle& f,int unit,int count,int origin)
{
    combatManager& b=*gpCombatManager;
    int side=f.stack->group;
    if (count<=0 || !unitAvailable(unit) || b.numArmies[side]>=combatManager::MAX_COMBAT_ARMIES)
        return;
    int hex=summonPosition(b,origin,side,unit,4);
    if (combatManager::ValidHex(hex))
        b.AddArmy(ECombatSide(side),TCreatureType(unit),count,hex,creatureSummoned,0);
}

static void reward(hero* h,int resource,int amount)
{
    if (amount>0 && unsigned(h->playerOwner)<kNumPlayers) {
        long& stock=gpGame->player[h->playerOwner].resources[resource];
        stock=stock>INT_MAX-amount ? INT_MAX : stock+amount;
    }
}

void officerHit(army* source,army* target,bool ranged,int previousHp)
{
    OfficerBattle* officer=identify(source);
    if (!officer || !target || target->group==source->group || previousHp<=0 ||
        target->Is(creatureSiegeWeapon) || !gpCombatManager || unsigned(target->group)>1)
        return;
    OfficerBattle& f=*officer;
    int damage=previousHp-health(target);
    OfficerStrikeResult r={0};
    if (damage<1 || !strike(f,target,ranged,previousHp,damage,false,r))
        return;
    if (r.kill)
        credit(f);
    f.gold=min(1000000,f.gold+r.gold);
    f.experience=min(10000000,f.experience+r.experience);
    f.owner->mana=short(min(32767,f.owner->mana+r.mana));
    source->residualDamage=max(0,source->residualDamage-r.drain);
    int i;
    for (i=0; i<7; ++i)
        reward(f.owner,i,r.goods[i]);
    if (target->numTroops>0) {
        TCreatureTypeTraits& t=target->sMonInfo;
        if (r.charm && !target->Is(creatureImmuneToMindSpells))
            target->SetSpellInfluence(eSpellHypnotize,2,eMasteryAdvanced,f.owner);
        if (r.weaken) {
            t.attackSkill=max(0,t.attackSkill-r.weaken);
            t.defenseSkill=max(0,t.defenseSkill-r.weaken);
        }
        if (r.slow)
            t.speed=max(1,t.speed-r.slow);
    }
    combatManager& b=*gpCombatManager;
    int side=source->group,other=target->group;
    if (r.attackerBonus)
        for (i=0; i<b.numArmies[side]; ++i) {
            army& a=b.Armies[side][i];
            if (a.numTroops<1 || a.Is(creatureSiegeWeapon))
                continue;
            a.sMonInfo.attackSkill+=4;
            a.sMonInfo.defenseSkill+=4;
            ++a.sMonInfo.speed;
        }
    if (r.arrows || r.blast || r.surround) {
        int candidates[combatManager::MAX_COMBAT_ARMIES+1];
        int n=0;
        for (i=0; i<b.numArmies[other]; ++i) {
            army& a=b.Armies[other][i];
            if (&a==target || a.numTroops<1 || a.Is(creatureSiegeWeapon))
                continue;
            if (r.surround && distance(&a,source)<=1) {
                a.Damage(min(r.surround,health(&a)));
                if (a.numTroops<1) {
                    credit(f);
                    continue;
                }
            }
            if (r.blast && distance(&a,target)<=1 && (f.officer.path!=18 || a.Is(creatureAlive))) {
                a.Damage(min(r.blast,health(&a)));
                if (a.numTroops<1)
                    credit(f);
            }
            if (a.numTroops>0)
                candidates[n++]=i;
        }
        for (i=0; i<r.arrows && n; ++i) {
            int pick=SRandom(0,n-1);
            army& a=b.Armies[other][candidates[pick]];
            candidates[pick]=candidates[--n];
            a.Damage(min(damage,health(&a)));
            if (a.numTroops<1)
                credit(f);
        }
    }
    if (r.skeletons)
        summonOfficerTroops(f,eCreatureSkeleton,r.skeletons,source->gridIndex);
    if (r.count)
        summonOfficerTroops(f,r.raised,r.count,target->gridIndex);
}

// The spell calculations in spells.cpp also apply to other creature casts.
// Scope the override to this cast so the next hero keeps the normal formula.
static int s_spell=-1, s_quantity;
int officerQuantity(int spell,int raw)
{
    return spell==s_spell && s_quantity>0 ? s_quantity : raw;
}

bool officerCast(army& a,int hex,int id,int power)
{
    OfficerBattle* source=identify(&a);
    if (!source || !gpCombatManager || unsigned(id)>69)
        return false;
    OfficerBattle& f=*source;
    combatManager& b=*gpCombatManager;
    hero* h=f.owner;
    int side=a.group,other=1-side;
    army* target=combatManager::ValidHex(hex) ? b.cell[hex].get_army() : NULL;
    const BattleTrainingResult* field=fieldBonuses(h);
    OfficerSpell e={{0}};
    e.officer=f.officer;
    e.casting=id;
    e.hero=h->id;
    e.level=h->Level;
    e.sorcery=skillRank(h,eSecSkillSorcery);
    e.points=field ? field->strength : 0;
    e.critical=field ? field->spellCrit : 0;
    e.criticalDamage=field ? field->spellCritDamage : 100;
    e.tier=target ? target->sMonInfo.level : -1;
    e.mana=h->mana;
    e.power=power;
    e.roll=SRandom(0,99);
    OfficerSpellResult r={0};
    if (!emit(e,r))
        return false;
    int prior[combatManager::MAX_COMBAT_ARMIES+1]={0};
    int i;
    for (i=0; i<b.numArmies[other]; ++i)
        prior[i]=b.Armies[other][i].numTroops;
    h->mana=short(max(0,h->mana-r.mana));
    int oldSpell=s_spell,oldQuantity=s_quantity;
    s_spell=id;
    s_quantity=r.quantity;
    b.CastSpell(SpellID(id),id>=eSpellSummonFireElemental ? 0 : hex,
        combatManager::eCasterCreature,-1,eMasteryAdvanced,r.power);
    s_spell=oldSpell;
    s_quantity=oldQuantity;
    for (i=0; i<b.numArmies[other]; ++i)
        if (prior[i]>0 && b.Armies[other][i].numTroops<=0 && !b.Armies[other][i].Is(creatureSiegeWeapon))
            credit(f);
    if (target && target->numTroops>0 && target->group==side) {
        StackEffect* slot=slotEffect(target);
        if (slot && r.block)
            slot->block=r.block;
        if (slot && r.bloodlust)
            slot->bloodlust=r.bloodlust;
        if (r.resurrect && target->numTroops<target->origNumTroops)
            b.Resurrect(target,min(1000000,target->sMonInfo.hitPoints)*r.resurrect,false);
        if (r.haste) {
            target->CancelIndividualSpell(eSpellTailWind);
            target->sMonInfo.speed+=r.haste;
        }
    }
    if (r.summonedHP)
        for (i=0; i<b.numArmies[side]; ++i) {
            army& summoned=b.Armies[side][i];
            if (summoned.armyType!=eCreatureAirElemental || !summoned.Is(creatureSummoned))
                continue;
            TCreatureTypeTraits& t=summoned.sMonInfo;
            t.hitPoints=summoned.origHitPoints=r.summonedHP;
            t.damageLowBound=r.summonedDamage;
            t.damageHighBound=r.summonedDamage*3/2;
        }
    return true;
}
}
