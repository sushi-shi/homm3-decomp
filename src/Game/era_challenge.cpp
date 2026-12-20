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
#include "era_challenge.h"
#include "era_commanders.h"
#include "era_henchmen.h"
#include "era_difficulty.h"
#include "era_sites.h"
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

// The same army slot can be reused by a summon during the fight. Clear its
// temporary abilities in army::Init, even if the new stack is the same type.
struct Guard {
    const army* stack;
    GuardTalents traits;
};
static Guard s_guards[2][combatManager::MAX_COMBAT_ARMIES+1];
static bool s_roaming;

void clearGuard(const army& stack)
{
    if (unsigned(stack.group)<2 && unsigned(stack.index)<=combatManager::MAX_COMBAT_ARMIES) {
        Guard& g=s_guards[stack.group][stack.index];
        if (g.stack==&stack)
            g.stack=NULL;
    }
}

static const GuardTalents* talents(const army* a)
{
    if (!a || unsigned(a->group)>=2 || unsigned(a->index)>combatManager::MAX_COMBAT_ARMIES)
        return NULL;
    const Guard& g=s_guards[a->group][a->index];
    return g.stack==a ? &g.traits : NULL;
}

static bool officer(const army& a)
{
    return a.armyType>=eCreatureCommanderAttacker && a.armyType<eCreatureCommanderDefender+9;
}

static void observe(const army& a,GuardStats& s)
{
    const TCreatureTypeTraits& t=a.sMonInfo;
    s.attack=max(0,t.attackSkill);
    s.defense=max(0,t.defenseSkill);
    s.low=max(0,t.damageLowBound);
    s.high=max(0,t.damageHighBound);
    s.hp=max(1,t.hitPoints);
    s.speed=max(0,t.speed);
}

static void apply(army& a,const GuardStats& s)
{
    TCreatureTypeTraits& t=a.sMonInfo;
    t.attackSkill=s.attack;
    t.defenseSkill=s.defense;
    t.damageLowBound=s.low;
    t.damageHighBound=max(s.low,s.high);
    if (s.hp!=t.hitPoints)
        t.hitPoints=a.origHitPoints=max(1,s.hp);
    if (s.speed!=t.speed)
        t.speed=a.origSpeed=s.speed;
}

static void empower(army& a,const GuardTalents& p)
{
    Guard& g=s_guards[a.group][a.index];
    g.stack=&a;
    g.traits=p;
    TCreatureTypeTraits& t=a.sMonInfo;
    if (p.doubleStrike) t.attributes|=creatureTwoAttacks;
    if (p.flight) t.attributes|=creatureFlyingArmy;
    if (p.free) t.attributes|=creatureFreeAttack;
    if (p.breath) t.attributes|=creatureHasExtendedAttack;
    if (p.sweep) t.attributes|=creatureMultiHeaded;
    if (p.melee) t.attributes|=creatureNoMeleePenalty;
    if (p.rebirth && !t.m_numSpells)
        t.m_numSpells=1;
    if (p.aura)
        a.SetSpellInfluence(p.aura,1000,TSkillMastery(2),NULL);
}

static bool buffCaster(int unit)
{
    switch (unit) {
    case eCreatureStormElemental:
    case eCreatureIceElemental:
    case eCreatureMagmaElemental:
    case eCreatureEnergyElemental:
    case eCreatureOgreMage:
        return true;
    }
    return false;
}

static army* counterpart(combatManager& b,bool commander)
{
    for (int i=0;i<b.numArmies[0];++i) {
        army& a=b.Armies[0][i];
        if (commander ? officer(a) : isHench(&a))
            return &a;
    }
    return NULL;
}

