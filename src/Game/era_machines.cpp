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
#include "era_engineering.h"
#include "era_field_training.h"
#include "era_creatures.h"
#include "army.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "spelldefs.h"
#include "era_machines.h"
#include "era_commanders.h"
#include "era_bank.h"
#include "era_balance.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {

enum { ordinary, upgrade, field, multiple };
enum { ballista, cart, tent, catapult };
static MachineRulesResult s_rules;
static const int s_type[] = {eCreatureBallista,eCreatureAmmoCart,eCreatureFirstAidTent,eCreatureCatapult};
extern TCreatureTypeTraits (&creatureTable)[kNumCreatureAndSiegeWeaponTypes];

struct Machine {
    const army* stack;
    MachineStackResult stats;
    int start;
};
static Machine s_deployed[2][4];
static int s_mana[2];

void resetMachines()
{
    memset(&s_rules,0,sizeof(s_rules));
    memset(s_deployed,0,sizeof(s_deployed));
}

void configureMachines()
{
    resetMachines();
    if (!handles(onMachineRules))
        return;
    MachineRules e = {unitAvailable(eCreatureGhost)};
    if (!emit(e,s_rules))
        return;
    for (int i=0; i<3; ++i)
        if (s_rules.prices[i]>0)
            creatureTable[s_type[i]].cost[GOLD] = s_rules.prices[i];
}

static int machineIndex(int type)
{
    for (int i=0; i<4; ++i)
        if (s_type[i]==type)
            return i;
    return -1;
}

static bool equipped(const hero* h, int index)
{
    return h && unsigned(h->id)<kNumHeroes && unsigned(index)<3 &&
           h->get_artifact(TArtifactSlot(eArtifactSlotWarMachine1+index)).type==eArtifactBallista+index;
}

// The physical artifact is the first machine or first upgrade level.
// Only the excess travels in the scenario extension.
int machineAmount(const hero* h, int index)
{
    if (!equipped(h,index))
        return 0;
    int extra = read(MachineLevel,3*h->id+index);
    return 1+(unsigned(extra)<1000 ? extra : 0);
}

static bool setAmount(hero* h, int index, int count)
{
    if (!h || unsigned(h->id)>=kNumHeroes || unsigned(index)>=3 || unsigned(count)>1000)
        return false;
    TArtifactSlot slot = TArtifactSlot(eArtifactSlotWarMachine1+index);
    if (!count) {
        if (equipped(h,index))
            h->remove_artifact(slot);
        store(MachineDisabled,3*h->id+index,0);
    } else if (!equipped(h,index) && (h->get_artifact(slot).type!=eArtifactNone ||
                   !h->equip_artifact(TArtifact(eArtifactBallista+index),slot)))
        return false;
    store(MachineLevel,3*h->id+index,count ? count-1 : 0);
    return true;
}

bool collectExtraMachine(hero* h, int artifact)
{
    int index = artifact-eArtifactBallista;
    if (s_rules.mode!=multiple || !equipped(h,index))
        return false;
    return setAmount(h,index,machineAmount(h,index)+1);
}

bool splitMachine(hero* src, hero* dest, int index, int count)
{
    if (s_rules.mode!=multiple || !src || !dest || src==dest || src->playerOwner!=dest->playerOwner ||
        unsigned(src->playerOwner)>=8 || count<=0)
        return false;
    int owned = machineAmount(src,index);
    int held = machineAmount(dest,index);
    return count<=owned && count<=1000-held && setAmount(dest,index,held+count) &&
           setAmount(src,index,owned-count);
}

void shareMachines(hero* left, hero* right, bool human)
{
    if (s_rules.mode!=multiple || human || !left || !right || left->playerOwner!=right->playerOwner)
        return;
    double strength = 0;
    int i;
    for (i=0; i<7; ++i)
        strength += double(left->heroArmy.numTroops[i])-right->heroArmy.numTroops[i];
    hero* src = strength>0 ? right : left;
    hero* dst = strength>0 ? left : right;
    for (i=0; i<3; ++i)
        splitMachine(src,dst,i,machineAmount(src,i));
}

