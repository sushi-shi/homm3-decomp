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
#include "era_buttons.h"
#include "bridge.h"
#include "era_commanders.h"
#include "era_demolition.h"
#include "era_magic.h"
#include "era_damage.h"
#include "era_talents.h"
#include "era_spell_hints.h"

#include <stdio.h>
#include <string.h>

namespace Era {

// The two blocks of SpDescr.txt have the same order. WoG chooses the
// language by the first character of ZMESS00.TXT (0x703F43-0x703F9A).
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
        const int offset = wogText(0)[0] == 'R' ? 17 : 0;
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

// SpDescr supplies the selected language. ScreenHint receives the live
// numbers in full, including a clone's single hit point. A donor names
// the offering while the health and count describe the recipient.
static std::string preview(SpellLine row, PreviewLineNames line, int spell, int player,
                           const army* stack, int first, int last = 0, const char* donor = NULL)
{
    ScreenHint hint = {HintSpell};
    hint.screen = line == PreviewLineBook ? SpellbookScreen : BattleScreen;
    hint.player = player;
    if (unsigned(spell) < kNumSpells && akSpellTraits[spell].m_name)
        strncpy(hint.name, akSpellTraits[spell].m_name, sizeof(hint.name)-1);
    SpellPreview& p = hint.preview;
    p.spell = spell;
    p.line = line;
    p.low = first;
    p.high = line == PreviewLineHit ? last : first;
    if (s_spellLines[row].size() >= sizeof(p.pattern))
        return std::string();
    strcpy(p.pattern, s_spellLines[row].c_str());
    if (stack) {
        strncpy(p.unit, donor ? donor : stack->GetName(), sizeof(p.unit)-1);
        p.count = stack->numTroops;
        p.start = stack->origNumTroops;
        p.health = stack->sMonInfo.hitPoints;
        p.total = p.count ? stack->get_total_hit_points(false) : 0;
        p.wound = p.count ? stack->residualDamage : 0;
    }
    return screenHint(hint);
}

bool sacrificeHint(combatManager& battle, int hex, bool first, char* text)
{
    if (!hasSpellDescriptions() || battle.giNextAction != COMBAT_ACTION_CAST_SPELL ||
        battle.giNextActionExtra != eSpellSacrifice)
        return false;
    const ECombatSide side = battle.currControl;
    if (first) {
        const army* target = battle.find_spell_target(eSpellSacrifice, side, hex, true, combatManager::eCasterHero);
        return target && writeHint(text, preview(LossLine, PreviewLineLoss, eSpellSacrifice,
                                                 battle.iPlayer[side], target, 0));
    }

    const combatManager::SacrificeTargets targets = battle.sacrifice_targets(
        battle.giNextActionGridIndex, hex, combatManager::eCasterHero);
    if (!targets.valid() || !battle.Heroes[side])
        return false;
    const TSkillMastery mastery = battle.Heroes[side]->get_spell_level(eSpellSacrifice, battle.m_magicTerrain);
    // A festival prank rolls at execution only. Show the ordinary gift.
    const int gift = battle.sacrifice_amount(*targets.donor, battle.iSideSpellPower[side], mastery);
    return writeHint(text, preview(SacrificeLine, PreviewLineSacrifice, eSpellSacrifice,
                                   battle.iPlayer[side], targets.recipient, gift, 0, targets.donor->GetName()));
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
        if (target->armyType >= eCreatureCommanderAttacker && target->armyType <= 191)
            amount = commanderResist(target,original);
        else
            amount = ::modify_spell_damage(original,SpellID(spell),target->armyType);
        amount = spellShield(target,spell,original,amount);
        if (traits.m_flags & SPELL_FLAG_DAMAGE)
            amount = spellImpact(battle, *target, spell, original, amount, false, actor ? NULL : caster, actor);
        amount = battle.ModifySpellDamageForSpells(amount,spell,target);
    }
    return amount;
}

static bool estimate(const combatManager& battle, int spell, const army* target, const army* actor, char* text)
{
    const int kind = spellCaption(spell).aim;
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
    const int amount = previewAmount(battle, spell, target, actor, strength.minimum, strength.mastery);
    if (kind == AimCure)
        return writeHint(text, preview(HealLine, PreviewLineHeal, spell, battle.iPlayer[side], target, amount));
    if (kind == AimDamage) {
        const int upper = strength.minimum == strength.maximum ? amount :
            previewAmount(battle, spell, target, actor, strength.maximum, strength.mastery);
        return writeHint(text, preview(HitLine, PreviewLineHit, spell, battle.iPlayer[side], target, amount, upper));
    }
    return writeHint(text, preview(RiseLine, PreviewLineRise, spell, battle.iPlayer[side], target, amount));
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
    const bool angel = actor.armyType == eCreatureArchangel || actor.armyType == eCreatureSupremeArchangel;
    const army* target = angel
        ? gpCombatManager->find_resurrection_target(side,hex,combatManager::eCasterCreature)
        : gpCombatManager->find_demonic_resurrection_target(side,hex);
    if (!target)
        return false;
    return writeHint(text, preview(angel ? AngelsLine : DemonsLine, PreviewLineRaise, -1,
                                   gpCombatManager->iPlayer[side], target, actor.get_resurrection_size(target)));
}

// 0x100015C0 takes the place of the whole function 0x5A89A0.
bool spellHint(combatManager& battle, int spell, int hex, bool first, bool originPicked)
{
    if (!hasSpellDescriptions())
        return false;
    const int kind = spellCaption(spell).aim;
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
    const int note = spellCaption(spell).book;
    if (note == BookLineStock || !hasSpellDescriptions())
        return false;
    if (note == BookLinePlain)
        return true;
    static const SpellLine lines[] = {
        NoLine, NoLine, DamageInBook, HealInBook, HypnotizeInBook, MineInBook,
        RiseInBook, ChainInBook, SummonInBook
    };
    int amount;
    if (note == BookLineSummon) {
        if (spell < eSpellSummonFireElemental || spell > eSpellSummonAirElemental)
            return false;
        int creature = get_elemental_type(SpellID(spell));
        amount = elemental(&who, spell, who.GetPrimarySkill(ePriSkillPower), mastery, creature);
    } else {
        const TSpellTraits& traits = akSpellTraits[spell];
        amount = traits.m_power_factor*who.GetPrimarySkill(ePriSkillPower) + traits.m_mastery_bonus[mastery];
        if (traits.m_flags & SPELL_FLAG_DAMAGE)
            amount = who.modify_spell_damage(SpellID(spell),amount,NULL);
        else
            amount += who.GetHeroSpellBonus(SpellID(spell),0,amount);
    }
    const std::string line = preview(lines[note], PreviewLineBook, spell, who.playerOwner, NULL, amount);
    if (line.empty())
        return false;
    text += line;
    return true;
}

}
