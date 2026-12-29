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
#include "army.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "spelldefs.h"
#include "era_career.h"
#include "era_site_battle.h"
#include "era_mastery.h"
#include "hexcell.h"
#include "path.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {

// These effects belong to a combat slot, never to the shared monster
// traits. Reusing the slot for a summoned or cloned stack starts afresh.
struct Enchantment {
    int value[kNumSpells];
    int birth, hits, attack, armor, growth, burn, shock, fireVisits, wallTurns;
    int morale, leechBonus, speedSpell;
    bool barrier;
    EnchantedBlowResult strike;
};

static Enchantment s_status[2][combatManager::MAX_COMBAT_ARMIES+1];
static int s_mines[2],s_sacrifice[2];

void clearMastery()
{
    memset(s_status,0,sizeof(s_status));
    memset(s_mines,0,sizeof(s_mines));
    memset(s_sacrifice,0,sizeof(s_sacrifice));
}

static Enchantment* slot(const army* a)
{
    if (!gpCombatManager || !a || unsigned(a->group)>1 ||
        unsigned(a->index)>combatManager::MAX_COMBAT_ARMIES ||
        &gpCombatManager->Armies[a->group][a->index]!=a)
        return NULL;
    return &s_status[a->group][a->index];
}

void clearEnchantment(army& a)
{
    Enchantment* p=slot(&a);
    if (p)
        memset(p,0,sizeof(*p));
}

int masteryOf(const hero* h,int spell)
{
    const SchoolEffects* s=schoolEffects(h);
    return s && unsigned(spell)<kNumSpells ? s->values[spell] : 0;
}

static int armyHealth(const army& a)
{
    if (a.numTroops<1 || a.sMonInfo.hitPoints<1)
        return 0;
    __int64 life=__int64(a.numTroops)*a.sMonInfo.hitPoints-a.residualDamage;
    return life>INT_MAX ? INT_MAX : max(0,int(life));
}

static int increase(int n,int amount)
{
    return n>INT_MAX-amount ? INT_MAX : n+amount;
}

static void restoreHealth(army& a,int extra)
{
    if (extra<=0 || a.Is(creatureClone) || a.numTroops<1 || a.sMonInfo.hitPoints<=0 ||
        a.numTroops>a.origNumTroops)
        return;
    int hp=a.sMonInfo.hitPoints;
    __int64 total=__int64(a.numTroops)*hp-a.residualDamage+extra;
    if (total<=0)
        return;
    if (total>=__int64(a.origNumTroops)*hp) {
        a.numTroops=a.origNumTroops;
        a.residualDamage=0;
    } else {
        a.numTroops=int(1+(total-1)/hp);
        a.residualDamage=int(__int64(a.numTroops)*hp-total);
    }
}

static void age(army& a,Enchantment& m,int spell)
{
    if (spell==eSpellBloodLust) {
        a.sMonInfo.attackSkill=max(0,int(a.sMonInfo.attackSkill)-m.attack);
        m.attack=0;
    }
    if (spell==eSpellToughSkin) {
        a.sMonInfo.defenseSkill=max(0,int(a.sMonInfo.defenseSkill)-m.armor);
        m.armor=0;
    }
}

void expire(army& a,int spell)
{
    if (!advancedClasses() || unsigned(spell)>=kNumSpells)
        return;
    Enchantment* p=slot(&a);
    if (p && p->value[spell]) {
        age(a,*p,spell);
        p->value[spell]=0;
    }
}