static void message(const char* body, int unit)
{
    NormalDialog(body,NORMAL_DIALOG_DEFAULT,-1,-1,RES_MONSTER,unit,-1,0,-1,0,-1,0);
}

bool machineSlot(hero* h, int slot, bool right, hero* other)
{
    int index = slot-eArtifactSlotWarMachine1;
    if (right && workshopInfo(h,index))
        return true;
    if ((s_rules.mode!=upgrade && s_rules.mode!=multiple) || unsigned(index)>=3)
        return false;
    int n = machineAmount(h,index);
    if (!n)
        return false;
    char body[360];
    const TCreatureTypeTraits& t = creatureTable[s_type[index]];
    int key = 3*h->id+index;
    if (s_rules.mode==upgrade) {
        bool off = read(MachineDisabled,key)!=0;
        sprintf(body,"{%s, level %d}\n\n%s",t.m_name,n,
                right ? (off ? "Disabled for battle." : "Ready for battle.") :
                (off ? "Deploy in future battles?" : "Leave this machine out of future battles?"));
        if (!right) {
            NormalDialog(body,NORMAL_DIALOG_YESNO,-1,-1,RES_MONSTER,s_type[index],-1,0,-1,0,-1,0);
            if (gpWindowManager->dialogReturn==DIALOG_RETURN_ACCEPT)
                store(MachineDisabled,key,!off);
            return true;
        }
    } else {
        sprintf(body,"{%s}\n\n%.32s has %d.",t.m_name,h->name,n);
        if (!right && other && h->playerOwner==other->playerOwner) {
            int move = boundedInput(t.m_name,"How many machines should change hands?",0,n);
            if (move>0)
                splitMachine(h,other,index,move);
            return true;
        }
        if (!right)
            return false;
    }
    message(body,s_type[index]);
    return true;
}

static const int s_workshop[] = {ballista,tent,cart,cart,tent,ballista,cart,tent,ballista};

static bool offer(hero* h, int index, town* city, int key, bool ai, bool built)
{
    if (!h || unsigned(h->playerOwner)>=8 || unsigned(index)>=3)
        return false;
    int day = gpGame->get_current_turn();
    int week = (day-1)/7+1;
    long& gold = gpGame->player[h->playerOwner].resources[GOLD];
    const TCreatureTypeTraits& unit = creatureTable[s_type[index]];
    int n = machineAmount(h,index);
    int used = city && read(WorkshopDay,city->id)==day ? read(WorkshopCount,city->id) : 0;
    int stock = read(MachineStock,key);
    int age = week-read(MachineWeek,key);
    Workshop e = {index,!city,unit.cost[GOLD],stock,age,built,h->Level,n,used,gold,ai,day};
    WorkshopResult r = {0};
    if (!emit(e,r))
        return false;
    if (!r.upgrade) {
        store(MachineStock,key,r.stock);
        store(MachineWeek,key,week);
    }
    if (!r.maximum) {
        if (!ai && r.note[0])
            message(r.note,s_type[index]);
        return false;
    }
    int number = r.autoBuy;
    if (!ai) {
        char body[350];
        if (r.upgrade) {
            sprintf(body,"Upgrade %s to level %d for %d gold?\n\n%d of 3 upgrades used today.",
                    unit.m_name,n+1,r.cost,used);
            NormalDialog(body,NORMAL_DIALOG_YESNO,-1,-1,RES_MONSTER,s_type[index],GOLD,-r.cost,-1,0,-1,0);
            number = gpWindowManager->dialogReturn==DIALOG_RETURN_ACCEPT;
        } else {
            sprintf(body,"%d available at %d gold each. You have %d.",r.stock,r.cost,n);
            number = boundedInput(unit.m_name,body,0,r.maximum);
        }
    }
    if (number<=0 || number>r.maximum || (!r.upgrade && number>r.stock) ||
        (r.cost>0 && number>gold/r.cost) || !setAmount(h,index,n+number))
        return false;
    gold -= r.cost*number;
    if (r.upgrade && city) {
        store(WorkshopDay,city->id,day);
        store(WorkshopCount,city->id,used+number);
    } else
        store(MachineStock,key,r.stock-number);
    return true;
}

