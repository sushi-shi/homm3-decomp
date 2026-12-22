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
#include "era_arcana.h"
#include "era_engineering.h"
#include "era_officers.h"
#include "era_creatures.h"
#include "army.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "spelldefs.h"
#include "spells.h"
#include "era_career.h"
#include "era_field_training.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {

struct Military {
    const hero* owner;
    BattleTrainingResult bonuses;
    int firstTurn[21], capacity, tried;
};
static Military s_army[2];

static Military* find(const hero* who)
{
    if (!who || !advancedClasses())
        return NULL;
    for (int i=0; i<2; ++i)
        if (who==s_army[i].owner)
            return s_army+i;
    return NULL;
}

const BattleTrainingResult* fieldBonuses(const hero* who)
{
    Military* m=find(who);
    return m ? &m->bonuses : NULL;
}

static int percent(int base,int factor)
{
    if (base<=0 || factor<=0)
        return 0;
    __int64 value=__int64(base)*factor/100;
    return value>=INT_MAX ? INT_MAX : int(value);
}

static int add(int value,int n)
{
    return value>INT_MAX-n ? INT_MAX : value+n;
}

static int life(const army& a)
{
    if (a.numTroops<1 || a.sMonInfo.hitPoints<1)
        return 0;
    __int64 total=__int64(a.numTroops)*a.sMonInfo.hitPoints-a.residualDamage;
    return total>INT_MAX ? INT_MAX : max(0,int(total));
}

static const BattleTrainingResult* unitEffects(const army* a)
{
    if (!advancedClasses() || !a || !gpCombatManager || unsigned(a->group)>1 ||
        a->Is(creatureSiegeWeapon) || !unitAvailable(a->armyType))
        return NULL;
    return fieldBonuses(a->get_controller());
}

bool fearless(const army* a)
{
    const BattleTrainingResult* stats=unitEffects(a);
    return stats && stats->sets.fearless;
}

bool champion(const army* a)
{
    const BattleTrainingResult* stats=unitEffects(a);
    return stats && stats->sets.champion && !a->sMonInfo.level;
}

bool extraStrike(const army* a)
{
    const BattleTrainingResult* stats=unitEffects(a);
    return stats && stats->sets.extras && SRandom(1,100)<=stats->sets.extras;
}

int moreCounters(const army* a)
{
    const BattleTrainingResult* stats=unitEffects(a);
    return stats ? stats->sets.turns : 0;
}

void applyVenom(army* a,army* victim)
{
    const BattleTrainingResult* stats=unitEffects(a);
    if (stats && stats->sets.poison && victim && victim->numTroops>0 &&
        victim->Is(creatureAlive) && victim->group!=a->group)
        victim->SetSpellInfluence(eSpellPoison,2,eMasteryExpert,NULL);
}

int lucky(const army* a,int amount)
{
    const BattleTrainingResult* stats=unitEffects(a);
    return stats && stats->sets.uncapped ? amount : fortune(amount);
}

int battleSpirit(const hero* who,const hero* against,int n,bool luck)
{
    const BattleTrainingResult* own=fieldBonuses(who);
    const BattleTrainingResult* other=fieldBonuses(against);
    if (own)
        n+=luck ? own->luck : own->morale;
    if (other)
        n-=luck ? other->sets.enemyLuck : other->sets.enemyMorale;
    return n;
}

bool freeCast(const hero* caster)
{
    Military* m=find(caster);
    if (!m || m->tried || !m->bonuses.sets.doubleCast)
        return false;
    m->tried=1;
    return SRandom(1,100)<=m->bonuses.sets.doubleCast;
}

int relicSpell(const hero* caster,int spell,int value)
{
    const BattleTrainingResult* r=fieldBonuses(caster);
    return r && unsigned(spell)<70 && value>0 ? percent(value,100+r->sets.spell[spell]) : value;
}

bool firstRoundWard(const army* a)
{
    const BattleTrainingResult* stats=unitEffects(a);
    return stats && stats->protection && gpCombatManager->turn_number<=1 &&
        SRandom(1,100)<=stats->protection;
}

