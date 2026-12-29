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
#include "era_career.h"
#include "era_rounds.h"
#include "era_magic.h"
#include "era_creatures.h"
#include "era_instinct.h"
#include "era_actions.h"
#include "era_health_bars.h"
#include "era_hits.h"
#include "era_talents.h"
#include "era_strikes.h"
#include "battle_turns.h"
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

const MonsterPerkResult& perks(int unit)
{
    static const MonsterPerkResult none = {-1};
    return unsigned(unit) < kNumCreatureAndSiegeWeaponTypes ? s_perks[unit] : none;
}

void resetPerks()
{
    memset(s_perks,0,sizeof(s_perks));
}

void configurePerks()
{
    resetPerks();
    if (!handles(onMonsterPerk))
        return;
    for (int i=0; i<kNumCreatureAndSiegeWeaponTypes; ++i) {
        MonsterPerk e = {i,handles(onBattleExperience)};
        MonsterPerkResult r = {-1};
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
            decay(city.defenders());
    }
}

// A vulnerability multiplies the damage that survived the normal
// immunity and resistance checks.
int exposure(int unit, int spell, int, int damage)
{
    if (!handles(onMagicExposure) || damage <= 0)
        return damage;
    MagicExposure e = {unit,spell};
    MagicExposureResult r = {100};
    if (!emit(e,r) || r.percent==100)
        return damage;
    const __int64 value = (__int64)damage*r.percent/100;
    return value >= INT_MAX ? INT_MAX : int(value);
}

// Renew a short ward only at a round boundary. Dispelling it creates
// an opening until then. A hero's stronger or longer spell takes priority.
static void wards(combatManager& battle)
{
    if (!handles(onMonsterPerk))
        return;
    for (int side=0; side<2; ++side)
        for (int i=0; i<battle.numArmies[side]; ++i) {
            army& a = battle.Armies[side][i];
            const MonsterPerkResult& p = perks(a.armyType);
            if (a.numTroops <= 0 || p.spell < eSpellFirstCombatSpell || !p.rank || !p.duration)
                continue;
            if (a.get_spell_time(SpellID(p.spell)) < p.duration)
                a.SetSpellInfluence(p.spell,p.duration,TSkillMastery(p.rank),NULL);
        }
}

int extraReplies(int unit)
{
    return perks(unit).counters;
}

void beginInstinct(combatManager& battle)
{
    BattleStorage::turns().leaper = 0;
    wards(battle);
}

void instinctRound(combatManager& battle)
{
    wards(battle);
}

// Reach belongs to a particular activation, never to the initiative
// calculation for the next stack or to a later occupant of this slot.
void instinctTurn(army& who)
{
    BattleStorage::turns().leaper = gpCombatManager && !gpCombatManager->InPlacementPhase &&
        perks(who.armyType).reach ? stackGeneration(who) : 0;
}

int instinctSpeed(const army& who)
{
    const int speed = who.sMonInfo.speed;
    const MonsterPerkResult& p = perks(who.armyType);
    if (p.reach && who.numTroops > 0 && speed < p.reachBelow && BattleStorage::turns().leaper &&
        BattleStorage::turns().leaper == stackGeneration(who))
        return speed+p.reach;
    return speed;
}

void instinctEnd()
{
    BattleTurns& turns = BattleStorage::turns();
    if (turns.action.order != COMBAT_ACTION_CAST_SPELL)
        turns.leaper = 0;
}

static void show(const char* text)
{
    if (text[0] && !gpCombatManager->IsQuickCombat() && gpCombatManager->mainWindow)
        gpCombatManager->mainWindow->combat_message(text,true,false);
}

// Every decision names the live participants of this exact strike. A
// responder, a second attack and a new activation never borrow a cached
// order's target, roll or population.
static bool reaction(int step, const army& source, const army& target, InstinctResult& r)
{
    if (!handles(onInstinct) || !gpCombatManager || gpCombatManager->InPlacementPhase ||
        source.numTroops <= 0 || source.Is(creatureDead) || source.IsIncapacitated() ||
        !combatManager::ValidHex(source.gridIndex) ||
        gpCombatManager->cell[source.gridIndex].get_army() != &source || target.numTroops <= 0 ||
        target.Is(creatureDead | creatureSiegeWeapon | creatureClone) ||
        !combatManager::ValidHex(target.gridIndex) ||
        gpCombatManager->cell[target.gridIndex].get_army() != &target)
        return false;
    Instinct e = {0};
    e.step = step;
    e.unit = source.armyType;
    e.kind = e.other = target.armyType;
    e.count = source.numTroops;
    e.initial = source.origNumTroops;
    e.wounds = source.residualDamage;
    e.living = target.Is(creatureAlive) && !target.Is(creatureUndead);
    e.defense = target.sMonInfo.defenseSkill;
    memset(&r,0,sizeof(r));
    r.spell = r.effect = -1;
    return emit(e,r);
}

