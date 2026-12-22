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
#include "era_classes.h"
#include "era_career.h"
#include "era_engineering.h"
#include "era_field_training.h"
#include "era_machines.h"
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

static bool eligible(const hero* h)
{
    return advancedClasses() && h && unsigned(h->id)<kNumHeroes &&
        unsigned(h->hero_class)<kNumHeroClasses && unsigned(h->playerOwner)<kNumPlayers;
}

static int upgradeRank(const hero* h,int id)
{
    return min(3,max(0,careerValue(h->id,MachineUpgrades+id)));
}

void engineering(const hero* h,Engineering& plan)
{
    for (int i=0; i<24; ++i)
        plan.levels[i]=upgradeRank(h,i);
    plan.maintained=min(1000,max(0,careerValue(h->id,ServiceBonus)));
    plan.resisted=min(1000,max(0,careerValue(h->id,ResistanceBonus)));
}

static bool quote(hero* who,int page,int choice,bool promotion,ImprovementResult& result)
{
    if (!eligible(who) || unsigned(page)>=8 || choice < -1 || choice>=3)
        return false;
    Improvement e={{0}};
    adventurer(who,e.leader);
    engineering(who,e.plan);
    e.page=page;
    e.choice=choice;
    e.levelUp=promotion;
    int i;
    for (i=0; i<3; ++i)
        e.present[i]=machineAmount(who,i)>0;
    for (i=0; i<7; ++i)
        e.funds[i]=gpGame->player[who->playerOwner].resources[i];
    if (promotion)
        for (i=0; i<(e.leader.human ? 5 : 50); ++i)
            e.roll[i]=roll16();
    memset(&result,0,sizeof(result));
    return emit(e,result);
}

void improveMachines(hero* h)
{
    if (!eligible(h))
        return;
    if (gpGame->IsHuman(h->playerOwner)) {
        int n=0;
        const int awards[]={49,50,51,108};
        for (int j=0; j<4; ++j)
            n+=h->IsWieldingArtifact(TArtifact(awards[j]));
        if (n<2)
            return;
    } else if (h->Level<=5 || h->Level>50)
        return;
    ImprovementResult r;
    if (!quote(h,0,-1,true,r))
        return;
    for (int i=0; i<24; ++i)
        if (r.levels[i]>upgradeRank(h,i) && r.levels[i]<3)
            setCareerValue(h->id,MachineUpgrades+i,r.levels[i]);
    if (r.primary)
        h->AdjustPrimarySkill(r.primary-1,1);
    if (*r.prompt && gpGame->IsLocalHuman(h->playerOwner))
        NormalDialog(r.prompt,NORMAL_DIALOG_DEFAULT,-1,-1,-1,0,-1,0,-1,0,-1,0);
}

static void show(const char* body)
{
    if (*body)
        NormalDialog(body,NORMAL_DIALOG_DEFAULT,-1,-1,-1,0,-1,0,-1,0,-1,0);
}

bool buyImprovement(hero* h,int page,int choice,bool ask)
{
    ImprovementResult r;
    if (unsigned(choice)>=3 || !quote(h,page,choice,false,r))
        return false;
    if (!r.buy) {
        if (ask)
            show(r.prompt);
        return false;
    }
    int id=3*page+choice;
    if (r.levels[id]!=upgradeRank(h,id)+1)
        return false;
    if (ask) {
        NormalDialog(r.prompt,NORMAL_DIALOG_YESNO,-1,-1,-1,0,-1,0,-1,0,-1,0);
        if (gpWindowManager->dialogReturn!=DIALOG_RETURN_ACCEPT)
            return false;
    }
    playerData& p=gpGame->player[h->playerOwner];
    int i;
    for (i=0; i<7; ++i)
        if (r.cost[i]>p.resources[i])
            return false;
    for (i=0; i<7; ++i)
        p.resources[i]-=r.cost[i];
    setCareerValue(h->id,MachineUpgrades+id,r.levels[id]);
    return true;
}