bool blacksmith(town* site, hero* h, int creature, bool ai)
{
    if ((s_rules.mode!=upgrade && s_rules.mode!=multiple) || !site || !h ||
        unsigned(site->townType)>=9 || site->playerOwner!=h->playerOwner)
        return false;
    int index = machineIndex(creature);
    if (unsigned(index)>=3)
        return false;
    if (s_rules.mode==upgrade && !equipped(h,index)) {
        setAmount(h,index,0);
        return false;
    }
    int key = 2*site->id+(s_workshop[site->townType]!=index);
    do {
        if (!offer(h,index,site,key,ai,true))
            break;
    } while (s_rules.mode==upgrade && read(WorkshopCount,site->id)<3 && machineAmount(h,index)<h->Level);
    return true;
}

bool factory(hero* h, const type_point& point, bool human)
{
    if (s_rules.mode!=multiple)
        return false;
    int base = 1000+tile(point)*3;
    if (!human) {
        const int order[] = {tent,ballista,cart};
        for (int i=0; i<3; ++i)
            offer(h,order[i],NULL,base+order[i],true,true);
        return true;
    }
    const char* choices[3];
    for (int i=0; i<3; ++i)
        choices[i]=creatureTable[s_type[i]].m_plural_name;
    while (true) {
        int selected = choose("War Machine Factory",choices,3);
        if (unsigned(selected)>=3 || !offer(h,selected,NULL,base+selected,false,true))
            break;
    }
    return true;
}

void machineDay(int owner)
{
    if ((s_rules.mode!=upgrade && s_rules.mode!=multiple) || unsigned(owner)>=8)
        return;
    int day = gpGame->get_current_turn();
    bool ai = !gpGame->player[owner].IsHuman() && (s_rules.mode==upgrade || day%3==0);
    for (int i=0; i<gpGame->townPool.size(); ++i) {
        town& city = gpGame->townPool[i];
        if (city.playerOwner!=owner || unsigned(city.townType)>=9)
            continue;
        for (int j=0; j<1+(city.townType==eTownStronghold); ++j) {
            int key = 2*city.id+j;
            bool built = city.HasBuilding(j ? 22 : BLACKSMITH_ID,true) && city.HasBuilding(HALL_VILLAGE_ID,true);
            int index = j ? ballista : s_workshop[city.townType];
            if (s_rules.mode==multiple && day%7==1) {
                int week = (day-1)/7+1;
                Workshop e = {index,false,0,read(MachineStock,key),week-read(MachineWeek,key),built};
                WorkshopResult r = {0};
                if (emit(e,r)) {
                    store(MachineWeek,key,week);
                    store(MachineStock,key,r.stock);
                }
            }
            if (!ai || !built)
                continue;
            int id = city.occupyingHero>=0 ? city.occupyingHero : city.garrisonHero;
            if (unsigned(id)<kNumHeroes)
                blacksmith(&city,gpGame->GetHero(THeroID(id)),s_type[index],true);
            if (s_rules.mode==upgrade && id!=city.garrisonHero && unsigned(city.garrisonHero)<kNumHeroes)
                blacksmith(&city,gpGame->GetHero(city.garrisonHero),s_type[index],true);
        }
    }
}

int cartRefund(hero* h, int step)
{
    if (!s_rules.cartMovement || step<=0 || !equipped(h,cart) ||
        gpGame->get_cell(h->get_location())->GroundSet==eTerrainWater)
        return 0;
    return s_rules.cartMovement<step ? s_rules.cartMovement : step;
}

void machineStart(combatManager& battle)
{
    memset(s_deployed,0,sizeof(s_deployed));
    for (int i=0; i<2; ++i) {
        hero* h = battle.Heroes[i];
        s_mana[i] = h ? h->mana : 0;
        if (s_rules.mode==upgrade && h && s_mana[i]>h->GetMaxMana())
            s_mana[i] = h->GetMaxMana();
    }
}

