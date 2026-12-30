#include "includes.h"
#include "army.h"
#include "armygrp.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "creaturetype.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "kb.h"
#include "misc.h"
#include "resourcemanager.h"
#include "spell_type.h"
#include "spells.h"
#include "text.h"
#include "textresource.h"
#include "era.h"
#include "era_language.h"
#include "bridge.h"
#include "era_wog_text.h"
#include "era_magic.h"
#include "era_battle_hooks.h"
#include "era_damage.h"
#include "era_talents.h"
#include "era_spell_hints.h"

#include <stdio.h>
#include <string.h>

namespace Era {

// The two blocks of SpDescr.txt have the same order.
enum SpellLine {
    NoLine, HitLine, RiseLine, HealLine, LossLine, SacrificeLine,
    DamageInBook = 7, HealInBook, HypnotizeInBook, MineInBook, RiseInBook,
    ChainInBook, SummonInBook, DemonsLine, AngelsLine, SpellLines
};
static std::vector<std::string> s_spellLines;

static bool hasSpellDescriptions()
{
    if (!plugins())
        return false;
    if (s_spellLines.empty()) {
        if (!ResourceManager::PointToBitmapResource("SpDescr.txt"))
            return false;
        TTextResource* table = ResourceManager::GetText("SpDescr.txt");
        const int offset = Wog::russianSpellDescriptions() ? 17 : 0;
        if (table && table->GetNumberOfStrings() >= offset + SpellLines)
            for (int i = 0; i < SpellLines; ++i)
                s_spellLines.push_back((*table)[offset + i]);
        ResourceManager::Dispose(table);
    }
    return !s_spellLines.empty();
}

// Both types of aiming use the game's combat message buffer.
static bool writeHint(char* text, const std::string& line)
{
    if (line.empty() || line.size() >= sizeof(gText))
        return false;
    strcpy(text, line.c_str());
    return true;
}

static std::string amount(int value)
{
    return value >= 10000000 ? numberText(value / 1000000) + "M" : value >= 10000 ? numberText(value / 1000) + "k"
                                                                                  : numberText(value);
}

static std::string interval(int low, int high)
{
    return low == high ? amount(low) : amount(low) + "-" + amount(high);
}

static int piles(int health, int each) { return (health + each - 1) / each; }

// The live numbers of the stack a spell aims at, in full: a clone has a single
// hit point.
struct Aim {
    std::string unit;
    int count, lost, each, total, wound;