void battlemageCast(combatManager& b,int side)
{
    if (!advancedClasses() || b.InPlacementPhase || unsigned(side)>1)
        return;
    hero* caster=b.Heroes[side];
    Military* m=find(caster);
    if (!m || !m->bonuses.openSpell || !caster->IsWieldingArtifact(eArtifactSpellbook) ||
        !b.can_cast_spells(ECombatSide(side),false))
        return;
    m->bonuses.openSpell=0;
    SpellID available[9];
    int count=0;
    int i;
    for (i=15; i<=23; ++i) {
        SpellID spell=SpellID(i==19 ? 21 : i==20 ? 16 : i);
        if (!gpGame->m_spellDisabledInfo[spell] && caster->SpellIsAvailable(spell))
            available[count++]=spell;
    }
    if (!count)
        return;
    SpellID spell=available[SRandom(0,count-1)];
    int cells[combatManager::MAX_COMBAT_ARMIES],n=0;
    for (i=0; i<b.numArmies[1-side] && i<combatManager::MAX_COMBAT_ARMIES; ++i) {
        army& a=b.Armies[1-side][i];
        if (unitAvailable(a.armyType) && a.numTroops>0 && b.ValidHex(a.gridIndex) &&
            b.ValidSpellTarget(spell,eMasteryExpert,a.gridIndex,side,true,combatManager::eCasterScroll))
            cells[n++]=a.gridIndex;
    }
    if (!n)
        return;
    const ECombatSide previous=b.currControl;
    int cast=b.bSpellsCast[side];
    b.currControl=ECombatSide(side);
    b.CastSpell(spell,cells[SRandom(0,n-1)],combatManager::eCasterScroll,-1,eMasteryExpert,b.iSideSpellPower[side]);
    b.bSpellsCast[side]=cast;
    b.currControl=previous;
}

static void equipSets(combatManager& b)
{
    for (int side=0; side<2; ++side) {
        const BattleTrainingResult& r=s_army[side].bonuses;
        const SetEffects& set=r.sets;
        int slow=s_army[1-side].bonuses.sets.slow;
        int cry=s_army[1-side].bonuses.battleCry;
        army* slowest=NULL;
        for (int i=0; i<b.numArmies[side] && i<21; ++i) {
            army& a=b.Armies[side][i];
            if (a.numTroops<1 || !unitAvailable(a.armyType) || a.Is(creatureSiegeWeapon))
                continue;
            TCreatureTypeTraits& t=a.sMonInfo;
            if (cry) {
                t.hitPoints=max(1,percent(t.hitPoints,100-cry));
                a.origHitPoints=t.hitPoints;
            }
            if (slow && t.speed>3)
                t.speed=max(3,int(t.speed)-slow);
            if (!slowest || t.speed<slowest->sMonInfo.speed)
                slowest=&a;
            if (set.turns)
                a.set_retaliation_count();
            if (set.mirror || set.reflect)
                a.SetSpellInfluence(eSpellBacklash,set.mirror ? 50 : set.reflect,eMasteryExpert,NULL);
            if (set.element)
                a.SetSpellInfluence(SpellID(eSpellProtectionFromAir+set.element-1),50,eMasteryBasic,NULL);
            if (set.bless)
                a.SetSpellInfluence(eSpellBless,50,eMasteryExpert,NULL);
            if (s_army[1-side].bonuses.sets.curse)
                a.SetSpellInfluence(eSpellCurse,50,eMasteryExpert,NULL);
        }
        if (slowest && set.speed)
            slowest->sMonInfo.speed+=set.speed;
    }
}

void clearTraining()
{
    resetArcana();
    memset(s_army,0,sizeof(s_army));
}