void enchant(army& a,const hero* caster,int spell)
{
    int n=masteryOf(caster,spell);
    if (!n || a.Is(creatureSiegeWeapon) || a.numTroops<1)
        return;
    Enchantment* p=slot(&a);
    if (!p)
        return;
    Enchantment& m=*p;
    age(a,m,spell);
    if (spell==eSpellDisruptiveRay)
        m.value[spell]=min(1000,m.value[spell]+n);
    else
        m.value[spell]=n;
    switch (spell) {
    // The extra speed step survives Dispel. Only the opposite Master
    // spell lets this stack gain or lose another step in the same battle.
    case eSpellTailWind:
    case eSpellMuckAndMire:
        if (m.speedSpell!=spell) {
            int delta=spell==eSpellTailWind ? n : -n;
            a.sMonInfo.speed=max(1,int(a.sMonInfo.speed)+delta);
            m.speedSpell=spell;
        }
        break;
    case eSpellToughSkin:
        m.hits=0;
        m.armor=5;
        a.sMonInfo.defenseSkill+=m.armor;
        break;
    case eSpellBloodLust:
        m.attack=max(0,int(a.bloodlustBonus));
        a.sMonInfo.attackSkill+=m.attack;
        break;
    case eSpellWeakness: m.birth=gpCombatManager->turn_number; break;
    case eSpellForgetfulness:
        if (!a.Is(creatureImmuneToMindSpells) && SRandom(0,99)<n)
            a.SetSpellInfluence(eSpellBerserk,1,eMasteryExpert,NULL);
        break;
    }
}

// Blind can survive one attempt to cleanse it. A Master Dispel leaves
// allied beneficial spells with just their last round.
bool keepSpell(army& a,int spell,const hero* caster,bool dispel)
{
    if (!advancedClasses() || unsigned(spell)>=kNumSpells || a.spellInfluence[spell]<=0)
        return false;
    Enchantment* p=slot(&a);
    if (!p)
        return false;
    if (spell==eSpellBlind && p->value[spell]) {
        p->value[spell]=0;
        a.spellInfluence[spell]=1;
        return true;
    }
    if (dispel && caster && a.get_controller()==caster && masteryOf(caster,eSpellDispel) &&
        akSpellTraits[spell].m_karma>0) {
        a.spellInfluence[spell]=1;
        return true;
    }
    return false;
}

void recover(army& a,const hero* caster,int spell)
{
    const SchoolEffects* m=schoolEffects(caster);
    if (!m || unsigned(spell)>=kNumSpells || !m->values[spell] || a.numTroops<=0)
        return;
    Enchantment* p=slot(&a);
    if (!p)
        return;
    if (spell==eSpellCure)
        restoreHealth(a,m->values[spell]);
    else if (spell==eSpellAnimateDead) {
        p->value[spell]=m->values[spell];
        p->leechBonus=m->earthBonus;
    } else if (spell==eSpellResurrection) {
        static const int benefits[]={27,28,29,30,31,32,33,36,41,43,44,46,48,49,51,53,55,58};
        a.SetSpellInfluence(benefits[SRandom(0,17)],2,eMasteryExpert,NULL);
    }
}

void startCast(combatManager& b,const hero* caster,int spell)
{
    int n=masteryOf(caster,spell);
    if (!n || !caster)
        return;
    int own=b.Heroes[1]==caster;
    if (spell==eSpellLandMine)
        s_mines[own]=1;
    if (spell!=eSpellDeathRipple && spell!=eSpellSacredBreath && spell!=eSpellEarthquake && spell!=eSpellFirestorm)
        return;
    for (int side=0; side<2; ++side)
        for (int i=0; i<b.numArmies[side]; ++i) {
            army& a=b.Armies[side][i];
            if (a.numTroops<=0 || a.Is(creatureSiegeWeapon))
                continue;
            Enchantment& m=s_status[side][i];
            if (spell==eSpellEarthquake && side!=own) {
                if (SRandom(0,99)<n)
                    a.sMonInfo.attributes|=creatureDone;
                if (a.sMonInfo.numShots && SRandom(0,1))
                    a.sMonInfo.numShots=max(0,int(a.sMonInfo.numShots)-3);
            }
            if ((spell==eSpellDeathRipple || spell==eSpellSacredBreath) && a.Is(creatureAlive)) {
                int change=spell==eSpellDeathRipple ? -1 : 1;
                a.adjustBattleMorale(change);
                m.morale+=change;
            }
            if (spell==eSpellFirestorm && side==own)
                a.SetSpellInfluence(eSpellProtectionFromFire,1,eMasteryExpert,NULL);
        }
}

