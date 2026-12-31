#include "era.h"
#include "era_none.h"
#include "era_wog_text.h"
#include "era_hooks.h"
#include "era_arcana.h"
#include "era_relics.h"
#include "era_career.h"
#include "era_field.h"
#include "era_machines.h"
#include "era_battle_hooks.h"
#include "era_talents.h"
#include "era_gear.h"
#include "era_gifts.h"
#include "era_magic.h"
#include "era_events.h"
#include "era_repairs.h"
#include "era_spell_hints.h"
#include "era_battle_bars.h"
#include "includes.h"
#include "misc.h"

#include <math.h>
#include <limits.h>
#include <stdlib.h>
#include <stdio.h>
#include "platform.h"

#include "spells.h"

#include "army.h"
#include "armygrp.h"
#include "bitmap16.h"
#include "cmbtmgr.h"
#include "drawprobe.h"
#include "redrawcheck.h"
#include "combatwindow.h"
#include "creaturetype.h"
#include "csprite.h"
#include "drawing.h"
#include "game.h"
#include "hdoptions.h"
#include "hero.h"
#include "herospec.h"
#include "inputmgr.h"
#include "kb.h"
#include "kbwin.h"
#include "mousemgr.h"
#include "path.h"
#include "prefs.h"
#include "resourcemanager.h"
#include "sample.h"
#include "soundmgr.h"
#include "spellbookwindow.h"
#include "spelldefs.h"
#include "terrain.h"
#include "textresource.h"
#include "wingraph.h"
#include "winmgr.h"
#include "language.h"
#include "era_creatures.h"
#include "Platform/Sound.h"
#include "canvas.h"
#include "screengeometry.h"

static i32 handle_sacrifice_beneficiary(message& msg);
static i32 HandleCastSacrifice(message& msg);
static i32 HandleCastSpell(message& msg);
static i32 HandleCastWallSpell(message& msg);
static i32 HandleCastTeleport(message& msg);
static i32 HandleGetTeleportDestination(message& msg);
static void mark_area_highlights(SpellID spell, TSkillMastery mastery, i32 hex);
static i32 updateSpellTarget(i32 hex);


// Teleport prompts for a destination after the first click.
static bool bInTeleportGetDest;

// The Orb of Inhibition prevents opening the book. Its message names
// the holder. The Recanter's Cloak check comes after spell selection
// and names the hero trying to cast.
SpellID combatManager::ViewSpells() const
{
    i32 i;

    if (!Heroes[currControl])
        return eSpellNone;

    if (bSpellsCast[currControl] && !DebugNoSpellLimit)
        return eSpellNone;

    if (OnAntiMagicGarrison) {
        NormalDialog((*GameText)[GENERAL_TEXT_ANTI_MAGIC_GARRISON], NORMAL_DIALOG_DEFAULT);
        return eSpellNone;
    }

    for (i = 0; i < NUM_SIDES; ++i) {
        if (Heroes[i]
            && Heroes[i]->IsWieldingArtifact(eArtifactOrbOfInhibition)) {
            NormalDialog(
                format_string(
                    (*GameText)[GENERAL_TEXT_ANTI_MAGIC_ARTIFACT_FORMAT], Heroes[i]->get_name(),
                    akArtifactTraits[eArtifactOrbOfInhibition].m_name)
                    .c_str(),
                NORMAL_DIALOG_DEFAULT);
            return eSpellNone;
        }
    }

    // Close the book before showing any reason the spell cannot be cast.
    {
        TSpellbookWindow spell_book_window(*Heroes[currControl],
                                   ArmyGroups[opposite_combat_side(currControl)],
                                   TSpellbookWindow::eContextCombat,
                                   m_magicTerrain);
        spell_book_window.DoModal(false);
    }

    if (gpWindowManager->dialogReturn == DIALOG_RETURN_CANCEL)
        return eSpellNone;

    if (akSpellTraits[gpWindowManager->dialogReturn].m_level
            > MAX_SPELL_LEVEL_ON_CURSED_GROUND
        && m_magicTerrain == MAGIC_TERRAIN_CURSED_GROUND) {
        NormalDialog((*GameText)[GENERAL_TEXT_CURSED_GROUND_HIGH_LEVEL_SPELL],
                     NORMAL_DIALOG_DEFAULT);
        return eSpellNone;
    }

    if (akSpellTraits[gpWindowManager->dialogReturn].m_level
            > MAX_SPELL_LEVEL_WITH_RECANTERS_CLOAK) {
        for (i32 j = 0; j < NUM_SIDES; ++j) {
            if (Heroes[j]
                && Heroes[j]->IsWieldingArtifact(eArtifactRecantersCloak)) {
                std::string msg = format_string(
                    (*GameText)[GENERAL_TEXT_ARTIFACT_BLOCKS_HIGH_LEVEL_SPELLS_FORMAT],
                    akArtifactTraits[eArtifactRecantersCloak].m_name,
                    Heroes[currControl]->get_name());
                NormalDialog(msg.c_str(), NORMAL_DIALOG_DEFAULT);
                return eSpellNone;
            }
        }
    }

    return SpellID(gpWindowManager->dialogReturn);
}

// Highlight each eligible stack that would be hit. With mouse hexes
// enabled, also show the spell's footprint, leaving out squares occupied
// by unaffected stacks.
static void mark_area_highlights(SpellID spell, TSkillMastery mastery, i32 hex)
{
    army_array targets;
    i32 i;
    bool changed = false;
    i32 side;
    army* thisArmy;
    gpCombatManager->mark_area_effect(spell, hex, mastery, targets);
    for (side = 0; side < combatManager::NUM_SIDES; side++) {
        thisArmy = gpCombatManager->Armies[side];
        for (i = 0; i < gpCombatManager->numArmies[side];
             i++, thisArmy++) {
            if (thisArmy->Is(creatureDead))
                continue;
            if (!gpCombatManager->ValidSpellTargetArmy(
                    spell, gpCombatManager->currControl, thisArmy, true, combatManager::eCasterHero))
                continue;
            if (thisArmy->set_inside_area_effect(
                    gpCombatManager->ArmyEffected[side][i]))
                changed = true;
        }
    }
    if (gConfig.bCombatShowMouseHex) {
        std::vector<i32> hexes;
        if (spell == eSpellBerserk) {
            gpCombatManager->mark_berserk_area_effect(hex, mastery, hexes);
        } else {
            i32 radius = spell == eSpellFireblast ? 2 : 1;
            bool includeCenter = spell != eSpellFrostRing;
            gpCombatManager->mark_area_effect(hex, radius, includeCenter,
                                              hexes);
        }
        i = hexes.size();
        while (i--) {
            if (!combatManager::ValidHex(hexes[i]))
                continue;
            thisArmy = gpCombatManager->cell[hexes[i]].get_army();
            if (thisArmy && !thisArmy->is_in_area_highlight())
                hexes.erase(hexes.begin() + i);
        }
        gpCombatManager->UpdateMouseGrid(hex, hexes, true);
        changed = true;
    }
    gpCombatManager->ClearEffects();
    if (changed)
        gpCombatManager->DrawFrame(true, true);
}

static i32 updateSpellTargetFromMouse()
{
    i32 x;
    i32 y;
    gpMouseManager->MouseCoords(x, y);
    i32 hex = gpCombatManager->GetGridIndex(x - gScreen.battleX,
                                            y - gScreen.battleY);
    return updateSpellTarget(hex);
}

// Set the next action immediately for spells without a target. Other
// spells run one or two mouse dialogs. Sacrifice selects the beneficiary
// before the donor. Teleport selects the stack before the destination.
void combatManager::InitiateSpell(SpellID spellToCast, TSpellCasterType creatureSpell)
{
    // Retail bug: this also refuses a Faerie Dragon's spell from the F key
    // or the Cast button once the hero has cast one. A click on the enemy
    // works.
    // GEM: a creature's spell does not wait for the hero's next turn.
    if (bSpellsCast[currControl] && !DebugNoSpellLimit
        && !(Era::engineRepairs() && creatureSpell == eCasterCreature))
        return;
    if (spellToCast == eSpellNone)
        return;

    giNextAction = COMBAT_ACTION_NONE;
    giNextActionExtra = -1;
    giNextActionGridIndex = INVALID_HEX_INDEX;
    giNextActionGridIndex2 = INVALID_HEX_INDEX;

    // A Faerie Dragon can get here without a hero, for example in the
    // garrison of a town. The original asked the missing hero for the
    // skill and crashed; the HD edition takes it as advanced. The spells a
    // dragon casts come out the same with either skill.
#if HOMM3_FIX_BUGS
    TSkillMastery mastery = eMasteryNone;
    if (Heroes[currControl])
        mastery = Heroes[currControl]->get_spell_level(spellToCast, m_magicTerrain);
#else
    // FixNoHero4SpellLevelCalc of WoG (0x767CBA): without a hero only the
    // ground gives a rank.
    TSkillMastery mastery = Era::plugins() ? eMasteryNone : eMasteryAdvanced;
    if (Heroes[currControl])
        mastery = Heroes[currControl]->get_spell_level(spellToCast, m_magicTerrain);
    else if (Era::plugins()
        && (akSpellTraits[spellToCast].m_school & boostedSpellSchools(m_magicTerrain)))
        mastery = eMasteryExpert;
#endif
    switch (spellToCast) {
    case eSpellQuicksand:
    case eSpellLandMine:
        if (!Era::canLayTrap(spellToCast, OnNativeTerrain[opposite_combat_side(currControl)])) {
            NormalDialog((*GameText)[GENERAL_TEXT_SPELL_NO_VALID_TARGET],
                         NORMAL_DIALOG_DEFAULT);
        } else {
            giNextAction = COMBAT_ACTION_CAST_SPELL;
            giNextActionExtra = spellToCast;
        }
        break;

    case eSpellEarthquake:
        if (fortificationLevel <= eFortificationNone) {
            NormalDialog((*GameText)[GENERAL_TEXT_EARTHQUAKE_NO_WALLS],
                         NORMAL_DIALOG_DEFAULT);
        } else {
            giNextAction = COMBAT_ACTION_CAST_SPELL;
            giNextActionExtra = spellToCast;
        }
        break;

    case eSpellMagicBolt:
    case eSpellIceRay:
    case eSpellLightningBolt:
    case eSpellDecay:
    case eSpellChainLightning:
    case eSpellDeathRipple:
    case eSpellSacredBreath:
    case eSpellFirestorm:
    case eSpellShield:
    case eSpellAirShield:
    case eSpellFireShield:
    case eSpellProtectionFromAir:
    case eSpellProtectionFromFire:
    case eSpellProtectionFromWater:
    case eSpellProtectionFromEarth:
    case eSpellAntiMagic:
    case eSpellDispel:
    case eSpellBacklash:
    case eSpellCure:
    case eSpellResurrection:
    case eSpellAnimateDead:
    case eSpellBless:
    case eSpellCurse:
    case eSpellBloodLust:
    case eSpellPrecision:
    case eSpellWeakness:
    case eSpellToughSkin:
    case eSpellDisruptiveRay:
    case eSpellPrayer:
    case eSpellMirth:
    case eSpellSorrow:
    case eSpellFortune:
    case eSpellMisfortune:
    case eSpellTailWind:
    case eSpellMuckAndMire:
    case eSpellSlayer:
    case eSpellFrenzy:
    case eSpellTitansLightningBolt:
    case eSpellCounterstroke:
    case eSpellHypnotize:
    case eSpellForgetfulness:
    case eSpellBlind: {
        if (!HasValidSpellTarget(spellToCast, mastery, currControl, true, eCasterHero)) {
            NormalDialog((*GameText)[GENERAL_TEXT_SPELL_NO_VALID_TARGET],
                         NORMAL_DIALOG_DEFAULT);
            break;
        }

        if (creatureSpell == eCasterCreature)
            giNextAction = COMBAT_ACTION_ARMY_CAST_SPELL;
        else
            giNextAction = COMBAT_ACTION_CAST_SPELL;
        giNextActionExtra = spellToCast;
        if (SpellTargetsASingleArmy(spellToCast, mastery)) {
            updateSpellTargetFromMouse();
            gpWindowManager->DoDialog(NULL, HandleCastSpell);
            // Cancelling leaves no target to test for Magic Mirror.
            if (giNextAction) {
                army* target = find_spell_target(spellToCast, currControl,
                                                 giNextActionGridIndex, true, eCasterHero);
                if (Era::reflectsSpell(target, spellToCast, currControl)) {
                    if (target->get_backlash_chance() >= Random(1, 100)) {
                        TPickANumber picker(0, numArmies[currControl] - 1);
                        i32 picked;
                        do {
                            picked = picker.Pick();
                        } while (picked >= 0
                                 && (Armies[currControl][picked].Is(creatureDead)
                                     || Armies[currControl][picked].armyType
                                            == eCreatureArrowTower));
                        if (picked >= 0)
                            giNextActionGridIndex2 = Armies[currControl][picked].gridIndex;
                    }
                }
            }
        }
        break;
    }

    case eSpellFrostRing:
    case eSpellSpontaneousCombustion:
    case eSpellFireblast:
    case eSpellMeteorShower:
    case eSpellBerserk: {
        i32 shadeLevel = gConfig.iCombatGridLevel;
        if (creatureSpell == eCasterCreature)
            giNextAction = COMBAT_ACTION_ARMY_CAST_SPELL;
        else
            giNextAction = COMBAT_ACTION_CAST_SPELL;
        giNextActionExtra = spellToCast;
        if (shadeLevel && gConfig.bCombatShowMouseHex)
            SetCombatGrid(gConfig.bCombatShowEntireGrid, 1, 0, true);
        updateSpellTargetFromMouse();
        gpWindowManager->DoDialog(NULL, HandleCastSpell);
        if (shadeLevel && gConfig.bCombatShowMouseHex)
            SetCombatGrid(gConfig.bCombatShowEntireGrid, 1, 1,
                          giNextAction == COMBAT_ACTION_NONE);
        break;
    }

    case eSpellStoneWall:
    case eSpellFireWall: {
        i32 shadeLevel = gConfig.iCombatGridLevel;
        giNextAction = COMBAT_ACTION_CAST_SPELL;
        giNextActionExtra = spellToCast;
        if (shadeLevel && gConfig.bCombatShowMouseHex)
            SetCombatGrid(gConfig.bCombatShowEntireGrid, 1, 0, true);
        gpWindowManager->DoDialog(NULL, HandleCastWallSpell);
        if (shadeLevel && gConfig.bCombatShowMouseHex)
            SetCombatGrid(gConfig.bCombatShowEntireGrid, 1, 1,
                          giNextAction == COMBAT_ACTION_NONE);
        break;
    }

    case eSpellTeleport:
        bInTeleportGetDest = false;
        if (!HasValidSpellTarget(spellToCast, mastery, currControl, true, eCasterHero)) {
            NormalDialog((*GameText)[GENERAL_TEXT_SPELL_NO_VALID_TARGET],
                         NORMAL_DIALOG_DEFAULT);
            return;
        }
        giNextAction = COMBAT_ACTION_CAST_SPELL;
        giNextActionExtra = spellToCast;
        gpWindowManager->DoDialog(NULL, HandleCastTeleport);
        if (!giNextAction)
            break;
        bInTeleportGetDest = true;
        gpWindowManager->DoDialog(NULL, HandleGetTeleportDestination);
        break;

    case eSpellSacrifice:
        if (!HasValidSpellTarget(spellToCast, mastery, currControl, true, eCasterHero)) {
            NormalDialog((*GameText)[GENERAL_TEXT_SPELL_NO_VALID_TARGET],
                         NORMAL_DIALOG_DEFAULT);
            return;
        }
        // Retail bug: a wounded stack passes both tests on its own. With
        // only one stack the spell starts, but there is nobody to give up
        // for it.
        if (!HasValidSpellTarget(spellToCast, mastery, currControl, false, eCasterHero)) {
            NormalDialog((*GameText)[GENERAL_TEXT_SPELL_NO_VALID_TARGET],
                         NORMAL_DIALOG_DEFAULT);
            return;
        }
        giNextAction = COMBAT_ACTION_CAST_SPELL;
        giNextActionExtra = spellToCast;
        gpWindowManager->DoDialog(NULL, handle_sacrifice_beneficiary);
        if (giNextAction)
            gpWindowManager->DoDialog(NULL, HandleCastSacrifice);
        if (!giNextAction && Era::plugins()) {
            giNextActionGridIndex = giNextActionGridIndex2 = INVALID_HEX_INDEX;
            giNextActionExtra = eSpellNone;
        }
        break;

    case eSpellRemoveObstacle:
        if (!HasValidSpellTarget(spellToCast, mastery, currControl, true, eCasterHero)) {
            NormalDialog((*GameText)[GENERAL_TEXT_SPELL_WILL_NOT_AFFECT_ANYTHING],
                         NORMAL_DIALOG_DEFAULT);
            return;
        }
        giNextAction = COMBAT_ACTION_CAST_SPELL;
        giNextActionExtra = spellToCast;
        gpWindowManager->DoDialog(NULL, HandleCastSpell);
        break;

    case eSpellClone:
        // Retail bug: numArmies never goes down. After 20 stacks no clone
        // can be made, although AddArmy could reuse the slot of a dead
        // summoned stack.
        if (numArmies[currControl] >= MAX_COMBAT_ARMIES) {
            sprintf(gText, (*GameText)[GENERAL_TEXT_SUMMON_ARMY_LIMIT_FORMAT],
                    numArmies[currControl]);
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT);
            return;
        }
        if (!HasValidSpellTarget(spellToCast, mastery, currControl, true, eCasterHero)) {
            NormalDialog((*GameText)[GENERAL_TEXT_SPELL_NO_VALID_TARGET],
                         NORMAL_DIALOG_DEFAULT);
            return;
        }
        giNextAction = COMBAT_ACTION_CAST_SPELL;
        giNextActionExtra = spellToCast;
        gpWindowManager->DoDialog(NULL, HandleCastSpell);
        break;

    case eSpellSummonFireElemental:
    case eSpellSummonEarthElemental:
    case eSpellSummonWaterElemental:
    case eSpellSummonAirElemental:
        if (AbleToSummonElemental(spellToCast, currControl)) {
            giNextAction = COMBAT_ACTION_CAST_SPELL;
            giNextActionExtra = spellToCast;
        } else if (Era::spellLimits(spellToCast).fullArmyWarning && numArmies[currControl] >= MAX_COMBAT_ARMIES) {
            NormalDialog((*GameText)[GENERAL_TEXT_SPELL_NO_VALID_TARGET], NORMAL_DIALOG_DEFAULT);
        } else {
            sprintf(gText, (*GameText)[GENERAL_TEXT_ELEMENTAL_SUMMON_LIMIT_FORMAT],
                    Heroes[currControl]->get_name(),
                    GetArmyName(SummonedElemental[currControl]),
                    Heroes[currControl]->IsMale()
                        ? (*GameText)[GENERAL_TEXT_MALE_POSSESSIVE_PRONOUN]
                        : (*GameText)[GENERAL_TEXT_FEMALE_POSSESSIVE_PRONOUN]);
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT);
        }
        break;

    default:
        break;
    }

    gpMouseManager->SetPointer(CBT_ARROW_POINTER, mouseManager::COMBAT_SET);
}

// Chain Lightning must start on an enemy stack. A later jump may hit
// either side. An area spell previews its footprint even over a hex
// where the cast would fail.
static i32 updateSpellTarget(i32 hex)
{
    Era::markQueueStack(*gpCombatManager, hex);
    hero* castingHero =
        gpCombatManager->Heroes[gpCombatManager->currControl];
    SpellID spell = SpellID(gpCombatManager->giNextActionExtra);
    combatManager::TSpellCasterType creatureSpell = combatManager::TSpellCasterType(
        gpCombatManager->giNextAction == COMBAT_ACTION_ARMY_CAST_SPELL);
    u32 spellFlags = akSpellTraits[spell].m_flags;
    TSkillMastery mastery;
    bool markArea = false;
    i32 result = hex;
    if (!castingHero)
        mastery = eMasteryNone;
    else
        mastery = castingHero->get_spell_level(
            spell, gpCombatManager->m_magicTerrain);

    if ((spellFlags & SPELL_TARGET_MARK_AREA) == SPELL_TARGET_MARK_AREA
            || spell == eSpellBerserk)
        markArea = true;

    const bool validTarget = !combatManager::InInvisibleColumn(hex)
        && gpCombatManager->ValidSpellTarget(
            spell, mastery, hex, gpCombatManager->currControl, true, creatureSpell);
    if (validTarget
        && (spell != eSpellChainLightning
            || !gpCombatManager->cell[hex].HasArmy()
            || gpCombatManager->cell[hex].get_army()->get_owning_side()
                != gpCombatManager->currControl)) {
        result = hex;
        gpMouseManager->SetPointer(spell + 1, mouseManager::SPELL_SET);
        gpCombatManager->SpellTargetMessage(spell, hex, true);
        if (!markArea)
            gpCombatManager->CheckChangeHighlighter(hex);
    } else {
        result = combatManager::INVALID_HEX_INDEX;
        gpMouseManager->SetPointer(SELECT_NULL, mouseManager::COMBAT_SET);
        gpCombatManager->display_failure_reason(
            spell,
            (*GameText)[GENERAL_TEXT_SELECT_SPELL_TARGET], hex);
        gpCombatManager->TurnOffHighlighter(true);
    }
    if (markArea)
        mark_area_highlights(spell, mastery, hex);
    return result;
}

// A stack can walk over a mine its side can see. An explosion removes
// the mine and interrupts the walking sound.
bool combatManager::check_landmine(i32 hex, army* current_army,
                                      bool is_walking)
{
    if (!current_army->numTroops)
        return false;
    if ((cell[hex].attributes & hexcell::IS_LANDMINE) == 0)
        return false;

    TObstacle* obstacle = &GetObstacle(hex);

    const i32 side = current_army->get_owning_side();
    if (Era::spellLimits(eSpellLandMine).trap == Era::SpellTrapHostile
            ? obstacle->owner == side : obstacle->IsVisible(side))
        return false;

    if (SpellCastWorkChance(eSpellLandMine, obstacle->owner, current_army,
                            false, true, eCasterHero) <= 0.0f)
        return false;

    if (is_walking)
        current_army->stop_sample(army::WALK_SAMPLE);

    i32 damage = obstacle->damage;
    i32 deaths = 0;
    damage = ModifySpellDamage(damage, eSpellLandMine,
                               Heroes[obstacle->owner],
                               current_army->get_controller(),
                               current_army, ReportDamage);
    deaths = current_army->Damage(damage);

    damage_message(akSpellTraits[eSpellLandMine].m_name, 1, damage,
                   current_army, deaths);
    RemoveObstacle(cell[hex].obstacleIndex);

    SAMPLE2 mine_sample;

    if (!IsQuickCombat()) {
        mine_sample = LoadPlaySample(
            "landkill.wav");
        current_army->bShowPowEffect = true;
    }
    PowEffect(eSpellEffectLandMineExplosion, 1);
    if (!IsQuickCombat())
        WaitEndSample(mine_sample);

    if (current_army->numTroops > 0 && is_walking)
        current_army->play_sample(army::WALK_SAMPLE);
    checkRebirth();
    return true;
}

// A fire wall stays in place after dealing damage.
bool combatManager::check_fire_wall(i32 hex, army* current_army,
                                      bool is_walking)
{
    if (!current_army->numTroops)
        return false;
    if ((cell[hex].attributes & hexcell::IS_FIREWALL) == 0)
        return false;

    TObstacle* obstacle = &GetObstacle(hex);

    if (SpellCastWorkChance(eSpellFireWall, obstacle->owner, current_army,
                            false, true, eCasterHero) <= 0.0f)
        return false;

    if (is_walking)
        current_army->stop_sample(army::WALK_SAMPLE);

    i32 damage = obstacle->damage;
    i32 deaths = 0;
    damage = ModifySpellDamage(damage, eSpellFireWall,
                               Heroes[obstacle->owner],
                               current_army->get_controller(),
                               current_army, ReportDamage);
    deaths = current_army->Damage(damage);

    damage_message(akSpellTraits[eSpellFireWall].m_name, 1, damage,
                   current_army, deaths);
    PowEffect(eSpellEffectNone, 1);

    if (current_army->numTroops > 0 && is_walking)
        current_army->play_sample(army::WALK_SAMPLE);
    checkRebirth();
    return true;
}