static void trainGuard(combatManager& b,army& a,const EncounterPlan& plan,
                       const EncounterPlanResult& bonuses,const army* visitor)
{
    GuardTraining e={0};
    e.options=plan.options;
    e.unit=a.armyType;
    e.neutral=a.group==1 && plan.neutral && plan.human;
    e.commander=officer(a);
    e.companion=isHench(&a);
    e.ai=e.commander && !e.neutral && b.Heroes[a.group] && !b.IsHuman[a.group];
    if ((!e.neutral && !e.ai) || a.numTroops<=0 || a.Is(creatureSiegeWeapon))
        return;
    if (e.neutral && (e.commander || e.companion) && &a!=visitor) {
        const army* other=counterpart(b,e.commander!=0);
        if (other)
            observe(*other,e.mirror);
    }
    e.shots=min(1000,max(0,a.sMonInfo.numShots));
    e.casts=min(1000,max(0,a.sMonInfo.m_numSpells));
    e.ranked=handles(onBattleExperience);
    e.undead=a.Is(creatureUndead);
    observe(a,e.stats);
    memcpy(e.buffs,bonuses.buffs,sizeof(e.buffs));
    for (int i=0;i<10;++i)
        e.roll[i]=SRandom(0,65535);
    GuardTrainingResult r={0};
    r.stats=e.stats;
    if (!emit(e,r))
        return;
    apply(a,r.stats);
    if (r.clear && (e.ai || buffCaster(a.armyType)))
        a.sMonInfo.m_numSpells=0;
    for (int k=0;k<4;++k)
        if (r.buffs[k])
            a.SetSpellInfluence(r.buffs[k],50,TSkillMastery(1),NULL);
    empower(a,r.talents);
}

void beginChallenge(combatManager& b,const type_point& p)
{
    memset(s_guards,0,sizeof(s_guards));
    s_roaming=false;
    if (!handles(onGuardTraining))
        return;
    EncounterPlan e={0};
    challenge(e.options);
    hero* lead=b.Heroes[0];
    bool onMap=unsigned(p.x)<MAP_WIDTH && unsigned(p.y)<MAP_HEIGHT &&
               unsigned(p.z)<gpGame->GetNumMapLevels();
    e.object=b.combatTown ? TOWN : onMap ? gpGame->worldMap.cell(p.x,p.y,p.z)->type : -1;
    e.human=lead && b.IsHuman[0];
    int owner=b.iPlayer[1];
    e.neutral=(unsigned(owner)>=kNumPlayers || gpGame->playerDead[owner]) &&
              (!b.combatTown || b.combatTown->playerOwner<0);
    e.free=b.numArmies[1]<combatManager::MAX_COMBAT_ARMIES && unitAvailable(eCreatureCommanderDefender);
    for (int j=0;j<b.numArmies[1];++j)
        if (officer(b.Armies[1][j]))
            e.free=false;
    EncounterPlanResult r={-1};
    army* visitor=NULL;
    if (e.human && e.neutral && handles(onEncounterPlan)) {
        e.level=lead->Level;
        e.attack=lead->GetPrimarySkill(0);
        e.defense=lead->GetPrimarySkill(1);
        for (int k=0;k<b.numArmies[0];++k) {
            const army& a=b.Armies[0][k];
            __int64 hp=__int64(max(0,a.numTroops))*max(0,a.sMonInfo.hitPoints);
            e.health=hp>=INT_MAX-e.health ? INT_MAX : e.health+int(hp);
        }
        for (int n=0;n<14;++n)
            e.roll[n]=SRandom(0,65535);
        if (emit(e,r) && e.free && r.commander>=eCreatureCommanderDefender &&
            r.commander<eCreatureCommanderDefender+9)
            visitor=placeCompanion(b,1,r.commander);
    }
    if (visitor) {
        s_roaming=true;
        apply(*visitor,r.stats);
        visitor->sMonInfo.numShots=visitor->sMonInfo.m_numSpells=0;
        visitor->sMonInfo.attributes&=~creatureShootingArmy;
        static const int turns[]={5,3,7,10,10};
        for (int i=0;i<5;++i)
            if (r.protections[i])
                visitor->SetSpellInfluence(r.protections[i],turns[i],TSkillMastery(i==2?3:2),NULL);
    }
    for (int side=0;side<2;++side)
        for (int slot=0;slot<b.numArmies[side];++slot)
            trainGuard(b,b.Armies[side][slot],e,r,visitor);
}