int impact(const army* a,const hero* h,int spell,int damage)
{
    if (!advancedClasses() || !h || !a || damage<=0 || unsigned(spell)>=kNumSpells ||
        a->numTroops<=0 || a->Is(creatureSiegeWeapon))
        return damage;
    Enchantment* p=slot(a);
    const SchoolEffects* s=schoolEffects(h);
    if (!p || !s || (!s->values[spell] && !p->shock) || !handles(onSpellImpact))
        return damage;
    int side=gpCombatManager->Heroes[1]==h;
    SpellImpact e={spell};
    e.tier=a->sMonInfo.level;
    e.damage=damage;
    e.health=armyHealth(*a);
    e.mastery=min(1000,s->values[spell]);
    e.power=s->power;
    e.visits=p->fireVisits;
    e.mine=s_mines[side]!=0;
    e.shock=p->shock>0;
    e.burn=p->burn;
    for (int i=0; i<3; ++i)
        e.roll[i]=SRandom(0,99);
    SpellImpactResult r={damage};
    if (!emit(e,r))
        return damage;
    p->burn=r.burn;
    p->shock=max(p->shock,r.shock);
    s_mines[side]=r.mine;
    if (r.visits!=e.visits) {
        p->fireVisits=r.visits;
        p->wallTurns=5;
    }
    army& victim=gpCombatManager->Armies[a->group][a->index];
    if (r.crush)
        victim.sMonInfo.defenseSkill=max(0,int(victim.sMonInfo.defenseSkill)-r.crush);
    if (r.frost && victim.sMonInfo.speed>3)
        victim.sMonInfo.speed=max(3,int(victim.sMonInfo.speed)-r.frost);
    return r.damage;
}

bool antiMagic(const army* a)
{
    Enchantment* p=slot(a);
    return p && p->value[eSpellAntiMagic] && SRandom(0,99)<p->value[eSpellAntiMagic];
}

void callElemental(army* target,const hero* caster,int spell)
{
    int n=masteryOf(caster,spell);
    Enchantment* p=slot(target);
    if (!p || !n)
        return;
    if (spell==eSpellClone) {
        int growth=int((__int64(target->numTroops)*n+99)/100);
        target->origNumTroops=target->numTroops=increase(target->numTroops,growth);
    } else
        p->growth=n;
}

void enchantedRound(combatManager& b)
{
    if (!advancedClasses() || b.InPlacementPhase || b.turn_number<=1)
        return;
    const int schools[]={eSchoolAir,eSchoolFire,eSchoolWater,eSchoolEarth};
    for (int side=0; side<2; ++side)
        for (int i=0; i<b.numArmies[side]; ++i) {
            Enchantment& m=s_status[side][i];
            army& a=b.Armies[side][i];
            if (a.numTroops<=0)
                continue;
            age(a,m,eSpellToughSkin);
            age(a,m,eSpellBloodLust);
            a.adjustBattleMorale(-m.morale);
            m.morale=0;
            if (m.shock>0)
                --m.shock;
            if (m.wallTurns && !--m.wallTurns)
                m.fireVisits=0;
            if (m.growth) {
                __int64 value=__int64(a.numTroops)*m.growth/100;
                a.numTroops=increase(a.numTroops,value>INT_MAX ? INT_MAX : int(value));
                a.origNumTroops=max(int(a.origNumTroops),int(a.numTroops));
                m.growth=0;
            }
            for (int j=0; j<4; ++j) {
                int chance=m.value[eSpellProtectionFromAir+j];
                if (!chance || SRandom(0,99)>=chance)
                    continue;
                for (int id=eSpellShield; id<=eSpellBlind; ++id)
                    if (a.spellInfluence[id] && akSpellTraits[id].m_karma<0 && (akSpellTraits[id].m_school&schools[j]))
                        a.CancelIndividualSpell(id);
            }
            if (m.burn) {
                a.Damage(min(m.burn,armyHealth(a)));
                m.burn=0;
            }
        }
}