void fieldTraining(combatManager& b,bool siege)
{
    clearTraining();
    startEquipment(b);
    if (!advancedClasses() || !handles(onBattleTraining))
        return;
    for (int side=0; side<2; ++side) {
        hero* h=b.Heroes[side];
        if (!h || unsigned(h->id)>=kNumHeroes || unsigned(h->hero_class)>=kNumHeroClasses)
            continue;
        BattleTraining e={{0}};
        adventurer(h,e.leader);
        e.specialtyKind=akHeroSpecificAbilities[h->id].m_type;
        e.specialtySubject=akHeroSpecificAbilities[h->id].m_subject;
        engineering(h,e.plan);
        e.enemy=b.Heroes[1-side]!=NULL;
        e.week=read(CurrentMagicWeek,0);
        e.siege=siege;
        e.attack=!side;
        for (int spell=15; spell<=23; ++spell)
            e.knownDamage[spell-15]=h->SpellIsAvailable(spell);
        e.luck=h->GetLuck(b.Heroes[1-side],false,false);
        e.morale=h->GetMorale(b.Heroes[1-side],false,false);
        int i;
        for (i=0; i<8; ++i)
            e.roll[i]=roll16();
        Military& field=s_army[side];
        BattleTrainingResult& r=field.bonuses;
        if (!emit(e,r))
            continue;
        field.owner=h;
        officerForces(b,side,r);
        studyMagic(b,side,r.strength);
        int total=0;
        for (i=0; i<b.numArmies[side] && i<21; ++i) {
            army& a=b.Armies[side][i];
            if (a.numTroops<=0 || a.armyType==eCreatureArrowTower)
                continue;
            TCreatureTypeTraits& t=a.sMonInfo;
            if (a.Is(creatureSiegeWeapon) || (a.armyType>=eCreatureCatapult && a.armyType<=eCreatureAmmoCart)) {
                t.hitPoints=percent(t.hitPoints,100+r.machineLife);
                if (a.armyType==eCreatureBallista)
                    t.hitPoints=add(t.hitPoints,r.ballista);
                prepareEquipment(a,h,r.machines,true);
                a.origHitPoints=t.hitPoints;
                continue;
            }
            if (!unitAvailable(a.armyType))
                continue;
            t.attackSkill+=r.attack;
            t.defenseSkill+=r.defense;
            t.damageLowBound+=r.minDamage;
            t.damageHighBound+=r.maxDamage+(a.Is(creatureShootingArmy) ? r.ranged : 0);
            t.damageHighBound=max(t.damageLowBound,t.damageHighBound);
            t.speed+=r.speed+r.movement;
            int initiative=a.Is(creatureShootingArmy) && (a.armyType<174 || a.armyType>191) ? r.initiative : 0;
            t.speed+=initiative;
            field.firstTurn[i]=r.movement+initiative;
            const SetEffects& set=r.sets;
            if (set.undead && a.Is(creatureUndead)) {
                t.attackSkill+=set.undead;
                t.defenseSkill+=set.undead;
                t.speed+=set.undead;
            }
            int flat=set.vitality+(a.Is(creatureAlive) ? set.living : 0);
            if (set.novice && unsigned(t.level)<2)
                flat+=1+t.level;
            t.hitPoints=add(t.hitPoints,flat);
            if (r.health)
                t.hitPoints=max(add(t.hitPoints,1),percent(t.hitPoints,100+r.health));
            // A Grandmaster Warrior improves commanders and the henchman.
            if (e.leader.career.path==1 && e.leader.career.level==5 &&
                ((a.armyType>=174 && a.armyType<=182) || i==20)) {
                t.attackSkill=percent(t.attackSkill,120);
                t.defenseSkill=percent(t.defenseSkill,120);
                t.hitPoints=percent(t.hitPoints,120);
                t.damageLowBound=percent(t.damageLowBound,120);
                t.damageHighBound=percent(t.damageHighBound,120);
                t.speed=percent(t.speed,120);
            }
            prepareEquipment(a,h,r.machines,false);
            a.origHitPoints=t.hitPoints;
            total=add(total,life(a));
        }
        field.capacity=add(add(r.heal,percent(total,2)),officerTent(side));
        field.capacity=add(add(field.capacity,r.machines.reserve),percent(total,r.machines.recovery));
    }
    equipSets(b);
    inheritMagic(b,0);
    inheritMagic(b,1);
}

static army* openingTarget(combatManager& b,int side)
{
    int targets[21], n=0, other=1-side;
    for (int i=0; i<b.numArmies[other] && i<21; ++i) {
        army& a=b.Armies[other][i];
        // ACM_Generate_Random_Stack_0 also skips the unused elemental slot 124.
        if (a.armyType!=124 && unitAvailable(a.armyType) && life(a)>0 && !a.Is(creatureSiegeWeapon))
            targets[n++]=i;
    }
    return n ? &b.Armies[other][targets[SRandom(0,n-1)]] : NULL;
}

static void openingArtillery(combatManager& b,int side,const BattleTrainingResult& bonus)
{
    if (bonus.volleyMax<1)
        return;
    for (int i=0; i<b.numArmies[side] && i<21; ++i) {
        const army& machine=b.Armies[side][i];
        if (machine.armyType!=eCreatureBallista || machine.numTroops<1)
            continue;
        army* target=openingTarget(b,side);
        if (!target)
            return;
        // ACM_KillWithArtillery picks one target, then rolls each shot
        // independently inside the scaled, inclusive damage range.
        int shots=b.Heroes[side]->IsWieldingArtifact(TArtifact(142)) ? 2 : 1;
        for (int shot=0; shot<shots; ++shot) {
            int damage=SRandom(bonus.volleyMin,bonus.volleyMax);
            if (!b.IsQuickCombat())
                b.SpellEffect(eSpellEffectPoof,target,100,false);
            target->Damage(min(damage,life(*target)));
            if (!target->numTroops) {
                target->ProcessDeath(0);
                break;
            }
        }
        return;
    }
}

static void openingBolt(combatManager& b,int side,int damage)
{
    if (damage<1)
        return;
    army* target=openingTarget(b,side);
    if (!target || life(*target)<=1)
        return;
    if (!b.IsQuickCombat())
        b.SpellEffect(eSpellEffectPoof,target,100,false);
    // Magic_Artillery_Shoot1 always leaves at least one hit point.
    target->Damage(min(damage,life(*target)-1));
}