bool workshopMenu(town& city,bool enchantment)
{
    if (!advancedClasses() || unsigned(city.occupyingHero)>=kNumHeroes)
        return false;
    hero* who=gpGame->GetHero(city.occupyingHero);
    if (!eligible(who) || !gpGame->IsLocalHuman(who->playerOwner))
        return false;
    const char* tabs[]={"Ballista","Ammo Cart","First Aid Tent","All machines"};
    for (;;) {
        int page=choose(enchantment ? "War machine enchantments" : "War machine upgrades",tabs,4);
        if (page<0)
            return true;
        if (enchantment)
            page+=4;
        for (;;) {
            ImprovementResult r;
            if (!quote(who,page,-1,false,r))
                return false;
            const char* choices[]={r.name[0],r.name[1],r.name[2]};
            const char* help[]={r.help[0],r.help[1],r.help[2]};
            int selection=chooseDetails(r.title,choices,3,help);
            if (selection<0)
                break;
            buyImprovement(who,page,selection,true);
        }
    }
}

bool workshopInfo(hero* h,int machine)
{
    if (!eligible(h) || unsigned(machine)>3 || (machine<3 && !machineAmount(h,machine)))
        return false;
    ImprovementResult upgrades, enchantments;
    if (!quote(h,machine,-1,false,upgrades) || !quote(h,machine+4,-1,false,enchantments))
        return false;
    const char* choices[7];
    const char* help[7];
    for (int i=0; i<3; ++i) {
        choices[i]=upgrades.name[i];
        help[i]=upgrades.help[i];
        choices[3+i]=enchantments.name[i];
        help[3+i]=enchantments.help[i];
    }
    choices[6]="All machines";
    help[6]="Shared upgrades and enchantments";
    int n=chooseDetails(upgrades.title,choices,machine==3 ? 6 : 7,help);
    if (n==6)
        workshopInfo(h,3);
    else if (n>=0)
        show(help[n]);
    return true;
}

int supplyDistance(const hero* h)
{
    if (!eligible(h) || !machineAmount(h,1))
        return 0;
    MachineTravel e={upgradeRank(h,3)};
    MachineTravelResult r={0};
    return e.supply && emit(e,r) ? r.movement : 0;
}

bool flexibleDeployment(const hero* h)
{
    return eligible(h) && upgradeRank(h,11)>0;
}

int spareMachine(const hero* h,int amount)
{
    return amount && eligible(h) && gpCombatManager && gpCombatManager->IsSurrounded &&
        upgradeRank(h,11)==3 ? amount+1 : amount;
}

static void gain(hero* h,int kind,int amount)
{
    if (amount>0) {
        long& stock=gpGame->player[h->playerOwner].resources[kind];
        stock=stock>INT_MAX-amount ? INT_MAX : stock+amount;
    }
}

void serviceEquipment(hero* h,int lost,bool attack)
{
    if (!eligible(h) || !handles(onEquipmentCare))
        return;
    EquipmentCare e={{{0}}};
    adventurer(h,e.leader);
    engineering(h,e.plan);
    e.lost=lost&15;
    e.attack=attack;
    e.won=1;
    e.day=gpGame->get_current_turn();
    int i;
    for (i=0; i<7; ++i) {
        e.troops[i].unit=h->heroArmy.armies[i];
        e.troops[i].count=max(0,h->heroArmy.numTroops[i]);
    }
    for (i=0; i<12; ++i)
        e.roll[i]=roll16();
    EquipmentCareResult r={0};
    r.unit=r.artifact=-1;
    if (!emit(e,r) || (r.restore&~e.lost))
        return;
    for (i=0; i<3; ++i)
        if (r.restore&(1<<i))
            h->equip_artifact(TArtifact(eArtifactBallista+i),TArtifactSlot(eArtifactSlotWarMachine1+i));
    if (r.improved)
        setCareerValue(h->id,ServiceBonus,min(1000,e.plan.maintained+r.improved));
    h->currMobility=max(0,h->currMobility-r.cost);
    if (r.mana && h->mana<(r.overflow ? 999 : h->GetMaxMana()))
        h->mana=short(min(32767,min(r.overflow ? 999 : h->GetMaxMana(),h->mana+r.mana)));
    for (i=0; i<7; ++i)
        gain(h,i,r.goods[i]);
    if (r.unit>=0 && r.count>0 && unitAvailable(r.unit))
        h->heroArmy.Add(TCreatureType(r.unit),r.count,-1);
    if (r.artifact>=0 && r.artifact<kNumArtifacts && !gpGame->reservedArtifactInfo[r.artifact] && !akArtifactTraits[r.artifact].m_disabled)
        h->GiveArtifact(type_artifact(TArtifact(r.artifact)),false,false);
    if (r.text[0] && gpGame->IsLocalHuman(h->playerOwner))
        show(r.text);
    if (r.experience)
        h->GiveExperience(r.experience,true,false);
}