static bool marked(const Enchantment& m)
{
    for (int i=27; i<=62; ++i)
        if (m.value[i])
            return true;
    return false;
}

int enchantedDamage(const army* a,const army* d,int damage,bool ranged,bool simulated)
{
    if (!advancedClasses() || !handles(onEnchantedBlow))
        return damage;
    Enchantment* x=slot(a);
    Enchantment* y=slot(d);
    if (!x || !y)
        return damage;
    if (!simulated)
        memset(&x->strike,0,sizeof(x->strike));
    if (damage<=0 || (!marked(*x) && !marked(*y)))
        return damage;
    EnchantedBlow e={{0}};
    memcpy(e.attack,x->value,sizeof(e.attack));
    memcpy(e.guard,y->value,sizeof(e.guard));
    e.attackerTier=a->sMonInfo.level;
    e.defenderTier=d->sMonInfo.level;
    e.troops=max(0,int(a->numTroops));
    e.damage=damage;
    e.defenderLife=armyHealth(*d);
    e.morale=a->Is(creatureMorale);
    e.undead=d->Is(creatureUndead);
    int i;
    for (i=eSpellShield; i<=eSpellBlind; ++i)
        if (a->spellInfluence[i] && akSpellTraits[i].m_karma<0)
            ++e.curses;
    e.age=max(0,min(1000,int(gpCombatManager->turn_number)-x->birth));
    e.ranged=ranged;
    e.response=gpCombatManager->currArmyGroup!=a->group || gpCombatManager->currArmyIndex!=a->index;
    e.preview=simulated;
    e.hits=y->hits;
    e.power=x->leechBonus;
    const SchoolEffects* defense=schoolEffects(d->get_controller());
    e.defensePower=defense ? defense->power : 0;
    for (i=0; i<10; ++i)
        e.roll[i]=simulated ? 99 : SRandom(0,99);
    EnchantedBlowResult r={damage};
    if (!emit(e,r))
        return damage;
    if (!simulated) {
        x->strike=r;
        if (y->hits<1000)
            ++y->hits;
        x->value[eSpellBless]=0;
        x->value[eSpellAnimateDead]=0;
        if (ranged)
            x->value[eSpellPrecision]=0;
        y->value[eSpellShield]=0;
        if (r.damage>=e.defenderLife)
            x->strike.strength=e.attack[eSpellBloodLust];
    }
    return r.damage;
}

static void drain(army& a,army& d,int value)
{
    TCreatureTypeTraits& t=a.sMonInfo;
    TCreatureTypeTraits& u=d.sMonInfo;
    switch (value) {
    case 1:
        t.attackSkill+=4;
        u.attackSkill=max(1,int(u.attackSkill)-4);
        break;
    case 2:
        t.defenseSkill+=4;
        u.defenseSkill=max(1,int(u.defenseSkill)-4);
        break;
    case 3:
        ++t.speed;
        if (u.speed>3)
            --u.speed;
        break;
    case 4:
        ++t.damageLowBound;
        ++t.damageHighBound;
        u.damageLowBound=max(1,int(u.damageLowBound)-1);
        u.damageHighBound=max(int(u.damageLowBound),int(u.damageHighBound)-1);
        break;
    }
}