    explicit Aim(const army& stack)
        : unit(stack.GetName()), count(stack.numTroops), lost(stack.origNumTroops - stack.numTroops),
          each(max(1, stack.sMonInfo.hitPoints)), total(count ? stack.get_total_hit_points(false) : 0),
          wound(count ? stack.residualDamage : 0) {}
    // How many a hit kills, and how many a revival raises once the wound of
    // the first creature is healed.
    int killed(int damage) const { return damage >= total ? count : count - piles(total - damage, each); }
    int missing() const { return (count + lost) * each - total; }
    int raised(int health) const { return health >= missing() ? lost : piles(max(0, health - wound), each); }
};

static std::string spellName(int spell) { return akSpellTraits[spell].m_name; }

// What the line for the target of a spell tells, and what the spell book adds.
enum SpellAim { AimStock, AimPlain, AimDamage, AimRevive, AimAnimate, AimCure, AimSacrifice, AimTeleport, AimObstacle };
enum BookLine {
    BookLineStock, BookLinePlain, BookLineDamage, BookLineHeal, BookLineHypnotize, BookLineMine, BookLineRise,
    BookLineChain, BookLineSummon
};

static int aimOf(int spell)
{
    switch (spell) {
    case eSpellCure: return AimCure;
    case eSpellResurrection: return AimRevive;
    case eSpellAnimateDead: return AimAnimate;
    case eSpellSacrifice: return AimSacrifice;
    case eSpellTeleport: return AimTeleport;
    case eSpellRemoveObstacle: return AimObstacle;
    // Magic Arrow, Ice Bolt, Lightning Bolt, Implosion, Chain Lightning,
    // Fireball, Inferno, Meteor Shower
    case eSpellMagicBolt: case eSpellIceRay: case eSpellLightningBolt: case eSpellDecay:
    case eSpellChainLightning: case eSpellSpontaneousCombustion: case eSpellFireblast: case eSpellMeteorShower:
    case eSpellTitansLightningBolt: return AimDamage;
    }
    return unsigned(spell) < kNumSpells ? AimPlain : AimStock;
}

static int bookLineOf(int spell)
{
    if (unsigned(spell) >= kNumSpells || !spellLimits(spell).amountShown)
        return BookLineStock;
    switch (spell) {
    case eSpellLandMine: return BookLineMine;
    case eSpellFireWall: return BookLineDamage;
    case eSpellChainLightning: return BookLineChain;
    case eSpellCure: return BookLineHeal;
    case eSpellResurrection: case eSpellAnimateDead: return BookLineRise;
    case eSpellHypnotize: return BookLineHypnotize;
    }
    return spell >= eSpellSummonFireElemental ? BookLineSummon
        : akSpellTraits[spell].m_flags & SPELL_FLAG_DAMAGE ? BookLineDamage : BookLinePlain;
}

bool sacrificeHint(combatManager& battle, int hex, bool first, char* text)
{
    if (!hasSpellDescriptions() || battle.giNextAction != COMBAT_ACTION_CAST_SPELL ||
        battle.giNextActionExtra != eSpellSacrifice)
        return false;
    const ECombatSide side = battle.currControl;
    if (first) {
        const army* target = battle.find_spell_target(eSpellSacrifice, side, hex, true, combatManager::eCasterHero);
        if (!target)
            return false;
        const Aim aim(*target);
        return writeHint(text, fillText(s_spellLines[LossLine], aim.unit, amount(aim.missing()), amount(aim.lost)));
    }

    const combatManager::SacrificeTargets targets = battle.sacrifice_targets(
        battle.giNextActionGridIndex, hex, combatManager::eCasterHero);
    if (!targets.valid() || !battle.Heroes[side])
        return false;
    const TSkillMastery mastery = battle.Heroes[side]->get_spell_level(eSpellSacrifice, battle.m_magicTerrain);
    // A festival prank rolls at execution only. Show the ordinary gift.
    const int gift = battle.sacrifice_amount(*targets.donor, battle.iSideSpellPower[side], mastery);
    const Aim aim(*targets.recipient);
    return writeHint(text, fillText(s_spellLines[SacrificeLine], targets.donor->GetName(), amount(gift),
                                    amount(aim.missing()), amount(aim.raised(gift)), amount(aim.lost)));
}

// The aiming line must not roll combat chances or apply on-hit effects.
static int previewAmount(const combatManager& battle, int spell, const army* target, const army* actor,
                         int strength, int mastery)
{
    const hero* caster = battle.Heroes[battle.currControl];
    const TSpellTraits& traits = akSpellTraits[spell];
    int amount = traits.m_power_factor*strength + traits.m_mastery_bonus[mastery];
    if (caster) {
        if (traits.m_flags & SPELL_FLAG_DAMAGE)
            amount = caster->modify_spell_damage(SpellID(spell),amount,target);
        else
            amount += caster->GetHeroSpellBonus(SpellID(spell),target->sMonInfo.level,amount);
    }
    if (!(traits.m_flags & SPELL_FLAG_CALIPH_SPELL)) {
        const int original = amount;
        amount = ::modify_spell_damage(original,SpellID(spell),target->armyType);
        amount = spellShield(target,spell,original,amount);
        amount = damaging(actor, *target, actor ? NULL : caster, spell, original, amount, false, true);
        if (traits.m_flags & SPELL_FLAG_DAMAGE)
            amount = spellImpact(battle, *target, spell, original, amount, false, actor ? NULL : caster, actor);
        amount = battle.ModifySpellDamageForSpells(amount,spell,target);
    }
    return amount;
}

static bool estimate(const combatManager& battle, int spell, const army* target, const army* actor, char* text)
{
    const int kind = aimOf(spell);
    if (!target || (kind != AimDamage && kind != AimCure && kind != AimRevive && kind != AimAnimate))
        return false;
    const ECombatSide side = battle.currControl;
    if (!target->Is(creatureDead) &&
        !battle.ValidSpellTargetArmy(SpellID(spell),side,target,true,
                                     actor ? combatManager::eCasterCreature : combatManager::eCasterHero))
        return false;
    const hero* caster = battle.Heroes[side];
    army::SpellStrength strength;
    if (actor) {
        strength = actor->get_creature_spell_strength();
        if (battle.m_magicTerrain == MAGIC_TERRAIN_MAGIC_PLAINS)
            strength.mastery = eMasteryExpert;
    } else {
        strength.minimum = strength.maximum = caster ? battle.iSideSpellPower[side] : 1;
        strength.mastery = caster ? caster->get_spell_level(SpellID(spell),battle.m_magicTerrain) : eMasteryNone;
    }
    const int health = previewAmount(battle, spell, target, actor, strength.minimum, strength.mastery);
    const Aim aim(*target);
    if (kind == AimCure)
        return writeHint(text, fillText(s_spellLines[HealLine], aim.unit, amount(min(health, aim.wound))));
    if (kind == AimDamage) {
        const int upper = strength.minimum == strength.maximum ? health :
            previewAmount(battle, spell, target, actor, strength.maximum, strength.mastery);
        return writeHint(text, fillText(s_spellLines[HitLine], spellName(spell), aim.unit, interval(health, upper),
                                        interval(aim.killed(health), aim.killed(upper)), ""));
    }
    return writeHint(text, fillText(s_spellLines[RiseLine], spellName(spell), aim.unit, amount(health),
                                    amount(aim.raised(health)), ""));
}

bool creatureSpellHint(const combatManager& battle, const army& target, char* text)
{
    if (!hasSpellDescriptions())
        return false;
    const army& actor = spellCasterSlot(battle);
    return estimate(battle,actor.get_dragon_spell(),&target,&actor,text);
}

bool revivalHint(const army& actor, int hex, char* text)
{
    if (!hasSpellDescriptions())
        return false;
    const int side = actor.get_controlling_side();
    const bool angel = actor.resurrection_power() > 0;
    const army* target = angel
        ? gpCombatManager->find_resurrection_target(side,hex,combatManager::eCasterCreature)
        : gpCombatManager->find_demonic_resurrection_target(side,hex);
    if (!target)
        return false;
    return writeHint(text, fillText(s_spellLines[angel ? AngelsLine : DemonsLine],
                                    amount(actor.get_resurrection_size(target)), target->GetName()));
}

// 0x100015C0 takes the place of the whole function 0x5A89A0.
bool spellHint(combatManager& battle, int spell, int hex, bool first, bool originPicked)
{
    if (!hasSpellDescriptions())
        return false;
    const int kind = aimOf(spell);
    if (kind == AimStock)
        return false;
    army* target = battle.cell[hex].get_army();
    const char* text = gText;
    if (kind == AimObstacle) {
        text = (*GameText)[GENERAL_TEXT_COMBAT_REMOVE_OBSTACLE_TARGET];
    } else if (kind == AimSacrifice) {
        if (!sacrificeHint(battle, hex, first, gText))
            return false;
    } else if (kind == AimTeleport && originPicked) {
        text = (*GameText)[GENERAL_TEXT_TELEPORT_HERE];
    } else {
        if (kind == AimRevive || kind == AimAnimate)
            target = kind == AimRevive
                ? battle.find_resurrection_target(battle.currControl,hex,combatManager::eCasterHero)
                : battle.find_animate_dead_target(battle.currControl,hex);
        const army* actor = battle.giNextAction == COMBAT_ACTION_ARMY_CAST_SPELL ? &spellCasterSlot(battle) : NULL;
        if (!estimate(battle,spell,target,actor,gText)) {
            if (target)
                sprintf(gText,(*GameText)[GENERAL_TEXT_CAST_SPELL_ON_TARGET_FORMAT],akSpellTraits[spell].m_name,
                        target->GetName());
            else
                sprintf(gText,(*GameText)[GENERAL_TEXT_CAST_SPELL_FORMAT],akSpellTraits[spell].m_name);
        }
    }
    battle.mainWindow->combat_message(text,false,true);
    return true;
}

// The standard description remains available without the plugin or
// whenever the active sheet leaves the book line to the game.
bool bookNote(const hero& who, int spell, int mastery, std::string& text)
{
    const int note = bookLineOf(spell);
    if (note == BookLineStock || !hasSpellDescriptions())
        return false;
    if (note == BookLinePlain)
        return true;
    static const SpellLine lines[] = {
        NoLine, NoLine, DamageInBook, HealInBook, HypnotizeInBook, MineInBook,
        RiseInBook, ChainInBook, SummonInBook
    };
    int points;
    if (note == BookLineSummon) {
        if (spell < eSpellSummonFireElemental || spell > eSpellSummonAirElemental)
            return false;
        int creature = get_elemental_type(SpellID(spell));
        points = elemental(&who, spell, who.GetPrimarySkill(ePriSkillPower), mastery, creature);
    } else {
        const TSpellTraits& traits = akSpellTraits[spell];
        points = traits.m_power_factor*who.GetPrimarySkill(ePriSkillPower) + traits.m_mastery_bonus[mastery];
        if (traits.m_flags & SPELL_FLAG_DAMAGE)
            points = who.modify_spell_damage(SpellID(spell),points,NULL);
        else
            points += who.GetHeroSpellBonus(SpellID(spell),0,points);
    }
    text += fillText(s_spellLines[lines[note]], numberText(points));
    return true;
}

}