static bool machineType(int type)
{
    return type>=eCreatureCatapult && type<=eCreatureAmmoCart;
}

struct FieldTools {
    int hitCount, burn, type;
    bool acted;
};
static FieldTools s_tools[2][combatManager::MAX_COMBAT_ARMIES+1];
static int s_shots[2];

void startEquipment(combatManager& battle)
{
    memset(s_tools,0,sizeof(s_tools));
    memset(s_shots,0,sizeof(s_shots));
}

static FieldTools* tools(const army* a)
{
    if (!a || unsigned(a->group)>1 || unsigned(a->index)>combatManager::MAX_COMBAT_ARMIES)
        return NULL;
    FieldTools& t=s_tools[a->group][a->index];
    if (t.type!=a->armyType) {
        memset(&t,0,sizeof(t));
        t.type=a->armyType;
    }
    return &t;
}

static int totalHealth(const army& a)
{
    if (a.numTroops<1 || a.sMonInfo.hitPoints<1)
        return 0;
    __int64 hp=__int64(a.numTroops)*a.sMonInfo.hitPoints-a.residualDamage;
    return hp>INT_MAX ? INT_MAX : max(0,int(hp));
}

static int scaled(int n,int percent)
{
    if (percent<=0 || n<=0)
        return 0;
    __int64 v=__int64(n)*percent/100;
    return v>=INT_MAX ? INT_MAX : int(v);
}

static int key(const hero* h,const army& a)
{
    return (h->id*kNumCreatureAndSiegeWeaponTypes+a.armyType)*5;
}

static void shield(army& a,int spell,int duration)
{
    if (!a.get_spell_time(SpellID(spell)))
        a.SetSpellInfluence(spell,duration,eMasteryExpert,NULL);
}

void prepareEquipment(army& a,hero* h,const EngineeringEffects& effect,bool machine)
{
    TCreatureTypeTraits& t=a.sMonInfo;
    if (machine) {
        if (!machineType(a.armyType))
            return;
        t.defenseSkill+=effect.defense;
        t.attackSkill+=effect.attack;
        t.hitPoints=max(1,scaled(t.hitPoints+effect.fortified,effect.efficiency));
        for (int i=0; i<3; ++i)
            if (effect.shield[i])
                shield(a,eSpellShield+i,99);
    } else {
        if (effect.protectArmy) {
            shield(a,eSpellShield,1);
            shield(a,eSpellAirShield,1);
        }
        if (effect.auraBonus) {
            ++t.speed;
            ++t.damageLowBound;
            ++t.damageHighBound;
        }
        if (upgradeRank(h,8)==3) {
            int id=key(h,a);
            int improvements[5];
            for (int j=0; j<5; ++j)
                improvements[j]=min(1000,max(0,read(TreatedUnit,id+j)));
            t.attackSkill+=improvements[0];
            t.defenseSkill+=improvements[1];
            t.hitPoints+=improvements[2];
            t.damageLowBound+=improvements[3];
            t.damageHighBound+=improvements[3];
            t.speed+=improvements[4];
        }
    }
}

int machinePower(const army* a,int damage)
{
    if (!advancedClasses() || !a || damage<1 ||
        (a->armyType!=eCreatureBallista && a->armyType!=eCreatureArrowTower))
        return damage;
    const BattleTrainingResult* field=fieldBonuses(a->get_controller());
    return field && field->machines.efficiency ? scaled(damage,field->machines.efficiency) : damage;
}