void enchantedHit(army* a,army* d,int previousHp)
{
    if (!advancedClasses() || !a || !d || !slot(d))
        return;
    Enchantment* x=slot(a);
    if (!x || a==d)
        return;
    EnchantedBlowResult& r=x->strike;
    if (r.slow && a->numTroops>0)
        a->SetSpellInfluence(eSpellMuckAndMire,3,eMasteryExpert,NULL);
    if (r.damage<=0 || previousHp<=armyHealth(*d))
        return;
    if (r.steal && !d->Is(creatureSiegeWeapon))
        drain(*a,*d,r.steal);
    if (d->numTroops<=0)
        a->sMonInfo.attackSkill+=r.strength;
    else {
        d->sMonInfo.defenseSkill+=r.armor;
        if (r.reduce&1)
            d->sMonInfo.attackSkill=max(1,int(d->sMonInfo.attackSkill)-5);
        if (r.reduce&2)
            d->sMonInfo.defenseSkill=max(1,int(d->sMonInfo.defenseSkill)-5);
        if (r.reduce&4)
            d->sMonInfo.speed=max(1,int(d->sMonInfo.speed)-3);
        if (r.blind && !d->Is(creatureImmuneToMindSpells))
            d->SetSpellInfluence(eSpellBlind,2,eMasteryExpert,NULL);
    }
    restoreHealth(*a,r.leech);
    combatManager& b=*gpCombatManager;
    if (r.splash)
        for (int i=0; i<b.numArmies[d->group]; ++i) {
            army& victim=b.Armies[d->group][i];
            if (victim.numTroops>0 && &victim!=d && !victim.Is(creatureSiegeWeapon) &&
                combatManager::get_distance(victim.gridIndex,d->gridIndex)==1)
                victim.Damage(min(r.splash,armyHealth(victim)));
        }
    if (r.fire && b.numArmies[d->group]<combatManager::MAX_COMBAT_ARMIES) {
        int p=summonPosition(b,d->gridIndex,d->group,eCreatureFireElemental,3);
        if (combatManager::ValidHex(p))
            b.AddArmy(d->group,eCreatureFireElemental,r.fire,p,creatureSummoned,0);
    }
    r.damage=0;
}

bool skipResponse(const army& a)
{
    Enchantment* x=slot(&a);
    if (!x || !x->strike.avoid)
        return false;
    x->strike.avoid=0;
    return true;
}

void forceField(combatManager& b,const hero* h)
{
    int bonus=masteryOf(h,eSpellStoneWall);
    if (!bonus || !h)
        return;
    int side=b.Heroes[1]==h;
    for (int i=0; i<b.numArmies[side]; ++i) {
        army& a=b.Armies[side][i];
        Enchantment* m=slot(&a);
        if (!m || m->barrier || a.numTroops<=0 || a.Is(creatureSiegeWeapon))
            continue;
        for (int dir=0; dir<6; ++dir) {
            int hex=GetAdjacentCellIndexNoArmy(a.gridIndex,ECombatDirection(dir));
            if (combatManager::ValidHex(hex) && (b.cell[hex].attributes&hexcell::IS_STONEWALL)) {
                a.sMonInfo.hitPoints=increase(a.sMonInfo.hitPoints,int(__int64(a.sMonInfo.hitPoints)*bonus/100));
                a.origHitPoints=a.sMonInfo.hitPoints;
                a.sMonInfo.damageLowBound+=a.sMonInfo.level+2;
                a.sMonInfo.damageHighBound+=a.sMonInfo.level+2;
                m->barrier=true;
                break;
            }
        }
    }
}

void martyr(combatManager& b,army* donor,const hero* h)
{
    if (!h || !masteryOf(h,eSpellSacrifice) || !donor || unsigned(donor->group)>1 ||
        !unitAvailable(donor->armyType) || donor->origNumTroops<=0 || s_sacrifice[donor->group] ||
        b.numArmies[donor->group]>=combatManager::MAX_COMBAT_ARMIES)
        return;
    int side=donor->group,type=donor->armyType,count=donor->origNumTroops;
    int pos=summonPosition(b,donor->gridIndex,side,type,4);
    if (!combatManager::ValidHex(pos))
        return;
    __int64 life=__int64(count)*donor->sMonInfo.hitPoints/3;
    army* sacrifice=b.AddArmy(ECombatSide(side),TCreatureType(type),1,pos,creatureSummoned,0);
    if (sacrifice) {
        s_sacrifice[side]=1;
        sacrifice->origHitPoints=sacrifice->sMonInfo.hitPoints=life>INT_MAX ? INT_MAX : max(1,int(life));
        sacrifice->sMonInfo.damageHighBound=max(count,int(sacrifice->sMonInfo.damageLowBound));
    }
}
}