bool guardCharge(const army* a) { const GuardTalents* t=talents(a); return t && t->charge; }
bool guardClose(const army* a) { const GuardTalents* t=talents(a); return t && t->close; }
bool guardReturn(const army* a) { const GuardTalents* t=talents(a); return t && t->returns; }
bool guardRebirth(const army* a) { const GuardTalents* t=talents(a); return t && t->rebirth; }

static bool roll(int chance)
{
    return chance>0 && (chance>=100 || SRandom(1,100)<=chance);
}

bool guardWard(const army* a,int spell)
{
    const GuardTalents* t=talents(a);
    if (!t || unsigned(spell)>=kNumSpells)
        return false;
    if (t->earth && (akSpellTraits[spell].m_school&eSchoolEarth))
        return true;
    if (t->mental && (spell==eSpellBlind || spell==eSpellSorrow ||
        spell==eSpellBerserk || spell==eSpellHypnotize || spell==eSpellForgetfulness))
        return true;
    return roll(t->resist);
}

int guardMagic(const army* a,int amount)
{
    const GuardTalents* t=talents(a);
    return t && t->absorb && amount>0 ? int(__int64(amount)*(100-t->absorb)/100) : amount;
}

int guardDamage(const army* attacker,const army* defender,int amount,bool simulated)
{
    if (amount<=0)
        return amount;
    const GuardTalents* t=talents(attacker);
    const GuardTalents* d=talents(defender);
    if (t && (!simulated || t->deathBlow==100) && roll(t->deathBlow))
        amount=min(amount,(INT_MAX-defender->residualDamage)/2)*2;
    if (!simulated && d && roll(d->block))
        amount=int(__int64(amount)*70/100);
    return amount;
}

// Roll offensive magic only for a committed blow. Opening damage is added
// to the same casualty report, so the damage path can kill the stack once.
static int guardCast(const army& a,army& target,SpellID spell,int factor)
{
    combatManager& b=*gpCombatManager;
    if (!b.ValidSpellTargetArmy(spell,a.group,&target,true,combatManager::eCasterCreature) ||
        !b.SpellCastWorks(spell,a.group,&target,false,combatManager::eCasterCreature))
        return 0;
    if (factor==0) {
        target.SetSpellInfluence(spell,3,TSkillMastery(1),NULL);
        return 0;
    }
    const TSpellTraits& t=akSpellTraits[spell];
    int power=max(1,min(1000,a.numTroops)*factor);
    int base=t.m_mastery_bonus[1]+power*t.m_power_factor;
    return max(0,b.ModifySpellDamage(base,spell,NULL,target.get_controller(),&target,false));
}

int guardOpening(const army& a,army& target)
{
    const GuardTalents* t=talents(&a);
    if (!t || a.numTroops<=0 || target.numTroops<=0 || a.group==target.group)
        return 0;
    const SpellID spells[]={eSpellIceRay,eSpellMagicBolt,eSpellMisfortune,eSpellWeakness};
    int extra=0;
    for (int i=0;i<4;++i)
        if (roll(t->opening[i]))
            extra+=guardCast(a,target,spells[i],i<2 ? 1 : 0);
    return extra;
}

void guardHit(army* a,army* target)
{
    const GuardTalents* t=talents(a);
    if (!t || !target || a->numTroops<=0 || target->numTroops<=0 || a->group==target->group)
        return;
    if (roll(t->follow[0]))
        for (int id=0;id<kNumSpells;++id)
            if (target->spellInfluence[id] && akSpellTraits[id].m_karma>0)
                target->CancelIndividualSpell(id);
    const SpellID spells[]={eSpellMagicBolt,eSpellMagicBolt,eSpellSpontaneousCombustion,
                            eSpellSorrow,eSpellParalyze,eSpellLightningBolt};
    const int power[]={2,1,1,0,0,1};
    for (int i=0;i<6 && target->numTroops>0;++i)
        if (roll(t->follow[i+1])) {
            int amount=guardCast(*a,*target,spells[i],power[i]);
            if (amount>0)
                target->Damage(min(amount,INT_MAX-target->residualDamage));
        }
}

