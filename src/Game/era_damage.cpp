#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "herospec.h"
#include "artifact.h"
#include "army.h"
#include "cmbtmgr.h"
#include "csprite.h"
#include "hexcell.h"
#include "spells.h"
#include "spelldefs.h"
#include "spelleffect_type.h"
#include "era.h"
#include "era_actions.h"
#include "era_battle_memory.h"
#include "era_career.h"
#include "era_damage.h"
#include "era_engineering.h"
#include "era_field_training.h"
#include "era_festival.h"
#include "era_hits.h"
#include "era_magic.h"
#include "era_mastery.h"
#include "era_officers.h"
#include "era_modes.h"
#include "era_rounds.h"
#include "era_strikes.h"
#include "bridge.h"
#include "state.h"
#include <limits.h>
#include <string.h>
#include <string>
#include <vector>

extern TSpellTraits g_spellTraitsImp[kNumSpellsAndCreatureEffects];

namespace Era {

static void snapshotLeader(DamageHero& out, const hero* who)
{
    out.hero = out.specialty = out.spellSpecialty = -1;
    const bool present = who && unsigned(who->id) < kNumHeroes;
    for (int i = 0; i < kNumArtifactSlots; ++i) {
        const int id = present ? int(who->get_artifact(TArtifactSlot(i)).type) : -1;
        out.worn[i] = unsigned(id) < kNumArtifactTypes ? id : -1;
    }
    if (!present)
        return;
    out.hero = who->id;
    out.level = who->Level;
    out.reborn = read(Reborn, who->id) != 0;
    for (int j = 0; j < kNumSecSkills; ++j)
        out.skills[j] = who->SSLevel[j];
    const THeroSpecificAbility& ability = akHeroSpecificAbilities[who->id];
    if (ability.m_type == eHeroAbilitySecondarySkill && unsigned(ability.m_subject) < kNumSecSkills)
        out.specialty = ability.m_subject;
    if (ability.m_type == eHeroAbilitySpell && unsigned(ability.m_subject) < kNumSpells)
        out.spellSpecialty = ability.m_subject;
}

void snapshotDamageTeam(DamageTeam& out, int side, const combatManager* battle)
{
    memset(&out, 0, sizeof(out));
    if (!battle)
        battle = gpCombatManager;
    const hero* who = battle && unsigned(side) < 2 ? battle->Heroes[side] : NULL;
    snapshotLeader(out.leader, who);
    if (out.leader.hero < 0)
        return;

    out.human = unsigned(who->playerOwner) < kNumPlayers && gpGame->IsHuman(who->playerOwner);
    strncpy(out.name, who->name, sizeof(out.name) - 1);
    out.power = who->GetPrimarySkill(ePriSkillPower);
    out.mana = who->mana;
    out.maximum = spellLimit(who);
    out.efficiency = 100;
    getCareer(who, out.career);
    if (battle == gpCombatManager)
        officerState(side, out.officer);
    const int id = who->id;
    out.ward = min(3, max(0, careerValue(id, MachineUpgrades + 22)));
    out.aura = min(3, max(0, careerValue(id, MachineUpgrades + 23)));
    out.resisted = min(1000, max(0, careerValue(id, ResistanceBonus)));
    const BattleTrainingResult* field = fieldBonuses(who);
    if (field)
        out.efficiency = field->efficiency;
    for (int i = 0; i < 3; ++i)
        out.victories[i] = min(999, max(0, careerValue(id, SetVictories + i)));
    for (int j = 0; j < 6; ++j)
        out.discoveries[j] = min(1000, max(0, careerValue(id, Discoveries + j)));
}

struct DamagePass {
    DamageStep step;
    int spell, base;
    const hero* caster;
    const army* source;
    int selection;
    bool ranged, indirect, stopped;
    int consumed;
    bool cast;
    int accumulated;
    bool* blind;
};

static bool physicalStage(int step)
{
    return step == PhysicalAdjustment || step == PhysicalContact || step == PhysicalReaction ||
           step == PhysicalSecondary || step == PhysicalImpact;
}

static void snapshotDamage(DamageContext& hit, const combatManager& b, const army& target,
                           const DamagePass& pass)
{
    snapshotBattle(hit.battle, b);
    snapshotImpact(hit.impact, pass.source, &target, -1, pass.ranged, pass.indirect);
    hit.step = pass.step;
    hit.spell = pass.spell;
    hit.selection = pass.selection;
    hit.base = max(0, pass.base);
    hit.stopped = pass.stopped;
    snapshotDamageTeam(hit.teams[0], 0, &b);
    snapshotDamageTeam(hit.teams[1], 1, &b);
    if (pass.caster && pass.caster == b.Heroes[0])
        hit.caster = hit.teams[0].leader;
    else if (pass.caster && pass.caster == b.Heroes[1])
        hit.caster = hit.teams[1].leader;
    else
        snapshotLeader(hit.caster, pass.caster);
    if (unsigned(target.group) < 2)
        hit.guard = hit.teams[target.group].leader;
    else
        snapshotLeader(hit.guard, NULL);
    if (pass.step == SpellCorrection)
        snapshotSchool(hit, target, pass.source);
    else if (pass.step == MagicWard)
        snapshotWard(hit, target);
    else if (pass.step == ReflectedFire) {
        hit.school.cast = pass.cast;
        hit.school.guarded = target.get_spell_time(eSpellProtectionFromFire) > 0;
        if (hit.caster.hero >= 0)
            hit.school.upgrade = min(1000, max(0, careerValue(hit.caster.hero, SpellUpgrade + hit.spell)));
    } else if (pass.step == BurningStack)
        hit.school.accumulated = pass.accumulated;
    if (physicalStage(pass.step) && pass.source)
        snapshotPhysical(hit, *pass.source, target);
    if (pass.step == PhysicalSecondary) {
        hit.school.week = read(CurrentMagicWeek, 0);
        hit.physical.human = b.IsHuman[0] || b.IsHuman[1];
        for (int side = 0; side < 2; ++side)
            if (hit.teams[side].leader.hero >= 0 && unsigned(b.Heroes[side]->playerOwner) < kNumPlayers)
                engineering(b.Heroes[side], hit.physical.plans[side]);
    }
    if ((pass.step == PhysicalImpact || pass.step == PhysicalAdjustment) &&
        pass.source && pass.source->get_spell_time(eSpellSlayer) &&
        unsigned(pass.source->slayerLevel) < 4)
        hit.slayer = akSpellTraits[eSpellSlayer].m_mastery_bonus[pass.source->slayerLevel];
}

static bool validSecondary(const DamageContext& hit, const SecondaryImpact& r)
{
    const BattleStack& target = hit.impact.target.stack;
    if (hit.step != PhysicalSecondary || !resolveStack(hit.impact.source.stack) || !resolveStack(target) ||
        r.effect >= kNumSpellEffects || r.flash >= kNumSpellEffects || !validCue(r.cue))
        return false;
    if (r.health && (__int64(target.health) + r.health < 1 || __int64(target.health) + r.health > INT_MAX))
        return false;
    if ((!r.radius && (r.nearby || r.effect)) || (!r.recoil && (r.cue.message[0] || r.cue.effect || r.cue.sound[0] || r.cue.delay)))
        return false;
    // Only the four direct bolts have a fixed power and a single target.
    if (!r.spell)
        return !r.power;
    return r.spell >= eSpellMagicBolt && r.spell <= eSpellDecay && r.power && combatManager::ValidHex(target.hex);
}

static bool applySecondary(const BattleImpact& hit, const SecondaryImpact& r, army& a, army& d)
{
    combatManager& battle = *gpCombatManager;
    if (r.radius) {
        // A wide neighbor still occupies one slot. Save all identities
        // before damage callbacks can remove or replace any of them.
        BattleStack nearby[combatManager::MAX_COMBAT_ARMIES + 1];
        int count = 0, i;
        for (i = 0; i < battle.numArmies[d.group] && i <= combatManager::MAX_COMBAT_ARMIES; ++i) {
            army& other = battle.Armies[d.group][i];
            if (&other != &d && other.numTroops > 0 && combatManager::ValidHex(other.gridIndex) &&
                between(&d, &other) <= r.radius && snapshotStack(nearby[count], &other))
                ++count;
        }
        hitPicture(r.effect, &d);
        for (i = 0; i < count && r.nearby; ++i) {
            if (gpCombatManager != &battle)
                return false;
            army* other = resolveStack(nearby[i]);
            if (other && other->numTroops > 0)
                other->Damage(min(r.nearby, stackHealth(other->numTroops, other->sMonInfo.hitPoints, other->residualDamage)));
        }
        if (gpCombatManager != &battle || resolveStack(hit.source.stack) != &a || resolveStack(hit.target.stack) != &d)
            return false;
    }
    hitPicture(r.flash, &d);
    if (r.spell) {
        TSpellTraits& traits = g_spellTraitsImp[r.spell];
        const int bonus = traits.m_mastery_bonus[eMasteryExpert], factor = traits.m_power_factor;
        traits.m_mastery_bonus[eMasteryExpert] = r.power;
        traits.m_power_factor = 0;
        castAs(a, r.spell, d.gridIndex, eMasteryExpert, 3, true);
        traits.m_mastery_bonus[eMasteryExpert] = bonus;
        traits.m_power_factor = factor;
        if (gpCombatManager != &battle || resolveStack(hit.source.stack) != &a || resolveStack(hit.target.stack) != &d)
            return false;
    }
    if (r.health)
        d.origHitPoints = d.sMonInfo.hitPoints = hit.target.stack.health + r.health;
    if (r.recoil && a.numTroops > 0) {
        burnDamage(a, r.recoil);
        if (gpCombatManager != &battle || resolveStack(hit.source.stack) != &a)
            return false;
        showCue(a, r.cue);
        battle.PowEffect(eSpellEffectNone, 1);
    }
    return gpCombatManager == &battle && resolveStack(hit.source.stack) == &a && resolveStack(hit.target.stack) == &d;
}

static bool permitted(const DamageContext& hit, const BattleDamageResult& r)
{
    static const SchoolEffects empty = {0};
    if (hit.step != SpellCorrection && memcmp(&r.school, &empty, sizeof(empty)))
        return false;
    if (!validCue(r.cue) || (r.pose && hit.step != PhysicalImpact && hit.step != PhysicalAdjustment))
        return false;
    if (hit.step == BurningStack && (r.cue.sound[0] || r.cue.effect || r.cue.delay))
        return false;
    if (r.stop && (!physicalStage(hit.step) || hit.step == PhysicalAdjustment))
        return false;
    if (r.consume && hit.step != PhysicalImpact)
        return false;
    return !r.consume || (hit.impact.target.hp && r.damage >= hit.impact.target.hp);
}

bool estimateBattle(BattleEstimate& e, BattleEstimateResult& result)
{
    Listener who;
    bool accepted = false;
    for (bool more = firstListener(onBattleEstimate, who); more; more = nextListener(who)) {
        BattleMemory cells(who, e.left, e.right);
        BattleEstimateResult next = result;
        if (!emitOne(who, e, next) || !cells.current())
            continue;
        const int step = e.hit.step;
        if ((step == SpellHelp || step == SpellChance || step == SpellRadius || step == ActiveSpell) &&
            next.damage != result.damage) {
            rejectRequest(who, "spell information cannot change damage");
            continue;
        }
        if (next.help[0] && step != SpellHelp && step != StrikeFortune && step != MagicArtillery) {
            rejectRequest(who, "unexpected text for a damage estimate");
            continue;
        }
        if (next.chance != result.chance && step != SpellChance && step != StrikeFortune) {
            rejectRequest(who, "unexpected chance for a damage estimate");
            continue;
        }
        if ((next.roundChance != result.roundChance && step != SpellChance) ||
            (next.fortune != result.fortune && step != StrikeFortune) ||
            (next.radius != result.radius && step != SpellRadius) ||
            (next.applies != result.applies && step != ActiveSpell)) {
            rejectRequest(who, "unexpected effect for a battle estimate");
            continue;
        }
        if ((step == StrikeFortune && next.damage > 1000) ||
            (step == MagicArtillery && next.damage > (e.artillery.blocked ? 0 : max(0, e.hit.impact.target.hp - 1)))) {
            rejectRequest(who, "damage estimate exceeds the allowed amount");
            continue;
        }
        if (e.hit.step == SpellQuantity ? next.damage != result.damage ||
                !validQuantity(e.cast.spell, next.quantity, next.creature, result.creature != -1)
            : next.quantity != result.quantity || next.creature != result.creature) {
            rejectRequest(who, "invalid spell quantity estimate");
            continue;
        }
        accepted = true;
        result = next;
    }
    return accepted;
}

float spellGuard(const combatManager& b, int side, const army* d, int spell, float chance, bool hostile)
{
    if (!handles(onBattleEstimate) || gpCombatManager != &b || !d || unsigned(d->group) > 1 ||
        unsigned(d->index) > combatManager::MAX_COMBAT_ARMIES || unsigned(side) > 1 ||
        unsigned(spell) >= kNumSpells || d->armyType == eCreatureNone)
        return chance;

    BattleEstimate e = {{{0}}};
    DamagePass pass = { SpellChance, spell, 0, b.Heroes[side], NULL, -1 };
    snapshotDamage(e.hit, b, *d, pass);
    SpellResistance& guard = e.resistance;
    guard.friendly = !hostile && akSpellTraits[spell].m_karma > 0;
    guard.shooter = d->Is(creatureShootingArmy);

    // Every living stack on this side can sustain the Anti-Magic bonus.
    for (int i = 0; i < b.numArmies[d->group] && i <= combatManager::MAX_COMBAT_ARMIES; ++i) {
        const army& stack = b.Armies[d->group][i];
        if (stack.armyType != eCreatureNone && stack.numTroops > 0 && stack.get_spell_time(eSpellAntiMagic) > 0) {
            guard.antiMagic = true;
            break;
        }
    }
    static const int posts[2][3] = {{18,51,153}, {32,67,169}};
    static const int machines[3] = {eCreatureAmmoCart, eCreatureBallista, eCreatureFirstAidTent};
    for (int j = 0; j < 3; ++j) {
        const army* post = b.cell[posts[d->group][j]].get_army();
        guard.posts[j] = post && post->armyType == machines[j];
    }

    BattleEstimateResult result = {0};
    const int initial = int((1.0f - chance) * 100.0f + 0.5f);
    result.chance = min(100, max(0, initial));
    if (!estimateBattle(e, result) || (!result.roundChance && result.chance == initial))
        return chance;
    return (100 - result.chance) / 100.0f;
}

static int damagePass(const combatManager& b, const army& target, DamagePass& pass, int amount, bool live,
                      std::vector<std::string>* reports = NULL)
{
    if (!handles(live ? onBattleDamage : onBattleEstimate))
        return amount;
    if (!live) {
        BattleEstimate e = {{{0}}};
        snapshotDamage(e.hit, b, target, pass);
        BattleEstimateResult r = {amount};
        return estimateBattle(e, r) ? r.damage : amount;
    }

    Listener who;
    for (bool more = firstListener(onBattleDamage, who); more; more = nextListener(who)) {
        BattleDamage e = {{{0}}};
        snapshotDamage(e.hit, b, target, pass);
        BattleMemory cells(who, e.left, e.right);
        e.targetMark = cells.mark(e.hit.impact.target.stack);
        BattleDamageResult r = {amount};
        if (pass.step == SpellCorrection)
            r.school.burn = -1;
        if (!emitOne(who, e, r))
            continue;
        if (!matchesActor(e.hit.impact.target, &target) ||
            (pass.source && !matchesActor(e.hit.impact.source, pass.source))) {
            rejectRequest(who, "damage participant changed");
            continue;
        }
        army& at = const_cast<army&>(target);
        static const SecondaryImpact empty = {0};
        const bool secondary = memcmp(&r.secondary, &empty, sizeof empty) != 0;
        static const PhysicalEffects none = {{{0}}};
        const bool physical = memcmp(&r.physical, &none, sizeof none) != 0;
        if (!permitted(e.hit, r) || (secondary && (!pass.source || !validSecondary(e.hit, r.secondary))) ||
            (pass.step == SpellCorrection && !validSchool(e.hit, r, at)) ||
            (physical && (!physicalStage(pass.step) || !pass.source || !validatePhysical(e.hit, r.physical, pass.blind != NULL)))) {
            rejectRequest(who, "invalid damage request");
            continue;
        }
        if (!cells.prepare(r.left, r.right, &e.hit.impact.target.stack, &r.targetMark))
            continue;
        cells.commit();
        amount = r.damage;
        if (pass.step == SpellCorrection) {
            applySchool(e.hit, r, at);
            continue;
        }
        if (r.stop)
            pass.stopped = true;
        if (r.consume)
            pass.consumed = e.hit.impact.target.hp;
        if (secondary && !applySecondary(e.hit.impact, r.secondary, *const_cast<army*>(pass.source), at))
            break;
        if (physical) {
            if (r.physical.blind)
                *pass.blind = true;
            applyPhysical(e.hit, r.physical, *const_cast<army*>(pass.source), at);
            if (&b != gpCombatManager || resolveStack(e.hit.impact.target.stack) != &target ||
                resolveStack(e.hit.impact.source.stack) != pass.source)
                break;
        }
        if (reports) {
            if (r.cue.message[0])
                reports->push_back(r.cue.message);
        } else
            showCue(at, r.cue);
        // PowEffect consumes the struck stack's animation. This is not a Defend order.
        if (r.pose && !e.hit.battle.quick && b.mainWindow && !at.Is(creatureDefending)) {
            at.bShowAttackFrames = true;
            at.iShowAttackFrameType = cs_defend;
        }
    }
    return amount;
}

int wardImpact(const combatManager& b, const army& target, int spell, int amount)
{
    if (gpCombatManager != &b || unsigned(spell) >= kNumSpells || amount <= 0 ||
        !handles(onBattleDamage) || !stackGeneration(target))
        return amount;
    DamagePass ward = { MagicWard, spell, amount, unsigned(b.currControl) < 2 ? b.Heroes[b.currControl] : NULL,
                        NULL, -1 };
    return damagePass(b, target, ward, amount, true);
}

int reflectImpact(const army& shield, const army& target, int amount, int physical, bool cast)
{
    const combatManager& b = *gpCombatManager;
    DamagePass pass = { ReflectedFire, eSpellFireShield, physical, b.Heroes[shield.group], &shield, -1 };
    pass.cast = cast;
    return damagePass(b, target, pass, amount, true);
}

void burnImpact(army& target, int spell, int amount, int accumulated)
{
    BattleStack recipient;
    if (!snapshotStack(recipient, &target))
        return;
    DamagePass pass = { BurningStack, spell, amount, NULL, NULL, -1 };
    pass.accumulated = accumulated;
    // The damage can remove the corpse. Print its messages after the hit,
    // before the one mass effect covering all the burning stacks.
    std::vector<std::string> reports;
    amount = damagePass(*gpCombatManager, target, pass, amount, true, &reports);
    if (resolveStack(recipient) != &target)
        return;
    burnDamage(target, amount);
    for (size_t i = 0; i < reports.size(); ++i)
        hitNote(reports[i].c_str());
}

int spellImpact(const combatManager& b, const army& target, int spell, int base,
                int amount, bool live, const hero* caster, const army* source)
{
    if (handles(live ? onBattleDamage : onBattleEstimate) && gpCombatManager == &b && !b.InPlacementPhase &&
        unsigned(b.currControl) < 2 && unsigned(b.currArmyGroup) < 2 &&
        unsigned(target.group) < 2 && unsigned(target.index) <= combatManager::MAX_COMBAT_ARMIES &&
        unsigned(spell) < kNumSpells) {
        const army* actor = source;
        if (!actor && unsigned(b.currArmyIndex) <= combatManager::MAX_COMBAT_ARMIES)
            actor = &b.Armies[b.currArmyGroup][b.currArmyIndex];
        if (actor && actor->armyType == eCreatureNone)
            actor = NULL;
        DamagePass correction = { SpellCorrection, spell, base, b.Heroes[b.currControl], actor, -1 };
        amount = damagePass(b, target, correction, amount, live);
    }
    if (live && Cast::active(spell)) {
        festivalSpell(target, amount);
        // Only damage can be dodged. Slow or Curse still work on such a stack.
        if ((b.giNextAction == COMBAT_ACTION_CAST_SPELL || b.giNextAction == COMBAT_ACTION_ARMY_CAST_SPELL) &&
            avoidSpell(&target, target.gridIndex != b.giNextActionGridIndex))
            amount = 0;
    }
    if (amount <= 0)
        return amount;
    // An order may trigger several secondary spells. Only the acting
    // stack's own cast supplies a source stack and a selection.
    if (live) {
        caster = b.giNextAction == COMBAT_ACTION_CAST_SPELL && unsigned(b.currControl) < 2
                 ? b.Heroes[b.currControl] : NULL;
        source = b.giNextAction == COMBAT_ACTION_ARMY_CAST_SPELL && Cast::active(spell) &&
                 selectedUnit(b) >= 0 ? b.get_current_army() : NULL;
    }
    DamagePass pass = { MagicDamage, spell, base, caster, source, live && source ? b.giNextActionExtra : -1 };
    return damagePass(b, target, pass, amount, live);
}

int adjustImpact(const army& source, const army& target, int base, int amount, bool ranged, bool live)
{
    if (!gpCombatManager || unsigned(source.group) >= 2)
        return amount;
    DamagePass pass = { PhysicalAdjustment, -1, base, gpCombatManager->Heroes[source.group], &source, -1, ranged };
    return damagePass(*gpCombatManager, target, pass, amount, live);
}

int physicalImpact(DamageStep step, const army& source, const army& target, int amount, bool ranged,
                   bool indirect, bool& blocked, int* preyHp, bool* blind)
{
    if (!gpCombatManager || unsigned(source.group) >= 2 || !physicalStage(step))
        return amount;
    DamagePass pass = { step, -1, amount, gpCombatManager->Heroes[source.group], &source, -1,
                        ranged, indirect, blocked };
    pass.blind = blind;
    amount = damagePass(*gpCombatManager, target, pass, amount, true);
    blocked = pass.stopped;
    if (preyHp && !blocked)
        *preyHp = pass.consumed;
    return amount;
}

} // namespace Era