void equipmentRound(combatManager& b)
{
    if (!advancedClasses() || b.InPlacementPhase)
        return;
    for (int side=0; side<2; ++side) {
        s_shots[side]=0;
        for (int i=0; i<b.numArmies[side]; ++i) {
            army& a=b.Armies[side][i];
            FieldTools* t=tools(&a);
            if (!t)
                continue;
            t->acted=false;
            t->hitCount=0;
            if (t->burn && a.numTroops>0)
                a.Damage(min(t->burn,totalHealth(a)));
            t->burn=0;
        }
    }
}

void equipmentTurn(combatManager& b,army* a)
{
    if (!advancedClasses() || !a || a->numTroops<=0 || !machineType(a->armyType) ||
        !a->Is(creatureDone) || b.InPlacementPhase)
        return;
    FieldTools* slot=tools(a);
    const BattleTrainingResult* stats=fieldBonuses(a->get_controller());
    if (!slot || slot->acted || !stats)
        return;
    const EngineeringEffects& effect=stats->machines;
    if ((effect.extraTurn && b.turn_number==1) ||
        (a->armyType==eCreatureFirstAidTent && effect.doubleTent) ||
        (a->armyType==eCreatureBallista && effect.morale && SRandom(1,100)<=effect.morale)) {
        slot->acted=true;
        a->sMonInfo.attributes&=~(creatureDone|creatureWaiting);
    }
}

int machineProtection(const army* target,int damage,bool apply)
{
    if (!target || damage<=0 || !advancedClasses() || !machineType(target->armyType))
        return damage;
    hero* h=target->get_controller();
    const BattleTrainingResult* r=fieldBonuses(h);
    if (!r || !r->machines.immunity)
        return damage;
    if (apply && r->machines.gains && damage>totalHealth(*target)) {
        int n=careerValue(h->id,ResistanceBonus);
        if (n<h->Level)
            setCareerValue(h->id,ResistanceBonus,n+1);
    }
    return scaled(damage,100-r->machines.immunity);
}

bool machineWard(const army* target)
{
    if (!advancedClasses() || !target || !gpCombatManager || unsigned(target->group)>1 ||
        machineType(target->armyType) || !combatManager::ValidHex(target->gridIndex))
        return false;
    const BattleTrainingResult* stats=fieldBonuses(target->get_controller());
    if (!stats || !stats->machines.aura)
        return false;
    int side=target->group,chance=0;
    for (int i=0; i<gpCombatManager->numArmies[side]; ++i) {
        army& a=gpCombatManager->Armies[side][i];
        if (a.numTroops>0 && machineType(a.armyType) && combatManager::ValidHex(a.gridIndex) &&
            combatManager::get_distance(target->gridIndex,a.gridIndex)<=1)
            chance+=stats->machines.aura;
    }
    return chance>0 && SRandom(1,100)<=chance;
}

