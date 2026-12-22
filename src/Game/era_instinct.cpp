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
#include "era_instinct.h"
#include "era_ranks.h"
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

static MonsterPerkResult s_perks[kNumCreatureAndSiegeWeaponTypes];
static army* s_active;

static const MonsterPerkResult& perks(int unit)
{
    static const MonsterPerkResult none = {-1};
    return unsigned(unit) < kNumCreatureAndSiegeWeaponTypes ? s_perks[unit] : none;
}

void resetPerks()
{
    s_active = NULL;
    memset(s_perks,0,sizeof(s_perks));
}

void configurePerks()
{
    resetPerks();
    // The base Ghost Behemoth gets a second counter and ignores defense.
    // Enhanced Monsters can add counters and replace the penetration.
    if (unitAvailable(eCreatureGhostBehemoth)) {
        s_perks[eCreatureGhostBehemoth].counters = 1;
        s_perks[eCreatureGhostBehemoth].penetration = 100;
    }
    if (!handles(onMonsterPerk))
        return;
    for (int i=0; i<kNumCreatureAndSiegeWeaponTypes; ++i) {
        MonsterPerk e = {i,handles(onBattleExperience)};
        MonsterPerkResult r = s_perks[i];
        r.spell = -1;
        if (unitAvailable(i) && emit(e,r))
            s_perks[i] = r;
    }
}

static void decay(armyGroup& group)
{
    for (int i=0; i<7; ++i) {
        if (group.numTroops[i]<=1 || !perks(group.armies[i]).decay)
            continue;
        TroopLoss e = {group.armies[i],group.numTroops[i]};
        TroopLossResult r = {0};
        if (emit(e,r) && r.lost>0 && r.lost<e.count) {
            group.numTroops[i] -= r.lost;
            syncRanks(group);
        }
    }
}

void monsterMorning(int player)
{
    if (!handles(onTroopLoss) || unsigned(player)>=8)
        return;
    int i;
    for (i=0; i<kNumHeroes; ++i) {
        hero* h = gpGame->GetHero(THeroID(i));
        if (h->playerOwner==player && h->id==i)
            decay(h->heroArmy);
    }
    for (i=0; i<gpGame->townPool.size(); ++i) {
        town& city = gpGame->townPool[i];
        if (city.playerOwner==player && city.garrisonHero<0)
            decay(city.get_army());
    }
}

int monsterCounters(int unit)
{
    return perks(unit).counters;
}

int monsterArmor(int unit, int defense)
{
    return defense - int(double(defense)*perks(unit).penetration/100);
}

bool ignoresSlow(int unit)
{
    return perks(unit).slowImmune!=0;
}

int exposure(int unit, int spell, int damage)
{
    if (!handles(onMagicExposure) || damage<=0)
        return damage;
    MagicExposure e = {unit,spell};
    MagicExposureResult r = {100};
    if (!emit(e,r))
        return damage;
    double d = double(damage)*r.percent/100;
    return d >= INT_MAX ? INT_MAX : int(d);
}

void wards(combatManager& battle)
{
    s_active = NULL;
    if (!handles(onMonsterPerk))
        return;
    for (int side=0; side<2; ++side)
        for (int i=0; i<battle.numArmies[side]; ++i) {
            army& a = battle.Armies[side][i];
            const MonsterPerkResult& p = perks(a.armyType);
            if (a.numTroops>0 && p.spell>=eSpellFirstCombatSpell && p.rank>0 &&
                a.get_spell_time(SpellID(p.spell))==0)
                a.SetSpellInfluence(p.spell,100,TSkillMastery(p.rank),NULL);
        }
}

void activeMonster(army* who)
{
    s_active = who && perks(who->armyType).reach ? who : NULL;
}

int battleRange(const army* who, int speed)
{
    if (s_active!=who || !who)
        return speed;
    int reach = perks(who->armyType).reach;
    return speed<reach ? speed+reach : speed;
}

void monsterAttack(army* who)
{
    int p = perks(who->armyType).furious;
    if (p && gpCombatManager && who->group==gpCombatManager->currArmyGroup &&
        who->index==gpCombatManager->currArmyIndex && SRandom(0,99)<p)
        who->SetSpellInfluence(eSpellFrenzy,1,eMasteryBasic,NULL);
}