void guardRound(combatManager& b)
{
    int initial=b.numArmies[1];
    for (int i=0;i<initial && b.numArmies[1]<combatManager::MAX_COMBAT_ARMIES;++i) {
        army& a=b.Armies[1][i];
        const GuardTalents* t=talents(&a);
        if (!t || !t->copy || a.numTroops<=0 || a.iMirrorDestIndex>=0 || a.Is(creatureClone))
            continue;
        int hex=summonPosition(b,a.gridIndex,1,a.armyType,19);
        if (hex<0)
            continue;
        int count=max(1,int(__int64(a.numTroops)*t->copy/100));
        army* mirror=b.AddArmy(1,a.armyType,count,hex,creatureClone,0);
        if (mirror) {
            mirror->sMonInfo.attributes|=creatureSummoned;
            mirror->iRoundsLeftBeforeVanish=1;
            mirror->iMirrorSourceIndex=i;
            a.iMirrorDestIndex=mirror->index;
        }
    }
}

static void reward(hero* h,bool visitor)
{
    ChallengePrize e={0};
    challenge(e.options);
    e.commander=visitor;
    e.level=h->Level;
    e.experience=max(0,int(h->experience));
    e.book=h->IsWieldingArtifact(eArtifactSpellbook);
    e.wisdom=h->SSLevel[eSecSkillWisdom];
    for (int i=0;i<6;++i)
        e.roll[i]=SRandom(0,65535);
    ChallengePrizeResult r={-1,0,-1};
    if (!emit(e,r))
        return;
    int icon=-1,value=0;
    if (r.resource>=0 && r.count>0) {
        h->GiveResource(r.resource,r.count);
        icon=r.resource;
        value=r.count;
    } else if (r.primary>=0 && h->GetStoredPrimarySkill(r.primary)<100) {
        h->AdjustPrimarySkill(r.primary,1);
        icon=RES_PRIMARY_SKILL_ATTACK+r.primary;
        value=1;
    } else if (r.experience>0) {
        int limit=gpGame->sMapHeader.m_maxHeroLevel;
        if (limit<=0 || limit>74)
            limit=74;
        if (h->Level<limit && h->experience>=0 && h->experience<hero::GetExperience(limit)) {
            icon=RES_EXPERIENCE;
            value=min(r.experience,hero::GetExperience(limit)-int(h->experience));
            h->GiveExperience(value,true,false);
        }
    } else if (r.spell && e.book) {
        int choices[kNumSpells],n=0;
        for (int id=0;id<kNumSpells;++id)
            if (!gpGame->m_spellDisabledInfo[id] && akSpellTraits[id].m_level>=1 &&
                akSpellTraits[id].m_level<=r.spell && !h->is_in_spellbook(SpellID(id)))
                choices[n++]=id;
        if (n) {
            icon=RES_SPELL;
            value=choices[SRandom(0,n-1)];
            h->SetSpellAccess(SpellID(value),true,true);
        }
    } else if (r.artifact) {
        value=randomArtifact(r.artifact,false);
        if (value>=0 && h->GiveArtifact(type_artifact(TArtifact(value)),false,false))
            icon=RES_ARTIFACT;
    }
    if (icon>=0)
        NormalDialog(r.text,NORMAL_DIALOG_DEFAULT,-1,-1,icon,value);
}

void challengePrize(combatManager& b,int winner)
{
    if (winner!=0 || !b.IsHuman[0] || !b.Heroes[0] || !handles(onChallengePrize))
        return;
    if (s_roaming)
        reward(b.Heroes[0],true);
    reward(b.Heroes[0],false);
}

}