void machineImpact(army* a,army* target,bool ranged,int previous)
{
    if (!advancedClasses() || !a || !target || !gpCombatManager || previous<=0 ||
        unsigned(a->group)>1 || unsigned(target->group)>1 || a->group==target->group)
        return;
    int hit=previous-totalHealth(*target);
    if (hit<=0)
        return;
    hero* owner=target->get_controller();
    hero* source=a->get_controller();
    if (machineType(target->armyType) && eligible(owner) && upgradeRank(owner,15) &&
        a->numTroops>0 && target->numTroops<=0) {
        MachineImpact e={{{0}}};
        MachineImpactResult r={0};
        engineering(owner,e.plan);
        e.type=target->armyType;
        e.opponent=a->armyType;
        e.hp=previous;
        e.enemyHP=totalHealth(*a);
        e.damage=hit;
        e.resistance=source ? skillRank(source,eSecSkillMagicResistance) : 0;
        r.spell=-1;
        if (emit(e,r) && r.shock)
            a->Damage(min(e.enemyHP,r.shock));
    }
    if (!ranged || !eligible(source) || (a->armyType!=eCreatureBallista &&
        (!machineAmount(source,1) || !upgradeRank(source,17))))
        return;
    FieldTools* t=tools(target);
    if (!t)
        return;
    MachineImpact e={{{0}}};
    MachineImpactResult r={0};
    engineering(source,e.plan);
    if (!machineAmount(source,1))
        e.plan.levels[17]=0;
    e.attacker=e.shooting=1;
    e.type=a->armyType;
    e.opponent=target->armyType;
    e.damage=hit;
    e.hp=totalHealth(*a);
    e.enemyHP=previous;
    e.unitHP=target->sMonInfo.hitPoints;
    e.hits=t->hitCount;
    e.power=source->GetPrimarySkill(ePriSkillPower);
    e.level=source->Level;
    int i;
    for (i=0; i<6; ++i)
        e.roll[i]=SRandom(0,99);
    r.spell=-1;
    if (!emit(e,r))
        return;
    int radius=1;
    if (a->armyType==eCreatureBallista && s_shots[a->group]++==0 && e.plan.levels[12]==3)
        radius=2;
    if (r.blast && combatManager::ValidHex(target->gridIndex)) {
        combatManager& b=*gpCombatManager;
        for (i=0; i<b.numArmies[target->group]; ++i) {
            army& other=b.Armies[target->group][i];
            if (&other!=target && other.numTroops>0 && combatManager::ValidHex(other.gridIndex) &&
                combatManager::get_distance(target->gridIndex,other.gridIndex)<=radius)
                other.Damage(min(r.blast,totalHealth(other)));
        }
    }
    if (target->numTroops<=0)
        return;
    TCreatureTypeTraits& trait=target->sMonInfo;
    if (r.weaken) {
        t->hitCount=min(1000,t->hitCount+1);
        trait.attackSkill=max(0,trait.attackSkill-r.weaken);
        trait.defenseSkill=max(0,trait.defenseSkill-r.weaken);
        trait.speed=max(1,trait.speed-r.slow);
        if (r.health) {
            target->origHitPoints=trait.hitPoints=max(1,trait.hitPoints-r.health);
            target->residualDamage=min(target->residualDamage,trait.hitPoints-1);
        }
    }
    if (r.burn && !target->Is(creatureImmuneToFireSpells))
        t->burn=r.burn>INT_MAX-t->burn ? INT_MAX : t->burn+r.burn;
    if (r.extra) {
        int amount=gpCombatManager->ModifySpellDamage(r.extra,r.spell>=0 ? r.spell : eSpellMagicBolt,
                                                   NULL,owner,target,false);
        if (amount>0)
            target->Damage(min(amount,totalHealth(*target)));
    }
}

void treatment(army* target,hero* h,int restored)
{
    if (!eligible(h) || !target || !restored || !unitAvailable(target->armyType) ||
        (target->armyType>=174 && target->armyType<=191))
        return;
    Treatment e={{{0}}};
    engineering(h,e.plan);
    e.amount=restored;
    e.hp=target->sMonInfo.hitPoints;
    e.total=target->numTroops;
    e.limit=target->origNumTroops;
    e.tier=target->sMonInfo.level;
    for (int i=0; i<3; ++i)
        e.rolls[i]=SRandom(0,99);
    TreatmentResult r={0};
    r.improve=-1;
    if (!emit(e,r))
        return;
    gain(h,GOLD,r.reward);
    if (r.improve>=0) {
        int index=key(h,*target)+r.improve;
        store(TreatedUnit,index,min(1000,max(0,read(TreatedUnit,index))+1));
    }
    int herbs=e.plan.levels[18];
    if (herbs>0) {
        int bonus=herbs==3 ? 5 : herbs==2 ? 3 : 1;
        target->sMonInfo.attackSkill+=bonus;
        target->sMonInfo.defenseSkill+=bonus;
        if (herbs==3) {
            ++target->sMonInfo.speed;
            target->sMonInfo.hitPoints+=2;
        }
    }
    if (r.extra && e.hp>0 && e.hp<=1000000 && r.extra<=(INT_MAX-100)/e.hp &&
        target->numTroops<INT_MAX-r.extra && tentBudget(h)>0) {
        int spend=trainedHealing(h,100+e.hp*r.extra);
        if (spend>100)
            target->numTroops+=min(r.extra,(spend-100)/e.hp);
    }
}
}