static int immunity(const army& a)
{
    return a.get_spell_time(eSpellAntiMagic)>0 ? a.antiMagicSpellLevel-1 : 0;
}

static void wound(army* target, int amount, int spell)
{
    if (!target || target->numTroops<=0 || amount<=0)
        return;
    if (spell==eSpellSpontaneousCombustion && target->Is(creatureImmuneToFireSpells))
        return;
    if (spell>=0 && spell<kNumSpells) {
        amount = gpCombatManager->ModifySpellDamageForSpells(amount,spell,target);
        amount = exposure(target->armyType,spell,amount);
    }
    long hp = target->get_total_hit_points(false);
    if (hp>0 && amount>0)
        target->Damage(amount>hp ? hp : amount);
}

bool monsterHit(army* who, army* target, bool ranged)
{
    if (!handles(onMonsterHit) || !who || !target || !gpCombatManager || who->numTroops<1)
        return false;
    combatManager& battle = *gpCombatManager;
    bool active = who->group==battle.currArmyGroup && who->index==battle.currArmyIndex;
    MonsterHit e = {who->armyType,target->armyType,who->numTroops,ranged,active,
        target->Is(creatureAlive),target->Is(creatureImmuneToFireSpells),
        target->Is(creatureImmuneToMindSpells),immunity(*target),who->Is(creatureImmuneToFireSpells),
        immunity(*who),SRandom(0,99)};
    MonsterHitResult r = {-1};
    if (!emit(e,r))
        return false;
    if (r.curse)
        who->SetSpellInfluence(eSpellCurse,3,eMasteryBasic,NULL);
    if (target->numTroops<1)
        return false;
    if (r.spell==eSpellAcidBreathDefense)
        target->sMonInfo.defenseSkill = target->sMonInfo.defenseSkill>3 ? target->sMonInfo.defenseSkill-3 : 0;
    else if (r.spell==eSpellDispelHelpful) {
        for (int i=eSpellQuicksand; i<kNumSpells; ++i)
            if (target->get_spell_time(SpellID(i)) && akSpellTraits[i].m_karma>0)
                target->CancelIndividualSpell(SpellID(i));
    } else if (r.spell>=eSpellFirstCombatSpell && !r.damage && r.turns)
        target->SetSpellInfluence(r.spell,r.turns,eMasteryBasic,NULL);
    if (r.damage) {
        // A two-hex stack can cover two of the six neighboring cells.
        army* hit[7] = {target};
        int n = 1;
        if (r.area)
            for (int d=0; d<6; ++d) {
                int hex = target->GetAdjacentCellIndex(target->gridIndex,ECombatDirection(d));
                if (!battle.ValidHex(hex))
                    continue;
                army* other = battle.cell[hex].get_army();
                if (other) {
                    int j;
                    for (j=0; j<n && hit[j]!=other; ++j) {}
                    if (j==n)
                        hit[n++] = other;
                }
            }
        for (int i=0; i<n; ++i)
            wound(hit[i],r.damage,r.spell);
        battle.PowEffect(eSpellEffectNone,1);
    }
    return r.suppress!=0;
}

void recoverMonster(army* who)
{
    s_active = NULL;
    if (!handles(onMonsterRecovery) || !who || who->numTroops<1)
        return;
    MonsterRecovery e = {who->armyType,who->numTroops,who->origNumTroops,SRandom(0,99)};
    MonsterRecoveryResult r = {-1};
    if (!emit(e,r))
        return;
    if (r.revive && who->numTroops<who->origNumTroops && who->sMonInfo.hitPoints>0) {
        ++who->numTroops;
        who->residualDamage = r.wound<who->sMonInfo.hitPoints ? r.wound : who->sMonInfo.hitPoints-1;
    }
    if (r.healing)
        who->residualDamage = who->residualDamage>r.healing ? who->residualDamage-r.healing : 0;
    if (r.spell>=eSpellFirstCombatSpell && r.rank && r.turns)
        who->SetSpellInfluence(r.spell,r.turns,TSkillMastery(r.rank),NULL);
}
}