void trainingRound(combatManager& b)
{
    if (!advancedClasses() || b.InPlacementPhase || b.turn_number<1 || b.turn_number>2)
        return;
    for (int side=0; side<2; ++side) {
        Military& field=s_army[side];
        if (!field.owner || field.owner!=b.Heroes[side])
            continue;
        if (b.turn_number==1) {
            hero* enemy=b.Heroes[1-side];
            if (!enemy || !enemy->IsWieldingArtifact(eArtifactEmblemOfCognizance)) {
                openingArtillery(b,side,field.bonuses);
                openingBolt(b,side,field.bonuses.bolt);
            }
            if (!b.IsQuickCombat() && b.mainWindow && field.bonuses.lucky[0])
                b.mainWindow->combat_message(field.bonuses.lucky,true,false);
        } else {
            for (int i=0; i<b.numArmies[side] && i<21; ++i)
                if (field.firstTurn[i]) {
                    army& a=b.Armies[side][i];
                    a.sMonInfo.speed=max(1,int(a.sMonInfo.speed)-field.firstTurn[i]);
                    field.firstTurn[i]=0;
                }
        }
    }
}

int attackBonus(const army* a,const army* target,int damage,bool simulated)
{
    if (!advancedClasses() || !a || damage<=0)
        return damage;
    const hero* h=a->get_controller();
    const BattleTrainingResult* stats=fieldBonuses(h);
    const BattleTrainingResult* defense=unitEffects(target);
    if (defense && !simulated && defense->sets.dodge && SRandom(1,100)<=defense->sets.dodge)
        return 0;
    int block=defense ? defense->sets.shield+defense->defensePool : 0;
    if (!stats)
        return max(0,damage-block);
    if (a->iLuckStatus>0)
        damage=percent(damage,100+rates(skillRank(h,eSecSkillLuck)).luckDamage);
    if (a->Is(creatureMorale))
        damage=percent(damage,100+rates(skillRank(h,eSecSkillLeadership)).moraleDamage);
    int chance=stats->critical-(defense ? defense->sets.diminish : 0);
    int power=stats->criticalDamage-(defense ? defense->sets.ward : 0);
    if (!simulated && chance>0 && SRandom(1,100)<=chance)
        damage=percent(damage,max(100,power));
    if (unitAvailable(a->armyType)) {
        damage=add(damage,stats->sets.flat);
        if (target && !target->Is(creatureImmuneToFireSpells))
            damage=add(damage,stats->sets.flame);
    }
    return max(0,damage-block);
}

float pierceResistance(const hero* caster,const hero* target,float chance)
{
    if (!caster || caster==target || chance>=1.0f)
        return chance;
    const BattleTrainingResult* r=fieldBonuses(caster);
    return r ? min(1.0f,chance+r->pierce/100.0f) : chance;
}

int trainedMagic(const hero* caster,const hero* target,int spell,int damage,bool* critical)
{
    const BattleTrainingResult* source=fieldBonuses(caster);
    if (!source || damage<=0 || unsigned(spell)>=kNumSpells || caster==target)
        return damage;
    const BattleTrainingResult* defending=fieldBonuses(target);
    int resist=defending ? defending->block : 0;
    int school=akSpellTraits[spell].m_school;
    int rank=0;
    const int elements[4]={eSchoolFire,eSchoolAir,eSchoolWater,eSchoolEarth};
    for (int i=0; i<4; ++i)
        if (school&elements[i])
            rank=max(rank,skillRank(caster,eSecSkillSchoolOfFireMagic+i));
    if (rank>3)
        damage=percent(damage,rank==4 ? 110 : 125);
    const SetEffects& set=source->sets;
    int bonus=set.power+spellPotency(caster,spell)+(spell<70 ? set.spell[spell] : 0);
    if (school&eSchoolFire) bonus+=set.fire;
    if (school&eSchoolEarth) bonus+=set.earth;
    damage=percent(damage,100+bonus);
    damage=arcaneDamage(caster,spell,damage);
    int chance=source->spellCrit-(defending ? defending->sets.diminish : 0);
    int power=source->spellCritDamage-(defending ? defending->sets.ward : 0);
    if (chance>0 && SRandom(1,100)<=chance) {
        *critical=true;
        damage=percent(damage,max(100,power-resist));
    }
    if (defending && defending->mageProtection)
        damage=percent(damage,100-defending->mageProtection);
    return percent(damage,100-min(resist,100));
}

int trainedShots(const army* source,int original)
{
    const BattleTrainingResult* stats=fieldBonuses(source->get_controller());
    return stats && stats->shots ? stats->shots : original;
}

int tentBudget(const hero* who)
{
    Military* m=find(who);
    return m ? m->capacity : -1;
}

int trainedHealing(const hero* who,int loss)
{
    Military* m=find(who);
    if (!m || !m->bonuses.heal)
        return -1;
    int restored=min(loss,min(m->capacity,m->bonuses.heal));
    m->capacity-=restored;
    return restored;
}
}