int deployMachine(army& a, hero* h, int type, int base, int side, int index, int hex)
{
    int which = machineIndex(type);
    if (!h || which<0 || unsigned(side)>=2)
        return 0;
    Machine& m = s_deployed[side][which];
    MachineStackResult& r = m.stats;
    memset(&m,0,sizeof(m));
    r.count = base;
    r.damagePercent = 100;
    if (s_rules.mode) {
        if (which<catapult && s_rules.mode==upgrade && read(MachineDisabled,3*h->id+which))
            return 0;
        int owned = machineAmount(h,which);
        Commander officer;
        if ((which==tent || which==ballista) && commanderState(h,officer) && officer.status==1 &&
            officer.faction==(which==tent ? eTownRampart : eTownStronghold)) {
            int extra = 1+officer.level/10;
            if (s_rules.extraLimit && extra>s_rules.extraLimit)
                extra = s_rules.extraLimit;
            r.count += extra;
        }
        int skill = which==catapult ? eSecSkillSiegeBallistics :
                    which==ballista ? eSecSkillBattlefieldBallistics : eSecSkillFirstAid;
        MachineStack e = {which,h->Level,h->GetPrimarySkill(ePriSkillAttack),
            h->GetPrimarySkill(ePriSkillDefense),h->SSLevel[skill],r.count,owned ? owned : 1,
            handles(onBattleExperience) && factionPolicy().enhanced};
        if (!emit(e,r))
            r.count = base;
        m.start = owned;
    }
    if (r.count<=0)
        return 0;
    r.count=spareMachine(h,r.count);
    a.Init(TCreatureType(type),r.count,h,ECombatSide(side),index,hex,-1);
    m.stack = &a;
    if (r.health)
        a.sMonInfo.hitPoints = a.origHitPoints = r.health;
    if (which==catapult) {
        a.sMonInfo.attributes |= creatureShootingArmy;
        a.sMonInfo.numShots = r.shots;
        a.sMonInfo.attackSkill = 10;
        a.sMonInfo.defenseSkill = 10;
        a.sMonInfo.damageLowBound = r.low;
        a.sMonInfo.damageHighBound = r.high;
    }
    a.LoadResources();
    return 1;
}

static const MachineStackResult* stats(const army* a)
{
    if (!s_rules.mode || !a || unsigned(a->group)>=2)
        return NULL;
    int which = machineIndex(a->armyType);
    if (which<0)
        return NULL;
    const Machine& m = s_deployed[a->group][which];
    return m.stack==a ? &m.stats : NULL;
}

bool fieldCatapult(const army* a)
{
    return a && a->armyType==eCreatureCatapult && stats(a)!=NULL;
}

int machineArmor(const army* a, int defense)
{
    const MachineStackResult* r = stats(a);
    return r ? defense-int(double(defense)*r->penetration/100) : defense;
}

bool longShot(const army* a)
{
    const MachineStackResult* r = stats(a);
    return r && r->noRange;
}

int machineDamage(const army* a, int damage)
{
    const MachineStackResult* r = stats(a);
    if (!r || r->damagePercent<=100 || damage<1)
        return damage;
    double amount = double(damage)*r->damagePercent/100;
    return amount>=INT_MAX ? INT_MAX : int(amount);
}

void machineShot(army* a, army* target)
{
    const MachineStackResult* r = stats(a);
    if (!r || !target || target->numTroops<=0 || a->numTroops<=0)
        return;
    if (r->speedLoss && target->sMonInfo.speed>1) {
        int speed = target->sMonInfo.speed-r->speedLoss;
        target->sMonInfo.speed = speed<1 ? 1 : speed;
    }
    if (r->crit && target->numTroops>1 && SRandom(0,99)<r->crit)
        --target->numTroops;
    if (r->fireball && a->get_controller() && gpCombatManager->ValidHex(target->gridIndex) &&
            gpCombatManager->ValidSpellTargetArmy(eSpellSpontaneousCombustion,a->group,target,true,
                                                  combatManager::eCasterCreature)) {
        TSkillMastery rank = a->get_controller()->get_secondary_skill(eSecSkillSiegeBallistics);
        gpCombatManager->CastSpell(eSpellSpontaneousCombustion,target->gridIndex,
                                   combatManager::eCasterCreature,-1,rank,3);
    }
}