void combatManager::shoot_magic_arrow(i32 x, i32 y, const army* target)
{
    static const char* const bolt_files[5] = { "c20spx0.def", "c20spx1.def", "c20spx2.def", "c20spx3.def", "c20spx4.def" };
    static const float angles[5] = { 0.0f, -16.0f, -34.0f, -56.0f, -83.0f };
    if (IsQuickCombat())
        return;
    ShootAnimatedMissile(x, y, target->MidX(), target->MidY(), 5,
                         angles, bolt_files);
}

// With HD+ the sounds still playing stop before a spell brings a new
// stack onto the battlefield: raised demons, a clone or an elemental.
static void StopSoundsBeforeNewStack(const combatManager& battle)
{
    if (gHDOptions.hdPlus && !battle.IsQuickCombat())
        gpSoundManager->StopAllSamples(KEEP_MUSIC);
}

// A hero spends mana before the spell's resistance roll. Creatures use
// their own power and mastery. Artifacts use the hero's casting animation
// but leave the round's spell available.
void combatManager::CastSpell(SpellID spellId, i32 targetIndex,
                              TSpellCasterType bIsMonsterSpell,
                              i32 secondaryIndex, TSkillMastery monster_skill,
                              i32 monster_power)
{
    if (spellId >= eSpellSummonFireElemental && spellId <= eSpellSummonAirElemental)
        StopSoundsBeforeNewStack(*this);
    Era::CasterSide commander(*this, bIsMonsterSpell);
    const ECombatSide other_side = opposite_combat_side(currControl);
    hero* castingHero = bIsMonsterSpell == eCasterCreature
        ? NULL : Heroes[currControl];
    hero* const other_hero = Heroes[other_side];
    const TSpellTraits* traits = &akSpellTraits[spellId];

    TSkillMastery mastery;
    if (!bIsMonsterSpell) {
        if (!Era::spellPermitted(castingHero,spellId))
            return;
        mastery = castingHero->get_spell_level(spellId, m_magicTerrain);
    } else {
        mastery = monster_skill;
        if (bIsMonsterSpell != eCasterScroll && m_magicTerrain == MAGIC_TERRAIN_MAGIC_PLAINS)
            mastery = eMasteryExpert;
    }

    // Scripts, the AI and a remote peer can submit an order directly. Refuse
    // invalid pairs before Eagle Eye, payment and the once-per-round flag.
    if (Era::plugins() && spellId == eSpellSacrifice &&
        !sacrifice_targets(targetIndex, secondaryIndex, bIsMonsterSpell).valid())
        return;

    i32 mana_cost = 0;
    if (!bIsMonsterSpell) {
        if (!can_cast_spells(currControl, true)) {
            sprintf(gText, (*GameText)[GENERAL_TEXT_SPELL_INCANTATION_NO_EFFECT_FORMAT], castingHero->get_name());
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT);
            return;
        }

        if (Era::canLearnInBattle() && other_hero
            && !other_hero->is_in_spellbook(spellId)) {
            i32 chance = 0;
            if (other_hero->SSLevel[eSecSkillEagleEye] > eMasteryNone && Era::learnLevel(other_hero) >= traits->m_level)
                chance = static_cast<i32>(other_hero->GetEagleEyeChance() * 100.0f);
            chance = Era::heroNumber(Era::HeroNumberEagleEye, other_hero, chance, chance, spellId);
            if (chance > 0 && SRandom(1, 100) <= chance)
                EagleEyeSpellLearned[other_side].insert(spellId);
        }

        mana_cost = castingHero->GetManaCost(spellId,
                                              ArmyGroups[other_side],
                                              m_magicTerrain);
        mana_cost = Era::spellPayment(*castingHero, spellId, mana_cost);
        castingHero->UseSpell(mana_cost);
        bSpellsCast[currControl] = 1;
        if (gpGame->IsHuman(iPlayer[currControl]) && !DebugNoSpellLimit
            && !IsQuickCombat())
            mainWindow->WidgetSetStatus(
                TCombatWindow::COMBAT_CAST_SPELL_ID,
                widget::WIDGET_DIMMED | widget::WIDGET_UPDATE);
    }

    TurnOffSelector(true);
    TurnOffHighlighter(true);

    army* target;
    if (ValidHex(targetIndex) && SpellTargetsASingleArmy(spellId, mastery)) {
        target = find_spell_target(
            spellId, currControl, targetIndex, true, bIsMonsterSpell);
        if (target && traits->m_karma < 0 && Era::Catalog::spellCombat(spellId) &&
            ((bIsMonsterSpell == eCasterHero && giNextAction == COMBAT_ACTION_CAST_SPELL) ||
             (bIsMonsterSpell == eCasterCreature && giNextAction == COMBAT_ACTION_ARMY_CAST_SPELL))) {
            army* guard = Era::spellReaches(*this, *target, spellId, bIsMonsterSpell, secondaryIndex);
            if (guard != target) {
                target = guard;
                targetIndex = guard->gridIndex;
            }
        }
    } else {
        target = NULL;
    }

    // Duration bonuses extend lasting hero spells.
    i32 power;
    i32 castX;
    i32 castY;
    if (!bIsMonsterSpell) {
        power = iSideSpellPower[currControl];
        if (traits->m_flags & SPELL_FLAG_DURATION)
            power += castingHero->GetSpellDurationBonus();
    } else {
        power = monster_power;
    }

    if (bIsMonsterSpell != eCasterCreature) {
        if (currControl == COMBAT_ATTACKER) {
            castX = sCmbtHero[akHeroClassTraits[castingHero->hero_class].m_townType][
                akHeroTraits[castingHero->id].m_sex].castX + COMBAT_ATTACKER_HERO_X;
            castY = sCmbtHero[akHeroClassTraits[castingHero->hero_class].m_townType][
                akHeroTraits[castingHero->id].m_sex].castY + COMBAT_HERO_Y;
        } else {
            castX = cmbtHero[COMBAT_DEFENDER]->GetWidth() + COMBAT_DEFENDER_HERO_X
                - sCmbtHero[akHeroClassTraits[castingHero->hero_class].m_townType][
                akHeroTraits[castingHero->id].m_sex].castX;
            castY = sCmbtHero[akHeroClassTraits[castingHero->hero_class].m_townType][
                akHeroTraits[castingHero->id].m_sex].castY + COMBAT_HERO_Y;
        }

        cmbtHeroFrameType[currControl] = chs_cast;
        for (i32 frame = 0;
             frame < sCmbtHero[akHeroClassTraits[castingHero->hero_class].m_townType][
                akHeroTraits[castingHero->id].m_sex].castFrame; frame++) {
            cmbtHeroFrameIndex[currControl] = frame;
            DrawFrame(true, false, false, DEFAULT_FRAME_DELAY, true, true);
        }
    } else {
        army* caster = get_current_army();
        if (!IsQuickCombat()) {
            castX = caster->MidX();
            castY = caster->MidY();
        }
    }

    // A second hex usually means Magic Mirror bounced the spell. Two
    // spells ask the player to pick both hexes before casting.
    //
    //                  targetIndex         secondaryIndex
    //   Magic Mirror   original target     reflected target
    //   Teleport       moving stack        destination
    //   Sacrifice      stack to raise      stack to consume
    bool redirected;
    if (secondaryIndex != INVALID_HEX_INDEX
        && spellId != eSpellTeleport
        && spellId != eSpellSacrifice) {
        // A later order change may have replaced the original target.
        // Never start the animation without a stack.
        army* mirror = target;
        if (!mirror && ValidHex(targetIndex))
            mirror = cell[targetIndex].get_army();
        if (mirror)
            SpellEffect(akSpellTraits[eSpellBacklash].m_effect, mirror, DEFAULT_FRAME_DELAY, false);
        target = find_spell_target(
            spellId, other_side, secondaryIndex, false, bIsMonsterSpell);
        redirected = true;
    } else {
        redirected = false;
    }

    bool spellWorks;
    i32 damage;
    if (!target || (bIsMonsterSpell == eCasterCreature && !Era::spellLimits(spellId).creatureResistance))
        spellWorks = true;
    else
        spellWorks = SpellCastWorks(spellId, currControl, target, redirected,
                                     bIsMonsterSpell);

    Era::Cast cast(bIsMonsterSpell ? NULL : castingHero, spellId);
    if (spellWorks) {
        if (!IsQuickCombat())
            launch_sample(traits->m_sample);

        // "game bug fixes extended.dll" (0x5A065D): the hero of a creature that
        // casts adds Sorcery, orbs and the speciality to a harmful spell.
        if (Era::plugins() && bIsMonsterSpell == eCasterCreature && traits->m_karma == Era::HostileKarma)
            castingHero = Heroes[currControl];

        switch (spellId) {
    // Each pit or mine needs its own free hex. Stop when every
    // possible site has been tried.
    case eSpellQuicksand: {
        static const i32 hex_count[kNumMasteries + 1] = { 4, 4, 6, 8 };
        const i32 fixedHex = Era::World::trapHex();
        const i32 nhexes = fixedHex >= 0 ? 1 : max(0, min(COMBAT_GRID_CELLS,
            Era::spellExtent(Era::SpellNumberQuantity, bIsMonsterSpell ? NULL : castingHero, eSpellQuicksand,
                             hex_count[mastery], hex_count[mastery], power, mastery, !bIsMonsterSpell)));
        // Each placement sounds; the HD edition does not wait for it.
        const char* const placeSound = "Quiksand.wav";
        const bool waitForSound = !IsQuickCombat() && !SoundsPlayWithoutWaiting();
        sample* sample2b = waitForSound ? ResourceManager::GetSample(placeSound) : NULL;

        TPickANumber picker(0, COMBAT_GRID_CELLS - 1);
        for (i32 i = 0; i < nhexes; ++i) {
            i32 hex;
            do {
                hex = fixedHex >= 0 ? fixedHex : picker.Pick();
            } while (fixedHex < 0 && hex >= 0
                     && (InInvisibleColumn(hex)
                         || (cell[hex].attributes & hexcell::IS_OBSTACLIZED)
                         || cell[hex].HasArmy()
                         || cell[hex].iBodiesInHex > 0));
            if (hex < 0)
                break;

            platform::Sample place_sample = NULL;
            if (waitForSound)
                place_sample = gpSoundManager->MemorySample(sample2b);
            else if (!IsQuickCombat())
                launch_sample(placeSound);

            SpellEffect(traits->m_effect, hex, DEFAULT_FRAME_DELAY, true);

            const TObstacleInfo* shape = &QuicksandInfo[0];
            TObstacle new_quicksand = {
                ResourceManager::GetSprite(shape->FileName),
                shape,
                static_cast<u8>(hex),
                static_cast<i8>(currControl),
                OnNativeTerrain[opposite_combat_side(currControl)],
                0,
                0,
                eSpellEffectDispelQuicksand
            };
            Obstacles.push_back(new_quicksand);
            PlaceObstacle(new_quicksand, Obstacles.size() - 1, hex, hexcell::IS_QUICKSAND);
            DrawFrame();

            if (waitForSound)
                gpSoundManager->WaitSample(place_sample);
        }
        ShowSpellMessage(bIsMonsterSpell, spellId, NULL);
        if (sample2b)
            ResourceManager::Dispose(sample2b);
        break;
    }

    case eSpellLandMine: {
        static const i32 hex_count[kNumMasteries + 1] = { 4, 4, 6, 8 };
        const i32 fixedHex = Era::World::trapHex();
        const i32 nhexes = fixedHex >= 0 ? 1 : hex_count[mastery];
        const i32 damage = ComputeSpellDamage(eSpellLandMine, power,
                                              mastery, NULL, NULL, NULL, SilentDamage);
        // Each placement sounds; the HD edition does not wait for it.
        const char* const placeSound = "landmine.wav";
        const bool waitForSound = !IsQuickCombat() && !SoundsPlayWithoutWaiting();
        sample* sample2b = waitForSound ? ResourceManager::GetSample(placeSound) : NULL;

        TPickANumber picker(0, COMBAT_GRID_CELLS - 1);
        for (i32 i = 0; i < nhexes; ++i) {
            i32 hex;
            do {
                hex = fixedHex >= 0 ? fixedHex : picker.Pick();
            } while (fixedHex < 0 && hex >= 0
                     && (InInvisibleColumn(hex)
                         || (cell[hex].attributes & hexcell::IS_OBSTACLIZED)
                         || cell[hex].HasArmy()
                         || cell[hex].iBodiesInHex > 0));
            if (hex < 0)
                break;

            platform::Sample place_sample = NULL;
            if (waitForSound)
                place_sample = gpSoundManager->MemorySample(sample2b);
            else if (!IsQuickCombat())
                launch_sample(placeSound);

            SpellEffect(traits->m_effect, hex, DEFAULT_FRAME_DELAY, true);

            const TObstacleInfo* shape = &LandMineInfo[0];
            TObstacle new_landmine = {
                ResourceManager::GetSprite(shape->FileName),
                shape,
                static_cast<u8>(hex),
                static_cast<i8>(currControl),
                OnNativeTerrain[opposite_combat_side(currControl)],
                damage,
                0,
                eSpellEffectDispelLandMine
            };
            Obstacles.push_back(new_landmine);
            PlaceObstacle(new_landmine, Obstacles.size() - 1, hex, hexcell::IS_LANDMINE);
            DrawFrame();

            if (waitForSound)
                gpSoundManager->WaitSample(place_sample);
        }
        ShowSpellMessage(bIsMonsterSpell, spellId, NULL);
        if (sample2b)
            ResourceManager::Dispose(sample2b);
        break;
    }

    case eSpellStoneWall: {
        const i32 strength = bIsMonsterSpell ? power : iSideSpellPower[currControl];
        const i32 duration = max(1, min(127, Era::spellExtent(Era::SpellNumberQuantity, bIsMonsterSpell ? NULL : castingHero,
                                                              eSpellStoneWall, 2, 2, strength, mastery, !bIsMonsterSpell)));
        // Living Scrolls check the complete wall before casting. Keep the
        // bounds check here for direct calls to the spell engine as well.
        const bool tall = mastery >= eMasteryAdvanced &&
            (bIsMonsterSpell != eCasterScroll ||
             ValidHex(GetSpellWallHex(targetIndex, SPELL_WALL_SECOND_ROW, currControl)));
        SpellEffect(tall ? eSpellEffectForcefield_3 : eSpellEffectForcefield_2,
                    targetIndex, DEFAULT_FRAME_DELAY, true);
        const TObstacleInfo* shape = &WallObstacleInfo[tall ? 1 : 0];

        TObstacle new_wall = {
            ResourceManager::GetSprite(shape->FileName),
            shape,
            static_cast<u8>(targetIndex),
            static_cast<i8>(currControl),
            1,
            0,
            duration,
            tall ? eSpellEffectDispelForcefield_3 : eSpellEffectDispelForcefield_2
        };
        Obstacles.push_back(new_wall);
        PlaceObstacle(new_wall, Obstacles.size() - 1, targetIndex, hexcell::IS_STONEWALL | hexcell::IS_BLOCKED);
        ShowSpellMessage(bIsMonsterSpell, spellId, NULL);
        break;
    }

    case eSpellFireWall: {
        const i32 duration = 2;
        const i32 damage = ComputeSpellDamage(eSpellFireWall, power,
                                              mastery, NULL, NULL, NULL, SilentDamage);
        const i32 n_hexes = (mastery >= eMasteryAdvanced) + 2;
        const TObstacleInfo* shape = &WallObstacleInfo[4];
        i32 hex = targetIndex;
        for (i32 i = SPELL_WALL_BASE_ROW; i < n_hexes; ++i) {
            // Retail bug: the flames rise on the target hex every time, not
            // on the hex of the wall that is placed next.
            SpellEffect(traits->m_effect, hex, DEFAULT_FRAME_DELAY, true);
            // Scrolls and Hell Steeds can target a stack on the top
            // row. Only place the parts of the wall inside the field.
            const i32 wallHex = GetSpellWallHex(targetIndex, i, currControl);
            if ((bIsMonsterSpell == eCasterScroll || (Era::plugins() && bIsMonsterSpell == eCasterCreature)) &&
                    (!ValidHex(wallHex) || InInvisibleColumn(wallHex)))
                continue;

            TObstacle new_wall = {
                ResourceManager::GetSprite(shape->FileName),
                shape,
                static_cast<u8>(wallHex),
                static_cast<i8>(currControl),
                1,
                damage,
                duration,
                eSpellEffectDispelFirewall_1
            };
            Obstacles.push_back(new_wall);
            PlaceObstacle(new_wall, Obstacles.size() - 1, new_wall.grid_index, hexcell::IS_FIREWALL);
            DrawFrame();
        }
        ShowSpellMessage(bIsMonsterSpell, spellId, NULL);
        break;
    }

    case eSpellEarthquake:
        Earthquake(mastery);
        break;

    case eSpellMagicBolt: {
        shoot_magic_arrow(castX, castY, target);
        damage = ComputeSpellDamage(eSpellMagicBolt, power,
                                    mastery, castingHero, other_hero, target, ReportDamage);
        i32 deaths = target->Damage(damage);
        target->bShowPowEffect = true;
        PowEffect(traits->m_effect, 1);
        damage_message(traits->m_name, 1, damage, target, deaths);
        checkRebirth();
        break;
    }

    case eSpellIceRay: {
        static const char* const iceray_files[5] = { "c08spw0.def", "c08spw1.def", "c08spw2.def", "c08spw3.def", "c08spw4.def" };
        static const float angles[5] = { 0.0f, -16.0f, -34.0f, -56.0f, -83.0f };
        if (!IsQuickCombat()) {
            ShootAnimatedMissile(castX, castY, target->MidX(), target->MidY(),
                                 5, angles, iceray_files);
        }
        damage = ComputeSpellDamage(eSpellIceRay, power,
                                    mastery, castingHero, other_hero,
                                    target, ReportDamage);
        i32 deaths = target->Damage(damage);
        SAMPLE2 iceray_sample;
        if (!IsQuickCombat()) {
            iceray_sample = LoadPlaySample(
                "IceRayEx.wav");
            target->bShowPowEffect = true;
        }
        PowEffect(traits->m_effect, 1);
        if (!IsQuickCombat()) {
            damage_message(traits->m_name, 1, damage, target, deaths);
            WaitEndSample(iceray_sample);
        }
        checkRebirth();
        break;
    }

    // The two Lightning Bolt spells share an effect but have their
    // own damage tables.
    case eSpellTitansLightningBolt:
    case eSpellLightningBolt: {
        SpellEffect(eSpellEffectLightning_Bolt, target, LIGHTNING_BOLT_DELAY, false);
        damage = ComputeSpellDamage(spellId, power,
                                    mastery, castingHero, other_hero,
                                    target, ReportDamage);
        i32 deaths = target->Damage(damage);
        target->bShowPowEffect = true;
        PowEffect(traits->m_effect, 1);
        damage_message(traits->m_name, 1, damage, target, deaths);
        checkRebirth();
        break;
    }

    case eSpellDecay: {
        damage = ComputeSpellDamage(eSpellDecay, power,
                                    mastery, castingHero, other_hero,
                                    target, ReportDamage);
        i32 deaths = target->Damage(damage);
        target->bShowPowEffect = true;
        PowEffect(traits->m_effect, 1);
        damage_message(traits->m_name, 1, damage, target, deaths);
        checkRebirth();
        break;
    }

    case eSpellChainLightning:
        ChainLightning(target->gridIndex, mastery, power);
        checkRebirth();
        break;

    case eSpellFrostRing:
        AreaEffect(targetIndex, eSpellFrostRing, mastery, power);
        break;

    case eSpellSpontaneousCombustion:
        AreaEffect(targetIndex, eSpellSpontaneousCombustion, mastery, power);
        break;

    case eSpellFireblast:
        AreaEffect(targetIndex, eSpellFireblast, mastery, power);
        break;

    case eSpellMeteorShower:
        AreaEffect(targetIndex, eSpellMeteorShower, mastery, power);
        break;

    // Death Ripple and Destroy Undead report the adjusted damage
    // for one victim. Otherwise the message uses a fresh calculation
    // without a target.
    case eSpellDeathRipple: {
        ShowSpellMessage(eCasterHero, eSpellDeathRipple, NULL);
        ClearEffects();
        bool bAnyEffects = false;
        i32 damage;
        bool multiple_victims = false;
        for (i32 iGroup = 0; iGroup < NUM_SIDES; ++iGroup) {
            for (i32 iIndex = 0; iIndex < numArmies[iGroup]; ++iIndex) {
                army* targetArmy = &Armies[iGroup][iIndex];
                // DeathRippleResist (0x5A0FF6): a stack's own ripple spares its side.
                if (SpellCastWorks(eSpellDeathRipple, currControl,
                                   targetArmy, false, bIsMonsterSpell)
                    && !(Era::plugins() && bIsMonsterSpell == eCasterCreature && iGroup == currControl)) {
                    ArmyEffected[iGroup][iIndex] = true;
                    damage = ComputeSpellDamage(
                        eSpellDeathRipple, power, mastery,
                        castingHero, targetArmy->get_controller(),
                        targetArmy, SilentDamage);
                    Era::strike(*targetArmy, damage);
                    if (bAnyEffects)
                        multiple_victims = true;
                    bAnyEffects = true;
                }
            }
        }
        if (!IsQuickCombat()) {
            if (multiple_victims || !bAnyEffects) {
                sprintf(gText, (*GameText)[GENERAL_TEXT_DEATH_RIPPLE_DAMAGE_FORMAT],
                        ComputeSpellDamage(eSpellDeathRipple, power, mastery,
                                           castingHero, NULL, NULL, SilentDamage));
            } else {
                sprintf(gText, (*GameText)[GENERAL_TEXT_DEATH_RIPPLE_DAMAGE_FORMAT], damage);
            }
            mainWindow->combat_message(gText, true, false);
        }
        if (bAnyEffects)
            ShowMassSpell(ArmyEffected, traits->m_effect, true);
        DrawFrame();
        checkRebirth();
        break;
    }

    case eSpellSacredBreath: {
        ShowSpellMessage(eCasterHero, eSpellSacredBreath, NULL);
        ClearEffects();
        bool bAnyEffects = false;
        i32 damage;
        bool multiple_victims = false;
        for (i32 iGroup = 0; iGroup < NUM_SIDES; ++iGroup) {
            for (i32 iIndex = 0; iIndex < numArmies[iGroup]; ++iIndex) {
                army* targetArmy = &Armies[iGroup][iIndex];
                if (SpellCastWorks(eSpellSacredBreath, currControl,
                                   targetArmy, false, bIsMonsterSpell)) {
                    ArmyEffected[iGroup][iIndex] = true;
                    damage = ComputeSpellDamage(
                        eSpellSacredBreath, power, mastery,
                        castingHero, targetArmy->get_controller(),
                        targetArmy, SilentDamage);
                    targetArmy->Damage(damage);
                    if (bAnyEffects)
                        multiple_victims = true;
                    bAnyEffects = true;
                }
            }
        }
        if (bAnyEffects)
            ShowMassSpell(ArmyEffected, traits->m_effect, true);
        if (!IsQuickCombat()) {
            if (multiple_victims || !bAnyEffects) {
                sprintf(gText, (*GameText)[GENERAL_TEXT_DESTROY_UNDEAD_DAMAGE_FORMAT], traits->m_name,
                        ComputeSpellDamage(eSpellSacredBreath, power, mastery,
                                           castingHero, NULL, NULL, SilentDamage));
            } else {
                sprintf(gText, (*GameText)[GENERAL_TEXT_DESTROY_UNDEAD_DAMAGE_FORMAT], traits->m_name, damage);
            }
            mainWindow->combat_message(gText, true, false);
            DrawFrame();
        }
        checkRebirth();
        break;
    }

    case eSpellFirestorm:
        Armageddon(mastery, power);
        break;

    case eSpellShield:
    case eSpellAirShield:
    case eSpellFireShield:
    case eSpellProtectionFromAir:
    case eSpellProtectionFromFire:
    case eSpellProtectionFromWater:
    case eSpellProtectionFromEarth:
    case eSpellAntiMagic:
    case eSpellBacklash:
    case eSpellBless:
    case eSpellCurse:
    case eSpellPrecision:
    case eSpellWeakness:
    case eSpellToughSkin:
    case eSpellPrayer:
    case eSpellMirth:
    case eSpellSorrow:
    case eSpellFortune:
    case eSpellMisfortune:
    case eSpellTailWind:
    case eSpellMuckAndMire:
    case eSpellSlayer:
    case eSpellFrenzy:
    case eSpellCounterstroke:
    case eSpellHypnotize:
    case eSpellForgetfulness:
    case eSpellBlind:
    case eSpellDisease:
    case eSpellParalyze:
        if (target) {
            target->SetSpellInfluence(spellId, power, mastery,
                                      castingHero);
            ShowSpellMessage(bIsMonsterSpell, spellId, target);
            SpellEffect(traits->m_effect, target, DEFAULT_FRAME_DELAY, false);
        } else {
            SetMassSpellInfluence(castingHero, spellId, mastery,
                                  power, currControl,
                                  bIsMonsterSpell);
            ShowSpellMessage(bIsMonsterSpell, spellId, NULL);
            ShowMassSpell(ArmyEffected, traits->m_effect, false);
        }
        break;

    case eSpellStoneGaze: {
        target->SetSpellInfluence(spellId, power, mastery,
                                  castingHero);
        ShowSpellMessage(bIsMonsterSpell, spellId, target);
        if (IsQuickCombat())
            break;
        target->sMonInfo.attributes |= creatureGreyColoring;
        ResetLimitCreature();
        MarkCreatureEffect(target->group, target->index);
        ComputeMaxExtent();
        for (i32 frame = 10; frame > 0; --frame) {
            target->PaletteEffect = frame * 0.1;
            DrawFrame(true, true, false, DEFAULT_FRAME_DELAY, true, true);
        }
        target->sMonInfo.attributes &= ~creatureGreyColoring;
        DrawFrame(true, true);
        break;
    }

    case eSpellBloodLust:
        if (target) {
            target->SetSpellInfluence(spellId, power, mastery,
                                      castingHero);
            ShowSpellMessage(bIsMonsterSpell, spellId, target);
            if (IsQuickCombat())
                break;
            target->sMonInfo.attributes |= creatureRedColoring;
            ResetLimitCreature();
            MarkCreatureEffect(target->group, target->index);
            ComputeMaxExtent();
            i32 frame;
            for (frame = 0; frame < 10; ++frame) {
                target->PaletteEffect = frame * 0.1;
                DrawFrame(true, true, false, DEFAULT_FRAME_DELAY, true, true);
            }
            for (frame = 10; frame > 0; --frame) {
                target->PaletteEffect = frame * 0.1;
                DrawFrame(true, true, false, DEFAULT_FRAME_DELAY, true, true);
            }
            target->sMonInfo.attributes &= ~creatureRedColoring;
        } else {
            SetMassSpellInfluence(castingHero, spellId, mastery,
                                  power, currControl,
                                  bIsMonsterSpell);
            ShowSpellMessage(bIsMonsterSpell, spellId, target);
            if (IsQuickCombat())
                break;
            ResetLimitCreature();
            i32 side;
            i32 index;
            for (side = 0; side < NUM_SIDES; ++side) {
                for (index = 0; index < numArmies[side]; ++index) {
                    if (ArmyEffected[side][index]) {
                        Armies[side][index].sMonInfo.attributes |= creatureRedColoring;
                        MarkCreatureEffect(side, index);
                    }
                }
            }
            ComputeMaxExtent();

            i32 frame;
            for (frame = 0; frame < 10; ++frame) {
                for (side = 0; side < NUM_SIDES; ++side) {
                    for (index = 0; index < numArmies[side]; ++index) {
                        if (ArmyEffected[side][index])
                            Armies[side][index].PaletteEffect = frame * 0.1;
                    }
                }
                DrawFrame(true, true, false, DEFAULT_FRAME_DELAY, true, true);
            }
            for (frame = 10; frame > 0; --frame) {
                for (side = 0; side < NUM_SIDES; ++side) {
                    for (index = 0; index < numArmies[side]; ++index) {
                        if (ArmyEffected[side][index])
                            Armies[side][index].PaletteEffect = frame * 0.1;
                    }
                }
                DrawFrame(true, true, false, DEFAULT_FRAME_DELAY, true, true);
            }
            for (side = 0; side < NUM_SIDES; ++side) {
                for (index = 0; index < numArmies[side]; ++index) {
                    if (ArmyEffected[side][index])
                        Armies[side][index].sMonInfo.attributes &= ~creatureRedColoring;
                }
            }
        }
        DrawFrame(true, true);
        break;

    case eSpellPoison:
        target->SetSpellInfluence(spellId, power, mastery, NULL);
        ShowSpellMessage(bIsMonsterSpell, spellId, target);
        SpellEffect(traits->m_effect, target, DEFAULT_FRAME_DELAY, true);
        break;

    case eSpellBind:
    case eSpellAge:
        target->SetSpellInfluence(spellId, power, mastery, NULL);
        ShowSpellMessage(bIsMonsterSpell, spellId, target);
        SpellEffect(traits->m_effect, target, DEFAULT_FRAME_DELAY, false);
        break;

    // Poison survives Dispel. The mass version also removes magic
    // obstacles and plays their disappearance effects.
    case eSpellDispel:
        if (target) {
            SpellEffect(traits->m_effect, target, DEFAULT_FRAME_DELAY, false);
            for (SpellID dispelledSpell = eSpellSummonBoat;
                 dispelledSpell < kNumSpellsAndCreatureEffects;
                 dispelledSpell = SpellID(dispelledSpell + 1)) {
                if (dispelledSpell != eSpellPoison)
                    target->CancelIndividualSpell(dispelledSpell);
            }
            ShowSpellMessage(bIsMonsterSpell, spellId, target);
        } else {
            ClearEffects();
            for (i32 side = 0; side < NUM_SIDES; ++side) {
                for (i32 index = 0; index < numArmies[side]; ++index) {
                    army& this_army = Armies[side][index];
                    if (ValidSpellTargetArmy(spellId, currControl,
                                             &this_army, true,
                                             bIsMonsterSpell)) {
                        for (SpellID dispelledSpell = eSpellSummonBoat;
                             dispelledSpell < kNumSpellsAndCreatureEffects;
                             dispelledSpell = SpellID(dispelledSpell + 1)) {
                            if (dispelledSpell != eSpellPoison)
                                this_army.CancelIndividualSpell(
                                    dispelledSpell);
                        }
                        ArmyEffected[side][index] = true;
                    }
                }
            }
            ShowSpellMessage(bIsMonsterSpell, spellId, NULL);
            ShowMassSpell(ArmyEffected, traits->m_effect, false);

            for (std::vector<TObstacle>::iterator it = Obstacles.begin();
                 it != Obstacles.end(); ++it) {
                TObstacle& obstacle = *it;
                if (obstacle.sprite
                    && (cell[obstacle.grid_index].attributes & hexcell::IS_MAGIC_OBSTACLE)) {
                    RemoveObstacle(it - Obstacles.begin());
                    if (obstacle.dispel_effect != eSpellEffectNone)
                        SpellEffect(obstacle.dispel_effect, obstacle.grid_index,
                                    DEFAULT_FRAME_DELAY, false);
                }
            }
        }
        break;

    // The creature ability removes only beneficial combat spells.
    // Its scan ends before the creature effects.
    case eSpellDispelHelpful: {
        for (SpellID dispelledSpell = eSpellQuicksand;
             dispelledSpell < kNumSpells;
             dispelledSpell = SpellID(dispelledSpell + 1)) {
            if (target->spellInfluence[dispelledSpell]
                && akSpellTraits[dispelledSpell].m_karma > 0) {
                target->CancelIndividualSpell(dispelledSpell);
            }
        }
        ShowSpellMessage(bIsMonsterSpell, spellId, target);
        SpellEffect(traits->m_effect, target, DEFAULT_FRAME_DELAY, false);
        break;
    }

    // Retail bug: Expert Cure skips the caster's hypnotized troops, and they
    // stay under the enemy's control. Cure on one stack frees it.
    case eSpellCure:
        if (target) {
            target->Cure(mastery, power, castingHero);
            SpellEffect(traits->m_effect, target, DEFAULT_FRAME_DELAY, false);
            ShowSpellMessage(bIsMonsterSpell, eSpellCure, target);
        } else {
            ClearEffects();
            for (i32 index = 0; index < numArmies[currControl]; ++index) {
                army& this_army = Armies[currControl][index];
#if HOMM3_FIX_BUGS
                if (ValidSpellTargetArmy(eSpellCure, currControl,
#else
                if (!this_army.spellInfluence[eSpellHypnotize]
                    && ValidSpellTargetArmy(eSpellCure, currControl,
#endif
                                             &this_army, true,
                                             bIsMonsterSpell)) {
                    this_army.Cure(mastery, power,
                                      castingHero);
                    ArmyEffected[currControl][index] = true;
                }
            }
            ShowSpellMessage(bIsMonsterSpell, eSpellCure, NULL);
            ShowMassSpell(ArmyEffected, traits->m_effect, false);
        }
        break;

    case eSpellResurrection:
    case eSpellAnimateDead:
        // Retail bug: this searches again on the first hex of a wide body.
        // If a small body lies there on top, the spell raises the small one
        // instead of the one the player chose.
        // The target may be gone by the time the effect is applied
        // (game bug fixes extended.dll, 0x5A1C17).
        if (target)
            Resurrect(spellId, target->gridIndex, power, mastery,
                      castingHero);
        break;

    // The donor's base hit points help determine how many hit points
    // to restore. Its current hit points determine the lethal damage.
    case eSpellSacrifice: {
        if (!ValidHex(secondaryIndex))
            break;
        army* sacrifice_army = cell[secondaryIndex].get_army();
        i32 hitPointsResurrected = sacrifice_amount(*sacrifice_army, power, mastery);
        sacrifice_army->Damage(sacrifice_army->numTroops
                               * sacrifice_army->sMonInfo.hitPoints);
        sacrifice_army->sMonInfo.attributes |= creatureSacrificed;
        sacrifice_army->bShowPowEffect = true;
        ShowSpellMessage(bIsMonsterSpell, spellId, sacrifice_army);
        PowEffect(eSpellEffectSacrifice_Slay, 1);
        Resurrect(target, Era::heroNumber(Era::HeroNumberSacrifice, castingHero, hitPointsResurrected, hitPointsResurrected), false);
        break;
    }

    // Display the actual loss of defense after applying the hero's
    // specialty and the zero lower bound.
    case eSpellDisruptiveRay: {
        static const char* const ray_files[1] = { "c07spA0.def" };
        static const float angles[1] = { 0.0f };
        if (!IsQuickCombat()) {
            ShootAnimatedMissile(castX, castY, target->MidX(),
                                 target->MidY(), 1,
                                 angles,
                                 ray_files);
        }
        const i32 previous_skill = target->sMonInfo.defenseSkill;
        const i32 deduction=traits->m_mastery_bonus[mastery];
        target->sMonInfo.defenseSkill -= deduction;
        if (castingHero) {
            target->sMonInfo.defenseSkill -= castingHero->GetHeroSpellBonus(
                eSpellDisruptiveRay, target->sMonInfo.level,deduction);
        }
        if (target->sMonInfo.defenseSkill < 0)
            target->sMonInfo.defenseSkill = 0;
        SpellEffect(traits->m_effect, target, DEFAULT_FRAME_DELAY, false);
        target->SetSpellInfluence(spellId, power, mastery,
                                  castingHero);
        if (!IsQuickCombat()) {
            sprintf(gText, (*GameText)[GENERAL_TEXT_COMBAT_DISRUPTING_RAY_FORMAT],
                    previous_skill - target->sMonInfo.defenseSkill);
            mainWindow->combat_message(gText, true, false);
        }
        break;
    }

    // Teleport breaks a binding. Remove the old aura before moving
    // the stack and apply it again around the landing hex.
    case eSpellTeleport:
        targetIndex = secondaryIndex;
        DrawFrame();
        if (bIsMonsterSpell != eCasterScroll || !IsQuickCombat())
            gpWindowManager->SaveFizzleSourceX(
                OnBattleScreen(0, 0, LAYOUT_WIDTH, COMBAT_AREA_HEIGHT));
        target->remove_aura();
        target->remove_binding();
        target->CancelIndividualSpell(eSpellBind);
        RemoveArmyFromGrid(*target);
        if (target->Is(creatureDoubleWide))
            target->CanFit(targetIndex, 1, &targetIndex);
        // Retail bug: nobody lowers the gate. A defender's stack sent into
        // the gateway stands inside the closed gate.
        PlaceArmyInGrid(*target, targetIndex);
        target->gridIndex = targetIndex;
        target->add_aura();
        DrawFrame(false);
        if (bIsMonsterSpell != eCasterScroll || !IsQuickCombat())
            gpWindowManager->FizzleForwardX(
                OnBattleScreen(0, 0, LAYOUT_WIDTH, COMBAT_AREA_HEIGHT),
                USE_DEFAULT_FADE_TIME);
        break;

    // Without a dispel animation, fade only the rectangle occupied
    // by the obstacle.
    case eSpellRemoveObstacle: {
        i32 obstacleIndex = cell[targetIndex].obstacleIndex;
        // The Adventure Cave's guards cast this in quick combat too.
        // Fading an ordinary obstacle needs both a window and its sprite.
        if ((bIsMonsterSpell == eCasterCreature || bIsMonsterSpell == eCasterScroll) &&
            (IsQuickCombat() || !Obstacles[obstacleIndex].sprite)) {
            RemoveObstacle(obstacleIndex);
            break;
        }
        TSpellEffectID replacementEffect = Obstacles[obstacleIndex].dispel_effect;
        SpellEffect(traits->m_effect, targetIndex, DEFAULT_FRAME_DELAY, false);
        if (replacementEffect == eSpellEffectNone) {
            SaveBiggestExtent = true;
            ComputeExtentOnly = 1;
            DrawObstacle(cell[targetIndex]);
            ComputeExtentOnly = 0;
            SaveBiggestExtent = false;
            gpWindowManager->SaveFizzleSourceX(OnBattleScreen(Extent));
            RemoveObstacle(obstacleIndex);
            DrawFrame(false);
            gpWindowManager->FizzleForwardX(OnBattleScreen(Extent), USE_DEFAULT_FADE_TIME);
        } else {
            // A magic obstacle dissolves from its own cell, as when it
            // expires; the original played it at the clicked cell. HD+
            // corrects that.
            const i32 dispelIndex = gHDOptions.hdPlus
                ? Obstacles[obstacleIndex].grid_index : targetIndex;
            RemoveObstacle(obstacleIndex);
            SpellEffect(replacementEffect, dispelIndex, DEFAULT_FRAME_DELAY, false);
        }
        break;
    }

    case eSpellClone:
        MirrorImage(target->gridIndex, mastery);
        break;

    case eSpellSummonFireElemental:
        SummonElemental(eSpellSummonFireElemental,
                        eCreatureFireElemental, power, mastery);
        break;
    case eSpellSummonEarthElemental:
        SummonElemental(eSpellSummonEarthElemental,
                        eCreatureEarthElemental, power, mastery);
        break;
    case eSpellSummonWaterElemental:
        SummonElemental(eSpellSummonWaterElemental,
                        eCreatureWaterElemental, power, mastery);
        break;
    case eSpellSummonAirElemental:
        SummonElemental(eSpellSummonAirElemental,
                        eCreatureAirElemental, power, mastery);
        break;

    case eSpellBerserk: {
        army_array targets;
        mark_berserk_area_effect(targetIndex, mastery, targets);
        for (army_array::iterator it = targets.begin();
             it != targets.end(); ++it) {
            army* this_army = *it;
            if (!SpellCastWorks(spellId, currControl, this_army, false,
                                bIsMonsterSpell)) {
                ArmyEffected[this_army->group][this_army->index] = false;
            } else {
                this_army->SetSpellInfluence(spellId, power,
                                             mastery, castingHero);
            }
        }
        ShowMassSpell(ArmyEffected, eSpellEffectBerserk, false);
        break;
    }

    // A Rust Dragon's breath removes up to three points of defense.
    case eSpellAcidBreathDefense: {
        const i32 previous_skill = target->sMonInfo.defenseSkill;
        target->sMonInfo.defenseSkill -= 3;
        if (target->sMonInfo.defenseSkill < 0)
            target->sMonInfo.defenseSkill = 0;
        SpellEffect(traits->m_effect, target, DEFAULT_FRAME_DELAY, false);
        if (!IsQuickCombat()) {
            // Never read.
            // The old Disrupting Ray message goes to gText. The combat
            // log uses the separate Acid Breath message below.
            sprintf(gText, (*GameText)[GENERAL_TEXT_COMBAT_DISRUPTING_RAY_FORMAT],
                    previous_skill - target->sMonInfo.defenseSkill);
            mainWindow->combat_message(
                format_string(Era::plugins() ? Era::wogText(Era::Wog::AcidBreath)
                                             : language::Tr("combat.acid_breath"),
                              target->GetName(),
                              previous_skill - target->sMonInfo.defenseSkill)
                    .c_str(),
                true, false);
        }
        break;
    }

    default:
        break;
        }
    } else {
        ShowSpellCastFailure(target, spellId);
    }

    // Reset the reaction even if the spell failed.
    for (i32 side = 0; side < NUM_SIDES; ++side) {
        for (i32 index = 0; index < numArmies[side]; ++index) {
            army* currentArmy = &Armies[side][index];
            currentArmy->bSomeUnitsDamaged = false;
            currentArmy->iDrawPriority = DP_NORMAL;
            currentArmy->bShowAttackFrames = false;
            currentArmy->numTroopsToShowOverride = army::NO_TROOP_COUNT_OVERRIDE;
        }
    }

    if (bIsMonsterSpell != eCasterCreature) {
        i32 nframes = cmbtHero[currControl]->GetNumFrames(chs_cast);
        for (i32 frame = sCmbtHero[akHeroClassTraits[castingHero->hero_class].m_townType][
                akHeroTraits[castingHero->id].m_sex].castFrame;
             frame < nframes; ++frame) {
            cmbtHeroFrameIndex[currControl] = frame;
            DrawFrame(true, false, false, DEFAULT_FRAME_DELAY, true, true);
        }
        cmbtHeroFrameType[currControl] = chs_stand;
        cmbtHeroFrameIndex[currControl] = 0;
        DrawFrame();
    }
    CheckChangeSelector();

    if (other_hero && bIsMonsterSpell == eCasterHero
        && mana_cost >= FAMILIAR_MANA_DIVISOR) {
        i32 manaRecovered = mana_cost / FAMILIAR_MANA_DIVISOR;
        i32 numFamiliars = 0;
        // Retail bug: Both rows use the opposing army's length. This
        // can miss hypnotized Familiars in the caster's later slots.
        for (i32 side = 0; side < NUM_SIDES; ++side) {
            for (i32 index = 0; index < numArmies[other_side]; ++index) {
                army* currentArmy = &Armies[side][index];
                if (currentArmy->armyType == eCreatureFamiliar
                    && currentArmy->get_controlling_side() != currControl) {
                    // Retail bug: Familiar clones whose time ran out keep
                    // their numTroops, so they still channel mana.
                    numFamiliars += currentArmy->numTroops;
                }
            }
        }

        if (numFamiliars > 0) {
            if (Era::plugins())
                manaRecovered = min(manaRecovered, SHRT_MAX - other_hero->mana);
            other_hero->mana += manaRecovered;
            if (!IsQuickCombat()) {
                std::string msg;
                if (numFamiliars == 1) {
                    msg = format_string((*GameText)[GENERAL_TEXT_MANA_ABSORBED_ONE_FORMAT],
                                        GetArmyName(eCreatureFamiliar,
                                                    CREATURE_NAME_SINGULAR),
                                        manaRecovered);
                } else {
                    msg = format_string((*GameText)[GENERAL_TEXT_MANA_ABSORBED_MANY_FORMAT],
                                        GetArmyName(eCreatureFamiliar),
                                        manaRecovered);
                }
                mainWindow->combat_message(msg.c_str(), true, false);
                SAMPLE2 drainSample = LoadPlaySample("MagChDrn.wav");
                SpellEffect(eSpellEffectMagicChannel_Spew,
                            currControl ? COMBAT_GRID_LAST_COLUMN : 0,
                    DEFAULT_FRAME_DELAY, false);
                SAMPLE2 fillSample = LoadPlaySample("MagChFil.wav");
                SpellEffect(eSpellEffectMagicChannel_Suck,
                            currControl ? 0 : COMBAT_GRID_LAST_COLUMN,
                    DEFAULT_FRAME_DELAY, false);
                WaitEndSample(drainSample);
                WaitEndSample(fillSample);
            }
        }
    }
    Era::spellCast(*this, spellId, targetIndex, bIsMonsterSpell, mastery, power);
}

// Keep the caller's prompt unless the spell or target provides a more
// specific reason to reject the cast.
std::string combatManager::get_failure_reason(SpellID spell, const char* msg,
                                              i32 hex)
{
    const TSpellTraits& spell_traits = akSpellTraits[spell];
    if (spell_traits.m_flags
            & (SPELL_TARGET_ALWAYS_SINGLE | SPELL_TARGET_MASS_AT_ADVANCED
               | SPELL_TARGET_MASS_AT_EXPERT)) {
        if (!ValidHex(hex))
            return msg;
        army* target = cell[hex].get_army();
        if (!target)
            return msg;
        if (target->get_spell_time(eSpellAntiMagic)
            && spell_traits.m_level < target->antiMagicSpellLevel)
            return format_string((*GameText)[GENERAL_TEXT_SPELL_PROTECTS_TARGET_FORMAT],
                                 akSpellTraits[eSpellAntiMagic].m_name,
                                 target->GetName());
        if (spell_traits.m_karma < 0
            && target->get_owning_side() == currControl)
            return format_string((*GameText)[GENERAL_TEXT_SPELL_HOSTILE_TARGET_ONLY_FORMAT],
                                 spell_traits.m_name);
        if (spell_traits.m_karma > 0
            && target->get_owning_side() != currControl)
            return format_string((*GameText)[GENERAL_TEXT_SPELL_FRIENDLY_TARGET_ONLY_FORMAT],
                                 spell_traits.m_name);
        if (get_spell_work_chance(spell, target->armyType,
                                  Heroes[currControl], target->get_controller(), target) <= 0.0) {
            if (spell == eSpellResurrection || spell == eSpellAnimateDead
                || spell == eSpellSacrifice)
                return format_string((*GameText)[GENERAL_TEXT_SPELL_NO_EFFECT_ON_TARGET_FORMAT],
                                     spell_traits.m_name,
                                     target->GetName(CREATURE_NAME_PLURAL));
            else
                return format_string((*GameText)[GENERAL_TEXT_SPELL_IMMUNITY_FORMAT],
                                     target->GetName(CREATURE_NAME_PLURAL),
                                     spell_traits.m_name);
        }
        return msg;
    } else {
        if (spell == eSpellFireWall || spell == eSpellStoneWall)
            return format_string((*GameText)[GENERAL_TEXT_WALL_SPELL_NO_ROOM_FORMAT],
                                 spell_traits.m_name);
        return msg;
    }
}

void combatManager::display_failure_reason(SpellID spell, const char* msg,
                                           i32 hex)
{
    mainWindow->combat_message(get_failure_reason(spell, msg, hex).c_str(),
                                 false, false);
}

// Each targeting dialog remembers the last hex under the mouse.
static i32 handle_sacrifice_beneficiary(message& msg)
{
    static i32 last_index = combatManager::INVALID_HEX_INDEX;
    static bool valid_target = false;
    hero* castingHero =
        gpCombatManager->Heroes[gpCombatManager->currControl];
    switch (msg.id) {
    case MESSAGE_MOUSE_MOVE: {
        i32 hex = gpCombatManager->GetGridIndex(msg.codeX - gScreen.battleX,
                                                msg.codeY - gScreen.battleY);
        if (hex != last_index) {
            TSkillMastery mastery = castingHero->get_spell_level(
                eSpellSacrifice, gpCombatManager->m_magicTerrain);
            last_index = hex;
            if (gpCombatManager->ValidSpellTarget(eSpellSacrifice, mastery, hex,
                                                  gpCombatManager->currControl,
                                                  true, combatManager::eCasterHero)) {
                valid_target = true;
                gpMouseManager->SetPointer(eSpellSacrifice + 1,
                                           mouseManager::SPELL_SET);
                gpCombatManager->SpellTargetMessage(eSpellSacrifice, hex, true);
                gpCombatManager->CheckChangeHighlighter(hex);
            } else {
                valid_target = false;
                gpMouseManager->SetPointer(SELECT_NULL, mouseManager::COMBAT_SET);
                gpCombatManager->display_failure_reason(
                    eSpellSacrifice, (*GameText)[GENERAL_TEXT_CHOOSE_RESURRECTION_TARGET], hex);
                gpCombatManager->TurnOffHighlighter(true);
            }
        }
        break;
    }
    case MESSAGE_LEFT_BUTTON_DOWN:
        if (valid_target) {
            gpCombatManager->giNextActionGridIndex = last_index;
            last_index = combatManager::INVALID_HEX_INDEX;
            valid_target = false;
            msg.id = MESSAGE_WIDGET;
            msg.codeX = widget::WIDGET_END_DIALOG;
            return MESSAGE_DISPATCH_FORWARD;
        }
        break;
    case MESSAGE_KEY_DOWN:
        if (msg.codeX != KEYCODE_ESCAPE)
            break;
        // fall through
    case MESSAGE_RIGHT_BUTTON_DOWN:
        gpCombatManager->giNextAction = COMBAT_ACTION_NONE;
        last_index = combatManager::INVALID_HEX_INDEX;
        valid_target = false;
        msg.id = MESSAGE_WIDGET;
        msg.codeX = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    }
    return MESSAGE_DISPATCH_CONSUME;
}

static i32 HandleCastSacrifice(message& msg)
{
    static i32 last_index = combatManager::INVALID_HEX_INDEX;
    static i32 index_is_valid = 0;
    hero* castingHero =
        gpCombatManager->Heroes[gpCombatManager->currControl];
    switch (msg.id) {
    case MESSAGE_MOUSE_MOVE: {
        i32 hex = gpCombatManager->GetGridIndex(msg.codeX - gScreen.battleX,
                                                msg.codeY - gScreen.battleY);
        if (hex != last_index) {
            TSkillMastery mastery = castingHero->get_spell_level(
                eSpellSacrifice, gpCombatManager->m_magicTerrain);
            last_index = hex;
            if (Era::plugins()
                ? gpCombatManager->sacrifice_targets(gpCombatManager->giNextActionGridIndex,
                                                      hex, combatManager::eCasterHero).valid()
                : gpCombatManager->ValidSpellTarget(eSpellSacrifice, mastery, hex,
                                                     gpCombatManager->currControl,
                                                     false, combatManager::eCasterHero)
                    && gpCombatManager->cell[hex].get_army()
                        != gpCombatManager->cell[gpCombatManager->giNextActionGridIndex].get_army()) {
                index_is_valid = 1;
                gpMouseManager->SetPointer(SELECT_SACRIFICE, mouseManager::COMBAT_SET);
                gpCombatManager->SpellTargetMessage(eSpellSacrifice, hex, false);
                gpCombatManager->CheckChangeHighlighter(hex);
            } else {
                index_is_valid = 0;
                gpMouseManager->SetPointer(SELECT_NULL, mouseManager::COMBAT_SET);
                gpCombatManager->display_failure_reason(
                    eSpellSacrifice, (*GameText)[GENERAL_TEXT_CHOOSE_SACRIFICE_TARGET], hex);
                gpCombatManager->TurnOffHighlighter(true);
            }
        }
        break;
    }
    case MESSAGE_LEFT_BUTTON_DOWN:
        if (index_is_valid) {
            gpCombatManager->giNextActionGridIndex2 = last_index;
            last_index = combatManager::INVALID_HEX_INDEX;
            index_is_valid = 0;
            msg.id = MESSAGE_WIDGET;
            msg.codeX = widget::WIDGET_END_DIALOG;
            return MESSAGE_DISPATCH_FORWARD;
        }
        break;
    case MESSAGE_KEY_DOWN:
        if (msg.codeX != KEYCODE_ESCAPE)
            break;
        // fall through
    case MESSAGE_RIGHT_BUTTON_DOWN:
        gpCombatManager->giNextAction = COMBAT_ACTION_NONE;
        last_index = combatManager::INVALID_HEX_INDEX;
        index_is_valid = 0;
        msg.id = MESSAGE_WIDGET;
        msg.codeX = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    }
    return MESSAGE_DISPATCH_CONSUME;
}

static void clear_area_highlights()
{
    for (i32 side = 0; side < combatManager::NUM_SIDES; side++) {
        i32 i;
        army* thisArmy = gpCombatManager->Armies[side];
        for (i = 0; i < gpCombatManager->numArmies[side]; i++, thisArmy++) {
            if (thisArmy->Is(creatureDead))
                continue;
            thisArmy->set_inside_area_effect(false);
        }
    }
}

static i32 HandleCastSpell(message& msg)
{
    static i32 indexToCastOn = combatManager::INVALID_HEX_INDEX;
    gpCombatManager->do_animations();
    switch (msg.id) {
    case MESSAGE_MOUSE_MOVE: {
        if (gpInputManager->PeekEvent().id == MESSAGE_MOUSE_MOVE)
            break;
        i32 hex = gpCombatManager->GetGridIndex(msg.codeX - gScreen.battleX,
                                                msg.codeY - gScreen.battleY);
        if (hex != indexToCastOn)
            indexToCastOn = updateSpellTarget(hex);
        break;
    }
    case MESSAGE_LEFT_BUTTON_DOWN:
        if (indexToCastOn != combatManager::INVALID_HEX_INDEX) {
            gpCombatManager->giNextActionGridIndex = indexToCastOn;
            msg.id = MESSAGE_WIDGET;
            msg.codeX = widget::WIDGET_END_DIALOG;
            clear_area_highlights();
            indexToCastOn = combatManager::INVALID_HEX_INDEX;
            return MESSAGE_DISPATCH_FORWARD;
        }
        break;
    case MESSAGE_KEY_DOWN:
        if (msg.codeX != KEYCODE_ESCAPE)
            break;
        // fall through
    case MESSAGE_RIGHT_BUTTON_DOWN:
        gpCombatManager->giNextAction = COMBAT_ACTION_NONE;
        msg.id = MESSAGE_WIDGET;
        msg.codeX = widget::WIDGET_END_DIALOG;
        indexToCastOn = combatManager::INVALID_HEX_INDEX;
        clear_area_highlights();
        return MESSAGE_DISPATCH_FORWARD;
    }
    return MESSAGE_DISPATCH_CONSUME;
}

// Fire Wall previews all its hexes when the mouse grid is enabled.
// Force Field uses the pointer alone.
//
// Retail bug: The last valid hex survives a click or cancellation.
// A new wall dialog can reuse it before the mouse moves.
static i32 HandleCastWallSpell(message& msg)
{
    static i32 indexToCastOn = combatManager::INVALID_HEX_INDEX;
    SpellID spell = static_cast<SpellID>(gpCombatManager->giNextActionExtra);
    hero* castingHero =
        gpCombatManager->Heroes[gpCombatManager->currControl];
    gpCombatManager->do_animations();
    switch (msg.id) {
    case MESSAGE_MOUSE_MOVE: {
        if (gpInputManager->PeekEvent().id == MESSAGE_MOUSE_MOVE)
            break;
        i32 hex = gpCombatManager->GetGridIndex(msg.codeX - gScreen.battleX,
                                                msg.codeY - gScreen.battleY);
        if (hex == indexToCastOn)
            break;
        TSkillMastery mastery = castingHero->get_spell_level(
            spell, gpCombatManager->m_magicTerrain);
        if (gpCombatManager->ValidSpellTarget(spell, mastery, hex,
                                              gpCombatManager->currControl,
                                              true, combatManager::eCasterHero)) {
            indexToCastOn = hex;
            gpMouseManager->SetPointer(spell + 1, mouseManager::SPELL_SET);
            gpCombatManager->SpellTargetMessage(spell, hex, true);
            // "game bug fixes extended.dll" (0x5A365D, 0x5A368C) also shades the Force
            // Field, which lies the same way for both sides.
            if (gConfig.bCombatShowMouseHex
                && (spell != eSpellStoneWall || Era::plugins())) {
                std::vector<i32> hexes;
                if (spell == eSpellStoneWall)
                    for (i32 i = combatManager::SPELL_WALL_BASE_ROW; i < (mastery < eMasteryAdvanced ? 2 : 3); ++i)
                        hexes.push_back(gpCombatManager->GetSpellWallHex(hex, i, COMBAT_ATTACKER));
                else
                    gpCombatManager->mark_wall_area_effect(hex, mastery, hexes);
                gpCombatManager->UpdateMouseGrid(hex, hexes, false);
            }
        } else {
            indexToCastOn = combatManager::INVALID_HEX_INDEX;
            gpMouseManager->SetPointer(SELECT_NULL, mouseManager::COMBAT_SET);
            gpCombatManager->display_failure_reason(
                spell,
                (*GameText)[GENERAL_TEXT_SELECT_SPELL_TARGET], hex);
            if (gConfig.bCombatShowMouseHex
                && (spell != eSpellStoneWall || Era::plugins())) {
                gpCombatManager->UpdateMouseGrid(hex, std::vector<i32>(), false);
            }
        }
        break;
    }
    case MESSAGE_LEFT_BUTTON_DOWN:
        if (indexToCastOn != combatManager::INVALID_HEX_INDEX) {
            gpCombatManager->giNextActionGridIndex = indexToCastOn;
            msg.id = MESSAGE_WIDGET;
            msg.codeX = widget::WIDGET_END_DIALOG;
            return MESSAGE_DISPATCH_FORWARD;
        }
        break;
    case MESSAGE_KEY_DOWN:
        if (msg.codeX != KEYCODE_ESCAPE)
            break;
        // fall through
    case MESSAGE_RIGHT_BUTTON_DOWN:
        gpCombatManager->giNextAction = COMBAT_ACTION_NONE;
        msg.id = MESSAGE_WIDGET;
        msg.codeX = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    }
    return MESSAGE_DISPATCH_CONSUME;
}

static i32 HandleCastTeleport(message& msg)
{
    static i32 army_hex = combatManager::INVALID_HEX_INDEX;
    static i32 previous_hex = combatManager::INVALID_HEX_INDEX;
    switch (msg.id) {
    case MESSAGE_MOUSE_MOVE: {
        i32 hex = gpCombatManager->GetGridIndex(msg.codeX - gScreen.battleX,
                                                msg.codeY - gScreen.battleY);
        if (hex != previous_hex) {
            hero* currentHero =
                gpCombatManager->Heroes[gpCombatManager->currControl];
            if (gpCombatManager->ValidSpellTarget(
                    eSpellTeleport,
                    currentHero->get_spell_level(eSpellTeleport,
                                                  gpCombatManager->m_magicTerrain),
                    hex, gpCombatManager->currControl, true, combatManager::eCasterHero)) {
                army_hex = hex;
                gpMouseManager->SetPointer(eSpellTeleport + 1,
                                           mouseManager::SPELL_SET);
                gpCombatManager->SpellTargetMessage(eSpellTeleport, hex, true);
                gpCombatManager->CheckChangeHighlighter(hex);
            } else {
                army_hex = combatManager::INVALID_HEX_INDEX;
                gpMouseManager->SetPointer(SELECT_NULL, mouseManager::COMBAT_SET);
                gpCombatManager->display_failure_reason(
                    eSpellTeleport, (*GameText)[GENERAL_TEXT_SELECT_SPELL_TARGET], hex);
                gpCombatManager->TurnOffHighlighter(true);
            }
            previous_hex = hex;
        }
        break;
    }
    case MESSAGE_LEFT_BUTTON_DOWN:
        if (army_hex != combatManager::INVALID_HEX_INDEX) {
            gpCombatManager->giNextActionGridIndex = army_hex;
            army_hex = previous_hex = combatManager::INVALID_HEX_INDEX;
            msg.id = MESSAGE_WIDGET;
            msg.codeX = widget::WIDGET_END_DIALOG;
            return MESSAGE_DISPATCH_FORWARD;
        }
        break;
    case MESSAGE_KEY_DOWN:
        if (msg.codeX != KEYCODE_ESCAPE)
            break;
        // fall through
    case MESSAGE_RIGHT_BUTTON_DOWN:
        gpCombatManager->giNextAction = COMBAT_ACTION_NONE;
        army_hex = previous_hex = combatManager::INVALID_HEX_INDEX;
        msg.id = MESSAGE_WIDGET;
        msg.codeX = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    }
    return MESSAGE_DISPATCH_CONSUME;
}

// Advanced Teleport can cross the moat. Expert can cross a wall.
bool combatManager::is_valid_teleport(const army* this_army, i32 new_hex)
{
    const hero* castingHero = Heroes[currControl];
    const TSkillMastery mastery = castingHero
        ? castingHero->get_spell_level(eSpellTeleport, m_magicTerrain) : eMasteryNone;
    return is_valid_teleport(this_army, new_hex, mastery);
}

bool combatManager::is_valid_teleport(const army* this_army, i32 new_hex, TSkillMastery mastery)
{
    i32 oldHex = this_army->gridIndex;
    if (new_hex == oldHex)
        return false;
    if (!this_army->CanFit(new_hex, 0, NULL))
        return false;

    bool hasLineOfSight = InLineOfSight(oldHex, new_hex);
    bool crossesMoat = bMoatOn
        && LeftOfMoat(oldHex) != LeftOfMoat(new_hex);
    if (mastery < eMasteryAdvanced && crossesMoat)
        return false;
    if (mastery < eMasteryExpert && !hasLineOfSight)
        return false;
    return true;
}

// The first click chose the stack. Test only its landing hex here.
static i32 HandleGetTeleportDestination(message& msg)
{
    static i32 destination_hex = combatManager::INVALID_HEX_INDEX;
    static i32 previous_hex = combatManager::INVALID_HEX_INDEX;
    switch (msg.id) {
    case MESSAGE_MOUSE_MOVE: {
        i32 hex = gpCombatManager->GetGridIndex(msg.codeX - gScreen.battleX,
                                                msg.codeY - gScreen.battleY);
        if (hex != previous_hex) {
            i32 sourceHex = gpCombatManager->giNextActionGridIndex;
            const hexcell* sourceCell = &gpCombatManager->cell[sourceHex];
            if (!gpCombatManager->ValidHex(sourceHex))
                break;
            army* sourceArmy = sourceCell->get_army();
            if (gpCombatManager->is_valid_teleport(sourceArmy, hex)) {
                destination_hex = hex;
                gpMouseManager->SetPointer(SELECT_TELEPORT, mouseManager::COMBAT_SET);
                gpCombatManager->SpellTargetMessage(eSpellTeleport, hex, true);
            } else {
                destination_hex = combatManager::INVALID_HEX_INDEX;
                gpMouseManager->SetPointer(SELECT_NULL, mouseManager::COMBAT_SET);
                gpCombatManager->mainWindow->combat_message(
                    (*GameText)[GENERAL_TEXT_INVALID_TELEPORT_DESTINATION], false, false);
            }
            previous_hex = hex;
        }
        break;
    }
    case MESSAGE_LEFT_BUTTON_DOWN:
        if (destination_hex != combatManager::INVALID_HEX_INDEX) {
            gpCombatManager->giNextActionGridIndex2 = destination_hex;
            destination_hex = previous_hex = combatManager::INVALID_HEX_INDEX;
            msg.id = MESSAGE_WIDGET;
            msg.codeX = widget::WIDGET_END_DIALOG;
            return MESSAGE_DISPATCH_FORWARD;
        }
        break;
    case MESSAGE_KEY_DOWN:
        if (msg.codeX != KEYCODE_ESCAPE)
            break;
        // fall through
    case MESSAGE_RIGHT_BUTTON_DOWN:
        gpCombatManager->giNextAction = COMBAT_ACTION_NONE;
        destination_hex = previous_hex = combatManager::INVALID_HEX_INDEX;
        msg.id = MESSAGE_WIDGET;
        msg.codeX = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    }
    return MESSAGE_DISPATCH_CONSUME;
}

// Sacrifice first needs a stack that can be raised, then a live donor.
army* combatManager::find_spell_target(SpellID spell, i32 side, i32 hex,
                                     bool first_target,
                                     TSpellCasterType creature_spell)
{
    if (!ValidHex(hex)) {
        return NULL;
    }
    army* target;
    switch (spell) {
    case eSpellSacrifice:
        if (first_target) {
            // Retail bug: this looks for a target of Resurrection, a spell
            // one level lower. Gold Dragons are immune to that, so
            // Sacrifice cannot raise them.
            // "game bug fixes extended.dll" (0x5A3C60): the dead stack is tested
            // for this spell, so the power of the hero does not limit its level.
            target = find_resurrection_target(side, hex, creature_spell,
                Era::plugins() ? eSpellSacrifice : eSpellResurrection);
        } else {
            target = cell[hex].get_army();
        }
        break;
    case eSpellResurrection:
        target = find_resurrection_target(side, hex, creature_spell);
        break;
    case eSpellAnimateDead:
        target = find_animate_dead_target(side, hex);
        break;
    default:
        target = cell[hex].get_army();
        break;
    }
    return target;
}

combatManager::SacrificeTargets combatManager::sacrifice_targets(
    i32 recipientHex, i32 donorHex, TSpellCasterType source)
{
    SacrificeTargets targets;
    targets.recipient = find_spell_target(eSpellSacrifice, currControl, recipientHex, true, source);
    targets.donor = find_spell_target(eSpellSacrifice, currControl, donorHex, false, source);
    if (targets.donor && (targets.donor == targets.recipient ||
        !ValidSpellTargetArmy(eSpellSacrifice, currControl, targets.donor, false, source)))
        targets.donor = NULL;
    return targets;
}

i32 combatManager::sacrifice_amount(const army& donor, i32 power, TSkillMastery mastery)
{
    return (power + akSpellTraits[eSpellSacrifice].m_mastery_bonus[mastery]
            + akCreatureTypeTraits[donor.armyType].hitPoints) * donor.numTroops;
}

// An army target needs some chance of success. Remove Obstacle starts
// with ordinary obstacles, adds Fire Wall at Advanced and allows all
// obstacles at Expert. A new wall needs every hex in its shape free.
bool combatManager::ValidSpellTarget(SpellID spellId, TSkillMastery mastery,
                                     i32 targetIndex,
                                     i32 casting_side,
                                     bool first_target,
                                     TSpellCasterType creature_spell)
{
    if (!ValidHex(targetIndex))
        return false;
    const u32 attributes = akSpellTraits[spellId].m_flags;
    if (attributes & (SPELL_TARGET_ALWAYS_SINGLE | SPELL_TARGET_MASS_AT_ADVANCED
                      | SPELL_TARGET_MASS_AT_EXPERT | SPELL_FLAG_AI_MASS_DAMAGE)) {
        army* target = find_spell_target(spellId, casting_side, targetIndex,
                                         first_target, creature_spell);
        return target && ValidSpellTargetArmy(spellId, casting_side, target,
                                              first_target, creature_spell);
    }
    if (attributes & SPELL_TARGET_OBSTACLE) {
        if (cell[targetIndex].obstacleIndex >= 0) {
            switch (mastery) {
            case eMasteryNone:
            case eMasteryBasic:
                if (!(cell[targetIndex].attributes & hexcell::IS_MAGIC_OBSTACLE))
                    return true;
                break;
            case eMasteryAdvanced:
                if (!(cell[targetIndex].attributes & hexcell::IS_MAGIC_OBSTACLE)
                        || (cell[targetIndex].attributes & hexcell::IS_FIREWALL))
                    return true;
                break;
            // Retail bug: the enemy's hidden Quicksand and Land Mines count
            // too, so the pointer shows the player where they are.
            case eMasteryExpert:
                return true;
            case eMasteryInvalid:
                break;
            }
        }
        return false;
    } else if (spellId == eSpellFireWall) {
        i32 wallCells = mastery < eMasteryAdvanced ? 2 : 3;
        for (i32 i = SPELL_WALL_BASE_ROW; i < wallCells; i++) {
            i32 hex = GetSpellWallHex(targetIndex, i, currControl);
            const hexcell* tcell = &cell[hex];
            if (!ValidHex(hex) || InInvisibleColumn(hex)
                || (tcell->attributes & hexcell::IS_OBSTACLIZED) || tcell->HasArmy())
                return false;
        }
        return true;
    } else if (spellId == eSpellStoneWall) {
        const TObstacleInfo* shape = mastery < eMasteryAdvanced
            ? &WallObstacleInfo[0] : &WallObstacleInfo[1];
        const bool base_row_is_odd = RowIsOdd(GridY(targetIndex));
        for (i32 i = 0; i < shape->numSquares; i++) {
            i32 hex = targetIndex + shape->sOffsets[i];
            if (base_row_is_odd && !RowIsOdd(GridY(hex)))
                hex--;
            const hexcell* tcell = &cell[hex];
            if (!ValidHex(hex) || InInvisibleColumn(hex)
                || (tcell->attributes & hexcell::IS_OBSTACLIZED) || tcell->HasArmy())
                return false;
        }
        return true;
    }
    return true;
}

bool combatManager::ValidSpellTargetArmy(SpellID spellId,
                                         i32 casting_side,
                                         const army* targetArmy,
                                         bool first_target,
                                         TSpellCasterType creature_spell) const
{
    return SpellCastWorkChance(spellId, casting_side, targetArmy, false,
                               first_target, creature_spell) > 0.0;
}

// A rule can let Resurrection reach a stack that is not alive (0x5A4029 and
// 0x5A40C1).
static bool revivable(const army* fallen)
{
    return fallen->Is(creatureAlive) || Era::marked(fallen, Era::TraitRevivable);
}

// A wounded stack takes precedence over bodies beneath it. On an empty
// hex, search from the most recent death back. A wide stack needs both
// of its original hexes clear.
army* combatManager::find_resurrection_target(i32 iArmyGroup, i32 targetIndex,
                                              TSpellCasterType creature_spell, SpellID tested)
{
    if (!ValidHex(targetIndex))
        return NULL;
    const hexcell& tcell = cell[targetIndex];
    if (tcell.HasArmy()) {
        army* target = tcell.get_army();
        if (target->get_owning_side() == iArmyGroup
            && revivable(target)
            && target->numTroops < target->origNumTroops
            && ValidSpellTargetArmy(tested, iArmyGroup, target, true,
                                    creature_spell))
            return target;
    } else {
        // Retail bug: the gateway counts as a wall for the whole siege,
        // even with the gate down or destroyed. Bodies there can never be
        // raised. Animate Dead and the Pit Lords have the same test.
        if (tcell.attributes & hexcell::IS_BLOCKED)
            return NULL;
        // A wide corpse appears in both hex lists. Its part number
        // selects the neighboring hex to check, regardless of facing.
        //
        //             +--------+--------+
        //             | part 0 | part 1 |
        //             +--------+--------+
        //     on part 0   hex      hex+1
        //     on part 1  hex-1      hex
        for (i32 i = tcell.iBodiesInHex - 1; i >= 0; i--) {
            i32 group = tcell.deadArmyGroup[i];
            i32 index = tcell.deadArmyIndex[i];
            army* corpse = &Armies[group][index];
            if (group != iArmyGroup || !revivable(corpse))
                continue;
            if (tcell.deadPartOfDouble[i] == 0) {
                if (cell[targetIndex + 1].HasArmy())
                    continue;
                if (cell[targetIndex + 1].attributes & hexcell::IS_BLOCKED)
                    continue;
            }
            if (tcell.deadPartOfDouble[i] == 1) {
                if (cell[targetIndex - 1].HasArmy())
                    continue;
                if (cell[targetIndex - 1].attributes & hexcell::IS_BLOCKED)
                    continue;
            }
            if (!ValidSpellTargetArmy(tested, iArmyGroup, corpse, true,
                                      creature_spell))
                continue;
            return corpse;
        }
    }
    return NULL;
}

// A Pit Lord raises Demons from a friendly corpse. This requires an
// empty hex and bypasses the normal spell resistance check.
//
// The Demons are a new stack. In the HD edition the side also needs a
// place no stack has taken, so a side with 20 stacks offers no target
// (the game would reuse the place of a dead summoned stack).
army* combatManager::find_demonic_resurrection_target(i32 iArmyGroup, i32 targetIndex)
{
    if (!ValidHex(targetIndex))
        return NULL;
    if (gHDOptions.active) {
        i32 slot;
        for (slot = 0; slot < MAX_COMBAT_ARMIES; slot++) {
            if (Armies[iArmyGroup][slot].armyType == eCreatureNone)
                break;
        }
        if (slot == MAX_COMBAT_ARMIES)
            return NULL;
    }
#if HOMM3_FIX_BUGS
    if (!has_army_slot(iArmyGroup))
        return NULL;
#endif
    // GEM: a side with no room for another stack raises no Demons.
    if (Era::engineRepairs() && numArmies[iArmyGroup] >= MAX_COMBAT_ARMIES)
        return NULL;
    const hexcell& tcell = cell[targetIndex];
    if ((tcell.attributes & hexcell::IS_BLOCKED) || tcell.HasArmy())
        return NULL;
    for (i32 i = tcell.iBodiesInHex - 1; i >= 0; i--) {
        i32 deadSide = tcell.deadArmyGroup[i];
        i32 deadSlot = tcell.deadArmyIndex[i];
        if (deadSide != iArmyGroup
            || !Armies[deadSide][deadSlot].Is(creatureAlive))
            continue;
        if (tcell.deadPartOfDouble[i] == 0) {
            if (cell[targetIndex + 1].HasArmy())
                continue;
            if (cell[targetIndex + 1].attributes & hexcell::IS_BLOCKED)
                continue;
        }
        if (tcell.deadPartOfDouble[i] == 1) {
            if (cell[targetIndex - 1].HasArmy())
                continue;
            if (cell[targetIndex - 1].attributes & hexcell::IS_BLOCKED)
                continue;
        }
        return &Armies[deadSide][deadSlot];
    }
    return NULL;
}

army* combatManager::find_animate_dead_target(i32 iArmyGroup, i32 targetIndex)
{
    if (!ValidHex(targetIndex))
        return NULL;
    const hexcell& tcell = cell[targetIndex];
    army* target = NULL;
    if (tcell.HasArmy()) {
        target = tcell.get_army();
        if (target->get_owning_side() == iArmyGroup
            && target->Is(creatureUndead)
            && target->numTroops < target->origNumTroops
            && ValidSpellTargetArmy(eSpellAnimateDead, iArmyGroup, target,
                                    true, eCasterHero))
            return target;
    } else {
        if (tcell.attributes & hexcell::IS_BLOCKED)
            return NULL;
        for (i32 i = tcell.iBodiesInHex - 1; i >= 0; i--) {
            i32 group = tcell.deadArmyGroup[i];
            i32 index = tcell.deadArmyIndex[i];
            target = &Armies[group][index];
            if (group != iArmyGroup)
                continue;
            if (!target->Is(creatureUndead))
                continue;
            if (tcell.deadPartOfDouble[i] == 0) {
                if (cell[targetIndex + 1].HasArmy())
                    continue;
                if (cell[targetIndex + 1].attributes & hexcell::IS_BLOCKED)
                    continue;
            }
            if (tcell.deadPartOfDouble[i] == 1) {
                if (cell[targetIndex - 1].HasArmy())
                    continue;
                if (cell[targetIndex - 1].attributes & hexcell::IS_BLOCKED)
                    continue;
            }
            if (!ValidSpellTargetArmy(eSpellAnimateDead, iArmyGroup, target,
                                      true, eCasterHero))
                continue;
            return target;
        }
    }
    return NULL;
}

// The first Chain Lightning target must be an enemy.
bool combatManager::HasValidSpellTarget(SpellID spellId, TSkillMastery mastery,
                                        i32 casting_side,
                                        bool first_target,
                                        TSpellCasterType creature_spell)
{
    for (i32 i = 0; i < COMBAT_GRID_CELLS; i++) {
        if (InInvisibleColumn(i))
            continue;
        if (spellId == eSpellChainLightning && cell[i].HasArmy()
            && cell[i].get_army()->get_owning_side() == casting_side)
            continue;
        if (ValidSpellTarget(spellId, mastery, i, casting_side,
                             first_target, creature_spell))
            return true;
    }
    return false;
}

// Measure positions on the two diagonal axes. The difference between
// the two coordinates gives the grid row.
//
// Steps to the six neighbors of H, as (x, y). get_distance takes the
// larger of the two when they have the same sign, else their sum.
//
//            NW 0,-1      NE +1,0
//      W -1,-1       H       E +1,+1
//            SW -1,0      SE 0,+1
tagPOINT combatManager::hex_to_point(i32 hex)
{
    i32 col = GridX(hex);
    i32 row = GridY(hex);
    tagPOINT result;
    result.x = col - (row + 1) / 2;
    result.y = col + row / 2;
    return result;
}

i32 combatManager::point_to_hex(tagPOINT point)
{
    i32 x = (point.x + point.y + 1) / 2;
    i32 y = point.y - point.x;
    if (x <= 0 || x >= COMBAT_GRID_LAST_COLUMN)
        return INVALID_HEX_INDEX;
    if (y < 0 || y >= COMBAT_GRID_ROW_COUNT)
        return INVALID_HEX_INDEX;
    return GetHexIndex(x, y);
}

i32 combatManager::get_distance(tagPOINT start, tagPOINT stop)
{
    i32 dx = stop.x - start.x;
    i32 dy = stop.y - start.y;
    if ((dx < 0) == (dy < 0))
        return max(abs(dx), abs(dy));
    return abs(dx) + abs(dy);
}

// Sweep the square on the two diagonal axes. The distance test cuts off
// its opposite corners to leave the hexagonal area of the spell.
void combatManager::mark_area_effect(i32 target_hex, i32 radius,
                                     bool include_center,
                                     std::vector<i32>& result)
{
    // Distance from the selected hex. The radius-two footprint
    // covers 19 hexes. Frost Ring uses only the six marked 1.
    //
    //           2 2 2
    //          2 1 1 2
    //         2 1 0 1 2
    //          2 1 1 2
    //           2 2 2
    i32 hex;
    tagPOINT center = hex_to_point(target_hex);
    tagPOINT point;
    for (point.x = center.x - radius; point.x <= center.x + radius; point.x++) {
        for (point.y = center.y - radius; point.y <= center.y + radius;
             point.y++) {
            if (get_distance(point, center) <= radius) {
                hex = point_to_hex(point);
                if (ValidHex(hex)
                    && (include_center || hex != target_hex))
                    result.push_back(hex);
            }
        }
    }
}

// Berserk always includes the center. Advanced adds one ring and Expert
// adds a second.
void combatManager::mark_berserk_area_effect(i32 target_hex, TSkillMastery mastery,
                                             std::vector<i32>& result)
{
    static const i32 radius[kNumMasteries + 1] = { 0, 0, 1, 2 };
    const i32 reach = max(0, min(2, Era::spellExtent(Era::SpellNumberRadius, Heroes[currControl], eSpellBerserk,
        radius[mastery], radius[mastery], 0, mastery, giNextAction == COMBAT_ACTION_CAST_SPELL)));
    i32 hex;
    tagPOINT center = hex_to_point(target_hex);
    tagPOINT point;
    for (point.x = center.x - reach;
         point.x <= center.x + reach; point.x++) {
        for (point.y = center.y - reach;
             point.y <= center.y + reach; point.y++) {
            if (get_distance(point, center) <= reach) {
                hex = point_to_hex(point);
                if (ValidHex(hex))
                    result.push_back(hex);
            }
        }
    }
}

// Fire Wall starts on the selected hex and grows up the battlefield.
void combatManager::mark_wall_area_effect(i32 target_hex,
                                          TSkillMastery mastery,
                                          std::vector<i32>& result)
{
    i32 rows = mastery < eMasteryAdvanced ? 2 : 3;
    for (i32 i = SPELL_WALL_BASE_ROW; i < rows; i++) {
        i32 hex = GetSpellWallHex(target_hex, i, currControl);
        result.push_back(hex);
    }
}

// A wide stack can occupy two affected hexes. Record it only once.
void combatManager::mark_area_effect(i32 target_hex, i32 radius,
                                         bool include_center,
                                         army_array& result)
{
    std::vector<i32> hex_list;
    mark_area_effect(target_hex, radius, include_center, hex_list);
    ClearEffects();
    i32 i = hex_list.size();
    while (i-- > 0) {
        if (!ValidHex(hex_list[i]))
            continue;
        army* target = cell[hex_list[i]].get_army();
        if (target != NULL) {
            if (target->Is(creatureDead))
                continue;
            if (!ArmyEffected[target->group][target->index]) {
                ArmyEffected[target->group][target->index] = true;
                result.push_back(target);
            }
        }
    }
}

void combatManager::mark_berserk_area_effect(i32 target_hex,
                                             TSkillMastery mastery,
                                             army_array& result)
{
    std::vector<i32> hex_list;
    mark_berserk_area_effect(target_hex, mastery, hex_list);
    ClearEffects();
    i32 i = hex_list.size();
    while (i-- > 0) {
        if (!ValidHex(hex_list[i]))
            continue;
        army* target = cell[hex_list[i]].get_army();
        if (target != NULL) {
            if (target->Is(creatureDead))
                continue;
            if (!ArmyEffected[target->group][target->index]) {
                ArmyEffected[target->group][target->index] = true;
                result.push_back(target);
            }
        }
    }
}

void combatManager::mark_area_effect(SpellID spell, i32 target_hex,
                                     TSkillMastery mastery, army_array& result)
{
    if (spell == eSpellBerserk) {
        mark_berserk_area_effect(target_hex, mastery, result);
        return;
    }
    i32 radius = spell == eSpellFireblast ? 2 : 1;
    bool includeCenter = spell != eSpellFrostRing;
    mark_area_effect(target_hex, radius, includeCenter, result);
}

// Each stack rolls resistance separately. Remove misses from the
// animation. With one victim the message names it and gives its damage.
// With several, show the damage before target modifiers and count all
// casualties.
void combatManager::AreaEffect(i32 targetCell, SpellID iSpellType,
                               TSkillMastery mastery, i32 power)
{
    SpellEffect(akSpellTraits[iSpellType].m_effect, targetCell,
        DEFAULT_FRAME_DELAY, false);
    army_array targets;
    i32 damage;
    mark_area_effect(iSpellType, targetCell, mastery, targets);
    i32 deaths = 0;
    i32 i;
    // Retail bug: a Faerie Dragon's Fireball also gets the Sorcery and the
    // artifacts of the hero on its side. So does its Chain Lightning, but
    // not its spells that hit a single stack.
    hero* casting_hero = Heroes[currControl];
    army* target;
    army* victim = NULL;
    bool multiple_targets = false;
    i = targets.size();
    while (i--) {
        target = targets[i];
        if (!SpellCastWorks(iSpellType, currControl, target, false, eCasterHero)) {
            ArmyEffected[target->group][target->index] = false;
        } else {
            damage = ComputeSpellDamage(iSpellType, power, mastery,
                                        casting_hero, target->get_controller(),
                                        target, SilentDamage);
            deaths += target->Damage(damage);
            if (!victim)
                victim = target;
            else
                multiple_targets = true;
        }
    }
    if (victim) {
        if (multiple_targets) {
            damage = ComputeSpellDamage(iSpellType, power, mastery,
                                        casting_hero, NULL, NULL, SilentDamage);
            damage_message(akSpellTraits[iSpellType].m_name, 1, damage, NULL,
                           deaths);
        } else {
            damage_message(akSpellTraits[iSpellType].m_name, 1, damage, victim,
                           deaths);
        }
        PowEffect(eSpellEffectNone, 1);
        checkRebirth();
    }
}

// Armageddon tests both armies and tiles the fire animation across the
// battlefield. The tile count covers all 600 screen rows. Drawing stops
// above the controls at y=556.
void combatManager::Armageddon(i32 level, i32 power)
{
    TBattleView field;
    const TSpellTraits& spell_traits = akSpellTraits[eSpellFirestorm];
    bool bDamageDone;
    i32 side;
    i32 i;
    i32 damage;
    ClearEffects();
    bDamageDone = false;

    for (side = 0; side < NUM_SIDES; side++) {
        for (i = 0; i < numArmies[side]; i++) {
            army* currentArmy = &Armies[side][i];
            if (SpellCastWorks(eSpellFirestorm, currControl,
                               currentArmy, false, eCasterHero)) {
                damage = ComputeSpellDamage(
                    eSpellFirestorm, power, level, Heroes[currControl],
                    currentArmy->get_controller(), currentArmy, SilentDamage);
                currentArmy->Damage(damage);
                ArmyEffected[side][i] = true;
                bDamageDone = true;
            }
        }
    }

    if (!IsQuickCombat()) {
        LoadSpellEffect(spell_traits.m_effect);
        i32 iMaxFrames = gCurLoadedSpellIcon
            ? gCurLoadedSpellIcon->GetNumFrames() : 0;

        // Keep drawing until the last fire, wince or death frame.
        for (side = 0; side < NUM_SIDES; side++) {
            for (i = 0; i < numArmies[side]; i++) {
                army* currentArmy = &Armies[side][i];
                if (ArmyEffected[side][i]) {
                    if (currentArmy->numTroops <= 0) {
                        if (currentArmy->stdIcon->GetNumFrames(cs_death)
                            > iMaxFrames)
                            iMaxFrames =
                                currentArmy->stdIcon->GetNumFrames(cs_death);
                        currentArmy->currFrameType = cs_death;
                        currentArmy->play_sample(army::DIE_SAMPLE);
                    } else {
                        if (currentArmy->stdIcon->GetNumFrames(cs_wince)
                            > iMaxFrames)
                            iMaxFrames =
                                currentArmy->stdIcon->GetNumFrames(cs_wince);
                        currentArmy->currFrameType = cs_wince;
                        currentArmy->play_sample(army::WINCE_SAMPLE);
                    }
                    currentArmy->currFrameIndex = 0;
                }
            }
        }

        const i32 twidth = gCurLoadedSpellIcon->GetWidth();
        const i32 theight = gCurLoadedSpellIcon->GetHeight();
        const i32 xtiles = (twidth + LAYOUT_WIDTH - 1) / twidth;
        const i32 ytiles = (theight + LAYOUT_HEIGHT - 1) / theight;
        for (i32 frame = 0; frame < iMaxFrames; frame++) {
            for (side = 0; side < NUM_SIDES; side++) {
                for (i = 0; i < numArmies[side]; i++) {
                    army* currentArmy = &Armies[side][i];
                    if (ArmyEffected[side][i]) {
                        // A dead stack holds its last frame.
                        if (currentArmy->currFrameIndex
                            < currentArmy->stdIcon->GetNumFrames(
                                  currentArmy->currFrameType) - 1) {
                            currentArmy->currFrameIndex++;
                        } else if (currentArmy->currFrameType == cs_wince) {
                            currentArmy->currFrameType = cs_wait;
                            currentArmy->currFrameIndex = 0;
                        }
                    }
                }
            }
            DrawFrame(false, false, false, DEFAULT_FRAME_DELAY, true, true);
            if (gCurLoadedSpellIcon && frame < gCurLoadedSpellIcon->GetNumFrames()) {
                for (i32 ty = 0; ty < ytiles; ty++) {
                    const i32 dy = ty * theight;
                    const i32 sh = theight <= COMBAT_AREA_HEIGHT - dy
                        ? theight : COMBAT_AREA_HEIGHT - dy;
                    for (i32 tx = 0; tx < xtiles; tx++) {
                        const i32 dx = tx * twidth;
                        const i32 sw = twidth <= LAYOUT_WIDTH - dx
                            ? twidth : LAYOUT_WIDTH - dx;
                        gCurLoadedSpellIcon->DrawSpellEffect(
                            0, frame, 0, 0, sw, sh,
                            &field, dx, dy, false, false);
                    }
                }
            }
            UpdateCombatArea();
            redraw_check::buffer("Armageddon", false);
        }
    }

    for (side = 0; side < NUM_SIDES; side++) {
        for (i = 0; i < numArmies[side]; i++)
            Armies[side][i].bShowPowEffect = false;
    }

    memset(bCreatureVanish, 0, sizeof(bCreatureVanish));
    bSomeCreaturesVanish = false;
    bool deaths = false;
    for (side = 0; side < NUM_SIDES; side++) {
        for (i = 0; i < numArmies[side]; i++) {
            army* currentArmy = &Armies[side][i];
            if (ArmyEffected[side][i] && currentArmy->numTroops == 0) {
                currentArmy->ProcessDeath(0);
                // Remove the destroyed machine from the hero's equipment.
                if (currentArmy->Is(creatureSiegeWeapon) && Heroes[side] && Era::deployedMachine(*currentArmy))
                    Heroes[side]->DestroySiegeWeaponArtifact(
                        currentArmy->armyType);
                deaths = true;
            }
        }
    }
    if (deaths)
        DrawFrame();
    if (bSomeCreaturesVanish)
        MakeCreaturesVanish();
    if (bDamageDone
        && !IsQuickCombat()) {
        // Retail bug: the damage in the log leaves out the hero's Sorcery
        // and the Orb of Tempestuous Fire. The real damage above includes
        // them.
        // "game bug fixes extended.dll" (0x5A5522) names the damage of this hero, with
        // Sorcery, orbs and the speciality.
        sprintf(gText, (*GameText)[GENERAL_TEXT_COMBAT_ARMAGEDDON_DAMAGE_FORMAT],
                ComputeSpellDamage(eSpellFirestorm, power, level,
                                   Era::plugins() ? Heroes[currControl] : NULL, NULL, NULL, SilentDamage));
        mainWindow->combat_message(gText, true, false);
    }
    checkRebirth();
}

// Turn toward the destination. Angles start on the downward y axis.
// Distortion is measured in hundredths of a radian.
void combatManager::ResetBoltAngle(SBolt* psBolt)
{
    i32 dx;
    i32 dy;
    i32 thickness;
    i32 span;
    i32 remaining;
    i32 toX;
    i32 toY;
    float wobble;
    float scaled;

    if (psBolt->m_nearDestination)
        return;

    dx = abs(psBolt->m_destX - psBolt->m_pixelX);
    dy = abs(psBolt->m_destY - psBolt->m_pixelY);
    remaining = static_cast<i32>(sqrt(static_cast<double>(dx * dx + dy * dy)));
    if (remaining > psBolt->m_totalLength) {
        psBolt->m_progress = 0;
    } else {
        psBolt->m_progress =
            (static_cast<float>(psBolt->m_totalLength - remaining)) /
            (static_cast<float>(psBolt->m_totalLength));
    }

    if (psBolt->m_startThickness != psBolt->m_endThickness) {
        // Bias the span by one so that even a one-pixel taper survives
        // truncation.
        span = psBolt->m_endThickness - psBolt->m_startThickness;
        if (span > 0)
            span++;
        else
            span--;
        thickness = psBolt->m_startThickness
            + static_cast<i32>(span * psBolt->m_progress);
        if (thickness < 1)
            thickness = 1;
        psBolt->m_thickness = thickness;
    }

    psBolt->m_spanFirst = -(psBolt->m_thickness >> 1);
    psBolt->m_spanLast = psBolt->m_spanFirst + psBolt->m_thickness - 1;

    toX = psBolt->m_destX - psBolt->m_pixelX;
    toY = psBolt->m_destY - psBolt->m_pixelY;
    psBolt->m_angle = atan2(static_cast<double>(toX), static_cast<double>(toY));
    // Retail bug: integer division. The limits are hundredths of a radian
    // and every caller's sum is below 200, so the average is always 0.
    wobble = (psBolt->m_angleDistortMin + psBolt->m_angleDistortMax) / 200;
    wobble = wobble * ((2.5 - psBolt->m_progress) / 2.0);
    psBolt->m_distortedAngle = wobble + psBolt->m_angle;

    if (psBolt->m_angleDistortMin == 0 && psBolt->m_angleDistortMax == 0)
        return;

    // Normally the last segment and a half go straight to the target.
    if (remaining > psBolt->m_segmentLength * 1.5 || psBolt->m_distortAlways) {
        if (psBolt->m_angleDistortMin == psBolt->m_angleDistortMax)
            scaled = psBolt->m_angleDistortMin / 100.0f;
        else
            scaled = DisplayRandom(psBolt->m_angleDistortMin,
                                   psBolt->m_angleDistortMax) / 100.0f;
        scaled = scaled * ((2.0f - psBolt->m_progress) / 1.5);
        psBolt->m_angle = scaled + psBolt->m_angle;
    }
}

u8 g_boltGreenSpanColors[5][3] = {
    { 0x98, 0xbc, 0x18 }, { 0x7c, 0xd8, 0x7c }, { 0x24, 0xb4, 0x24 },
    { 0x0c, 0x84, 0x0c }, { 0x00, 0x60, 0x00 }
};

u8 g_boltWhiteSpanColors[5][3] = {
    { 0xc0, 0xc0, 0xc0 }, { 0xd0, 0xd0, 0xd0 }, { 0xe0, 0xe0, 0xe0 },
    { 0xf0, 0xf0, 0xf0 }, { 0xff, 0xff, 0xff }
};

u8 g_boltSpectrumColors[15][3] = {
    { 0xb4, 0x24, 0x24 }, { 0xbc, 0x38, 0x38 }, { 0xe0, 0x84, 0x2c },
    { 0xec, 0xb8, 0x60 }, { 0xf4, 0xd0, 0x7c }, { 0xf0, 0xdc, 0x6c },
    { 0xe8, 0xcc, 0x34 }, { 0xe0, 0xc4, 0x00 }, { 0xa4, 0xd0, 0x00 },
    { 0x68, 0xb0, 0x5c }, { 0x70, 0xb0, 0xbc }, { 0x40, 0x4c, 0xb4 },
    { 0x20, 0x30, 0x98 }, { 0x70, 0x44, 0x94 }, { 0x5c, 0x30, 0x80 }
};

// A bolt colour as a 16-bit pixel. With 32-bit screen pixels it is
// RGB565 whatever the display is, and widened where it is drawn, so
// bolts keep their 16-bit colours.
static u16 BoltColor(i32 r, i32 g, i32 b)
{
    if (TrueColorScreen()) {
        const i32 full = kPixel32ChannelMask;
        return static_cast<u16>(((r * i32(RED_MASK_565) / full) & RED_MASK_565)
            | ((g * i32(GREEN_MASK_565) / full) & GREEN_MASK_565)
            | ((b * i32(BLUE_MASK_565) / full) & BLUE_MASK_565));
    }
    return static_cast<u16>(RGBto16(r, g, b));
}

// A bolt pixel of the battlefield view, widened for 32-bit pixels.
static void PutBoltPixel(Bitmap16Bit& field, i32 x, i32 y, u16 color)
{
    if (TrueColorScreen())
        *field.GetMap32(x, y) = Pixel32FromRGB565(color);
    else
        *field.GetMap(x, y) = color;
}

// Advance the pen along the bolt. Draw one span at each new pixel.
// Within 15 pixels of the target, track the smallest Manhattan distance.
// Stop within two pixels or when that distance rises by more than one.
void combatManager::DrawBolt(SBolt* psBolt, i32 iDrawLength)
{
    // The pixels are written on the battlefield, which InCombatArea
    // keeps them inside.
    TBattleView field;
    i32 k;
    i32 i;
    i32 x;
    i32 y;
    i32 iLastX;
    i32 iLastY;
    i32 remaining;
    i32 fromEdge;
    i32 spanFirst;
    i32 spanLast;

    iLastX = static_cast<i32>(psBolt->m_x);
    iLastY = static_cast<i32>(psBolt->m_y);
    spanFirst = psBolt->m_spanFirst;
    spanLast = psBolt->m_spanLast;
    // Preserve the thickness roll so later random draws stay in sequence.
    DisplayRandom(7, 12);

    for (i = 0; i < iDrawLength; i++) {
        psBolt->m_x += sin(psBolt->m_angle);
        psBolt->m_y += cos(psBolt->m_angle);
        psBolt->m_pixelX = static_cast<i32>(psBolt->m_x);
        psBolt->m_pixelY = static_cast<i32>(psBolt->m_y);
        if (psBolt->m_pixelX < 0) {
            psBolt->m_pixelX = 0;
            psBolt->m_x = 0;
        }
        if (psBolt->m_pixelX > LAYOUT_WIDTH - 1) {
            psBolt->m_pixelX = LAYOUT_WIDTH - 1;
            psBolt->m_x = LAYOUT_WIDTH - 1;
        }
        if (psBolt->m_pixelY < 0) {
            psBolt->m_pixelY = 0;
            psBolt->m_y = 0;
        }
        if (psBolt->m_pixelY > COMBAT_AREA_HEIGHT - 1) {
            psBolt->m_pixelY = COMBAT_AREA_HEIGHT - 1;
            psBolt->m_y = COMBAT_AREA_HEIGHT - 1;
        }

        x = psBolt->m_pixelX;
        y = psBolt->m_pixelY;
        if (psBolt->m_pixelX == iLastX) {
            if (psBolt->m_pixelY == iLastY)
                continue;
        }
        iLastX = psBolt->m_pixelX;
        iLastY = psBolt->m_pixelY;
        // Span offset k runs down for a shallow bolt and right otherwise.
        //
        //     nine pixels     -4 -3 -2 -1  0  1  2  3  4
        //     white or green   0  1  2  3  4  3  2  1  0   palette row
        //
        //     spectrum         0  1  2 ... 7 ... 12 13 14   across 15 pixels
        //     reversed        14 13 12 ... 7 ...  2  1  0
        for (k = spanFirst; k <= spanLast; k++) {
            if (psBolt->m_shallow)
                y = psBolt->m_pixelY + k;
            else
                x = psBolt->m_pixelX + k;
            if (!InCombatArea(x, y))
                continue;
            if (k < 0)
                fromEdge = -(spanFirst - k);
            else
                fromEdge = spanLast - k;

            switch (psBolt->m_color) {
            case BOLT_COLOR_WHITE: {
                u8* rgb = g_boltWhiteSpanColors[fromEdge];
                PutBoltPixel(field, x, y, BoltColor(rgb[0], rgb[1], rgb[2]));
                break;
            }
            case BOLT_COLOR_GREEN: {
                u8* rgb = g_boltGreenSpanColors[fromEdge];
                PutBoltPixel(field, x, y, BoltColor(rgb[0], rgb[1], rgb[2]));
                break;
            }
            case BOLT_COLOR_SPECTRUM: {
                u8* rgb = g_boltSpectrumColors[k - spanFirst];
                PutBoltPixel(field, x, y, BoltColor(rgb[0], rgb[1], rgb[2]));
                break;
            }
            case BOLT_COLOR_SPECTRUM_REVERSED: {
                u8* rgb = g_boltSpectrumColors[14 - (k - spanFirst)];
                PutBoltPixel(field, x, y, BoltColor(rgb[0], rgb[1], rgb[2]));
                break;
            }
            case BOLT_COLOR_CHAIN_LIGHTNING: {
                u16 color;
                if (fromEdge == 0)
                    color = BoltColor(255, 255, 255);
                else if (fromEdge == 1)
                    color = BoltColor(240, 240, 255);
                else if (fromEdge == 2)
                    color = BoltColor(224, 224, 255);
                else if (fromEdge == 3)
                    color = BoltColor(216, 216, 255);
                else if (fromEdge == 4)
                    color = BoltColor(200, 200, 255);
                else
                    color = BoltColor(192, 192, 255);
                PutBoltPixel(field, x, y, color);
                break;
            }
            default:
                // Other colors are already packed as 16-bit pixels.
                PutBoltPixel(field, x, y, static_cast<u16>(psBolt->m_color));
                break;
            }
        }

        remaining = abs(psBolt->m_destX - psBolt->m_pixelX)
            + abs(psBolt->m_destY - psBolt->m_pixelY);
        if (psBolt->m_nearDestination) {
            if (remaining > psBolt->m_closestDistance + 1 || remaining <= 2) {
                psBolt->m_atDestination = 1;
                return;
            } else if (remaining < psBolt->m_closestDistance) {
                psBolt->m_closestDistance = remaining;
            }
        } else if (remaining < 15) {
            psBolt->m_nearDestination = 1;
            psBolt->m_closestDistance = remaining;
        }
    }
}

// Clamp both ends to the battlefield. Normally the longer axis sets
// the direction of the stroke. A spectrum bolt runs across the screen
// if it enters from a side edge, down the screen otherwise.
void combatManager::AddBolt(SBolt* psBolt, i32 iSourceX, i32 iSourceY,
                            i32 iDestX, i32 iDestY, i32 iSplitFrequency,
                            i32 iStartThickness, i32 iEndThickness,
                            i32 iColor, i32 iAngleDistortMin,
                            i32 iAngleDistortMax, i32 iSegmentLength,
                            i32 bDistortAlways)
{
    if (iSourceX < 0)
        iSourceX = 0;
    if (iSourceX > LAYOUT_WIDTH - 1)
        iSourceX = LAYOUT_WIDTH - 1;
    if (iSourceY < 0)
        iSourceY = 0;
    if (iSourceY > COMBAT_AREA_HEIGHT - 1)
        iSourceY = COMBAT_AREA_HEIGHT - 1;
    if (iDestX < 0)
        iDestX = 0;
    if (iDestX > LAYOUT_WIDTH - 1)
        iDestX = LAYOUT_WIDTH - 1;
    if (iDestY < 0)
        iDestY = 0;
    if (iDestY > COMBAT_AREA_HEIGHT - 1)
        iDestY = COMBAT_AREA_HEIGHT - 1;

    psBolt->m_sourceX = iSourceX;
    psBolt->m_sourceY = iSourceY;
    psBolt->m_destX = iDestX;
    psBolt->m_destY = iDestY;
    psBolt->m_splitFrequency = iSplitFrequency;
    psBolt->m_thickness = iStartThickness;
    psBolt->m_startThickness = iStartThickness;
    psBolt->m_endThickness = iEndThickness;
    psBolt->m_color = iColor;
    psBolt->m_angleDistortMin = iAngleDistortMin;
    psBolt->m_angleDistortMax = iAngleDistortMax;
    psBolt->m_segmentLength = iSegmentLength;
    psBolt->m_x = static_cast<float>(iSourceX);
    psBolt->m_y = static_cast<float>(iSourceY);
    psBolt->m_pixelX = iSourceX;
    psBolt->m_pixelY = iSourceY;
    psBolt->m_atDestination = 0;
    psBolt->m_nearDestination = 0;
    psBolt->m_startX = iSourceX;
    psBolt->m_startY = iSourceY;
    psBolt->m_progress = 0;
    psBolt->m_distortAlways = bDistortAlways;

    if (iColor == BOLT_COLOR_SPECTRUM || iColor == BOLT_COLOR_SPECTRUM_REVERSED) {
        if (iSourceX <= 0 || iSourceX >= LAYOUT_WIDTH - 1)
            psBolt->m_shallow = 1;
        else
            psBolt->m_shallow = 0;
    } else {
        psBolt->m_shallow = abs(iDestX - iSourceX) > abs(iDestY - iSourceY);
    }

    i32 dx = abs(iDestX - iSourceX);
    i32 dy = abs(iDestY - iSourceY);
    psBolt->m_totalLength = static_cast<i32>(
        sqrt(static_cast<double>(dx * dx + dy * dy)));
    ResetBoltAngle(psBolt);
}

// Draw one segment of every active bolt and present their combined
// rectangle. New branches start moving on the next step. At most 25
// bolts share this animation.
void combatManager::DoBolt(i32 bHandleResets, i32 iSourceX, i32 iSourceY,
                           i32 iDestX, i32 iDestY, i32 iSplitFrequency,
                           i32 iMaxSplitLength, i32 iStartThickness,
                           i32 iEndThickness, i32 iColor,
                           i32 iAngleDistortMin, i32 iAngleDistortMax,
                           i32 iSegmentLength, i32 iDrawsPerSegment,
                           i32 bDistortAlways, i32 iDelay, i32 bFlashLighten)
{
    const i32 maxBolts = 25;
    SBolt* bolts;
    i32 i;
    i32 j;
    i32 iStepLength;
    i32 bComplete;
    i32 iDrawsPerSeg;
    i32 updTLX;
    i32 updTLY;
    i32 updBRX;
    i32 iUpdBRY;
    i32 iHalfThickness;
    i32 iMaxBolt;
    i32 iAbsDist;
    i32 iSplitChanceTimes100;
    i32 iMaxBoltForThisCycle;
    u32 iDelayTil;
    i32 iForkDist;
    float angle;
    float offset;
    i32 splitX;
    i32 splitY;
    i32 iDrawLength;
    i32 splitThickness;
    army* currentArmy;
    i32 frames;
    i32 frameDelay;

    if (IsQuickCombat())
        return;

    if (bHandleResets)
        gpMouseManager->HidePointer();

    iStepLength = iSegmentLength;
    bComplete = 0;
    // The step covers the whole segment, so each positive length
    // produces one draw. The caller's iDrawsPerSegment is ignored.
    iDrawsPerSeg = (iSegmentLength - 1) / iStepLength + 1;
    iSplitChanceTimes100 = iSplitFrequency * 100 / iSegmentLength;

    // Mirror the deflection on a leftward flight, then order the limits.
    if (iSourceX > iDestX) {
        iAngleDistortMin = -iAngleDistortMin;
        iAngleDistortMax = -iAngleDistortMax;
    }
    if (iAngleDistortMin > iAngleDistortMax) {
        i = iAngleDistortMax;
        iAngleDistortMax = iAngleDistortMin;
        iAngleDistortMin = i;
    }

    bolts = new SBolt[maxBolts];
    iHalfThickness = max(iStartThickness, iEndThickness) >> 1;

    AddBolt(bolts, iSourceX, iSourceY, iDestX, iDestY, iSplitFrequency,
            iStartThickness, iEndThickness, iColor, iAngleDistortMin,
            iAngleDistortMax, iSegmentLength, bDistortAlways);

    iDelay = static_cast<i32>(
        static_cast<float>(iDelay)
        * combatManager::CombatSpeedMod[gConfig.iCombatSpeed]);
    iDelayTil = GameTime::Get() + iDelay;
    iMaxBolt = 1;

    while (!bComplete) {
        for (j = 0; j < iDrawsPerSeg; j++) {
            bComplete = 1;
            updTLX = updTLY = 9999;
            updBRX = iUpdBRY = -1;

            // DrawBolt moves the pen. Include both ends of each segment
            // in the area to refresh.
            for (i = 0; i < iMaxBolt; i++) {
                if (!bolts[i].m_atDestination) {
                    if (bolts[i].m_pixelX > updBRX)
                        updBRX = bolts[i].m_pixelX;
                    if (bolts[i].m_pixelX < updTLX)
                        updTLX = bolts[i].m_pixelX;
                    if (bolts[i].m_pixelY > iUpdBRY)
                        iUpdBRY = bolts[i].m_pixelY;
                    if (bolts[i].m_pixelY < updTLY)
                        updTLY = bolts[i].m_pixelY;
                    DrawBolt(&bolts[i], iStepLength);
                    if (bolts[i].m_pixelX > updBRX)
                        updBRX = bolts[i].m_pixelX;
                    if (bolts[i].m_pixelX < updTLX)
                        updTLX = bolts[i].m_pixelX;
                    if (bolts[i].m_pixelY > iUpdBRY)
                        iUpdBRY = bolts[i].m_pixelY;
                    if (bolts[i].m_pixelY < updTLY)
                        updTLY = bolts[i].m_pixelY;
                }
            }

            updBRX += iHalfThickness;
            updTLX -= iHalfThickness;
            iUpdBRY += iHalfThickness;
            updTLY -= iHalfThickness;
            if (updTLX < 0)
                updTLX = 0;
            if (updTLY < 0)
                updTLY = 0;
            if (updBRX > LAYOUT_WIDTH - 1)
                updBRX = LAYOUT_WIDTH - 1;
            if (iUpdBRY > COMBAT_AREA_HEIGHT - 1)
                iUpdBRY = COMBAT_AREA_HEIGHT - 1;

            GameTime::DelayTil(iDelayTil);
            iDelayTil = GameTime::NextFrameTime(iDelayTil, iDelay);
            UpdateBattle(updTLX, updTLY,
                updBRX - updTLX + 1, iUpdBRY - updTLY + 1);
            redraw_check::buffer("DoBolt", true);

            for (i = 0; i < iMaxBolt; i++)
                if (!bolts[i].m_atDestination)
                    bComplete = 0;
            if (bComplete)
                goto done;

            if (iSplitFrequency) {
                iMaxBoltForThisCycle = iMaxBolt;
                for (i = 0; i < iMaxBoltForThisCycle; i++) {
                    if (bolts[i].m_atDestination)
                        continue;
                    iAbsDist = abs(bolts[i].m_destX - bolts[i].m_pixelX)
                        + abs(bolts[i].m_destY - bolts[i].m_pixelY);
                    if (iMaxBolt >= maxBolts || iAbsDist <= iSegmentLength * 2
                        || DisplayRandom(0, iSplitChanceTimes100) >= 100)
                        continue;

                    // Space out forks from the same bolt. A start
                    // point on the left screen edge skips this test.
                    if (bolts[i].m_startX != 0) {
                        iForkDist = abs(bolts[i].m_startX
                                        - bolts[i].m_pixelX)
                            + abs(bolts[i].m_startY
                                  - bolts[i].m_pixelY);
                        if (iForkDist < iSplitFrequency * 0.75)
                            continue;
                    }
                    bolts[i].m_startX = bolts[i].m_pixelX;
                    bolts[i].m_startY = bolts[i].m_pixelY;
                    // Angles start at +y, clockwise on screen for
                    // negative angles. A fork offsets the heading
                    // by 0.5 to 0.8 radians in either direction.
                    //
                    //               o------> +x
                    //              /|\    positive toward +x
                    //             - | +
                    //               v +y
                    offset = static_cast<float>(DisplayRandom(50, 80))
                        / 100.0f;
                    if (DisplayRandom(0, 1))
                        offset = -offset;
                    angle = bolts[i].m_distortedAngle;
                    angle += offset;
                    iDrawLength = DisplayRandom(iMaxSplitLength >> 1,
                                                iMaxSplitLength);
                    if (iDrawLength > (iAbsDist >> 1))
                        iDrawLength = iAbsDist >> 1;
                    splitX = static_cast<i32>(
                        bolts[i].m_pixelX
                        + iDrawLength
                            * sin(static_cast<double>(angle)));
                    splitY = static_cast<i32>(
                        bolts[i].m_pixelY
                        + iDrawLength
                            * cos(static_cast<double>(angle)));
                    if (bolts[i].m_endThickness
                        < bolts[i].m_startThickness)
                        splitThickness = bolts[i].m_thickness - 1;
                    else
                        splitThickness = bolts[i].m_thickness;
                    AddBolt(&bolts[iMaxBolt], bolts[i].m_pixelX,
                            bolts[i].m_pixelY, splitX, splitY,
                            iSplitFrequency, splitThickness, 1,
                            iColor,
                            static_cast<i32>(
                                -20 + iAngleDistortMin * 0.66),
                            static_cast<i32>(
                                20 + iAngleDistortMax * 0.66),
                            iSegmentLength,
                            bolts[i].m_distortAlways);
                    iMaxBolt++;
                }
            }
        }

        for (i = 0; i < iMaxBolt; i++)
            if (!bolts[i].m_atDestination)
                ResetBoltAngle(&bolts[i]);
    }

done:
    delete [] bolts;

    if (bHandleResets) {
        DrawFrame();
        // Finish the caster's attack before restoring the pointer.
        currentArmy = get_current_army();
        if (currentArmy->sMonFrameInfo.iAttackFrames) {
            frames = currentArmy->stdIcon->GetNumFrames(currentArmy->currFrameType);
            frameDelay = currentArmy->sMonFrameInfo.iAttackStartCycleTime / frames;
            for (; currentArmy->currFrameIndex < frames;
                 currentArmy->currFrameIndex++) {
                if (currentArmy->currFrameIndex == frames - 1)
                    DrawFrame(false, true, false, frameDelay, true, true);
                else
                    DrawFrame(true, true, false, frameDelay, true, true);
            }
            currentArmy->currFrameIndex =
                currentArmy->stdIcon->GetNumFrames(currentArmy->currFrameType) - 1;
        }
        gpMouseManager->ShowPointer(false);
    }
}

// Choose the nearest unhit stack in screen pixels. The AI can test for
// a possible hit without consuming the combat random sequence.
i32 combatManager::GetNextChainLightningTarget(const army* lastTargetArmy,
                                                i32 bUseSRandom)
{
    i32 iCurX;
    i32 iCurY;
    i32 dx;
    i32 dy;
    i32 distance;
    i32 iBestDist = 999999;
    i32 bestIndex = INVALID_HEX_INDEX;
    army* target;
    iCurX = lastTargetArmy->MidX();
    iCurY = lastTargetArmy->MidY();
    for (i32 side = 0; side < NUM_SIDES; side++) {
        for (i32 i = 0; i < numArmies[side]; i++) {
            target = &Armies[side][i];
            if (ArmyEffected[side][i])
                continue;
            if (bUseSRandom) {
                if (!SpellCastWorks(eSpellChainLightning, 1 - side, target, false, eCasterHero))
                    continue;
            } else {
                if (SpellCastWorkChance(eSpellChainLightning, 1 - side,
                                       target, false, true, eCasterHero) <= 0.0f)
                    continue;
            }
            dx = abs(target->MidX() - iCurX);
            dy = abs(target->MidY() - iCurY);
            distance = static_cast<i32>(
                sqrt(static_cast<double>(dx * dx + dy * dy)));
            if (distance < iBestDist) {
                iBestDist = distance;
                bestIndex = target->gridIndex;
            }
        }
    }
    return bestIndex;
}

// Strike up to four stacks, or five from Advanced mastery. Halve the
// base damage at each jump, then apply the new target's modifiers. The
// first strike uses the spell sprite. Later ones connect the midpoints
// of successive stacks with drawn bolts.
void combatManager::ChainLightning(i32 index, i32 level, i32 power)
{
    static const i32 max_affected[kNumMasteries + 1] = { 4, 4, 5, 5 };
    ClearEffects();
    gpMouseManager->HidePointer();

    i32 baseDamage = ComputeSpellDamage(eSpellChainLightning, power, level,
                                        NULL, NULL, NULL, SilentDamage);
    i32 total_killed = 0;
    i32 current_damage = baseDamage;
    i32 i;
    i32 iCurX;
    i32 iCurY;

    for (i = 0; i < max_affected[level]; i++) {
        if (!ValidHex(index))
            continue;
        army* target = cell[index].get_army();
        if (!IsQuickCombat()) {
            if (i == 0) {
                SpellEffect(eSpellEffectChainLightning_Bolt, target, 0,
                            false);
                iCurX = target->MidX();
                iCurY = target->MidY();
            } else {
                const i32 dest_x = target->MidX();
                i32 destY = target->MidY();
                const i32 dx = dest_x - iCurX;
                const i32 dy = destY - iCurY;
                i32 distance = static_cast<i32>(
                    sqrt(static_cast<double>(dx * dx + dy * dy)));
                const i32 iSegmentLength = limit(8, distance / 10, 30);
                i32 iDrawsPerSegment = iSegmentLength > 20 ? 3 : 2;
                DoBolt(0, iCurX, iCurY, dest_x, destY, 0, 80, 9, 2,
                       BOLT_COLOR_CHAIN_LIGHTNING, 10, 80,
                       iSegmentLength, iDrawsPerSegment, 0, 0, 0);
                iCurX = dest_x;
                iCurY = destY;
                GameTime::Delay(static_cast<i32>(
                    100.0f
                    * combatManager::CombatSpeedMod[gConfig.iCombatSpeed]));
                DrawFrame();
            }
            if (i <= 2 && target->get_owning_side() == currControl)
                PlayDoh[currControl] = 1;
        }
        total_killed += target->Damage(ModifySpellDamage(
            current_damage, eSpellChainLightning, Heroes[currControl],
            target->get_controller(), target, SilentDamage));
        ArmyEffected[target->group][target->index] = true;
        index = GetNextChainLightningTarget(target, 1);
        if (index == INVALID_HEX_INDEX)
            break;
        current_damage /= 2;
    }

    for (i32 side = 0; side < NUM_SIDES; side++) {
        for (i32 i = 0; i < numArmies[side]; i++)
            Armies[side][i].bShowPowEffect = ArmyEffected[side][i];
    }

    baseDamage = ModifySpellDamage(
        baseDamage, eSpellChainLightning, Heroes[currControl],
        Heroes[opposite_combat_side(currControl)], NULL, SilentDamage);
    PowEffect(akSpellTraits[eSpellChainLightning].m_effect, 1);
    damage_message(akSpellTraits[eSpellChainLightning].m_name, 1,
                   baseDamage, NULL, total_killed);
    DrawFrame();
    gpMouseManager->ShowPointer(false);
}

void combatManager::ClearEffects()
{
    memset(ArmyEffected, 0, sizeof(ArmyEffected));
}

// Hypnotized stacks are excluded from mass enchantments.
void combatManager::SetMassSpellInfluence(const hero* casting_hero, SpellID spell,
                                          TSkillMastery level, i32 power,
                                          i32 casting_side,
                                          TSpellCasterType creature_spell)
{
    ClearEffects();
    for (i32 side = 0; side < NUM_SIDES; side++) {
        for (i32 i = 0; i < numArmies[side]; i++) {
            army* target = &Armies[side][i];
            const int minimum = Era::definitionOf(target->armyType).massThreshold;
            if (!target->spellInfluence[eSpellHypnotize]
                && SpellCastWorks(spell, casting_side, target, false,
                                  creature_spell)
                && (!minimum || SpellCastWorkChance(spell, casting_side, target, false, true, creature_spell)
                    >= minimum / 100.0)) {
                target->SetSpellInfluence(spell, power, level, casting_hero);
                ArmyEffected[side][i] = true;
            }
        }
    }
}

// Start the spell effect and creature reactions together. A finished
// wince returns to idle. A death holds the final frame. Quick combat
// skips the drawing but still processes casualties and destroyed siege
// weapons.
void combatManager::ShowMassSpell(bool (&bEffected)[NUM_SIDES][MAX_COMBAT_ARMIES],
                                  i32 spellEffect, bool bShowWince)
{
    i32 side;
    i32 i;
    i32 frame;
    if (!IsQuickCombat()) {
        LoadSpellEffect(spellEffect);
        i32 iMaxFrames = gCurLoadedSpellIcon
            ? gCurLoadedSpellIcon->GetNumFrames() : 0;
        for (side = 0; side < NUM_SIDES; side++) {
            for (i = 0; i < numArmies[side]; i++) {
                army& stack = Armies[side][i];
                if (bEffected[side][i] && gCurLoadedSpellIcon)
                    stack.bShowPowEffect = true;
                if (bShowWince && bEffected[side][i]
                    && stack.currFrameType != cs_wince) {
                    if (stack.numTroops <= 0) {
                        if (stack.stdIcon->GetNumFrames(cs_death) > iMaxFrames)
                            iMaxFrames = stack.stdIcon->GetNumFrames(cs_death);
                        stack.play_sample(army::DIE_SAMPLE);
                    } else {
                        if (stack.stdIcon->GetNumFrames(cs_wince) > iMaxFrames)
                            iMaxFrames = stack.stdIcon->GetNumFrames(cs_wince);
                        stack.play_sample(army::WINCE_SAMPLE);
                    }
                }
            }
        }
        for (side = 0; side < NUM_SIDES; side++) {
            for (i = 0; i < numArmies[side]; i++) {
                army& stack = Armies[side][i];
                if (bShowWince && bEffected[side][i]) {
                    if (stack.numTroops <= 0) {
                        if (stack.currFrameType != cs_death) {
                            stack.currFrameType = cs_death;
                            stack.currFrameIndex = 0;
                        }
                    } else {
                        if (stack.currFrameType != cs_wince) {
                            stack.currFrameType = cs_wince;
                            stack.currFrameIndex = 0;
                        }
                    }
                }
            }
        }
        for (frame = 0; frame < iMaxFrames; frame++) {
            for (side = 0; side < NUM_SIDES; side++) {
                for (i = 0; i < numArmies[side]; i++) {
                    army& stack = Armies[side][i];
                    if (bShowWince && bEffected[side][i]) {
                        if (stack.currFrameIndex
                            < stack.stdIcon->GetNumFrames(stack.currFrameType) - 1) {
                            stack.currFrameIndex++;
                        } else if (stack.currFrameType == cs_wince) {
                            stack.currFrameType = cs_wait;
                            stack.currFrameIndex = 0;
                        }
                    }
                    if (gCurLoadedSpellIcon
                        && frame + 1 < gCurLoadedSpellIcon->GetNumFrames())
                        gCurSpellEffectFrame = frame;
                }
            }
            DrawFrame(true, false, false, DEFAULT_FRAME_DELAY, true, true);
        }
        for (side = 0; side < NUM_SIDES; side++) {
            for (i = 0; i < numArmies[side]; i++)
                Armies[side][i].bShowPowEffect = false;
        }
    }

    i32 anyDied = 0;
    memset(bCreatureVanish, 0, sizeof(bCreatureVanish));
    bSomeCreaturesVanish = false;
    for (side = 0; side < NUM_SIDES; side++) {
        for (i = 0; i < numArmies[side]; i++) {
            army& stack = Armies[side][i];
            if (bEffected[side][i] && stack.numTroops == 0) {
                stack.ProcessDeath(0);
                if (stack.Is(creatureSiegeWeapon) && Heroes[side] && Era::deployedMachine(stack))
                    Heroes[side]->DestroySiegeWeaponArtifact(
                        stack.armyType);
                anyDied = 1;
            }
        }
    }
    if (anyDied)
        DrawFrame();
    if (bSomeCreaturesVanish)
        MakeCreaturesVanish();
    checkRebirth();
}

// Whether the copy of a stack can stand with its rear hex on hex. The
// stack's own hexes count as free to CanFit, so HD+ rules out the hexes
// where the copy would share one with the stack:
//
//     facing right    . b s s .      s  the stack, rear hex first
//                                    b  the hex behind it
static bool CopyFits(const army* source, i32 hex)
{
    if (gHDOptions.hdPlus) {
        if (hex == source->gridIndex)
            return false;
        if (source->Is(creatureDoubleWide)
            && (hex == source->gridIndex + source->OffsetToFront()
                || hex == source->gridIndex - source->OffsetToFront()))
            return false;
    }
    return source->CanFit(hex, false, NULL) != 0;
}

void combatManager::MirrorImage(i32 targetIndex, i32 level)
{
    StopSoundsBeforeNewStack(*this);
    if (ValidHex(targetIndex))
        CreateMirror(targetIndex, currControl, iSideSpellPower[currControl], true);
}

// Find room along a ray from either occupied hex. Try the directions in
// reverse order when facing left. The copy slides out from the original
// over sixteen frames. A creature casting Clone can have no hero.
army* combatManager::CreateMirror(i32 targetIndex, ECombatSide side, i32 power, bool show)
{
    if (!ValidHex(targetIndex))
        return NULL;
    army* source = cell[targetIndex].get_army();
    if (!source)
        return NULL;
    i32 hex;
    for (i32 distance = 1; distance < 11; distance++) {
        for (i32 iSourceHexCount = 0; iSourceHexCount < 2; iSourceHexCount++) {
            i32 iSourceHexIndex;
            if (iSourceHexCount == 0) {
                iSourceHexIndex = source->gridIndex;
            } else {
                if (!source->Is(creatureDoubleWide))
                    continue;
                iSourceHexIndex =
                    source->gridIndex + source->OffsetToFront();
            }
            for (i32 iDirCount = 0; iDirCount < COMBAT_DIRECTION_COUNT;
                 iDirCount++) {
                const ECombatDirection dir = ECombatDirection(source->facing == FACING_RIGHT
                    ? iDirCount : COMBAT_DIRECTION_COUNT - 1 - iDirCount);
                // Pass N starts each search next to the source again
                // and goes up to N hexes out. Diagonals start on pass 1.
                //
                //    first pass to try          west    east
                //    gridIndex                    2       2
                //    second hex, facing right     3       1
                //    second hex, facing left      1       3
                if (source->facing == FACING_RIGHT && dir == COMBAT_DIRECTION_EAST &&
                    iSourceHexCount == 0 && distance == 1)
                    continue;
                if (source->facing == FACING_RIGHT && dir == COMBAT_DIRECTION_WEST &&
                    iSourceHexCount == 0 && distance == 1)
                    continue;
                if (source->facing == FACING_RIGHT && dir == COMBAT_DIRECTION_WEST &&
                    iSourceHexCount == 1 && distance <= 2)
                    continue;
                if (source->facing == FACING_LEFT && dir == COMBAT_DIRECTION_WEST &&
                    iSourceHexCount == 0 && distance == 1)
                    continue;
                if (source->facing == FACING_LEFT && dir == COMBAT_DIRECTION_EAST &&
                    iSourceHexCount == 0 && distance == 1)
                    continue;
                if (source->facing == FACING_LEFT && dir == COMBAT_DIRECTION_EAST &&
                    iSourceHexCount == 1 && distance <= 2)
                    continue;
                hex = iSourceHexIndex;
                for (i32 iHexCount = 0; iHexCount < distance;
                     iHexCount++) {
                    // In ERA the copy of a wide creature looks behind it
                    // from one hex further back at every step.
                    if (Era::plugins() && source->Is(creatureDoubleWide)
                        && ValidHex(hex)) {
                        if (source->facing == FACING_LEFT && dir == COMBAT_DIRECTION_EAST)
                            hex++;
                        else if (source->facing == FACING_RIGHT && dir == COMBAT_DIRECTION_WEST)
                            hex--;
                    }
                    hex = GetAdjacentCellIndexNoArmy(hex, dir);
                    if (!ValidHex(hex) || InInvisibleColumn(hex))
                        continue;
                    // Retail bug: the hexes of the original count as free.
                    // A two-hex stack with no room around it is found as
                    // the place for its own copy. No copy appears. The
                    // original is taken for it and vanishes when the spell
                    // ends. If only the hex behind the stack is free, the
                    // copy appears there, half on top of the original.
                    // Not with HD+ (CopyFits).
                    if (CopyFits(source, hex))
                        goto found;
                }
            }
        }
    }
    if (show)
        NormalDialog((*GameText)[GENERAL_TEXT_MIRROR_IMAGE_FAILED], NORMAL_DIALOG_DEFAULT);
    return NULL;

found:
    // Retail bug: a defender's copy can be placed in the closed gateway.
    // The gate would have to be lowered first, as it is for summoned
    // creatures.
    // With all 20 places taken, none of them by a dead summoned stack,
    // there is no room for the copy and the spell fails. The original
    // went on with the missing stack and crashed; only the computer
    // could get here.
    army* mirror = AddArmy(side, source->armyType, source->numTroops, hex,
                           creatureClone, false);
    if (!mirror) {
        if (show)
            NormalDialog((*GameText)[GENERAL_TEXT_MIRROR_IMAGE_FAILED], NORMAL_DIALOG_DEFAULT);
        return NULL;
    }
    mirror->sMonInfo.attributes |= creatureSummoned;
    mirror->iRoundsLeftBeforeVanish = power + (Heroes[side] ? Heroes[side]->GetSpellDurationBonus() : 0);
    source->iMirrorDestIndex = mirror->index;
    mirror->iMirrorSourceIndex = source->index;
    if (!show)
        return mirror;
    i32 dx = cell[source->gridIndex].refX - cell[mirror->gridIndex].refX;
    i32 dy = cell[source->gridIndex].refY - cell[mirror->gridIndex].refY;
    ResetLimitCreature();
    MarkCreatureEffect(cell[hex].armyGroup, cell[hex].armyIndex);
    MarkCreatureEffect(cell[targetIndex].armyGroup,
                       cell[targetIndex].armyIndex);
    ComputeMaxExtent();
    for (i32 frame = 0; frame < 16; frame++) {
        mirror->xSpecialMod = dx * (16 - frame) / 16;
        mirror->ySpecialMod = dy * (16 - frame) / 16;
        // The image leaves its original's place, shadow over shadow.
        const draw_probe::Pause pause(frame == 0);
        DrawFrame(true, true, false, BASE_COMBAT_ANIMATION_PERIOD, true, true);
    }
    mirror->xSpecialMod = 0;
    mirror->ySpecialMod = 0;
    UpdateGrid(0, 1);
    DrawFrame();
    return mirror;
}

// Stand in for a summons that is not on the field yet.
static void initSummon(army& test_army, ECombatSide side, TCreatureType type)
{
    test_army.InitClean();
    test_army.sMonInfo = akCreatureTypeTraits[type];
    test_army.group = side;
    test_army.index = NO_COMBAT_STACK;
    test_army.facing = initial_combat_facing(side);
}

// Try columns from the caster's side inward. In each column draw rows
// without replacement. A temporary army tests the fit before AddArmy
// creates the permanent stack.
//
// Retail bug: if every placement fails, summonHex stays -1. With an army
// slot free, AddArmy reads cell[-1]. A Water Elemental needs two adjacent
// hexes in one row even when many isolated hexes are free.
i32 combatManager::summonHex(ECombatSide side, TCreatureType type)
{
    army test_army;
    initSummon(test_army, side, type);
    for (i32 i = COMBAT_GRID_FIRST_PLAYABLE_COLUMN;
            i < COMBAT_GRID_LAST_COLUMN; i++) {
        const i32 col = side == COMBAT_ATTACKER
            ? i : COMBAT_GRID_LAST_COLUMN - i;
        i32 pick;
        TPickANumber row_picker(0, COMBAT_GRID_ROW_COUNT - 1);
        do {
            pick = row_picker.Pick();
            const i32 hex = GetHexIndex(col, pick);
            if (pick >= 0 && test_army.CanFit(hex, 0, NULL))
                return hex;
        } while (pick >= 0);
    }
    return INVALID_HEX_INDEX;
}

void combatManager::SummonElemental(SpellID spell, TCreatureType iMonType,
                                    i32 iSpellPower, i32 level)
{
    TCreatureType school = iMonType;
    i32 type = iMonType;
    i32 count = Era::elemental(Heroes[currControl], spell, iSpellPower, level, type, this);
    iMonType = TCreatureType(type);
    // The summon must fit its landing hex even if a Messenger replaces
    // an elemental of a different width.
    const i32 hex = summonHex(currControl, iMonType);
    if (hex == INVALID_HEX_INDEX || count <= 0)
        return;
    army test_army;
    initSummon(test_army, currControl, iMonType);
    SummonedElemental[currControl] = school;
    if (should_lower_door(&test_army, hex)) {
        DrawFrame();
        LowerDoor();
    }
    if (!IsQuickCombat()) {
        mainWindow->combat_message(
            format_string((*GameText)[GENERAL_TEXT_SUMMON_CREATURES_FORMAT],
                          Heroes[currControl] ? Heroes[currControl]->get_name() : "", count,
                          GetArmyName(iMonType, count))
                .c_str(),
            true, false);
    }
    AddArmy(currControl, iMonType, count, hex, creatureSummoned, true);
}

// Never called.
// A rainbow reaches the lucky stack from above or from a side edge.
// CheckLuck uses the Fortune effect instead.
void combatManager::DoLuck(i32 iTargetGroup, i32 iTargetIndex)
{
    const i32 sideMargin = 200;
    const i32 arcOffset = 150;

    army* target = &Armies[iTargetGroup][iTargetIndex];
    i32 targetX = target->MidX();
    i32 targetY = target->TopY();
    if (targetY < 50)
        targetY = 50;
    i32 startX;
    i32 startY = 0;
    if (target->facing == FACING_RIGHT) {
        if (targetX < LAYOUT_WIDTH - sideMargin)
            startX = targetX + targetY / 2 + arcOffset;
        else
            startX = targetX - arcOffset - targetY / 2;
    } else {
        if (targetX > sideMargin)
            startX = targetX - arcOffset - targetY / 2;
        else
            startX = targetX + targetY / 2 + arcOffset;
    }
    // Near the top, start on the side edge, 75 pixels below the target.
    if (targetY < 140) {
        startX = iTargetGroup ? LAYOUT_WIDTH - 1 : 0;
        startY = targetY + 75;
    }
    if (startX < 0)
        startX = 0;
    if (startX > LAYOUT_WIDTH - 1)
        startX = LAYOUT_WIDTH - 1;
    DoBolt(0, startX, startY, targetX, targetY, 0, 0, 15, 15,
           startX > targetX ? BOLT_COLOR_SPECTRUM : BOLT_COLOR_SPECTRUM_REVERSED,
           40, 40, 10, 1, 1, 30, 0);
}

// Retail bug: The shift reads one slot past the last body. At the
// capacity of 14, the two trailing clears then overwrite the first
// deadArmyIndex and deadPartOfDouble entries.
void combatManager::remove_corpse(hexcell& hex, i32 group, i32 index)
{
    i32 i;
    for (i = 0; i < hex.iBodiesInHex; i++) {
        if (hex.deadArmyGroup[i] == group && hex.deadArmyIndex[i] == index)
            break;
    }
    while (i < hex.iBodiesInHex) {
        hex.deadArmyGroup[i] = hex.deadArmyGroup[i + 1];
        hex.deadArmyIndex[i] = hex.deadArmyIndex[i + 1];
        hex.deadPartOfDouble[i] = hex.deadPartOfDouble[i + 1];
        i++;
    }
    hex.deadArmyGroup[i] = NO_COMBAT_STACK;
    hex.deadArmyIndex[i] = NO_COMBAT_STACK;
    hex.iBodiesInHex--;
}

// A wide corpse is recorded in both hexes.
void combatManager::remove_corpse(army* corpse)
{
    remove_corpse(cell[corpse->gridIndex], corpse->group,
                corpse->index);
    if (corpse->Is(creatureDoubleWide))
        remove_corpse(cell[corpse->get_second_grid_index()],
                    corpse->group, corpse->index);
}

// Whether AddArmy finds a place for a new stack of the side: one no stack
// has taken, or that of a dead summoned stack.
static bool has_place_for_new_stack(const combatManager& manager, i32 side)
{
    for (i32 slot = 0; slot < combatManager::MAX_COMBAT_ARMIES; slot++) {
        const army& stack = manager.Armies[side][slot];
        if (stack.armyType == eCreatureNone)
            return true;
        if (stack.numTroops == 0 && stack.Is(creatureDead)
            && stack.Is(creatureSummoned))
            return true;
    }
    return false;
}

// Keep the corpse's army slot when a Pit Lord raises Demons.
//
// Without a place for the Demons nothing happens. The original removed
// the corpse and then crashed on the missing stack.
void combatManager::demonic_resurrection(const army* caster, army* target)
{
    if (!has_place_for_new_stack(*this, caster->get_controlling_side()))
        return;
    StopSoundsBeforeNewStack(*this);
    SAMPLE2 sound;
    if (!IsQuickCombat())
        sound = LoadPlaySample(
            "Resurect.wav");

    remove_corpse(target);
    // In ERA the corpse is used up. A phoenix cannot rise from it.
    if (Era::plugins())
        target->sMonInfo.attributes |= creatureSacrificed;

    i32 raised = caster->get_resurrection_size(target);
    i32 origPosition = target->origPos;
    target = AddArmy(caster->get_controlling_side(),
                     eCreatureSingleHornedDemon, raised,
                     target->gridIndex, 0, 1);
    target->origPos = origPosition;
    ResetLimitCreature();
    if (!IsQuickCombat()) {
        UpdateGrid(0, 1);
        DrawFrame();
        if (raised != 1)
            sprintf(gText, (*GameText)[GENERAL_TEXT_RISE_FROM_DEAD_MANY_FORMAT], raised,
                    target->GetName(raised));
        else
            sprintf(gText, (*GameText)[GENERAL_TEXT_RISE_FROM_DEAD_ONE_FORMAT], raised,
                    target->GetName(raised));
        mainWindow->combat_message(gText, true, false);
        WaitEndSample(sound);
    }
}

// Round the hit points up to a whole stack count. The top creature
// carries the shortfall as damage. When a dead stack returns, play its
// death animation backwards under the spell effect.
void combatManager::Resurrect(army* target_army, i32 hit_points_resurrected,
                              bool temporary)
{
    i32 hex = target_army->gridIndex;
    i32 oldCount = target_army->numTroops;
#if HOMM3_FIX_BUGS
    // Count exactly. The limit of get_total_hit_points would cost a huge
    // stack some of its troops.
    const i64 hitPoints = target_army->sMonInfo.hitPoints;
    i64 total = hit_points_resurrected;
    if (oldCount != 0)
        total += oldCount * hitPoints - target_army->residualDamage;
    const i64 newCount = (total + hitPoints - 1) / hitPoints;
    target_army->numTroops = static_cast<i32>(newCount);
    target_army->residualDamage = static_cast<i32>(newCount * hitPoints - total);
#else
    i32 oldHitPoints;
    if (oldCount == 0)
        oldHitPoints = 0;
    else
        oldHitPoints = target_army->get_total_hit_points(false);
    i32 total = oldHitPoints + hit_points_resurrected;
    target_army->numTroops =
        (total + target_army->sMonInfo.hitPoints - 1) / target_army->sMonInfo.hitPoints;
    target_army->residualDamage =
        target_army->numTroops * target_army->sMonInfo.hitPoints - total;
#endif
    if (target_army->numTroops > target_army->origNumTroops) {
        target_army->numTroops = target_army->origNumTroops;
        target_army->residualDamage = 0;
    }

    if (temporary) {
        target_army->numTroopsBattleResurrected +=
            target_army->numTroops - oldCount;
        target_army->numTroopsBattleResurrected =
            min(target_army->numTroopsBattleResurrected,
                     target_army->origNumTroops);
    }

    if (oldCount <= 0) {
        target_army->add_aura();
        PlaceArmyInGrid(*target_army, hex);
        remove_corpse(target_army);
    }
    if (target_army->facing != 1 - target_army->group)
        target_army->Turn(false);

    if (!IsQuickCombat()) {
        if (target_army->numTroops - oldCount != 1)
            sprintf(gText, (*GameText)[GENERAL_TEXT_RISE_FROM_DEAD_MANY_FORMAT],
                    target_army->numTroops - oldCount,
                    target_army->GetName(target_army->numTroops - oldCount));
        else
            sprintf(gText, (*GameText)[GENERAL_TEXT_RISE_FROM_DEAD_ONE_FORMAT],
                    target_army->numTroops - oldCount,
                    target_army->GetName(target_army->numTroops - oldCount));
        mainWindow->combat_message(gText, true, false);

        TSpellEffectID effect = akSpellTraits[eSpellResurrection].m_effect;
        LoadSpellEffect(effect);
        i32 powFrames = gCurLoadedSpellIcon ? gCurLoadedSpellIcon->GetNumFrames() : 0;
        i32 deathFrames =
            target_army->stdIcon->GetNumFrames(cs_death);
        i32 frames = max(powFrames, deathFrames);
        target_army->bShowPowEffect = true;
        for (i32 i = 0; i < frames; i++) {
            gCurSpellEffectFrame = i;
            if (target_army->currFrameType == cs_death) {
                // Retail bug: if the death animation is as long as the
                // spell effect or longer, the else branch is never reached.
                // The stack then keeps the first pose of its death until
                // the next action. The game's own death animations are all
                // shorter than the effect, so this takes changed ones.
                if (i < deathFrames) {
                    target_army->currFrameIndex = deathFrames - i - 1;
                } else {
                    target_army->currFrameType = cs_wait;
                    target_army->currFrameIndex = 0;
                }
            }
            DrawFrame(true, false, false, DEFAULT_FRAME_DELAY, true, true);
        }
    }

    target_army->bShowPowEffect = false;
    target_army->sMonInfo.attributes &= ~creatureDead;
    DrawFrame();
}

// Resurrection below Advanced restores troops only for this battle.
// Animate Dead always makes the return permanent.
void combatManager::Resurrect(SpellID spell, i32 target_hex,
                              i32 power, TSkillMastery mastery,
                              const hero* casting_hero)
{
    army* targetArmy =
        find_resurrection_target(spell, currControl, target_hex, eCasterHero);
    if (!targetArmy)
        return;
    i32 hitPointsResurrected =
        akSpellTraits[spell].m_power_factor * power
        + akSpellTraits[spell].m_mastery_bonus[mastery];
    // At 0x5A1C7B the WoG hook calls GetHeroSpellBonus for a hero, then
    // clears EAX before returning. Only the base quantity is restored.
    if (casting_hero && !Era::plugins())
        hitPointsResurrected += casting_hero->GetHeroSpellBonus(
            spell, targetArmy->sMonInfo.level, hitPointsResurrected);
    bool temporary =
        spell == eSpellResurrection && mastery < eMasteryAdvanced;
    Resurrect(targetArmy, hitPointsResurrected, temporary);
}

void combatManager::ShowSpellCastFailure(army* targetArmy, i32 spellId)
{
    if (IsQuickCombat())
        return;
    SAMPLE2 sample = LoadPlaySample("MagicRes.wav");
    sprintf(gText, (*GameText)[GENERAL_TEXT_MAGIC_RESISTANCE_FORMAT],
            targetArmy->GetName(),
            targetArmy->numTroops == 1
                ? (*GameText)[GENERAL_TEXT_RESIST_ONE]
                : (*GameText)[GENERAL_TEXT_RESIST_MANY]);
    mainWindow->combat_message(gText, true, false);
    SpellEffect(eSpellEffectMagicResistance, targetArmy, DEFAULT_FRAME_DELAY, false);
    WaitEndSample(sample);
}

i32 combatManager::ComputeSpellDamage(SpellID id, i32 power, i32 spell_level,
                                      const hero* casting_hero,
                                      const hero* affected_hero,
                                      const army* target_army,
                                      DamagePurpose purpose) const
{
    i32 damage = akSpellTraits[id].m_power_factor * power
        + Era::spellEffect(id, spell_level);
    damage = Era::World::blastDamage(id, damage);
    damage = ModifySpellDamage(damage, id, casting_hero, affected_hero,
                               target_army, purpose);
    return damage;
}

// Apply the caster's bonuses before the creature and protection spell
// modifiers. The message gives the total change from the base damage.
i32 combatManager::ModifySpellDamage(i32 base_damage, i32 iSpellType,
                                     const hero* castingHero,
                                     const hero* affectedHero,
                                     const army* targetArmy,
                                     DamagePurpose purpose) const
{
    i32 damage = base_damage;
    const bool real = purpose != EstimateDamage;
    if (castingHero)
        damage = castingHero->modify_spell_damage(
            SpellID(iSpellType), damage, targetArmy);
    // Original bug: when a spell hits several stacks, the battle log names the
    // damage without what the caster's artifacts and skills add by rules. The
    // damage itself has it. Only the log asks with a hero and without a target.
    if (!targetArmy && castingHero && purpose == SilentDamage && Era::originalRepairs() && damage > 0 &&
        Era::Cast::active(iSpellType) && Era::Cast::source() && giNextAction == COMBAT_ACTION_CAST_SPELL)
        damage = Era::spellDamage(*Era::Cast::source(), iSpellType, damage);
    if (targetArmy) {
        // OnMagicBasicResistance, in the order of the files.
        const hero* wearer = Era::Cast::active(iSpellType) ? Era::Cast::source() : NULL;
        if (wearer && damage > 0 && giNextAction == COMBAT_ACTION_CAST_SPELL)
            damage = Era::spellDamage(*wearer, iSpellType, damage);
        const i32 original = damage;
        damage = ::modify_spell_damage(damage, static_cast<SpellID>(iSpellType), targetArmy->armyType);
        damage = Era::spellShield(targetArmy, iSpellType, original, damage);
        // OnMagicCorrectedResistance.
        const army* source = giNextAction == COMBAT_ACTION_ARMY_CAST_SPELL &&
            u32(currArmyGroup) < NUM_SIDES && u32(currArmyIndex) < MAX_COMBAT_ARMIES ?
            get_current_army() : NULL;
        damage = Era::damaging(source, *targetArmy, castingHero, iSpellType, original, damage, false, !real);
        damage = ModifySpellDamageForSpells(damage, iSpellType, targetArmy);
        if (purpose == ReportDamage && damage != base_damage
            && !IsQuickCombat()) {
            std::string msg;
            i32 delta = damage - base_damage;
            if (delta < 0) {
                if (targetArmy->numTroops == 1)
                    msg = format_string(
                        (*GameText)[GENERAL_TEXT_COMBAT_SPELL_DAMAGE_LOWERED_ONE_FORMAT],
                        targetArmy->GetName(),
                        -delta);
                else
                    msg = format_string(
                        (*GameText)[GENERAL_TEXT_COMBAT_SPELL_DAMAGE_LOWERED_MANY_FORMAT],
                        targetArmy->GetName(),
                        -delta);
            } else {
                if (targetArmy->numTroops == 1)
                    msg = format_string(
                        (*GameText)[GENERAL_TEXT_COMBAT_SPELL_DAMAGE_RAISED_ONE_FORMAT],
                        targetArmy->GetName(),
                        delta);
                else
                    msg = format_string(
                        (*GameText)[GENERAL_TEXT_COMBAT_SPELL_DAMAGE_RAISED_MANY_FORMAT],
                        targetArmy->GetName(),
                        delta);
            }
            mainWindow->combat_message(msg.c_str(), true, false);
        }
    }
    return damage;
}

// Retail bug: Magic Arrow belongs to all four schools, but only the first
// protection found here lowers its damage, not the best one. A weak
// Protection from Earth makes an Expert Protection from Air useless.
i32 combatManager::ModifySpellDamageForSpells(i32 damage, i32 iSpellType,
                                              const army* targetArmy) const
{
    if (!targetArmy)
        return damage;
    TSpellSchool school = akSpellTraits[iSpellType].m_school;
    if ((school & eSchoolEarth)
        && targetArmy->get_spell_time(eSpellProtectionFromEarth))
        return static_cast<i32>(static_cast<float>(damage)
                                * targetArmy->protectionFromEarthFactor);
    if ((school & eSchoolAir)
        && targetArmy->get_spell_time(eSpellProtectionFromAir))
        return static_cast<i32>(static_cast<float>(damage)
                                * targetArmy->protectionFromAirFactor);
    if ((school & eSchoolFire)
        && targetArmy->get_spell_time(eSpellProtectionFromFire))
        return static_cast<i32>(static_cast<float>(damage)
                                * targetArmy->protectionFromFireFactor);
    if ((school & eSchoolWater)
        && targetArmy->get_spell_time(eSpellProtectionFromWater))
        return static_cast<i32>(static_cast<float>(damage)
                                * targetArmy->protectionFromWaterFactor);
    return damage;
}

// Shake the screen, distribute hits among the walls, then blow up the
// affected sections together. Quick combat applies the damage at once.
void combatManager::Earthquake(i32 level)
{
    TBattleView field;
    // Three passes over these pixel offsets return to the original view.
    static const i32 iOff[15][2] = {
        {  2,  2 }, {  4,  1 }, {  3, -2 }, {  0, -6 }, {  2, -2 },
        { -1,  3 }, { -5,  4 }, { -8,  6 }, { -4,  2 }, { -1,  1 },
        { -3, -3 }, { -7, -5 }, { -5, -7 }, { -2, -3 }, {  0,  0 }
    };
    const i32 EARTHQUAKE_FRAMES = 15;
    if (!IsQuickCombat()) {
        gpMouseManager->HidePointer();
        SaveScreenPostGrid->Grab(&field, 0, 0);
        const i32 FRAME_PERIOD = static_cast<i32>(
            15 * combatManager::CombatSpeedMod[gConfig.iCombatSpeed]);
        for (i32 pass = 0; pass < 3; ++pass) {
            for (i32 step = 0; step < EARTHQUAKE_FRAMES; step++) {
                u32 iDelayTil = GameTime::Get() + FRAME_PERIOD;
                PollSound();
                SaveScreenPostGrid->Draw(0, 0, SaveScreenPostGrid->GetWidth(), SaveScreenPostGrid->GetHeight(),
                                 &field,
                                 iOff[step][0],
                                 iOff[step][1], false);
                UpdateCombatArea();
                GameTime::DelayTil(iDelayTil);
            }
        }
        bBackgroundDrawn = 0;
        DrawFrame();
    }

    i32 damage[kNumWallTargets];
    i32 remaining = akSpellTraits[eSpellEarthquake].m_mastery_bonus[level];
    i32 candidates;
    i32 drawn = 0;
    i32 i;
    memset(damage, 0, sizeof damage);
    // A wall loses strength only when the blast lands. During the draw
    // each new hit is still pending.
    //
    //                   section A   B   C
    //      wall strength        1   1   1
    //      pending hits         1   0   0
    //      counted for roll     .   x   x
    //      roll 1 or 2 hits     1   2   .
    while (remaining-- > 0) {
        candidates = 0;
        for (i = 0; i < kNumWallTargets; i++) {
            if (get_wall_strength(static_cast<TWallTargetId>(i)) > damage[i])
                candidates++;
        }
        if (candidates == 0)
            break;
        // Retail bug: The count excludes walls already assigned lethal
        // damage. The draw still includes them, so an early wall can
        // absorb extra hits at the expense of later walls.
        candidates = Random(1, candidates);
        for (i = 0; i < kNumWallTargets; i++) {
            if (get_wall_strength(static_cast<TWallTargetId>(i)) != 0) {
                candidates--;
                if (candidates == 0)
                    break;
            }
        }
        if (damage[i] == 0)
            drawn++;
        damage[i]++;
    }

    if (drawn != 0
        && !IsQuickCombat()) {
        const i32 FRAME_PERIOD = static_cast<i32>(
            15 * combatManager::CombatSpeedMod[gConfig.iCombatSpeed]);
        CSprite* blast = ResourceManager::GetSprite("SGEXPL.DEF");
        launch_sample("WallHit.82m");
        for (i32 frame = 0; frame < blast->GetNumFrames(); frame++) {
            u32 iDelayTil = GameTime::Get() + FRAME_PERIOD;
            // Retail bug: the original draws each frame over the one
            // before. The blasts pile up and every shadow grows darker.
            DrawFrame(false, false, false, 0, true);
            for (i = 0; i < kNumWallTargets; i++) {
                if (damage[i] == 0)
                    continue;
                i32 destX = wallTargets[i].hit_x;
                i32 destY = wallTargets[i].hit_y;
                Extent = SLimitData(
                    destX - blast->GetWidth() / 2,
                    destY - blast->GetHeight() / 2,
                    destX - blast->GetWidth() / 2 + blast->GetWidth() - 1,
                    destY - blast->GetHeight() / 2 + blast->GetHeight() - 1);
                Extent.Clip(combatManager::CombatAreaLimits);
                // The blast hits the wall on frame 5 of SGEXPL.DEF.
                if (frame == 5) {
                    DamageWall(static_cast<TWallTargetId>(i), damage[i]);
                }
                blast->Draw(0, frame, 0, 0,
                            Extent.Width(), Extent.Height(),
                            &field,
                            destX - blast->GetWidth() / 2, destY - blast->GetHeight() / 2,
                            false, true);
            }
            // A wall that falls changes outside its blast too. Retail bug:
            // the original shows only the blasts.
            UpdateCombatArea();
            redraw_check::buffer("Earthquake", false);
            GameTime::DelayTil(iDelayTil);
        }
        ResourceManager::Dispose(blast);
        DrawFrame();
    } else {
        for (i = 0; i < kNumWallTargets; i++) {
            DamageWall(static_cast<TWallTargetId>(i), damage[i]);
        }
    }
    gpMouseManager->ShowPointer(false);
}

// Never read.
// These 51 offsets describe the height of each column in a moving wave.
extern const u8 g_waveColumnOffsets[51] = {
    0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 4, 5, 6, 6, 6,
    7, 7, 7, 7, 7,
    6, 6, 6, 5, 4, 3, 3, 2, 2, 2, 2, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0
};

// Scrolls use the same effective school for eligibility, footprint and cast.
TSkillMastery combatManager::targetMastery(const hero& caster, SpellID spellId, TSpellCasterType) const
{
    return caster.get_spell_level(spellId, m_magicTerrain);
}

// Dispel checks the Sphere of Permanence and mastery before ordinary
// resistance. A reflected spell bypasses the friendly and hostile
// targeting rules. An aura reduces the chance of neutral or harmful
// magic by one fifth.
double combatManager::SpellCastWorkChance(SpellID spellId, i32 casting_side,
                                         const army* target_army,
                                         bool redirected,
                                         bool first_target,
                                         TSpellCasterType creature_spell, bool hostile) const
{
    const hero* const casting_hero = Heroes[casting_side];
    hero* targetHero = target_army->get_controller();
    TCreatureType target_army_type = target_army->armyType;
    const TSpellTraits& spell_traits = akSpellTraits[spellId];
    if (!Era::acceptsSpellTarget(spellId,target_army->sMonInfo.attributes))
        return 0.0f;

    if (m_magicTerrain == MAGIC_TERRAIN_CURSED_GROUND) {
        i32 maxLevel = MAX_SPELL_LEVEL_ON_CURSED_GROUND;
        if (spell_traits.m_level > maxLevel)
            return 0.0f;
    }
    if (spell_traits.m_level > MAX_SPELL_LEVEL_WITH_RECANTERS_CLOAK) {
        if ((Heroes[COMBAT_ATTACKER]
             && Heroes[COMBAT_ATTACKER]->IsWieldingArtifact(eArtifactRecantersCloak))
            || (Heroes[COMBAT_DEFENDER]
                && Heroes[COMBAT_DEFENDER]->IsWieldingArtifact(eArtifactRecantersCloak)))
            return 0.0f;
    }
    if (spellId == eSpellDispel) {
        if (targetHero
            && targetHero->IsWieldingArtifact(eArtifactSphereOfPermanence))
            return 0.0f;
        if (Era::keepsSpells(target_army, spellId, casting_side))
            return 0.0f;
        TSkillMastery mastery = targetMastery(*casting_hero, spellId, creature_spell);
        if (mastery < eMasteryAdvanced
            && target_army->get_owning_side() != casting_side)
            return 0.0f;
        if (mastery < eMasteryExpert) {
            // Retail bug: Poison or Disrupting Ray alone can qualify a
            // target for Dispel. Both survive the cancellation pass.
            // ERA repairs it for Poison.
            bool found = false;
            for (i32 i = eSpellFirstCombatSpell; i < kNumSpellsAndCreatureEffects; i++) {
                if (target_army->get_spell_time(SpellID(i))
                    && !(Era::plugins() && i == eSpellPoison)) {
                    found = true;
                    break;
                }
            }
            if (!found)
                return 0.0f;
        }
        return 1.0f;
    }
    if (spellId == eSpellDispelHelpful) {
        if (targetHero
            && targetHero->IsWieldingArtifact(eArtifactSphereOfPermanence))
            return 0.0f;
        if (Era::keepsSpells(target_army, spellId, casting_side))
            return 0.0f;
        for (i32 i = eSpellFirstCombatSpell; i < kNumSpellsAndCreatureEffects; i++) {
            if (target_army->get_spell_time(SpellID(i))
                && akSpellTraits[i].m_karma > 0)
                return 1.0f;
        }
        return 0.0f;
    }
    if (target_army->get_spell_time(eSpellAntiMagic)
        && spell_traits.m_level < target_army->antiMagicSpellLevel
        && !(spell_traits.m_flags & SPELL_FLAG_CREATURE_EFFECT))
        return 0.0f;
    if (target_army->Is(creatureDead) && spellId != eSpellResurrection
        && spellId != eSpellAnimateDead && spellId != eSpellSacrifice)
        return 0.0f;
    if (target_army->bAllUnitsKilled)
        return 0.0f;
    if (spellId == eSpellSacrifice && !first_target
        && target_army->get_controlling_side() != casting_side)
        return 0.0f;
    // A damaging use of Fortune or Fire Shield can test hostile targeting
    // without changing the definition seen by another cast or estimate.
    const i32 karma = hostile ? Era::HostileKarma : spell_traits.m_karma;
    if (!redirected && karma < 0
        && target_army->get_owning_side() == casting_side
        && spellId != eSpellBerserk)
        return 0.0f;
    if (!redirected && karma > 0
        && target_army->get_owning_side() != casting_side)
        return 0.0f;

    switch (spellId) {
    case eSpellHypnotize: {
        // In ERA creatures without a hero can cast it too, which closed the
        // original game.
        TSkillMastery mastery = casting_hero
            ? targetMastery(*casting_hero, spellId, creature_spell)
            : boostedSpellSchools(m_magicTerrain) & akSpellTraits[eSpellHypnotize].m_school
                ? eMasteryExpert : eMasteryNone;
        i32 value = iSideSpellPower[casting_side]
                * akSpellTraits[eSpellHypnotize].m_power_factor
            + akSpellTraits[eSpellHypnotize].m_mastery_bonus[mastery];
        // Without one the health of the stack that acts counts instead.
        if (casting_hero)
            value += casting_hero->GetHeroSpellBonus(eSpellHypnotize,
                                                 target_army->sMonInfo.level, value);
        else if (Era::plugins())
            value += get_current_army()->sMonInfo.hitPoints * get_current_army()->numTroops;
        if (target_army->get_spell_time(eSpellBacklash)
            || target_army->numTroops * target_army->sMonInfo.hitPoints > value)
            return 0.0f;
        break;
    }
    case eSpellFirestorm:
        if (targetHero
            && targetHero->IsWieldingArtifact(eArtifactArmageddonsBlade))
            return 0.0f;
        break;
    case eSpellAntiMagic:
        if (target_army->Is(creatureClone))
            return 0.0f;
        break;
    case eSpellClone:
        if (target_army->Is(creatureClone) || Era::Catalog::creatureCommander(target_army->armyType) ||
                target_army->iMirrorDestIndex != NO_COMBAT_STACK)
            return 0.0f;
        {
            TSkillMastery mastery = targetMastery(*casting_hero, spellId, creature_spell);
            if (target_army->sMonInfo.level + 1
                > akSpellTraits[eSpellClone].m_mastery_bonus[mastery])
                return 0.0f;
        }
        break;
    case eSpellResurrection:
    case eSpellAnimateDead: {
        i32 value;
        if (creature_spell == eCasterCreature) {
            const army* caster = get_current_army();
            // The same limits apply when the selection outline is gone,
            // including resolution and quick battles. Levels start at zero.
            const int tier = Era::definitionOf(caster->armyType).revivalTier;
            if (tier && target_army->sMonInfo.level >= tier)
                return 0.0f;
            const i32 power = caster->resurrection_power();
            if (power > 0)
                value = caster->numTroops > INT_MAX / power ? INT_MAX : caster->numTroops * power;
            else
                value = caster->numTroops * PIT_LORD_RESURRECTION_HP;
        } else {
            TSkillMastery mastery = targetMastery(*casting_hero, spellId, creature_spell);
            i32 power_factor = akSpellTraits[spellId].m_power_factor;
            value = iSideSpellPower[casting_side] * power_factor
                + akSpellTraits[spellId].m_mastery_bonus[mastery];
            value += casting_hero->GetHeroSpellBonus(spellId,
                                                     target_army->sMonInfo.level,
                                                     value);
        }
        if (target_army->numTroops >= target_army->origNumTroops
            || target_army->sMonInfo.hitPoints > value)
            return 0.0f;
        break;
    }
    case eSpellSacrifice:
        if (!target_army->Is(creatureAlive))
            return 0.0f;
        if (target_army->Is(creatureSummoned))
            return 0.0f;
        if (first_target) {
            if (target_army->numTroops >= target_army->origNumTroops)
                return 0.0f;
        } else if (target_army->Is(creatureUndead)
                   || target_army->numTroops <= 0) {
            return 0.0f;
        }
        break;
    default:
        // Continue with the shared spell resistance checks.
        break;
    }

    // Resolve the stack, its hero and any guard before the Unicorn aura.
    // The rank table for hostile spells already ran before hero resistance.
    float chance = get_spell_work_chance(spellId, target_army_type,
                                         casting_hero, targetHero, target_army, hostile);
    if (Era::plugins()) {
        i32 resisted = 100 - i32(chance * 100.0f + 0.5f);
        if (karma > 0)
            resisted = Era::resistance(target_army, spellId, resisted, true);
        chance = (100 - min(100, max(0, resisted))) / 100.0f;
    }
    if (karma <= 0)
        chance = Era::resistanceSet(targetHero, casting_hero, chance);
    if (Era::plugins()) {
        // The rules think in whole percent. What they leave alone stays exact.
        const i32 before = 100 - i32(chance * 100.0f + 0.5f);
        const i32 failing = Era::failure(*target_army, spellId, before, casting_side == target_army->group);
        if (failing != before)
            chance = (100 - min(100, max(0, failing))) / 100.0f;
    }
    return karma <= 0 && target_army->is_in_aura() ? static_cast<double>(chance) * 0.8f : chance;
}

bool combatManager::SpellCastWorks(SpellID spellId, i32 casting_side,
                                   const army* target_army,
                                   bool redirected,
                                   TSpellCasterType creature_spell) const
{
    const i32 reached = target_army ? Era::World::blastReaches(*target_army, spellId) : Era::NotSet;
    if (reached >= 0)
        return reached > 0;
    const i32 success = i32(SpellCastWorkChance(
        spellId, casting_side, target_army, redirected, true, creature_spell) * 100.0f);
    return SRandom(1, 100) <= success;
}

// Show the target under the spell cursor. Resurrection and Animate
// Dead can name a stack buried under the selected hex.
void combatManager::SpellTargetMessage(i32 spellId, i32 targetIndex,
                                       bool first_target)
{
    if (IsQuickCombat())
        return;
    Era::markQueueStack(*this, targetIndex, SpellID(spellId));
    if (Era::spellHint(*this, spellId, targetIndex, first_target, bInTeleportGetDest))
        return;

    army* target = NULL;
    hexcell* tcell = &cell[targetIndex];
    switch (spellId) {
    case eSpellSacrifice:
        if (first_target) {
            target = find_spell_target(eSpellSacrifice, currControl, targetIndex, true, eCasterHero);
            if (!target)
                return;
            sprintf(gText, (*GameText)[GENERAL_TEXT_COMBAT_RESURRECT_TARGET_FORMAT],
                    target->GetName());
        } else {
            sprintf(gText, (*GameText)[GENERAL_TEXT_COMBAT_SACRIFICE_TARGET_FORMAT],
                    tcell->get_army()->GetName());
        }
        mainWindow->combat_message(gText, false, false);
        return;
    case eSpellTeleport:
        if (bInTeleportGetDest) {
            mainWindow->combat_message((*GameText)[GENERAL_TEXT_TELEPORT_HERE], false, false);
            return;
        }
        target = tcell->get_army();
        break;
    case eSpellRemoveObstacle:
        strcpy(gText, (*GameText)[GENERAL_TEXT_COMBAT_REMOVE_OBSTACLE_TARGET]);
        mainWindow->combat_message(gText, false, false);
        return;
    case eSpellStoneWall:
    case eSpellFireWall:
    case eSpellFrostRing:
    case eSpellSpontaneousCombustion:
    case eSpellFireblast:
    case eSpellMeteorShower:
        break;
    case eSpellResurrection:
        target = find_resurrection_target(currControl, targetIndex, eCasterHero);
        break;
    case eSpellAnimateDead:
        target = find_animate_dead_target(currControl, targetIndex);
        break;
    default:
        target = tcell->get_army();
        break;
    }

    if (target)
        sprintf(gText, (*GameText)[GENERAL_TEXT_CAST_SPELL_ON_TARGET_FORMAT], akSpellTraits[spellId].m_name,
                target->GetName());
    else
        sprintf(gText, (*GameText)[GENERAL_TEXT_CAST_SPELL_FORMAT], akSpellTraits[spellId].m_name);
    mainWindow->combat_message(gText, false, false);
}

// Artifact casts name the item that supplied the spell. Angelic Alliance
// opens with Prayer. Armor of the Damned casts the four curses.
void combatManager::ShowSpellMessage(TSpellCasterType bIsMonsterSpell, i32 spellId,
                                     army* targetArmy)
{
    if (IsQuickCombat())
        return;

    const char* targetName = targetArmy ? targetArmy->GetName() : NULL;
    const char* spellName = akSpellTraits[spellId].m_name;
    std::string result;
    switch (bIsMonsterSpell) {
    case eCasterCreature:
        switch (spellId) {
        case eSpellAge: {
            // Subtract the current hit points from the maximum after
            // poison so the message reports only the loss from aging.
            i32 lost = static_cast<i32>(
                            static_cast<float>(targetArmy->origHitPoints)
                            * targetArmy->poison_penalty + 0.95f)
                - targetArmy->sMonInfo.hitPoints;
            if (targetArmy->numTroops == 1)
                result = format_string((*GameText)[GENERAL_TEXT_AGE_ONE_FORMAT],
                                        targetName, lost);
            else
                result = format_string((*GameText)[GENERAL_TEXT_AGE_MANY_FORMAT],
                                        targetName, lost);
            break;
        }
        case eSpellDisease:
            if (targetArmy->numTroops == 1)
                result = format_string((*GameText)[GENERAL_TEXT_DISEASE_ONE_FORMAT], targetName);
            else
                result = format_string((*GameText)[GENERAL_TEXT_DISEASE_MANY_FORMAT], targetName);
            break;
        case eSpellDispelHelpful:
            result = format_string((*GameText)[GENERAL_TEXT_DISPEL_BENEFICIAL_SPELLS_FORMAT], targetName);
            break;
        case eSpellBlind:
            result = format_string((*GameText)[GENERAL_TEXT_BLIND_FORMAT], targetName);
            break;
        case eSpellCurse:
            result = format_string((*GameText)[GENERAL_TEXT_CREATURE_CURSE_FORMAT], targetName);
            break;
        case eSpellStoneGaze:
            if (targetArmy->numTroops == 1)
                result = format_string((*GameText)[GENERAL_TEXT_PETRIFY_ONE_FORMAT], targetName);
            else
                result = format_string((*GameText)[GENERAL_TEXT_PETRIFY_MANY_FORMAT], targetName);
            break;
        case eSpellBind:
            result = format_string((*GameText)[GENERAL_TEXT_BIND_FORMAT], targetName);
            break;
        case eSpellPoison:
            if (targetArmy->numTroops == 1)
                result = format_string((*GameText)[GENERAL_TEXT_POISON_ONE_FORMAT], targetName);
            else
                result = format_string((*GameText)[GENERAL_TEXT_POISON_MANY_FORMAT], targetName);
            break;
        case eSpellParalyze:
            if (targetArmy->numTroops == 1)
                result = format_string((*GameText)[GENERAL_TEXT_PARALYZE_ONE_FORMAT], targetName);
            else
                result = format_string((*GameText)[GENERAL_TEXT_PARALYZE_MANY_FORMAT], targetName);
            break;
        default: {
            // Retail bug: a stack that strikes back is not the current one.
            // When Dragon Flies retaliate, the log says that their attacker
            // cast Weakness.
            const army* caster = get_current_army();
            const char* casterName = caster->GetName();
            if (caster->numTroops == 1)
                result = format_string((*GameText)[GENERAL_TEXT_CREATURE_CASTS_SPELL_ONE_FORMAT],
                                        casterName, spellName);
            else
                result = format_string((*GameText)[GENERAL_TEXT_CREATURE_CASTS_SPELL_MANY_FORMAT],
                                        casterName, spellName);
            if (targetName)
                result += format_string((*GameText)[GENERAL_TEXT_SPELL_TARGET_SUFFIX_FORMAT],
                                         targetName);
            break;
        }
        }
        break;
    case eCasterArtifact: {
        TArtifact artifact;
        switch (spellId) {
        case eSpellPrayer:
            artifact = eArtifactAngelicAlliance;
            break;
        case eSpellCurse:
        case eSpellWeakness:
        case eSpellMisfortune:
        case eSpellMuckAndMire:
            artifact = eArtifactArmorOfTheDamned;
            break;
        }
        result = format_string((*GameText)[GENERAL_TEXT_HERO_CASTS_SPELL_FORMAT],
                                akArtifactTraits[artifact].m_name, spellName);
        break;
    }
    default: {
        const char* heroName = Heroes[currControl] ? Heroes[currControl]->get_name() : "";
        if (targetName)
            result = format_string((*GameText)[GENERAL_TEXT_HERO_CASTS_SPELL_ON_TARGET_FORMAT],
                                    heroName, spellName,
                                    targetName);
        else
            result = format_string((*GameText)[GENERAL_TEXT_HERO_CASTS_SPELL_FORMAT],
                                    heroName, spellName);
        break;
    }
    }
    mainWindow->combat_message(result.c_str(), true, false);
}

// The effect sprite stays loaded until a different one is requested.
// Passing eSpellEffectNone releases it at the end of combat.
CSprite* combatManager::LoadSpellEffect(i32 effect)
{
    if (gCurLoadedSpellEffect != effect) {
        if (gCurLoadedSpellIcon)
            ResourceManager::Dispose(gCurLoadedSpellIcon);
        if (effect != eSpellEffectNone)
            gCurLoadedSpellIcon = ResourceManager::GetSprite(
                Era::spellPicture(effect, akSpellEffectTraits[effect].m_name));
        else
            gCurLoadedSpellIcon = NULL;
        gCurLoadedSpellEffect = effect;
    }
    return gCurLoadedSpellIcon;
}

TCreatureType get_elemental_type(SpellID spell)
{
    switch (spell) {
    case eSpellSummonFireElemental:
        return eCreatureFireElemental;
    case eSpellSummonEarthElemental:
        return eCreatureEarthElemental;
    case eSpellSummonWaterElemental:
        return eCreatureWaterElemental;
    case eSpellSummonAirElemental:
        return eCreatureAirElemental;
    default:
        return eCreatureNone;
    }
}

bool combatManager::AbleToSummonElemental(SpellID spell, i32 side)
{
    // Retail bug: numArmies never goes down. After 20 stacks no elemental
    // can be summoned, although AddArmy could reuse a dead one's slot.
    if (numArmies[side] >= MAX_COMBAT_ARMIES)
        return false;
    if (Era::spellLimits(spell).mixedSummons || SummonedElemental[side] == eCreatureNone)
        return true;
    return get_elemental_type(spell) == SummonedElemental[side];
}

i32 combatManager::GetSpellWallHex(i32 base_index, i32 row_offset, i32 side)
{
    // The first step goes diagonally toward the opposing side.
    // From Advanced mastery the second step comes back over the base.
    //
    //                   side 0      side 1
    //    two rows up       2           2
    //    one row up         1         1
    //    target            0           0
    i32 hex = base_index;
    if (row_offset == SPELL_WALL_FIRST_ROW) {
        hex -= COMBAT_GRID_ROW_STRIDE;
        if (RowIsOdd(GridY(base_index))) {
            if (side == COMBAT_DEFENDER)
                --hex;
        } else if (side == COMBAT_ATTACKER) {
            ++hex;
        }
    } else if (row_offset == SPELL_WALL_SECOND_ROW) {
        hex -= SPELL_WALL_SECOND_ROW * COMBAT_GRID_ROW_STRIDE;
    }
    return hex;
}