static bool apply(const InstinctResult& r, army& source, army& target)
{
    if (r.spell < eSpellFirstCombatSpell || r.spell >= kNumSpellsAndCreatureEffects || r.power <= 0)
        return false;
    combatManager& b = *gpCombatManager;
    const unsigned attempt = BattleStorage::serial();
    const int spawn = stackGeneration(target);
    const int side = source.get_controlling_side();
    const SpellID id = SpellID(r.spell);
    const bool direct = r.by == InstinctByTouch;
    const int health = stackHealth(target.numTroops,target.sMonInfo.hitPoints,target.residualDamage);
    const int defense = target.sMonInfo.defenseSkill;
    // A resistance-only request still needs a legal, non-immune target.
    const bool cast = !direct && r.by != InstinctByResist;
    // Let CastSpell roll exactly once when it handles resistance itself.
    // Area spells make that roll separately for each recipient.
    if (cast && (spellLimits(id).creatureResistance || !SpellTargetsASingleArmy(id,r.rank))) {
        if (!b.ValidSpellTargetArmy(id,side,&target,true,combatManager::eCasterCreature))
            return false;
    } else if (!b.SpellCastWorks(id,side,&target,false,combatManager::eCasterCreature))
        return false;
    if (direct)
        target.SetSpellInfluence(id,r.power,TSkillMastery(r.rank),NULL);
    else if (cast)
        castAs(source,id,target.gridIndex,r.rank,min(r.power,INT_MAX/100),true);
    if (&b != gpCombatManager || BattleStorage::serial() != attempt ||
        stackGeneration(target) != spawn || target.numTroops <= 0)
        return false;
    // A resisted cast cannot grant a free attack or secondary damage.
    if (cast && r.hold && (r.watch == InstinctWatchDefense
            ? target.sMonInfo.defenseSkill >= defense
            : stackHealth(target.numTroops,target.sMonInfo.hitPoints,target.residualDamage) >= health))
        return false;
    if (r.damage > 0) {
        if (r.effect >= 0 && !b.IsQuickCombat())
            b.SpellEffect(r.effect,&target,100,false);
        const int life = stackHealth(target.numTroops,target.sMonInfo.hitPoints,target.residualDamage);
        int damage = min(r.damage,min(life,INT_MAX-target.residualDamage));
        countDamage(target,damage);
        const int killed = strike(target,damage);
        b.damage_message(akSpellTraits[id].m_name,1,damage,&target,killed);
        if (damage > 0)
            b.PowEffect(eSpellEffectNone,1);
        else if (!cast && !direct)
            return false;
    }
    show(r.note);
    return r.hold != 0;
}

void instinctAim(army& source)
{
    InstinctResult r;
    if (reaction(InstinctAim,source,source,r))
        apply(r,source,source);
}

// A hold only prevents the reply to this blow. It never writes to the
// normal retaliation budget or forces a later turn to become a Wait.
bool instinctHit(army& source, army& target, bool ranged, bool answer)
{
    if (!handles(onInstinct) || source.get_controlling_side() == target.get_controlling_side())
        return false;
    const StrikeFrame* blow = StrikeFrame::current();
    if (!blow || blow->source != &source || blow->target != &target ||
        blow->sourceGeneration != stackGeneration(source) || blow->targetGeneration != stackGeneration(target))
        return false;
    InstinctResult r;
    bool held = false;
    if (reaction(ranged ? InstinctShot : answer ? InstinctAnswer : InstinctBlow,source,target,r))
        held = apply(r,source,target);
    if (blow->sourceGeneration != stackGeneration(source) || blow->targetGeneration != stackGeneration(target))
        return held;
    if (reaction(InstinctCurse,target,source,r))
        apply(r,target,source);
    return held || target.IsIncapacitated();
}

void instinctActivation(army& who)
{
    InstinctResult r;
    if (!reaction(InstinctRest,who,who,r))
        return;
    if (r.heal > 0) {
        who.residualDamage = max(0,int(who.residualDamage)-r.heal);
        woundSeen(who);
        show(r.note);
    }
    if (r.revive && who.numTroops < who.origNumTroops) {
        who.numTroops += min(r.revive, who.origNumTroops - who.numTroops);
        who.residualDamage = min(r.wound,max(0,int(who.sMonInfo.hitPoints)-1));
        woundSeen(who);
    }
    apply(r,who,who);
}
}