void machineRound(combatManager& battle)
{
    if (!s_rules.mode || battle.turn_number<1 || battle.InPlacementPhase)
        return;
    for (int i=0; i<2; ++i) {
        hero* h = battle.Heroes[i];
        const Machine& m = s_deployed[i][cart];
        if (!h || !m.stack || m.stack->numTroops<=0 || h->mana>=s_mana[i])
            continue;
        int mana = h->mana+(s_rules.mode==multiple ? m.stack->numTroops : m.stats.mana);
        h->mana = short(mana<s_mana[i] ? mana : s_mana[i]);
    }
}

void collectMachines(combatManager& b)
{
    for (int side=0; side<2; ++side)
        for (int i=0; i<3; ++i) {
            Machine& m = s_deployed[side][i];
            hero* h = b.Heroes[side];
            if (!h || !m.start || !m.stack)
                continue;
            if (s_rules.mode==upgrade && m.stack->numTroops<1)
                store(MachineLevel,3*h->id+i,0);
            if (s_rules.mode!=multiple)
                continue;
            int left = m.stack->numTroops;
            if (left>m.start)
                left = m.start;
            if (b.SideRetreated[side] && left>1)
                left = 1;
            setAmount(h,i,left>0 ? left : 0);
        }
    memset(s_deployed,0,sizeof(s_deployed));
}

int tentLoss(const army* target)
{
    int pool=gpCombatManager && unsigned(target->group)<2 ? tentBudget(target->get_controller()) : -1;
    if (!pool)
        return 0;
    if ((!s_rules.mode && pool<0) || target->numTroops>=target->origNumTroops)
        return target->residualDamage;
    double total = double(target->origNumTroops-target->numTroops)*target->sMonInfo.hitPoints+
                   target->residualDamage;
    return total>=INT_MAX ? INT_MAX : int(total);
}

// Heal the last wound and then rebuild whole creatures. The last member
// is represented by missing health, so 101 out of 200 HP means two
// members with a wound of 99 when one creature has 100 HP.
int healTroops(army* target, hero* healer, int count)
{
    if (!target || !healer || count<=0 || target->numTroops<1 ||
        target->sMonInfo.hitPoints<1 || target->Is(creatureSiegeWeapon) || unsigned(healer->id)>=kNumHeroes)
        return -1;
    int loss = tentLoss(target);
    int power = trainedHealing(healer,loss);
    if (power<0) {
        if (!s_rules.mode)
            return -1;
        const THeroSpecificAbility& a = akHeroSpecificAbilities[healer->id];
        int owned = machineAmount(healer,tent);
        TentPower e = {healer->Level,healer->SSLevel[eSecSkillFirstAid],
            a.m_type==eHeroAbilitySecondarySkill && a.m_skill==eSecSkillFirstAid,
            healer->GetPrimarySkill(ePriSkillDefense),count,owned ? owned : 1};
        TentPowerResult r = {0,0,0,1};
        if (!emit(e,r) || r.rolls<=0 || r.low>r.high || r.step<1)
            return -1;
        power = 0;
        int rolls = (r.high-r.low)/r.step;
        for (int i=0; i<r.rolls && power<loss; ++i) {
            int part = r.low+(rolls ? SRandom(0,rolls)*r.step : 0);
            power += part>loss-power ? loss-power : part;
        }
    }
    int gained = power-target->residualDamage;
    if (gained>0) {
        int hp = target->sMonInfo.hitPoints;
        target->numTroops += 1+(gained-1)/hp;
        target->residualDamage = hp-1-(gained-1)%hp;
    } else
        target->residualDamage -= power;
    treatment(target,healer,power);
    return power;
}

}
