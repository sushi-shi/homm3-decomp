#include "va.h"
#include "includes.h"
#include "misc.h"  // FLAGGED FOR CLEANUP (accepted for 100%): placed early for InitiateSpell's call order

#include <math.h>
#include <stdlib.h>
#include <stdio.h>
#include "platform.h"

#include "spells.h"

#include "army.h"
#include "armygrp.h"
#include "bitmap16.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "creaturetype.h"
#include "csprite.h"
#include "drawing.h"
#include "forcefeedback.h"
#include "game.h"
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

static int handle_sacrifice_beneficiary(message& msg);
static int HandleCastSacrifice(message& msg);
static int HandleCastSpell(message& msg);
static int HandleCastWallSpell(message& msg);
static int HandleCastTeleport(message& msg);
static int HandleGetTeleportDestination(message& msg);
static void mark_area_highlights(SpellID spell, TSkillMastery mastery, long hex);
static int updateSpellTarget(long hex);

// Teleport prompts for a destination after the first click.
//
// Evidence: InitiateSpell writes this flag and SpellTargetMessage reads
// it, the only references to 0x6a3cac. The name is Heroes II's.
DATA(0x006a3cac)
static bool bInTeleportGetDest;

// The Orb of Inhibition prevents opening the book. Its message names
// the holder. The Recanter's Cloak check comes after spell selection
// and names the hero trying to cast.
VA(0x0059e900, 0x34F)
DC_ADDRESS(0x14ea14, 0x2a8)
MAC_ADDRESS(0x18ef48, 0x368)
DC_LOC(97, 69)
SpellID combatManager::ViewSpells() const
{
    int i;

    if (!Heroes[currControl])
        return eSpellNone;

    // SoD 3.1 (replaced in Complete): The hero could reopen the book
    // after casting. English 3.2 and Complete check the per-round limit.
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
                    (*GameText)[GENERAL_TEXT_ANTI_MAGIC_ARTIFACT_FORMAT], Heroes[i]->name,
                    akArtifactTraits[eArtifactOrbOfInhibition].m_name)
                    .c_str(),
                NORMAL_DIALOG_DEFAULT);
            return eSpellNone;
        }
    }

    // Close the book before showing any reason the spell cannot be cast.
    {
        TSpellbookWindow spell_book_window(*Heroes[currControl],
                                   ArmyGroups[1 - currControl],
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
        for (int j = 0; j < NUM_SIDES; ++j) {
            if (Heroes[j]
                && Heroes[j]->IsWieldingArtifact(eArtifactRecantersCloak)) {
                std::string msg = format_string(
                    (*GameText)[GENERAL_TEXT_ARTIFACT_BLOCKS_HIGH_LEVEL_SPELLS_FORMAT],
                    akArtifactTraits[eArtifactRecantersCloak].m_name,
                    Heroes[currControl]->name);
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
//
// Evidence: Dreamcast marks this helper file-local. Mac retains it
// between ViewSpells and updateSpellTarget. Complete places it just
// after its first caller.
VA(0x0059f8a0, 0x293)
DC_ADDRESS(0x152240, 0x242)
MAC_ADDRESS(0x18f2b0, 0x288)
DC_LOC(2061, 67)
static void mark_area_highlights(SpellID spell, TSkillMastery mastery, long hex)
{
    army_array targets;
    int i;
    bool changed = false;
    int side;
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
        std::vector<long> hexes;
        if (spell == eSpellBerserk) {
            gpCombatManager->mark_berserk_area_effect(hex, mastery, hexes);
        } else {
            long radius = spell == eSpellFireblast ? 2 : 1;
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

// Evidence: Mac calls this helper from both targeting paths. Complete
// 0x59ee4f and 0x59eff6 use the global combat manager for the grid lookup.
MAC_ADDRESS(0x18f764, 0x48)
static int updateSpellTargetFromMouse()
{
    int x;
    int y;
    gpMouseManager->MouseCoords(x, y);
    int hex = gpCombatManager->GetGridIndex(x, y);
    return updateSpellTarget(hex);
}

// Set the next action immediately for spells without a target. Other
// spells run one or two mouse dialogs. Sacrifice selects the beneficiary
// before the donor. Teleport selects the stack before the destination.
//
// Evidence: Dreamcast has separate dialog and action branches for Land
// Mine and Earthquake. Mac retains both. The final default preserves
// the shared exits in the two pairs of targeting cases.
VA(0x0059ec50, 0xAA8)
DC_ADDRESS(0x14ecbc, 0x85e)
MAC_ADDRESS(0x18f7ac, 0x9b8)
DC_LOC(176, 335)
void combatManager::InitiateSpell(SpellID spellToCast, TSpellCasterType creatureSpell)
{
    // SoD 3.1 (replaced in Complete): English 3.2 and Complete also
    // check the per-round limit before accepting the spell.
    //
    // Retail bug: this also refuses a Faerie Dragon's spell from the F key
    // or the Cast button once the hero has cast one. A click on the enemy
    // works.
    if (bSpellsCast[currControl] && !DebugNoSpellLimit)
        return;
    if (spellToCast == eSpellNone)
        return;

    giNextAction = COMBAT_ACTION_NONE;
    giNextActionExtra = -1;
    giNextActionGridIndex = INVALID_HEX_INDEX;
    giNextActionGridIndex2 = INVALID_HEX_INDEX;

    // Retail bug: a Faerie Dragon can get here without a hero, for example
    // in the garrison of a town. There is no hero to ask, and the game
    // crashes.
    TSkillMastery mastery = Heroes[currControl]->get_spell_level(spellToCast,
                                                        m_magicTerrain);
    switch (spellToCast) {
    case eSpellQuicksand:
        giNextAction = COMBAT_ACTION_CAST_SPELL;
        giNextActionExtra = spellToCast;
        break;

    case eSpellLandMine:
        if (OnNativeTerrain[1 - currControl]) {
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
                if (target && spellToCast != eSpellDispel
                        && target->get_owning_side() != currControl
                        && !target->Is(creatureDead)) {
                    // Evidence: Windows checks the chance first. Mac
                    // 0x18facc rolls first in the same comparison.
                    if (target->get_backlash_chance() >= Random(1, 100)) {
                        TPickANumber picker(0, numArmies[currControl] - 1);
                        int picked;
                        do {
                            picked = picker.Pick();
                        } while (picked >= 0
                                 && (Armies[currControl][picked].Is(creatureDead)
                                     || Armies[currControl][picked].armyType
                                            == eCreatureArrowTower));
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
        int shadeLevel = gConfig.iCombatGridLevel;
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
        int shadeLevel = gConfig.iCombatGridLevel;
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
        if (!giNextAction)
            break;
        gpWindowManager->DoDialog(NULL, HandleCastSacrifice);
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
        } else {
            sprintf(gText, (*GameText)[GENERAL_TEXT_ELEMENTAL_SUMMON_LIMIT_FORMAT],
                    Heroes[currControl]->name,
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
//
// Evidence: SoD 3.1 /Od 0x69b270 already shares this operation between
// the first mouse check and subsequent movement.
VA(0x0059f700, 0x192)
MAC_ADDRESS(0x18f538, 0x22c)
static int updateSpellTarget(long hex)
{
    hero* castingHero =
        gpCombatManager->Heroes[gpCombatManager->currControl];
    SpellID spell = SpellID(gpCombatManager->giNextActionExtra);
    combatManager::TSpellCasterType creatureSpell = combatManager::TSpellCasterType(
        gpCombatManager->giNextAction == COMBAT_ACTION_ARMY_CAST_SPELL);
    unsigned int spellFlags = akSpellTraits[spell].m_flags;
    TSkillMastery mastery;
    bool markArea = false;
    int result = hex;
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
VA(0x0059fb40, 0x182)
DC_ADDRESS(0x14f51c, 0x18e)
MAC_ADDRESS(0x190164, 0x1f4)
DC_LOC(517, 47)
bool combatManager::check_landmine(long hex, army* current_army,
                                      bool is_walking)
{
    if (!current_army->numTroops)
        return false;
    if ((cell[hex].attributes & hexcell::IS_LANDMINE) == 0)
        return false;

    TObstacle* obstacle = &GetObstacle(hex);

    if (obstacle->IsVisible(current_army->get_owning_side()))
        return false;

    if (SpellCastWorkChance(eSpellLandMine, obstacle->owner, current_army,
                            false, true, eCasterHero) <= 0.0f)
        return false;

    if (is_walking)
        current_army->stop_sample(army::WALK_SAMPLE);

    long damage = obstacle->damage;
    int deaths = 0;
    damage = ModifySpellDamage(damage, eSpellLandMine,
                               Heroes[obstacle->owner],
                               current_army->get_controller(),
                               current_army, true);
    deaths = current_army->Damage(damage);

    damage_message(akSpellTraits[eSpellLandMine].m_name, 1, damage,
                   current_army, deaths);
    RemoveObstacle(cell[hex].obstacleIndex);

    SAMPLE2 mine_sample;

    if (!IsQuickCombat()) {
        mine_sample = LoadPlaySample(
            DATA_COMPGEN(0x00688410, landMineSoundName, "landkill.wav"));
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
VA(0x0059fcd0, 0x10E)
DC_ADDRESS(0x14f6ac, 0x12e)
MAC_ADDRESS(0x190358, 0x170)
DC_LOC(570, 34)
bool combatManager::check_fire_wall(long hex, army* current_army,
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

    long damage = obstacle->damage;
    int deaths = 0;
    damage = ModifySpellDamage(damage, eSpellFireWall,
                               Heroes[obstacle->owner],
                               current_army->get_controller(),
                               current_army, true);
    deaths = current_army->Damage(damage);

    damage_message(akSpellTraits[eSpellFireWall].m_name, 1, damage,
                   current_army, deaths);
    PowEffect(eSpellEffectNone, 1);

    if (current_army->numTroops > 0 && is_walking)
        current_army->play_sample(army::WALK_SAMPLE);
    checkRebirth();
    return true;
}

// Evidence: shoot_magic_arrow with a const target fits the SoD 3.1 jump table.
VA(0x0059fde0, 0x44)
MAC_ADDRESS(0x1904c8, 0x78)
OD_ADDRESS(0x69bc40, 0x56)
void combatManager::shoot_magic_arrow(int x, int y, const army* target)
{
    DATA(0x006421ec) static const char* const bolt_files[5] = { "c20spx0.def", "c20spx1.def", "c20spx2.def", "c20spx3.def", "c20spx4.def" };
    DATA(0x00642200) static const float angles[5] = { 0.0f, -16.0f, -34.0f, -56.0f, -83.0f };
    if (IsQuickCombat())
        return;
    ShootAnimatedMissile(x, y, target->MidX(), target->MidY(), 5,
                         angles, bolt_files);
}

// A hero spends mana before the spell's resistance roll. Creatures use
// their own power and mastery. Artifacts use the hero's casting animation
// but leave the round's spell available.
//
// Evidence: SoD 3.1 /Od 0x69bcb0 uses a shared damage local for the four
// direct hits and separate rows and durations for obstacles. Mac copies
// the four obstacle records before filling their variable fields.
// Dreamcast names the four insertions and both sample disposals.
//
// Evidence: The Force Field row address, Fire Wall's copy of the target,
// Bloodlust's shared counters, the Dispel iterator and Teleport's saved hex
// affect operand order in Complete. Moving a damage calculation or sharing
// an extra temporary changes the later Berserk or message code as well.
VA(0x0059fe30, 0x2A4F)
DC_ADDRESS(0x14f7dc, 0x2366)
MAC_ADDRESS(0x190540, 0x29f4)
DC_LOC(616, 1184)
void combatManager::CastSpell(SpellID spellId, int targetIndex,
                              TSpellCasterType bIsMonsterSpell,
                              int secondaryIndex, TSkillMastery monster_skill,
                              long monster_power)
{
    const int other_side = 1 - currControl;
    hero* castingHero = bIsMonsterSpell == eCasterCreature
        ? NULL : Heroes[currControl];
    hero* const other_hero = Heroes[other_side];
    const TSpellTraits* traits = &akSpellTraits[spellId];

    TSkillMastery mastery;
    if (!bIsMonsterSpell) {
        mastery = castingHero->get_spell_level(spellId, m_magicTerrain);
    } else {
        mastery = monster_skill;
        if (m_magicTerrain == MAGIC_TERRAIN_MAGIC_PLAINS)
            mastery = eMasteryExpert;
    }

    int mana_cost = 0;
    if (!bIsMonsterSpell) {
        if (!can_cast_spells(currControl, true)) {
            sprintf(gText, (*GameText)[GENERAL_TEXT_SPELL_INCANTATION_NO_EFFECT_FORMAT], castingHero->name);
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT);
            return;
        }

        if (other_hero
            && other_hero->SSLevel[eSecSkillEagleEye] > eMasteryNone
            && !other_hero->is_in_spellbook(spellId)
            && other_hero->SSLevel[eSecSkillEagleEye] + 1
                >= traits->m_level) {
            if (SRandom(1, 100)
                <= static_cast<int>(other_hero->GetEagleEyeChance()
                                    * 100.0f))
                EagleEyeSpellLearned[other_side].insert(spellId);
        }

        mana_cost = castingHero->GetManaCost(spellId,
                                              ArmyGroups[other_side],
                                              m_magicTerrain);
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
    } else {
        target = NULL;
    }

    // Duration bonuses extend lasting hero spells.
    long power;
    int castX;
    int castY;
    if (!bIsMonsterSpell) {
        power = iSideSpellPower[currControl];
        if (traits->m_flags & SPELL_FLAG_DURATION)
            power += castingHero->GetSpellDurationBonus();
    } else {
        power = monster_power;
    }

    if (!bIsMonsterSpell || bIsMonsterSpell == eCasterArtifact) {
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
        for (int frame = 0;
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
        SpellEffect(akSpellTraits[eSpellBacklash].m_effect, target, DEFAULT_FRAME_DELAY,
                    false);
        target = find_spell_target(
            spellId, other_side, secondaryIndex, false, bIsMonsterSpell);
        redirected = true;
    } else {
        redirected = false;
    }

    // Evidence: Dreamcast stores this result separately. Combining it
    // with the next test moves the failure path ahead of the switch.
    bool spellWorks;
    int damage;
    if (bIsMonsterSpell == eCasterCreature || !target)
        spellWorks = true;
    else
        spellWorks = SpellCastWorks(spellId, currControl, target, redirected,
                                     bIsMonsterSpell);

    if (spellWorks) {
        if (!IsQuickCombat())
            launch_sample(traits->m_sample);

        switch (spellId) {
    // Each pit or mine needs its own free hex. Stop when every
    // possible site has been tried.
    case eSpellQuicksand: {
        DATA(0x00642214) static const int hex_count[kNumMasteries + 1] = { 4, 4, 6, 8 };
        const int nhexes = hex_count[mastery];
        sample* sample2b;
        if (!IsQuickCombat())
            sample2b = ResourceManager::GetSample(
                DATA_COMPGEN(0x006884a0, quicksandSampleName,
                             "Quiksand.wav"));

        TPickANumber picker(0, COMBAT_GRID_CELLS - 1);
        for (int i = 0; i < nhexes; ++i) {
            int hex;
            do {
                hex = picker.Pick();
            } while (hex >= 0
                     && (InInvisibleColumn(hex)
                         || (cell[hex].attributes & hexcell::IS_OBSTACLIZED)
                         || cell[hex].HasArmy()
                         || cell[hex].iBodiesInHex > 0));
            if (hex < 0)
                break;

            HSAMPLE place_sample;
            if (!IsQuickCombat())
                place_sample = gpSoundManager->MemorySample(sample2b);

            SpellEffect(traits->m_effect, hex, DEFAULT_FRAME_DELAY, true);

            const TObstacleInfo* shape = &QuicksandInfo[0];
            TObstacle new_quicksand = {
                ResourceManager::GetSprite(shape->FileName),
                shape,
                static_cast<unsigned char>(hex),
                static_cast<signed char>(currControl),
                OnNativeTerrain[1 - currControl],
                0,
                0,
                eSpellEffectDispelQuicksand
            };
            Obstacles.push_back(new_quicksand);
            PlaceObstacle(new_quicksand, Obstacles.size() - 1, hex, hexcell::IS_QUICKSAND);
            DrawFrame();

            if (!IsQuickCombat())
                gpSoundManager->WaitSample(place_sample);
        }
        ShowSpellMessage(bIsMonsterSpell, spellId, NULL);
        if (!IsQuickCombat() && sample2b)
            ResourceManager::Dispose(sample2b);
        break;
    }

    case eSpellLandMine: {
        DATA(0x00642224) static const int hex_count[kNumMasteries + 1] = { 4, 4, 6, 8 };
        const int nhexes = hex_count[mastery];
        const int damage = ComputeSpellDamage(eSpellLandMine, power,
                                              mastery, NULL, NULL, NULL, false);
        sample* sample2b;
        if (!IsQuickCombat())
            sample2b = ResourceManager::GetSample(
                DATA_COMPGEN(0x00688490, landMineSampleName,
                             "landmine.wav"));

        TPickANumber picker(0, COMBAT_GRID_CELLS - 1);
        for (int i = 0; i < nhexes; ++i) {
            int hex;
            do {
                hex = picker.Pick();
            } while (hex >= 0
                     && (InInvisibleColumn(hex)
                         || (cell[hex].attributes & hexcell::IS_OBSTACLIZED)
                         || cell[hex].HasArmy()
                         || cell[hex].iBodiesInHex > 0));
            if (hex < 0)
                break;

            HSAMPLE place_sample;
            if (!IsQuickCombat())
                place_sample = gpSoundManager->MemorySample(sample2b);

            SpellEffect(traits->m_effect, hex, DEFAULT_FRAME_DELAY, true);

            const TObstacleInfo* shape = &LandMineInfo[0];
            TObstacle new_landmine = {
                ResourceManager::GetSprite(shape->FileName),
                shape,
                static_cast<unsigned char>(hex),
                static_cast<signed char>(currControl),
                OnNativeTerrain[1 - currControl],
                damage,
                0,
                eSpellEffectDispelLandMine
            };
            Obstacles.push_back(new_landmine);
            PlaceObstacle(new_landmine, Obstacles.size() - 1, hex, hexcell::IS_LANDMINE);
            DrawFrame();

            if (!IsQuickCombat())
                gpSoundManager->WaitSample(place_sample);
        }
        ShowSpellMessage(bIsMonsterSpell, spellId, NULL);
        if (!IsQuickCombat() && sample2b)
            ResourceManager::Dispose(sample2b);
        break;
    }

    case eSpellStoneWall: {
        const int duration = 2;
        SpellEffect(mastery >= eMasteryAdvanced ? eSpellEffectForcefield_3
                                               : eSpellEffectForcefield_2,
                    targetIndex, DEFAULT_FRAME_DELAY, true);
        const TObstacleInfo* shape = &(mastery < eMasteryAdvanced
            ? WallObstacleInfo[0] : WallObstacleInfo[1]);

        TObstacle new_wall = {
            ResourceManager::GetSprite(shape->FileName),
            shape,
            static_cast<unsigned char>(targetIndex),
            static_cast<signed char>(currControl),
            1,
            0,
            duration,
            mastery >= eMasteryAdvanced ? eSpellEffectDispelForcefield_3
                                       : eSpellEffectDispelForcefield_2
        };
        Obstacles.push_back(new_wall);
        PlaceObstacle(new_wall, Obstacles.size() - 1, targetIndex, hexcell::IS_STONEWALL | hexcell::IS_BLOCKED);
        ShowSpellMessage(bIsMonsterSpell, spellId, NULL);
        break;
    }

    case eSpellFireWall: {
        const int duration = 2;
        const int damage = ComputeSpellDamage(eSpellFireWall, power,
                                              mastery, NULL, NULL, NULL, false);
        const int n_hexes = (mastery >= eMasteryAdvanced) + 2;
        const TObstacleInfo* shape = &WallObstacleInfo[4];
        int hex = targetIndex;
        for (int i = SPELL_WALL_BASE_ROW; i < n_hexes; ++i) {
            // Retail bug: the flames rise on the target hex every time, not
            // on the hex of the wall that is placed next.
            SpellEffect(traits->m_effect, hex, DEFAULT_FRAME_DELAY, true);

            TObstacle new_wall = {
                ResourceManager::GetSprite(shape->FileName),
                shape,
                static_cast<unsigned char>(
                    GetSpellWallHex(targetIndex, i, currControl)),
                static_cast<signed char>(currControl),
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
        // Evidence: Mac 0x1912a0 calls shoot_magic_arrow.
        shoot_magic_arrow(castX, castY, target);
        damage = ComputeSpellDamage(eSpellMagicBolt, power,
                                    mastery, castingHero, other_hero,
                                    target, true);
        int deaths = target->Damage(damage);
        target->bShowPowEffect = true;
        PowEffect(traits->m_effect, 1);
        damage_message(traits->m_name, 1, damage, target, deaths);
        checkRebirth();
        break;
    }

    case eSpellIceRay: {
        DATA(0x00642234) static const char* const iceray_files[5] = { "c08spw0.def", "c08spw1.def", "c08spw2.def", "c08spw3.def", "c08spw4.def" };
        DATA(0x00642248) static const float angles[5] = { 0.0f, -16.0f, -34.0f, -56.0f, -83.0f };
        if (!IsQuickCombat()) {
            ShootAnimatedMissile(castX, castY, target->MidX(), target->MidY(),
                                 5, angles, iceray_files);
        }
        damage = ComputeSpellDamage(eSpellIceRay, power,
                                    mastery, castingHero, other_hero,
                                    target, true);
        int deaths = target->Damage(damage);
        SAMPLE2 iceray_sample;
        if (!IsQuickCombat()) {
            iceray_sample = LoadPlaySample(
                DATA_COMPGEN(0x00688480, iceRaySampleName,
                             "IceRayEx.wav"));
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
                                    target, true);
        int deaths = target->Damage(damage);
        target->bShowPowEffect = true;
        PowEffect(traits->m_effect, 1);
        damage_message(traits->m_name, 1, damage, target, deaths);
        checkRebirth();
        break;
    }

    case eSpellDecay: {
        damage = ComputeSpellDamage(eSpellDecay, power,
                                    mastery, castingHero, other_hero,
                                    target, true);
        int deaths = target->Damage(damage);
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
        int damage;
        bool multiple_victims = false;
        for (int iGroup = 0; iGroup < NUM_SIDES; ++iGroup) {
            for (int iIndex = 0; iIndex < numArmies[iGroup]; ++iIndex) {
                army* targetArmy = &Armies[iGroup][iIndex];
                if (SpellCastWorks(eSpellDeathRipple, currControl,
                                   targetArmy, false, bIsMonsterSpell)) {
                    ArmyEffected[iGroup][iIndex] = true;
                    damage = ComputeSpellDamage(
                        eSpellDeathRipple, power, mastery,
                        castingHero, targetArmy->get_controller(),
                        targetArmy, false);
                    targetArmy->Damage(damage);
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
                                           castingHero, NULL, NULL, false));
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
        int damage;
        bool multiple_victims = false;
        for (int iGroup = 0; iGroup < NUM_SIDES; ++iGroup) {
            for (int iIndex = 0; iIndex < numArmies[iGroup]; ++iIndex) {
                army* targetArmy = &Armies[iGroup][iIndex];
                if (SpellCastWorks(eSpellSacredBreath, currControl,
                                   targetArmy, false, bIsMonsterSpell)) {
                    ArmyEffected[iGroup][iIndex] = true;
                    damage = ComputeSpellDamage(
                        eSpellSacredBreath, power, mastery,
                        castingHero, targetArmy->get_controller(),
                        targetArmy, false);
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
                                           castingHero, NULL, NULL, false));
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
        for (int frame = 10; frame > 0; --frame) {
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
            int frame;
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
            int side;
            int index;
            for (side = 0; side < NUM_SIDES; ++side) {
                for (index = 0; index < numArmies[side]; ++index) {
                    if (ArmyEffected[side][index]) {
                        Armies[side][index].sMonInfo.attributes |= creatureRedColoring;
                        MarkCreatureEffect(side, index);
                    }
                }
            }
            ComputeMaxExtent();

            int frame;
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
            for (int side = 0; side < NUM_SIDES; ++side) {
                for (int index = 0; index < numArmies[side]; ++index) {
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

            for (TObstacle* it = Obstacles.begin();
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
            for (int index = 0; index < numArmies[currControl]; ++index) {
                army& this_army = Armies[currControl][index];
                if (!this_army.spellInfluence[eSpellHypnotize]
                    && ValidSpellTargetArmy(eSpellCure, currControl,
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
        Resurrect(spellId, target->gridIndex, power, mastery,
                  castingHero);
        break;

    // The donor's base hit points help determine how many hit points
    // to restore. Its current hit points determine the lethal damage.
    case eSpellSacrifice: {
        if (!ValidHex(secondaryIndex))
            break;
        army* sacrifice_army = cell[secondaryIndex].get_army();
        long hitPointsResurrected =
            (power + traits->m_mastery_bonus[mastery]
             + akCreatureTypeTraits[sacrifice_army->armyType].hitPoints)
            * sacrifice_army->numTroops;
        sacrifice_army->Damage(sacrifice_army->numTroops
                               * sacrifice_army->sMonInfo.hitPoints);
        sacrifice_army->sMonInfo.attributes |= creatureSacrificed;
        sacrifice_army->bShowPowEffect = true;
        ShowSpellMessage(bIsMonsterSpell, spellId, sacrifice_army);
        PowEffect(eSpellEffectSacrifice_Slay, 1);
        Resurrect(target, hitPointsResurrected, false);
        break;
    }

    // Display the actual loss of defense after applying the hero's
    // specialty and the zero lower bound.
    case eSpellDisruptiveRay: {
        DATA(0x0064225c) static const char* const ray_files[1] = { "c07spA0.def" };
        DATA(0x00642260) static const float angles[1] = { 0.0f };
        if (!IsQuickCombat()) {
            ShootAnimatedMissile(castX, castY, target->MidX(),
                                 target->MidY(), 1,
                                 angles,
                                 ray_files);
        }
        const int previous_skill = target->sMonInfo.defenseSkill;
        target->sMonInfo.defenseSkill -= traits->m_mastery_bonus[mastery];
        if (castingHero) {
            target->sMonInfo.defenseSkill -= castingHero->GetHeroSpellBonus(
                eSpellDisruptiveRay, target->sMonInfo.level,
                traits->m_mastery_bonus[mastery]);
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
        gpWindowManager->SaveFizzleSourceX(0, 0, SCREEN_WIDTH, COMBAT_AREA_HEIGHT);
        target->remove_aura();
        target->remove_binding();
        target->CancelIndividualSpell(eSpellBind);
        RemoveArmyFromGrid(*target);
        if (target->Is(creatureDoubleWide)) {
        // Dead in retail (never read; SoD 3.1 /Od 0x69bcb0, confirmed in Complete):
        // The chosen hex before fitting a wide stack.
        //
        // Evidence: Omitting the saved hex changes two later stores
        // to ArmyEffected in Complete.
            int previous_hex = targetIndex;
            target->CanFit(targetIndex, 1, &targetIndex);
        }
        // Retail bug: nobody lowers the gate. A defender's stack sent into
        // the gateway stands inside the closed gate.
        PlaceArmyInGrid(*target, targetIndex);
        target->gridIndex = targetIndex;
        target->add_aura();
        DrawFrame(false);
        gpWindowManager->FizzleForwardX(
            0, 0, SCREEN_WIDTH, COMBAT_AREA_HEIGHT, USE_DEFAULT_FADE_TIME);
        break;

    // Without a dispel animation, fade only the rectangle occupied
    // by the obstacle.
    case eSpellRemoveObstacle: {
        int obstacleIndex = cell[targetIndex].obstacleIndex;
        TSpellEffectID replacementEffect = Obstacles[obstacleIndex].dispel_effect;
        SpellEffect(traits->m_effect, targetIndex, DEFAULT_FRAME_DELAY, false);
        if (replacementEffect == eSpellEffectNone) {
            SaveBiggestExtent = true;
            ComputeExtentOnly = 1;
            DrawObstacle(cell[targetIndex]);
            ComputeExtentOnly = 0;
            SaveBiggestExtent = false;
            gpWindowManager->SaveFizzleSourceX(Extent);
            RemoveObstacle(obstacleIndex);
            DrawFrame(false);
            gpWindowManager->FizzleForwardX(Extent, USE_DEFAULT_FADE_TIME);
        } else {
            RemoveObstacle(obstacleIndex);
            // Retail bug: the hex under the pointer need not be the
            // obstacle's own. A Force Field removed by another of its hexes
            // fades in the wrong place.
            SpellEffect(replacementEffect, targetIndex, DEFAULT_FRAME_DELAY, false);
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
        const int previous_skill = target->sMonInfo.defenseSkill;
        target->sMonInfo.defenseSkill -= 3;
        if (target->sMonInfo.defenseSkill < 0)
            target->sMonInfo.defenseSkill = 0;
        SpellEffect(traits->m_effect, target, DEFAULT_FRAME_DELAY, false);
        if (!IsQuickCombat()) {
            // Dead in retail (never read; SoD 3.1 /Od 0x69e52e, confirmed in Complete):
            // The old Disrupting Ray message goes to gText. The combat
            // log uses the separate Acid Breath message below.
            sprintf(gText, (*GameText)[GENERAL_TEXT_COMBAT_DISRUPTING_RAY_FORMAT],
                    previous_skill - target->sMonInfo.defenseSkill);
            mainWindow->combat_message(
                format_string(DATA_COMPGEN(
                                  0x00688450, acidBreathDefenseFormat,
                                  "Acid breath reduces the defense of the %s by %i"),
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
    for (int side = 0; side < NUM_SIDES; ++side) {
        for (int index = 0; index < numArmies[side]; ++index) {
            army* currentArmy = &Armies[side][index];
            currentArmy->bSomeUnitsDamaged = false;
            currentArmy->iDrawPriority = DP_NORMAL;
            currentArmy->bShowAttackFrames = false;
            currentArmy->numTroopsToShowOverride = army::NO_TROOP_COUNT_OVERRIDE;
        }
    }

    if (!bIsMonsterSpell || bIsMonsterSpell == eCasterArtifact) {
        int nframes = cmbtHero[currControl]->GetNumFrames(chs_cast);
        for (int frame = sCmbtHero[akHeroClassTraits[castingHero->hero_class].m_townType][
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
        int manaRecovered = mana_cost / FAMILIAR_MANA_DIVISOR;
        int numFamiliars = 0;
        // Retail bug: Both rows use the opposing army's length. This
        // can miss hypnotized Familiars in the caster's later slots.
        //
        // Evidence: Complete 0x5a21b2 reads the count once before the
        // row loop. SoD 3.1 /Od 0x69e803 and 0x69e812 index the count
        // and the stack using different sides.
        for (int side = 0; side < NUM_SIDES; ++side) {
            for (int index = 0; index < numArmies[other_side]; ++index) {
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
                SAMPLE2 drainSample = LoadPlaySample(DATA_COMPGEN(
                    0x00688430, magicChannelDrainSampleName,
                    "MagChDrn.wav"));
                SpellEffect(eSpellEffectMagicChannel_Spew,
                            currControl ? COMBAT_GRID_LAST_COLUMN : 0,
                    DEFAULT_FRAME_DELAY, false);
                SAMPLE2 fillSample = LoadPlaySample(DATA_COMPGEN(
                    0x00688420, magicChannelFillSampleName,
                    "MagChFil.wav"));
                SpellEffect(eSpellEffectMagicChannel_Suck,
                            currControl ? 0 : COMBAT_GRID_LAST_COLUMN,
                    DEFAULT_FRAME_DELAY, false);
                WaitEndSample(drainSample);
                WaitEndSample(fillSample);
            }
        }
    }
}

// Keep the caller's prompt unless the spell or target provides a more
// specific reason to reject the cast.
VA(0x005a2880, 0x3D5)
DC_ADDRESS(0x151b44, 0x310)
MAC_ADDRESS(0x192f34, 0x304)
OD_ADDRESS(0x69f750, 0x2f7)
DC_LOC(1807, 40)
std::string combatManager::get_failure_reason(SpellID spell, const char* msg,
                                              long hex)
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
                                  Heroes[currControl], NULL) <= 0.0) {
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

VA(0x005a2c60, 0x9B)
DC_ADDRESS(0x151e54, 0x40)
MAC_ADDRESS(0x193238, 0x70)
OD_ADDRESS(0x69fb10, 0x86)
DC_LOC(1852, 3)
void combatManager::display_failure_reason(SpellID spell, const char* msg,
                                           long hex)
{
    mainWindow->combat_message(get_failure_reason(spell, msg, hex).c_str(),
                                 false, false);
}

// Each targeting dialog remembers the last hex under the mouse.
//
// Evidence: Dreamcast records the handler statics. Complete stores
// their initial invalid indices in handler order at 0x68831c..0x688338.
VA(0x005a2d00, 0x184)
DC_ADDRESS(0x151e94, 0x1c6)
MAC_ADDRESS(0x1932a8, 0x238)
OD_ADDRESS(0x69fbc0, 0x21b)
DC_LOC(1862, 90)
static int handle_sacrifice_beneficiary(message& msg)
{
    DATA(0x0068831c) static int last_index = combatManager::INVALID_HEX_INDEX;
    DATA(0x006a3cd4) static bool valid_target = false;
    hero* castingHero =
        gpCombatManager->Heroes[gpCombatManager->currControl];
    switch (msg.id) {
    case MESSAGE_MOUSE_MOVE: {
        long hex = gpCombatManager->GetGridIndex(msg.codeX, msg.codeY);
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

VA(0x005a2e90, 0x1D4)
DC_ADDRESS(0x15205c, 0x1e2)
MAC_ADDRESS(0x1934e0, 0x270)
OD_ADDRESS(0x69fe70, 0x261)
DC_LOC(1961, 94)
static int HandleCastSacrifice(message& msg)
{
    DATA(0x00688320) static int last_index = combatManager::INVALID_HEX_INDEX;
    DATA(0x006a3cd8) static int index_is_valid = 0;
    hero* castingHero =
        gpCombatManager->Heroes[gpCombatManager->currControl];
    switch (msg.id) {
    case MESSAGE_MOUSE_MOVE: {
        long hex = gpCombatManager->GetGridIndex(msg.codeX, msg.codeY);
        if (hex != last_index) {
            TSkillMastery mastery = castingHero->get_spell_level(
                eSpellSacrifice, gpCombatManager->m_magicTerrain);
            last_index = hex;
            if (gpCombatManager->ValidSpellTarget(eSpellSacrifice, mastery, hex,
                                                  gpCombatManager->currControl,
                                                  false, combatManager::eCasterHero)
                && gpCombatManager->cell[hex].get_army()
                    != gpCombatManager->cell[gpCombatManager->giNextActionGridIndex]
                           .get_army()) {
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

DC_ADDRESS(0x152484, 0xd4)
MAC_ADDRESS(0x193750, 0x90)
DC_LOC(2133, 15)
static void clear_area_highlights()
{
    for (int side = 0; side < combatManager::NUM_SIDES; side++) {
        int i;
        army* thisArmy = gpCombatManager->Armies[side];
        for (i = 0; i < gpCombatManager->numArmies[side]; i++, thisArmy++) {
            if (thisArmy->Is(creatureDead))
                continue;
            thisArmy->set_inside_area_effect(false);
        }
    }
}

VA(0x005a3070, 0x1D8)
DC_ADDRESS(0x152558, 0x262)
MAC_ADDRESS(0x1937e0, 0x148)
OD_ADDRESS(0x6a0170, 0x15a)
DC_LOC(2159, 98)
static int HandleCastSpell(message& msg)
{
    DATA(0x00688324) static int indexToCastOn = combatManager::INVALID_HEX_INDEX;
    gpCombatManager->do_animations();
    switch (msg.id) {
    case MESSAGE_MOUSE_MOVE: {
        if (gpInputManager->PeekEvent().id == MESSAGE_MOUSE_MOVE)
            break;
        long hex = gpCombatManager->GetGridIndex(msg.codeX, msg.codeY);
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
//
// Evidence: Complete writes indexToCastOn only at 0x5a3324 and 0x5a341e.
// SoD 3.1 /Od does the same at 0x6a051e and 0x6a05af. Dreamcast builds
// a temporary empty vector to clear the preview. CodeWarrior and Clang
// need a named object for the mutable reference.
VA(0x005a3250, 0x31C)
DC_ADDRESS(0x1527bc, 0x258)
MAC_ADDRESS(0x193928, 0x2a8)
DC_LOC(2266, 91)
static int HandleCastWallSpell(message& msg)
{
    DATA(0x00688328) static int indexToCastOn = combatManager::INVALID_HEX_INDEX;
    SpellID spell = static_cast<SpellID>(gpCombatManager->giNextActionExtra) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */;
    // Dead in retail (never read; SoD 3.1 /Od 0x6a042e, unconfirmed in Complete):
    // The spell's targeting flags.
    const unsigned int attributes = akSpellTraits[spell].m_flags;
    hero* castingHero =
        gpCombatManager->Heroes[gpCombatManager->currControl];
    gpCombatManager->do_animations();
    switch (msg.id) {
    case MESSAGE_MOUSE_MOVE: {
        if (gpInputManager->PeekEvent().id == MESSAGE_MOUSE_MOVE)
            break;
        long hex = gpCombatManager->GetGridIndex(msg.codeX, msg.codeY);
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
            if (gConfig.bCombatShowMouseHex
                && spell != eSpellStoneWall) {
                std::vector<long> hexes;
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
                && spell != eSpellStoneWall) {
#if defined(HOMM3_TARGET_MAC) || defined(__clang__)
                std::vector<long> hexes;
                gpCombatManager->UpdateMouseGrid(hex, hexes, false);
#else
                gpCombatManager->UpdateMouseGrid(hex, std::vector<long>(), false);
#endif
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
    case MESSAGE_RIGHT_BUTTON_DOWN:
        gpCombatManager->giNextAction = COMBAT_ACTION_NONE;
        msg.id = MESSAGE_WIDGET;
        msg.codeX = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    }
    return MESSAGE_DISPATCH_CONSUME;
}

VA(0x005a3570, 0x184)
DC_ADDRESS(0x152a14, 0x166)
MAC_ADDRESS(0x193bd0, 0x228)
DC_LOC(2367, 90)
static int HandleCastTeleport(message& msg)
{
    DATA(0x0068832c) static int army_hex = combatManager::INVALID_HEX_INDEX;
    DATA(0x00688330) static int previous_hex = combatManager::INVALID_HEX_INDEX;
    switch (msg.id) {
    case MESSAGE_MOUSE_MOVE: {
        long hex = gpCombatManager->GetGridIndex(msg.codeX, msg.codeY);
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
VA(0x005a3700, 0xC3)
DC_ADDRESS(0x152b7c, 0x102)
MAC_ADDRESS(0x193df8, 0x114)
DC_LOC(2463, 24)
bool combatManager::is_valid_teleport(const army* this_army, long new_hex)
{
    int oldHex = this_army->gridIndex;
    if (new_hex == oldHex)
        return false;
    if (!this_army->CanFit(new_hex, 0, NULL))
        return false;

    hero* castingHero = Heroes[currControl];
    TSkillMastery mastery = castingHero
        ? castingHero->get_spell_level(eSpellTeleport, m_magicTerrain) : eMasteryNone;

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
VA(0x005a37d0, 0x17C)
DC_ADDRESS(0x152c80, 0x16c)
MAC_ADDRESS(0x193f0c, 0x214)
DC_LOC(2497, 94)
static int HandleGetTeleportDestination(message& msg)
{
    DATA(0x00688334) static int destination_hex = combatManager::INVALID_HEX_INDEX;
    DATA(0x00688338) static int previous_hex = combatManager::INVALID_HEX_INDEX;
    switch (msg.id) {
    case MESSAGE_MOUSE_MOVE: {
        long hex = gpCombatManager->GetGridIndex(msg.codeX, msg.codeY);
        if (hex != previous_hex) {
            long sourceHex = gpCombatManager->giNextActionGridIndex;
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
//
// Evidence: Dreamcast has separate scopes for both choices. SoD 3.1
// /Od 0x6a0e50 stores the result after selection. Merging the branches
// makes VC6 expand this helper in all three main callers.
VA(0x005a3950, 0x68)
DC_ADDRESS(0x152dec, 0xee)
MAC_ADDRESS(0x194120, 0xd8)
DC_LOC(2604, 30)
army* combatManager::find_spell_target(SpellID spell, long side, long hex,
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
            target = find_resurrection_target(side, hex, creature_spell);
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

// An army target needs some chance of success. Remove Obstacle starts
// with ordinary obstacles, adds Fire Wall at Advanced and allows all
// obstacles at Expert. A new wall needs every hex in its shape free.
//
// Evidence: Dreamcast names attributes and base_row_is_odd. Mac retains
// find_spell_target, ValidSpellTargetArmy and GetSpellWallHex. Complete
// forms each cell address before the range and boundary checks and tests
// mastery against Advanced for both wall sizes.
VA(0x005a39c0, 0x2B4)
DC_ADDRESS(0x152edc, 0x228)
MAC_ADDRESS(0x1941f8, 0x3a4)
DC_LOC(2645, 107)
bool combatManager::ValidSpellTarget(SpellID spellId, TSkillMastery mastery,
                                     int targetIndex,
                                     int casting_side,
                                     bool first_target,
                                     TSpellCasterType creature_spell)
{
    if (!ValidHex(targetIndex))
        return false;
    const unsigned int attributes = akSpellTraits[spellId].m_flags;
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
            }
        }
        return false;
    } else if (spellId == eSpellFireWall) {
        long wallCells = mastery < eMasteryAdvanced ? 2 : 3;
        for (long i = SPELL_WALL_BASE_ROW; i < wallCells; i++) {
            long hex = GetSpellWallHex(targetIndex, i, currControl);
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
        for (long i = 0; i < shape->numSquares; i++) {
            long hex = targetIndex + shape->sOffsets[i];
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

VA(0x005a3c80, 0x3A)
DC_ADDRESS(0x153104, 0x54)
MAC_ADDRESS(0x19459c, 0x3c)
OD_ADDRESS(0x6a1370, 0x53)
DC_LOC(2768, 3)
bool combatManager::ValidSpellTargetArmy(SpellID spellId,
                                         int casting_side,
                                         const army* targetArmy,
                                         bool first_target,
                                         TSpellCasterType creature_spell) const
{
    return SpellCastWorkChance(spellId, casting_side, targetArmy, false,
                               first_target, creature_spell) > 0.0;
}

// A wounded stack takes precedence over bodies beneath it. On an empty
// hex, search from the most recent death back. A wide stack needs both
// of its original hexes clear.
//
// Evidence: Dreamcast gives tcell the type const hexcell& in all three
// target selectors.
VA(0x005a3cc0, 0x175)
DC_ADDRESS(0x153158, 0x1a0)
MAC_ADDRESS(0x1945d8, 0x1b0)
DC_LOC(2781, 77)
army* combatManager::find_resurrection_target(int iArmyGroup, int targetIndex,
                                              TSpellCasterType creature_spell)
{
    if (!ValidHex(targetIndex))
        return NULL;
    const hexcell& tcell = cell[targetIndex];
    if (tcell.HasArmy()) {
        army* target = tcell.get_army();
        if (target->get_owning_side() == iArmyGroup
            && target->Is(creatureAlive)
            && target->numTroops < target->origNumTroops
            && ValidSpellTargetArmy(eSpellResurrection, iArmyGroup, target, true,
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
        for (int i = tcell.iBodiesInHex - 1; i >= 0; i--) {
            int group = tcell.deadArmyGroup[i];
            int index = tcell.deadArmyIndex[i];
            army* corpse = &Armies[group][index];
            if (group != iArmyGroup || !corpse->Is(creatureAlive))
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
            if (!ValidSpellTargetArmy(eSpellResurrection, iArmyGroup, corpse, true,
                                      creature_spell))
                continue;
            return corpse;
        }
    }
    return NULL;
}

// A Pit Lord raises Demons from a friendly corpse. This requires an
// empty hex and bypasses the normal spell resistance check.
VA(0x005a3e40, 0x10D)
DC_ADDRESS(0x1532f8, 0x108)
MAC_ADDRESS(0x194788, 0x100)
DC_LOC(2866, 51)
army* combatManager::find_demonic_resurrection_target(int iArmyGroup, int targetIndex)
{
    if (!ValidHex(targetIndex))
        return NULL;
    const hexcell& tcell = cell[targetIndex];
    if ((tcell.attributes & hexcell::IS_BLOCKED) || tcell.HasArmy())
        return NULL;
    for (int i = tcell.iBodiesInHex - 1; i >= 0; i--) {
        int deadSide = tcell.deadArmyGroup[i];
        int deadSlot = tcell.deadArmyIndex[i];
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

VA(0x005a3f50, 0x171)
DC_ADDRESS(0x153400, 0x180)
MAC_ADDRESS(0x194888, 0x1ac)
DC_LOC(2926, 82)
army* combatManager::find_animate_dead_target(int iArmyGroup, int targetIndex)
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
        for (int i = tcell.iBodiesInHex - 1; i >= 0; i--) {
            int group = tcell.deadArmyGroup[i];
            int index = tcell.deadArmyIndex[i];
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
VA(0x005a40d0, 0x9B)
DC_ADDRESS(0x153580, 0xb8)
MAC_ADDRESS(0x194a34, 0x114)
DC_LOC(3078, 18)
bool combatManager::HasValidSpellTarget(SpellID spellId, TSkillMastery mastery,
                                        int casting_side,
                                        bool first_target,
                                        TSpellCasterType creature_spell)
{
    for (int i = 0; i < COMBAT_GRID_CELLS; i++) {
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
DC_ADDRESS(0x153638, 0x54)
MAC_ADDRESS(0x194b48, 0x64)
DC_LOC(3103, 12)
tagPOINT combatManager::hex_to_point(long hex)
{
    long col = GridX(hex);
    long row = GridY(hex);
    tagPOINT result;
    result.x = col - (row + 1) / 2;
    result.y = col + row / 2;
    return result;
}

DC_ADDRESS(0x15368c, 0x48)
MAC_ADDRESS(0x194bac, 0x5c)
DC_LOC(3121, 10)
long combatManager::point_to_hex(tagPOINT point)
{
    long x = (point.x + point.y + 1) / 2;
    long y = point.y - point.x;
    if (x <= 0 || x >= COMBAT_GRID_LAST_COLUMN)
        return INVALID_HEX_INDEX;
    if (y < 0 || y >= COMBAT_GRID_ROW_COUNT)
        return INVALID_HEX_INDEX;
    return GetHexIndex(x, y);
}

DC_ADDRESS(0x1536d4, 0x60)
MAC_ADDRESS(0x194c08, 0xd0)
DC_LOC(3138, 13)
long combatManager::get_distance(tagPOINT start, tagPOINT stop)
{
    long dx = stop.x - start.x;
    long dy = stop.y - start.y;
    if ((dx < 0) == (dy < 0))
        return max(abs(dx), abs(dy));
    return abs(dx) + abs(dy);
}

// Sweep the square on the two diagonal axes. The distance test cuts off
// its opposite corners to leave the hexagonal area of the spell.
VA(0x005a4170, 0x2B4)
DC_ADDRESS(0x153734, 0xa4)
MAC_ADDRESS(0x194cd8, 0x170)
OD_ADDRESS(0x6a1df0, 0xe2)
DC_LOC(3159, 18)
void combatManager::mark_area_effect(long target_hex, long radius,
                                     bool include_center,
                                     std::vector<long>& result)
{
    // Distance from the selected hex. The radius-two footprint
    // covers 19 hexes. Frost Ring uses only the six marked 1.
    //
    //           2 2 2
    //          2 1 1 2
    //         2 1 0 1 2
    //          2 1 1 2
    //           2 2 2
    long hex;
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
VA(0x005a4430, 0x2B8)
DC_ADDRESS(0x1537d8, 0xac)
MAC_ADDRESS(0x194e48, 0x184)
DC_LOC(3185, 21)
void combatManager::mark_berserk_area_effect(long target_hex, TSkillMastery mastery,
                                             std::vector<long>& result)
{
    DATA(0x00642264) static const int radius[kNumMasteries + 1] = { 0, 0, 1, 2 };
    long hex;
    tagPOINT center = hex_to_point(target_hex);
    tagPOINT point;
    for (point.x = center.x - radius[mastery];
         point.x <= center.x + radius[mastery]; point.x++) {
        for (point.y = center.y - radius[mastery];
             point.y <= center.y + radius[mastery]; point.y++) {
            if (get_distance(point, center) <= radius[mastery]) {
                hex = point_to_hex(point);
                if (ValidHex(hex))
                    result.push_back(hex);
            }
        }
    }
}

// Fire Wall starts on the selected hex and grows up the battlefield.
DC_ADDRESS(0x153884, 0x80)
MAC_ADDRESS(0x194fcc, 0xdc)
DC_LOC(3214, 5)
void combatManager::mark_wall_area_effect(long target_hex,
                                          TSkillMastery mastery,
                                          std::vector<long>& result)
{
    int rows = mastery < eMasteryAdvanced ? 2 : 3;
    for (int i = SPELL_WALL_BASE_ROW; i < rows; i++) {
        long hex = GetSpellWallHex(target_hex, i, currControl);
        result.push_back(hex);
    }
}

// A wide stack can occupy two affected hexes. Record it only once.
VA(0x005a46f0, 0x113)
DC_ADDRESS(0x153904, 0xf8)
MAC_ADDRESS(0x1950a8, 0x190)
OD_ADDRESS(0x6a20d0, 0x154)
DC_LOC(3227, 33)
void combatManager::mark_area_effect(long target_hex, long radius,
                                         bool include_center,
                                         army_array& result)
{
    std::vector<long> hex_list;
    mark_area_effect(target_hex, radius, include_center, hex_list);
    ClearEffects();
    int i = hex_list.size();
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

VA(0x005a4810, 0x10F)
DC_ADDRESS(0x1539fc, 0xee)
MAC_ADDRESS(0x195238, 0x188)
OD_ADDRESS(0x6a2280, 0x150)
DC_LOC(3265, 33)
void combatManager::mark_berserk_area_effect(long target_hex,
                                             TSkillMastery mastery,
                                             army_array& result)
{
    std::vector<long> hex_list;
    mark_berserk_area_effect(target_hex, mastery, hex_list);
    ClearEffects();
    int i = hex_list.size();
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

VA(0x005a4920, 0x42)
DC_ADDRESS(0x153aec, 0x72)
MAC_ADDRESS(0x1953c0, 0x64)
DC_LOC(3303, 13)
void combatManager::mark_area_effect(SpellID spell, long target_hex,
                                     TSkillMastery mastery, army_array& result)
{
    if (spell == eSpellBerserk) {
        mark_berserk_area_effect(target_hex, mastery, result);
        return;
    }
    long radius = spell == eSpellFireblast ? 2 : 1;
    bool includeCenter = spell != eSpellFrostRing;
    mark_area_effect(target_hex, radius, includeCenter, result);
}

// Each stack rolls resistance separately. Remove misses from the
// animation. With one victim the message names it and gives its damage.
// With several, show the damage before target modifiers and count all
// casualties.
//
// Evidence: SoD 3.1 /Od 0x6a24b0 retains the uninitialized damage local,
// victim pointer and multiple_targets flag. Mac 0x1954f0 calls
// SpellCastWorks at 0x199df8.
VA(0x005a4970, 0x249)
DC_ADDRESS(0x153b60, 0x1cc)
MAC_ADDRESS(0x195424, 0x21c)
DC_LOC(3324, 56)
void combatManager::AreaEffect(int targetCell, SpellID iSpellType,
                               TSkillMastery mastery, int power)
{
    SpellEffect(akSpellTraits[iSpellType].m_effect, targetCell,
        DEFAULT_FRAME_DELAY, false);
    army_array targets;
    int damage;
    mark_area_effect(iSpellType, targetCell, mastery, targets);
    long deaths = 0;
    int i;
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
                                        target, false);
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
                                        casting_hero, NULL, NULL, false);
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
//
// Evidence: Dreamcast records spell_traits as a const reference and
// names the tile sizes and counts. SoD 3.1 /Od 0x6a2770 shares the
// counters across the damage, animation and cleanup passes.
VA(0x005a4bc0, 0x699)
DC_ADDRESS(0x153d2c, 0x588)
MAC_ADDRESS(0x195640, 0x6e0)
DC_LOC(3389, 168)
void combatManager::Armageddon(int level, int power)
{
    const TSpellTraits& spell_traits = akSpellTraits[eSpellFirestorm];
    bool bDamageDone;
    int side;
    int i;
    int damage;
    ClearEffects();
    bDamageDone = false;

    for (side = 0; side < NUM_SIDES; side++) {
        for (i = 0; i < numArmies[side]; i++) {
            army* currentArmy = &Armies[side][i];
            if (SpellCastWorks(eSpellFirestorm, currControl,
                               currentArmy, false, eCasterHero)) {
                damage = ComputeSpellDamage(
                    eSpellFirestorm, power, level, Heroes[currControl],
                    currentArmy->get_controller(), currentArmy, false);
                currentArmy->Damage(damage);
                ArmyEffected[side][i] = true;
                bDamageDone = true;
            }
        }
    }

    if (!IsQuickCombat()) {
        LoadSpellEffect(spell_traits.m_effect);
        int iMaxFrames = gCurLoadedSpellIcon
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

        const int twidth = gCurLoadedSpellIcon->GetWidth();
        const int theight = gCurLoadedSpellIcon->GetHeight();
        const int xtiles = (twidth + SCREEN_WIDTH - 1) / twidth;
        const int ytiles = (theight + SCREEN_HEIGHT - 1) / theight;
        for (int frame = 0; frame < iMaxFrames; frame++) {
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
                for (int ty = 0; ty < ytiles; ty++) {
                    const int dy = ty * theight;
                    const int sh = theight <= COMBAT_AREA_HEIGHT - dy
                        ? theight : COMBAT_AREA_HEIGHT - dy;
                    for (int tx = 0; tx < xtiles; tx++) {
                        const int dx = tx * twidth;
                        const int sw = twidth <= SCREEN_WIDTH - dx
                            ? twidth : SCREEN_WIDTH - dx;
                        gCurLoadedSpellIcon->DrawSpellEffect(
                            0, frame, 0, 0, sw, sh,
                            gpWindowManager->screenBitmap, dx, dy, false, false);
                    }
                }
            }
            UpdateCombatArea();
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
                if (currentArmy->Is(creatureSiegeWeapon))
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
        sprintf(gText, (*GameText)[GENERAL_TEXT_COMBAT_ARMAGEDDON_DAMAGE_FORMAT],
                ComputeSpellDamage(eSpellFirestorm, power, level,
                                   NULL, NULL, NULL, false));
        mainWindow->combat_message(gText, true, false);
    }
    checkRebirth();
}

// Turn toward the destination. Angles start on the downward y axis.
// Distortion is measured in hundredths of a radian.
//
// Evidence: SoD 3.1 /Od 0x6a3040 stores the angle and scales the wobble
// and step in place. Mac 0x195fec and 0x19601c both divide by 100.
VA(0x005a5260, 0x1DC)
DC_ADDRESS(0x1542b4, 0x3ca)
MAC_ADDRESS(0x195d20, 0x348)
DC_LOC(3572, 80)
void combatManager::ResetBoltAngle(SBolt* psBolt)
{
    long dx;
    long dy;
    long thickness;
    long span;
    long remaining;
    long toX;
    long toY;
    float wobble;
    float scaled;

    if (psBolt->m_nearDestination)
        return;

    dx = abs(psBolt->m_destX - psBolt->m_pixelX);
    dy = abs(psBolt->m_destY - psBolt->m_pixelY);
    remaining = static_cast<long>(sqrt(static_cast<double>(dx * dx + dy * dy)));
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
            + static_cast<long>(span * psBolt->m_progress);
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
            scaled = Random(psBolt->m_angleDistortMin,
                            psBolt->m_angleDistortMax) / 100.0f;
        scaled = scaled * ((2.0f - psBolt->m_progress) / 1.5);
        psBolt->m_angle = scaled + psBolt->m_angle;
    }
}

// Evidence: DrawBolt alone addresses all three palettes. Their Dreamcast
// copies at 0x1d2fbc, 0x1d2fcc and 0x1d2fdc have no external name.
// Android 0x1e62f6 through 0x1e62fe addresses them directly.
DATA(0x0068833c)
unsigned char g_boltGreenSpanColors[5][3] = {
    { 0x98, 0xbc, 0x18 }, { 0x7c, 0xd8, 0x7c }, { 0x24, 0xb4, 0x24 },
    { 0x0c, 0x84, 0x0c }, { 0x00, 0x60, 0x00 }
};

DATA(0x0068834c)
unsigned char g_boltWhiteSpanColors[5][3] = {
    { 0xc0, 0xc0, 0xc0 }, { 0xd0, 0xd0, 0xd0 }, { 0xe0, 0xe0, 0xe0 },
    { 0xf0, 0xf0, 0xf0 }, { 0xff, 0xff, 0xff }
};

DATA(0x0068835c)
unsigned char g_boltSpectrumColors[15][3] = {
    { 0xb4, 0x24, 0x24 }, { 0xbc, 0x38, 0x38 }, { 0xe0, 0x84, 0x2c },
    { 0xec, 0xb8, 0x60 }, { 0xf4, 0xd0, 0x7c }, { 0xf0, 0xdc, 0x6c },
    { 0xe8, 0xcc, 0x34 }, { 0xe0, 0xc4, 0x00 }, { 0xa4, 0xd0, 0x00 },
    { 0x68, 0xb0, 0x5c }, { 0x70, 0xb0, 0xbc }, { 0x40, 0x4c, 0xb4 },
    { 0x20, 0x30, 0x98 }, { 0x70, 0x44, 0x94 }, { 0x5c, 0x30, 0x80 }
};

// Advance the pen along the bolt. Draw one span at each new pixel.
// Within 15 pixels of the target, track the smallest Manhattan distance.
// Stop within two pixels or when that distance rises by more than one.
//
// Evidence: Windows uses the fixed 800-pixel stride. Mac reads the pitch.
VA(0x005a5440, 0x64C)
DC_ADDRESS(0x154680, 0x440)
MAC_ADDRESS(0x196068, 0x51c)
DC_LOC(3702, 140)
void combatManager::DrawBolt(SBolt* psBolt, int iDrawLength)
{
    int k;
    int i;
    int x;
    int y;
    int iLastX;
    int iLastY;
    int remaining;
    int fromEdge;
    int spanFirst;
    int spanLast;
    int iUseThicknessStopOffset;

    iLastX = static_cast<long>(psBolt->m_x);
    iLastY = static_cast<long>(psBolt->m_y);
    spanFirst = psBolt->m_spanFirst;
    spanLast = psBolt->m_spanLast;
    // Dead in retail (never read; SoD 3.1 /Od 0x6a3381, confirmed in Complete):
    // This draw still advances the random sequence.
    iUseThicknessStopOffset = Random(7, 12);

    for (i = 0; i < iDrawLength; i++) {
        psBolt->m_x += sin(psBolt->m_angle);
        psBolt->m_y += cos(psBolt->m_angle);
        psBolt->m_pixelX = static_cast<long>(psBolt->m_x);
        psBolt->m_pixelY = static_cast<long>(psBolt->m_y);
        if (psBolt->m_pixelX < 0) {
            psBolt->m_pixelX = 0;
            psBolt->m_x = 0;
        }
        if (psBolt->m_pixelX > SCREEN_WIDTH - 1) {
            psBolt->m_pixelX = SCREEN_WIDTH - 1;
            psBolt->m_x = SCREEN_WIDTH - 1;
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
                unsigned char* rgb = g_boltWhiteSpanColors[fromEdge];
                (gpWindowManager->screenBitmap->GetMap() + y * SCREEN_WIDTH)[x] =
                    static_cast<unsigned short>(
                        RGBto16(rgb[0], rgb[1], rgb[2]));
                break;
            }
            case BOLT_COLOR_GREEN: {
                unsigned char* rgb = g_boltGreenSpanColors[fromEdge];
                (gpWindowManager->screenBitmap->GetMap() + y * SCREEN_WIDTH)[x] =
                    static_cast<unsigned short>(
                        RGBto16(rgb[0], rgb[1], rgb[2]));
                break;
            }
            case BOLT_COLOR_SPECTRUM: {
                unsigned char* rgb = g_boltSpectrumColors[k - spanFirst];
                (gpWindowManager->screenBitmap->GetMap() + y * SCREEN_WIDTH)[x] =
                    static_cast<unsigned short>(RGBto16(
                        rgb[0], rgb[1], rgb[2]));
                break;
            }
            case BOLT_COLOR_SPECTRUM_REVERSED: {
                unsigned char* rgb = g_boltSpectrumColors[14 - (k - spanFirst)];
                (gpWindowManager->screenBitmap->GetMap() + y * SCREEN_WIDTH)[x] =
                    static_cast<unsigned short>(RGBto16(
                        rgb[0], rgb[1], rgb[2]));
                break;
            }
            case BOLT_COLOR_CHAIN_LIGHTNING: {
                unsigned short color;
                if (fromEdge == 0)
                    color = RGBto16(255, 255, 255);
                else if (fromEdge == 1)
                    color = RGBto16(240, 240, 255);
                else if (fromEdge == 2)
                    color = RGBto16(224, 224, 255);
                else if (fromEdge == 3)
                    color = RGBto16(216, 216, 255);
                else if (fromEdge == 4)
                    color = RGBto16(200, 200, 255);
                else
                    color = RGBto16(192, 192, 255);
                (gpWindowManager->screenBitmap->GetMap() + y * SCREEN_WIDTH)[x] = color;
                break;
            }
            default:
                // Other colors are already packed as 16-bit pixels.
                (gpWindowManager->screenBitmap->GetMap() + y * SCREEN_WIDTH)[x] =
                    static_cast<unsigned short>(psBolt->m_color);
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
VA(0x005a5a90, 0x183)
DC_ADDRESS(0x154ac0, 0x190)
MAC_ADDRESS(0x196584, 0x210)
DC_LOC(3864, 51)
void combatManager::AddBolt(SBolt* psBolt, int iSourceX, int iSourceY,
                            int iDestX, int iDestY, int iSplitFrequency,
                            int iStartThickness, int iEndThickness,
                            int iColor, int iAngleDistortMin,
                            int iAngleDistortMax, int iSegmentLength,
                            int bDistortAlways)
{
    if (iSourceX < 0)
        iSourceX = 0;
    if (iSourceX > SCREEN_WIDTH - 1)
        iSourceX = SCREEN_WIDTH - 1;
    if (iSourceY < 0)
        iSourceY = 0;
    if (iSourceY > COMBAT_AREA_HEIGHT - 1)
        iSourceY = COMBAT_AREA_HEIGHT - 1;
    if (iDestX < 0)
        iDestX = 0;
    if (iDestX > SCREEN_WIDTH - 1)
        iDestX = SCREEN_WIDTH - 1;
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
        if (iSourceX <= 0 || iSourceX >= SCREEN_WIDTH - 1)
            psBolt->m_shallow = 1;
        else
            psBolt->m_shallow = 0;
    } else {
        psBolt->m_shallow = abs(iDestX - iSourceX) > abs(iDestY - iSourceY);
    }

    long dx = abs(iDestX - iSourceX);
    long dy = abs(iDestY - iSourceY);
    psBolt->m_totalLength = static_cast<long>(
        sqrt(static_cast<double>(dx * dx + dy * dy)));
    ResetBoltAngle(psBolt);
}

// Draw one segment of every active bolt and present their combined
// rectangle. New branches start moving on the next step. At most 25
// bolts share this animation.
//
// Evidence: SoD 3.1 /Od 0x6a3cd0 and Complete 0x5a5c20 present each
// rectangle through UpdateScreen. Dreamcast scrolls the viewport first.
VA(0x005a5c20, 0x5C2)
DC_ADDRESS(0x154c50, 0x82c)
MAC_ADDRESS(0x196794, 0x80c)
DC_LOC(3940, 254)
void combatManager::DoBolt(int bHandleResets, int iSourceX, int iSourceY,
                           int iDestX, int iDestY, int iSplitFrequency,
                           int iMaxSplitLength, int iStartThickness,
                           int iEndThickness, int iColor,
                           int iAngleDistortMin, int iAngleDistortMax,
                           int iSegmentLength, int iDrawsPerSegment,
                           int bDistortAlways, int iDelay, int bFlashLighten)
{
    const int maxBolts = 25;
    SBolt* bolts;
    long i;
    int j;
    int iStepLength;
    int bComplete;
    int iDrawsPerSeg;
    long updTLX;
    long updTLY;
    long updBRX;
    int iUpdBRY;
    int iHalfThickness;
    int iMaxBolt;
    int iAbsDist;
    int iSplitChanceTimes100;
    int iMaxBoltForThisCycle;
    int unusedFirst;
    int unusedSecond;
    unsigned long iDelayTil;
    int iForkDist;
    float angle;
    float offset;
    long splitX;
    long splitY;
    int iDrawLength;
    long splitThickness;
    army* currentArmy;
    long frames;
    long frameDelay;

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
    // Dead in retail (never read; SoD 3.1 /Od 0x6a3d30, unconfirmed in Complete):
    // Two integers cleared together. Their purpose is unknown.
    unusedFirst = 0;
    unusedSecond = 0;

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

    iDelay = static_cast<long>(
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
            if (updBRX > SCREEN_WIDTH - 1)
                updBRX = SCREEN_WIDTH - 1;
            if (iUpdBRY > COMBAT_AREA_HEIGHT - 1)
                iUpdBRY = COMBAT_AREA_HEIGHT - 1;

            GameTime::DelayTil(iDelayTil);
            iDelayTil = GameTime::NextFrameTime(iDelayTil, iDelay);
            gpWindowManager->UpdateScreen(updTLX, updTLY,
                updBRX - updTLX + 1, iUpdBRY - updTLY + 1);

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
                        || Random(0, iSplitChanceTimes100) >= 100)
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
                    offset = static_cast<float>(Random(50, 80))
                        / 100.0f;
                    if (Random(0, 1))
                        offset = -offset;
                    angle = bolts[i].m_distortedAngle;
                    angle += offset;
                    iDrawLength = Random(iMaxSplitLength >> 1,
                                         iMaxSplitLength);
                    if (iDrawLength > (iAbsDist >> 1))
                        iDrawLength = iAbsDist >> 1;
                    splitX = static_cast<long>(
                        bolts[i].m_pixelX
                        + iDrawLength
                            * sin(static_cast<double>(angle)));
                    splitY = static_cast<long>(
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
                            static_cast<long>(
                                -20 + iAngleDistortMin * 0.66),
                            static_cast<long>(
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
VA(0x005a61f0, 0x163)
DC_ADDRESS(0x15547c, 0x1e8)
MAC_ADDRESS(0x196fa0, 0x198)
DC_LOC(4202, 44)
int combatManager::GetNextChainLightningTarget(const army* lastTargetArmy,
                                                int bUseSRandom)
{
    int iCurX;
    int iCurY;
    int dx;
    int dy;
    int distance;
    int iBestDist = 999999;
    int bestIndex = INVALID_HEX_INDEX;
    army* target;
    iCurX = lastTargetArmy->MidX();
    iCurY = lastTargetArmy->MidY();
    for (int side = 0; side < NUM_SIDES; side++) {
        for (int i = 0; i < numArmies[side]; i++) {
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
            distance = static_cast<int>(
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
//
// Evidence: Dreamcast and Mac keep ClearEffects and ComputeSpellDamage.
// The long-jump test at 0x5a64bc compares the segment length to 20.
VA(0x005a6360, 0x34A)
DC_ADDRESS(0x155664, 0x3a4)
MAC_ADDRESS(0x197138, 0x46c)
DC_LOC(4255, 124)
void combatManager::ChainLightning(int index, int level, int power)
{
    DATA(0x00642274) static const int max_affected[kNumMasteries + 1] = { 4, 4, 5, 5 };
    ClearEffects();
    gpMouseManager->HidePointer();

    long baseDamage = ComputeSpellDamage(eSpellChainLightning, power, level,
                                         NULL, NULL, NULL, false);
    int total_killed = 0;
    int current_damage = baseDamage;
    int i;
    int iCurX;
    int iCurY;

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
                const int dest_x = target->MidX();
                long destY = target->MidY();
                const int dx = dest_x - iCurX;
                const int dy = destY - iCurY;
                long distance = static_cast<long>(
                    sqrt(static_cast<double>(dx * dx + dy * dy)));
                const int iSegmentLength = limit(8, distance / 10, 30);
                int iDrawsPerSegment = iSegmentLength > 20 ? 3 : 2;
                DoBolt(0, iCurX, iCurY, dest_x, destY, 0, 80, 9, 2,
                       BOLT_COLOR_CHAIN_LIGHTNING, 10, 80,
                       iSegmentLength, iDrawsPerSegment, 0, 0, 0);
                iCurX = dest_x;
                iCurY = destY;
                GameTime::Delay(static_cast<long>(
                    100.0f
                    * combatManager::CombatSpeedMod[gConfig.iCombatSpeed]));
                DrawFrame();
            }
            if (i <= 2 && target->get_owning_side() == currControl)
                PlayDoh[currControl] = 1;
        }
        total_killed += target->Damage(ModifySpellDamage(
            current_damage, eSpellChainLightning, Heroes[currControl],
            target->get_controller(), target, false));
        ArmyEffected[target->group][target->index] = true;
        index = GetNextChainLightningTarget(target, 1);
        if (index == INVALID_HEX_INDEX)
            break;
        current_damage /= 2;
    }

    for (int side = 0; side < NUM_SIDES; side++) {
        for (int i = 0; i < numArmies[side]; i++)
            Armies[side][i].bShowPowEffect = ArmyEffected[side][i];
    }

    baseDamage = ModifySpellDamage(
        baseDamage, eSpellChainLightning, Heroes[currControl],
        Heroes[1 - currControl], NULL, false);
    PowEffect(akSpellTraits[eSpellChainLightning].m_effect, 1);
    damage_message(akSpellTraits[eSpellChainLightning].m_name, 1,
                   baseDamage, NULL, total_killed);
    DrawFrame();
    gpMouseManager->ShowPointer(false);
}

VA(0x005a66b0, 0x14)
DC_ADDRESS(0x155a08, 0x18)
MAC_ADDRESS(0x1975a4, 0x28)
OD_ADDRESS(0x6a4dd0, 0x28)
DC_LOC(4387, 3)
void combatManager::ClearEffects()
{
    memset(ArmyEffected, 0, sizeof(ArmyEffected));
}

// Hypnotized stacks are excluded from mass enchantments.
VA(0x005a66d0, 0xE5)
DC_ADDRESS(0x155a20, 0x108)
MAC_ADDRESS(0x1975cc, 0xec)
DC_LOC(4399, 16)
void combatManager::SetMassSpellInfluence(const hero* casting_hero, SpellID spell,
                                          TSkillMastery level, int power,
                                          int casting_side,
                                          TSpellCasterType creature_spell)
{
    ClearEffects();
    for (int side = 0; side < NUM_SIDES; side++) {
        for (int i = 0; i < numArmies[side]; i++) {
            army* target = &Armies[side][i];
            if (!target->spellInfluence[eSpellHypnotize]
                && SpellCastWorks(spell, casting_side, target, false,
                                  creature_spell)) {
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
//
// Evidence: SoD 3.1 /Od 0x6a4f40 declares the three counters before
// testing quick combat and the frame budget after loading the effect.
// Each pass has its own stack reference.
VA(0x005a67c0, 0x4AC)
DC_ADDRESS(0x155b28, 0x3e2)
MAC_ADDRESS(0x1976b8, 0x588)
DC_LOC(4424, 143)
void combatManager::ShowMassSpell(bool (&bEffected)[NUM_SIDES][MAX_COMBAT_ARMIES],
                                  int spellEffect, bool bShowWince)
{
    int side;
    int i;
    int frame;
    if (!IsQuickCombat()) {
        LoadSpellEffect(spellEffect);
        int iMaxFrames = gCurLoadedSpellIcon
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
        force_feedback::start_effect(akSpellEffectTraits[spellEffect].m_immName, 1);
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

    int anyDied = 0;
    memset(bCreatureVanish, 0, sizeof(bCreatureVanish));
    bSomeCreaturesVanish = false;
    for (side = 0; side < NUM_SIDES; side++) {
        for (i = 0; i < numArmies[side]; i++) {
            army& stack = Armies[side][i];
            if (bEffected[side][i] && stack.numTroops == 0) {
                stack.ProcessDeath(0);
                if (stack.Is(creatureSiegeWeapon))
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

// Find room along a ray from either occupied hex. Try the directions in
// reverse order when facing left. The copy slides out from the original
// over sixteen frames.
//
// Dead in retail (never read; SoD 3.1 /Od 0x6a5630, unconfirmed in Complete):
// The speed-adjusted delay. Each frame uses the base period.
VA(0x005a6c70, 0x405)
DC_ADDRESS(0x155f0c, 0x370)
MAC_ADDRESS(0x197c40, 0x4c4)
OD_ADDRESS(0x6a5630, 0x4a1)
DC_LOC(4576, 122)
void combatManager::MirrorImage(int targetIndex, int level)
{
    if (!ValidHex(targetIndex))
        return;
    army* source = cell[targetIndex].get_army();
    long hex;
    for (int distance = 1; distance < 11; distance++) {
        for (int iSourceHexCount = 0; iSourceHexCount < 2; iSourceHexCount++) {
            int iSourceHexIndex;
            if (iSourceHexCount == 0) {
                iSourceHexIndex = source->gridIndex;
            } else {
                if (!source->Is(creatureDoubleWide))
                    continue;
                iSourceHexIndex =
                    source->gridIndex + source->OffsetToFront();
            }
            for (int iDirCount = 0; iDirCount < COMBAT_DIRECTION_COUNT;
                 iDirCount++) {
                int dir;
                if (source->facing == FACING_RIGHT)
                    dir = iDirCount;
                else
                    dir = COMBAT_DIRECTION_COUNT - 1 - iDirCount;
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
                for (int iHexCount = 0; iHexCount < distance;
                     iHexCount++) {
                    hex = GetAdjacentCellIndexNoArmy(hex, dir);
                    if (!ValidHex(hex) || InInvisibleColumn(hex))
                        continue;
                    // Retail bug: the hexes of the original count as free.
                    // A two-hex stack with no room around it is found as
                    // the place for its own copy. No copy appears. The
                    // original is taken for it and vanishes when the spell
                    // ends. If only the hex behind the stack is free, the
                    // copy appears there, half on top of the original.
                    if (source->CanFit(hex, 0, NULL))
                        goto found;
                }
            }
        }
    }
    NormalDialog((*GameText)[GENERAL_TEXT_MIRROR_IMAGE_FAILED], NORMAL_DIALOG_DEFAULT);
    return;

found:
    // Retail bug: a defender's copy can be placed in the closed gateway.
    // The gate would have to be lowered first, as it is for summoned
    // creatures.
    AddArmy(currControl, source->armyType, source->numTroops, hex,
            creatureClone, 0);
    army* mirror = cell[hex].get_army();
    mirror->sMonInfo.attributes |= creatureSummoned;
    mirror->iRoundsLeftBeforeVanish = iSideSpellPower[currControl]
        + Heroes[currControl]->GetSpellDurationBonus();
    source->iMirrorDestIndex = mirror->index;
    mirror->iMirrorSourceIndex = source->index;
    long dx = cell[source->gridIndex].refX - cell[mirror->gridIndex].refX;
    long dy = cell[source->gridIndex].refY - cell[mirror->gridIndex].refY;
    ResetLimitCreature();
    MarkCreatureEffect(cell[hex].armyGroup, cell[hex].armyIndex);
    MarkCreatureEffect(cell[targetIndex].armyGroup,
                       cell[targetIndex].armyIndex);
    ComputeMaxExtent();
    long iDelay = static_cast<long>(
        BASE_COMBAT_ANIMATION_PERIOD
        * combatManager::CombatSpeedMod[gConfig.iCombatSpeed]);
    for (int frame = 0; frame < 16; frame++) {
        mirror->xSpecialMod = dx * (16 - frame) / 16;
        mirror->ySpecialMod = dy * (16 - frame) / 16;
        DrawFrame(true, true, false, BASE_COMBAT_ANIMATION_PERIOD, true, true);
    }
    mirror->xSpecialMod = 0;
    mirror->ySpecialMod = 0;
    UpdateGrid(0, 1);
    DrawFrame();
}

// Try columns from the caster's side inward. In each column draw rows
// without replacement. A temporary army tests the fit before AddArmy
// creates the permanent stack.
//
// Retail bug: if every placement fails, summonHex stays -1. With an army
// slot free, AddArmy reads cell[-1]. A Water Elemental needs two adjacent
// hexes in one row even when many isolated hexes are free.
//
// Evidence: Complete 0x5a71a1 joins the success path after the last column.
// The call at 0x5a72f0 passes the index to the load at 0x47a179..0x47a188.
//
// Evidence: Dreamcast names col, row_picker and hex. SoD 3.1 /Od
// 0x6a5c00 copies the fitting hex out of the picker's scope.
VA(0x005a7080, 0x29A)
DC_ADDRESS(0x15627c, 0x248)
MAC_ADDRESS(0x198104, 0x2d8)
DC_LOC(4705, 53)
void combatManager::SummonElemental(SpellID spell, TCreatureType iMonType,
                                    int iSpellPower, int level)
{
    army test_army;
    test_army.InitClean();
    test_army.sMonInfo = akCreatureTypeTraits[iMonType];
    test_army.group = currControl;
    test_army.index = NO_COMBAT_STACK;
    test_army.facing = 1 - currControl;
    int summonHex = INVALID_HEX_INDEX;
    for (int i = COMBAT_GRID_FIRST_PLAYABLE_COLUMN;
            i < COMBAT_GRID_LAST_COLUMN; i++) {
        const int col = currControl == COMBAT_ATTACKER
            ? i : COMBAT_GRID_LAST_COLUMN - i;
        int pick;
        TPickANumber row_picker(0, COMBAT_GRID_ROW_COUNT - 1);
        do {
            pick = row_picker.Pick();
            const int hex = GetHexIndex(col, pick);
            if (pick >= 0 && test_army.CanFit(hex, 0, NULL))
                summonHex = hex;
        } while (pick >= 0 && summonHex == INVALID_HEX_INDEX);
        if (summonHex != INVALID_HEX_INDEX)
            break;
    }
    SummonedElemental[currControl] = iMonType;
    if (should_lower_door(&test_army, summonHex)) {
        DrawFrame();
        LowerDoor();
    }
    int count = akSpellTraits[spell].m_mastery_bonus[level] * iSpellPower;
    if (!IsQuickCombat()) {
        mainWindow->combat_message(
            format_string((*GameText)[GENERAL_TEXT_SUMMON_CREATURES_FORMAT],
                          Heroes[currControl]->name, count,
                          GetArmyName(iMonType, count))
                .c_str(),
            true, false);
    }
    AddArmy(currControl, iMonType, count, summonHex, creatureSummoned, 1);
}

// Dead in retail (never called; SoD 3.1 /Od 0x6a5fd0, unconfirmed in Complete):
// A rainbow reaches the lucky stack from above or from a side edge.
// CheckLuck uses the Fortune effect instead.
DC_ADDRESS(0x1564c4, 0x11e)
OD_ADDRESS(0x6a5fd0, 0x15c)
DC_LOC(4765, 44)
void combatManager::DoLuck(int iTargetGroup, int iTargetIndex)
{
    const int sideMargin = 200;
    const int arcOffset = 150;

    army* target = &Armies[iTargetGroup][iTargetIndex];
    int targetX = target->MidX();
    int targetY = target->TopY();
    if (targetY < 50)
        targetY = 50;
    int startX;
    int startY = 0;
    if (target->facing == FACING_RIGHT) {
        if (targetX < SCREEN_WIDTH - sideMargin)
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
        startX = iTargetGroup ? SCREEN_WIDTH - 1 : 0;
        startY = targetY + 75;
    }
    if (startX < 0)
        startX = 0;
    if (startX > SCREEN_WIDTH - 1)
        startX = SCREEN_WIDTH - 1;
    DoBolt(0, startX, startY, targetX, targetY, 0, 0, 15, 15,
           startX > targetX ? BOLT_COLOR_SPECTRUM : BOLT_COLOR_SPECTRUM_REVERSED,
           40, 40, 10, 1, 1, 30, 0);
}

// Retail bug: The shift reads one slot past the last body. At the
// capacity of 14, the two trailing clears then overwrite the first
// deadArmyIndex and deadPartOfDouble entries.
//
// Evidence: Complete 0x5a7379 and 0x5a737d and SoD 3.1 /Od 0x6a622d
// and 0x6a6237 clear both bytes before decrementing the count.
VA(0x005a7320, 0x68)
DC_ADDRESS(0x1565e4, 0xa8)
MAC_ADDRESS(0x1983dc, 0x90)
DC_LOC(4815, 18)
void combatManager::remove_corpse(hexcell& hex, long group, long index)
{
    int i;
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
DC_ADDRESS(0x15668c, 0x6a)
MAC_ADDRESS(0x19846c, 0x80)
DC_LOC(4838, 6)
void combatManager::remove_corpse(army* corpse)
{
    remove_corpse(cell[corpse->gridIndex], corpse->group,
                corpse->index);
    if (corpse->Is(creatureDoubleWide))
        remove_corpse(cell[corpse->get_second_grid_index()],
                    corpse->group, corpse->index);
}

// Keep the corpse's army slot when a Pit Lord raises Demons.
VA(0x005a7390, 0x1CB)
DC_ADDRESS(0x1566f8, 0x148)
MAC_ADDRESS(0x1984ec, 0x200)
DC_LOC(4850, 31)
void combatManager::demonic_resurrection(const army* caster, army* target)
{
    SAMPLE2 sound;
    if (!IsQuickCombat())
        sound = LoadPlaySample(
            DATA_COMPGEN(0x00660af4, resurrectSampleName, "Resurect.wav"));

    remove_corpse(target);

    long raised = caster->get_resurrection_size(target);
    long origPosition = target->origPos;
    // Retail bug: if the side already has 20 stacks and none of them is a
    // dead summoned one, AddArmy returns NULL and the game crashes on the
    // next line.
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

// Round the restored hit points up to a whole stack count. The top
// creature carries the shortfall as damage. When a dead stack returns,
// play its death animation backwards under the spell effect.
VA(0x005a7560, 0x32F)
DC_ADDRESS(0x156840, 0x228)
MAC_ADDRESS(0x1986ec, 0x3b4)
DC_LOC(4888, 87)
void combatManager::Resurrect(army* target_army, long hit_points_resurrected,
                              bool temporary)
{
    long hex = target_army->gridIndex;
    long oldCount = target_army->numTroops;
    long oldHitPoints;
    if (oldCount == 0)
        oldHitPoints = 0;
    else
        oldHitPoints = target_army->get_total_hit_points(false);
    long total = oldHitPoints + hit_points_resurrected;
    target_army->numTroops =
        (total + target_army->sMonInfo.hitPoints - 1) / target_army->sMonInfo.hitPoints;
    target_army->residualDamage =
        target_army->numTroops * target_army->sMonInfo.hitPoints - total;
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
        long powFrames = gCurLoadedSpellIcon ? gCurLoadedSpellIcon->GetNumFrames() : 0;
        long deathFrames =
            target_army->stdIcon->GetNumFrames(cs_death);
        long frames = max(powFrames, deathFrames);
        target_army->bShowPowEffect = true;
        force_feedback::start_effect(akSpellEffectTraits[effect].m_immName, 1);
        for (long i = 0; i < frames; i++) {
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
DC_ADDRESS(0x156a68, 0x84)
MAC_ADDRESS(0x198aa0, 0xd8)
DC_LOC(4984, 22)
void combatManager::Resurrect(SpellID spell, int target_hex,
                              int power, TSkillMastery mastery,
                              const hero* casting_hero)
{
    army* targetArmy =
        find_resurrection_target(spell, currControl, target_hex, eCasterHero);
    if (!targetArmy)
        return;
    long hitPointsResurrected =
        akSpellTraits[spell].m_power_factor * power
        + akSpellTraits[spell].m_mastery_bonus[mastery];
    hitPointsResurrected += casting_hero->GetHeroSpellBonus(
        spell, targetArmy->sMonInfo.level, hitPointsResurrected);
    bool temporary =
        spell == eSpellResurrection && mastery < eMasteryAdvanced;
    Resurrect(targetArmy, hitPointsResurrected, temporary);
}

// Evidence: Dreamcast records the unused spellId parameter. SoD 3.1
// /Od 0x6a6a2a and 0x6a6a3f choose the singular and plural verb before
// the message template.
DC_ADDRESS(0x156aec, 0xa8)
MAC_ADDRESS(0x198b78, 0x144)
DC_LOC(5041, 13)
void combatManager::ShowSpellCastFailure(army* targetArmy, int spellId)
{
    if (IsQuickCombat())
        return;
    SAMPLE2 sample = LoadPlaySample(DATA_COMPGEN(
        0x00688440, magicResistanceSampleName, "MagicRes.wav"));
    sprintf(gText, (*GameText)[GENERAL_TEXT_MAGIC_RESISTANCE_FORMAT],
            targetArmy->GetName(),
            targetArmy->numTroops == 1
                ? (*GameText)[GENERAL_TEXT_RESIST_ONE]
                : (*GameText)[GENERAL_TEXT_RESIST_MANY]);
    mainWindow->combat_message(gText, true, false);
    SpellEffect(eSpellEffectMagicResistance, targetArmy, DEFAULT_FRAME_DELAY, false);
    WaitEndSample(sample);
}

// Evidence: SoD 3.1 /Od 0x6a6b00 assigns the modified damage back to
// the same local. This also affects the copies expanded in CastSpell.
VA(0x005a7890, 0x4D)
DC_ADDRESS(0x156b94, 0x9c)
MAC_ADDRESS(0x198cbc, 0x5c)
OD_ADDRESS(0x6a6b00, 0x6d)
DC_LOC(5065, 7)
int combatManager::ComputeSpellDamage(SpellID id, int power, int spell_level,
                                      const hero* casting_hero,
                                      const hero* affected_hero,
                                      const army* target_army,
                                      bool print_result) const
{
    long damage = akSpellTraits[id].m_power_factor * power
        + akSpellTraits[id].m_mastery_bonus[spell_level];
    damage = ModifySpellDamage(damage, id, casting_hero, affected_hero,
                               target_army, print_result);
    return damage;
}

// Apply the caster's bonuses before the creature and protection spell
// modifiers. The message gives the total change from the base damage.
//
// Evidence: Dreamcast and SoD 3.1 /Od 0x6a6b90 keep affectedHero in
// the interface. Complete uses only the caster and target stack.
VA(0x005a78e0, 0x2CD)
DC_ADDRESS(0x156c30, 0x192)
MAC_ADDRESS(0x198d18, 0x35c)
OD_ADDRESS(0x6a6b90, 0x287)
DC_LOC(5086, 38)
int combatManager::ModifySpellDamage(int base_damage, int iSpellType,
                                     const hero* castingHero,
                                     const hero* affectedHero,
                                     const army* targetArmy,
                                     bool print_result) const
{
    long damage = base_damage;
    if (castingHero)
        damage = castingHero->modify_spell_damage(
            SpellID(iSpellType), damage, targetArmy);
    if (targetArmy) {
        damage = ::modify_spell_damage(
            damage, static_cast<SpellID>(iSpellType) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */,
                                     targetArmy->armyType);
        damage = ModifySpellDamageForSpells(damage, iSpellType, targetArmy);
        if (print_result && damage != base_damage
            && !IsQuickCombat()) {
            std::string msg;
            long delta = damage - base_damage;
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
VA(0x005a7bb0, 0xC5)
DC_ADDRESS(0x156dc4, 0xfe)
MAC_ADDRESS(0x199074, 0x15c)
DC_LOC(5134, 20)
int combatManager::ModifySpellDamageForSpells(int damage, int iSpellType,
                                              const army* targetArmy) const
{
    if (!targetArmy)
        return damage;
    TSpellSchool school = akSpellTraits[iSpellType].m_school;
    if ((school & eSchoolEarth)
        && targetArmy->get_spell_time(eSpellProtectionFromEarth))
        return static_cast<long>(static_cast<float>(damage)
                                 * targetArmy->protectionFromEarthFactor);
    if ((school & eSchoolAir)
        && targetArmy->get_spell_time(eSpellProtectionFromAir))
        return static_cast<long>(static_cast<float>(damage)
                                 * targetArmy->protectionFromAirFactor);
    if ((school & eSchoolFire)
        && targetArmy->get_spell_time(eSpellProtectionFromFire))
        return static_cast<long>(static_cast<float>(damage)
                                 * targetArmy->protectionFromFireFactor);
    if ((school & eSchoolWater)
        && targetArmy->get_spell_time(eSpellProtectionFromWater))
        return static_cast<long>(static_cast<float>(damage)
                                 * targetArmy->protectionFromWaterFactor);
    return damage;
}

// Shake the screen, distribute hits among the walls, then blow up the
// affected sections together. Quick combat applies the damage at once.
//
// Evidence: Dreamcast names EARTHQUAKE_FRAMES and both FRAME_PERIOD
// constants. Complete and SoD 3.1 /Od 0x6a6ff0 present each clipped
// blast rectangle directly through UpdateScreen.
VA(0x005a7c80, 0x408)
DC_ADDRESS(0x156ec4, 0x490)
MAC_ADDRESS(0x1991d0, 0x688)
DC_LOC(5164, 148)
void combatManager::Earthquake(int level)
{
    // Three passes over these pixel offsets return to the original view.
    DATA(0x00642284) static const int iOff[15][2] = {
        {  2,  2 }, {  4,  1 }, {  3, -2 }, {  0, -6 }, {  2, -2 },
        { -1,  3 }, { -5,  4 }, { -8,  6 }, { -4,  2 }, { -1,  1 },
        { -3, -3 }, { -7, -5 }, { -5, -7 }, { -2, -3 }, {  0,  0 }
    };
    const int EARTHQUAKE_FRAMES = 15;
    if (!IsQuickCombat()) {
        gpMouseManager->HidePointer();
        SaveScreenPostGrid->Grab(gpWindowManager->screenBitmap, 0, 0);
        const int FRAME_PERIOD = static_cast<int>(
            15 * combatManager::CombatSpeedMod[gConfig.iCombatSpeed]);
        for (int pass = 0; pass < 3; ++pass) {
            for (int step = 0; step < EARTHQUAKE_FRAMES; step++) {
                unsigned long iDelayTil = GameTime::Get() + FRAME_PERIOD;
                PollSound();
                SaveScreenPostGrid->Draw(0, 0, SaveScreenPostGrid->GetWidth(), SaveScreenPostGrid->GetHeight(),
                                 gpWindowManager->screenBitmap,
                                 iOff[step][0],
                                 iOff[step][1], false);
                UpdateCombatArea();
                GameTime::DelayTil(iDelayTil);
            }
        }
        bBackgroundDrawn = 0;
        DrawFrame();
    }

    int damage[kNumWallTargets];
    int remaining = akSpellTraits[eSpellEarthquake].m_mastery_bonus[level];
    int candidates;
    int drawn = 0;
    int i;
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
        //
        // Evidence: Complete 0x5a7dbd and 0x5a7de6 use different tests,
        // as do SoD 3.1 /Od 0x6a719b and 0x6a71e9.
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
        const int FRAME_PERIOD = static_cast<int>(
            15 * combatManager::CombatSpeedMod[gConfig.iCombatSpeed]);
        CSprite* blast = ResourceManager::GetSprite("SGEXPL.DEF");
        launch_sample("WallHit.82m");
        for (int frame = 0; frame < blast->GetNumFrames(); frame++) {
            unsigned long iDelayTil = GameTime::Get() + FRAME_PERIOD;
            DrawFrame(false, false, true, 0, false);
            for (i = 0; i < kNumWallTargets; i++) {
                if (damage[i] == 0)
                    continue;
                long destX = wallTargets[i].hit_x;
                long destY = wallTargets[i].hit_y;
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
                            gpWindowManager->screenBitmap,
                            destX - blast->GetWidth() / 2, destY - blast->GetHeight() / 2,
                            false, true);
                gpWindowManager->UpdateScreen(Extent);
            }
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

// Dead in retail (never read; SoD 3.1 /Od 0x7ccf00, confirmed in Complete):
// These 51 offsets describe the height of each column in a moving wave.
//
// Evidence: Loki 1.3.1a 0x81a7928 reads bytes 0..50 at 0x838db80. The copy
// loop multiplies the unsigned offset by the wave height. Complete
// 0x5a7d4e uses this address only as the end of Earthquake's iOff.
DATA(0x006422fc) extern const unsigned char g_waveColumnOffsets[51] = {
    0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 4, 5, 6, 6, 6,
    7, 7, 7, 7, 7,
    6, 6, 6, 5, 4, 3, 3, 2, 2, 2, 2, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0
};

// Dispel checks the Sphere of Permanence and mastery before ordinary
// resistance. A reflected spell bypasses the friendly and hostile
// targeting rules. An aura reduces the chance of neutral or harmful
// magic by one fifth.
VA(0x005a8090, 0x5A4)
DC_ADDRESS(0x157354, 0x4d2)
MAC_ADDRESS(0x199858, 0x5a0)
DC_LOC(5419, 229)
float combatManager::SpellCastWorkChance(SpellID spellId, int casting_side,
                                         const army* target_army,
                                         bool redirected,
                                         bool first_target,
                                         TSpellCasterType creature_spell) const
{
    const hero* const casting_hero = Heroes[casting_side];
    hero* targetHero = target_army->get_controller();
    TCreatureType target_army_type = target_army->armyType;
    const TSpellTraits& spell_traits = akSpellTraits[spellId];

    if (m_magicTerrain == MAGIC_TERRAIN_CURSED_GROUND) {
        int maxLevel = MAX_SPELL_LEVEL_ON_CURSED_GROUND;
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
        TSkillMastery mastery = casting_hero->get_spell_level(eSpellDispel, m_magicTerrain);
        if (mastery < eMasteryAdvanced
            && target_army->get_owning_side() != casting_side)
            return 0.0f;
        if (mastery < eMasteryExpert) {
            // Retail bug: Poison or Disrupting Ray alone can qualify a
            // target for Dispel. Both survive the cancellation pass.
            bool found = false;
            for (int i = eSpellFirstCombatSpell; i < kNumSpellsAndCreatureEffects; i++) {
                if (target_army->get_spell_time(SpellID(i))) {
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
        for (int i = eSpellFirstCombatSpell; i < kNumSpellsAndCreatureEffects; i++) {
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
    const int karma = spell_traits.m_karma;
    if (!redirected && karma < 0
        && target_army->get_owning_side() == casting_side
        && spellId != eSpellBerserk)
        return 0.0f;
    if (!redirected && karma > 0
        && target_army->get_owning_side() != casting_side)
        return 0.0f;

    switch (spellId) {
    case eSpellHypnotize: {
        TSkillMastery mastery = casting_hero->get_spell_level(eSpellHypnotize,
                                                    m_magicTerrain);
        int value = iSideSpellPower[casting_side]
                * akSpellTraits[eSpellHypnotize].m_power_factor
            + akSpellTraits[eSpellHypnotize].m_mastery_bonus[mastery];
        value += casting_hero->GetHeroSpellBonus(eSpellHypnotize,
                                                 target_army->sMonInfo.level, value);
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
        if (target_army->Is(creatureClone) ||
                target_army->iMirrorDestIndex != NO_COMBAT_STACK)
            return 0.0f;
        {
            TSkillMastery mastery = casting_hero->get_spell_level(eSpellClone,
                                                        m_magicTerrain);
            if (target_army->sMonInfo.level + 1
                > akSpellTraits[eSpellClone].m_mastery_bonus[mastery])
                return 0.0f;
        }
        break;
    case eSpellResurrection:
    case eSpellAnimateDead: {
        int value;
        if (creature_spell == eCasterCreature) {
            const army* caster = get_current_army();
            if (caster->armyType == eCreatureArchangel)
                value = caster->numTroops * ARCHANGEL_RESURRECTION_HP;
            else
                value = caster->numTroops * PIT_LORD_RESURRECTION_HP;
        } else {
            TSkillMastery mastery = casting_hero->get_spell_level(spellId, m_magicTerrain);
            int power_factor = akSpellTraits[spellId].m_power_factor;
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
    }

    if (karma <= 0 && target_army->is_in_aura())
        return get_spell_work_chance(spellId, target_army_type,
                                     casting_hero, targetHero)
            * 0.8f;
    return get_spell_work_chance(spellId, target_army_type,
                                 casting_hero, targetHero);
}

VA(0x005a8640, 0x49)
DC_ADDRESS(0x157828, 0x8c)
MAC_ADDRESS(0x199df8, 0x60)
OD_ADDRESS(0x6a7e80, 0x55)
DC_LOC(5660, 4)
bool combatManager::SpellCastWorks(SpellID spellId, int casting_side,
                                   const army* target_army,
                                   bool redirected,
                                   TSpellCasterType creature_spell) const
{
    return SRandom(1, 100)
        <= static_cast<long>(SpellCastWorkChance(
               spellId, casting_side, target_army, redirected, true,
               creature_spell)
                             * 100.0f);
}

// Show the target under the spell cursor. Resurrection and Animate
// Dead can name a stack buried under the selected hex.
VA(0x005a8690, 0x2BD)
DC_ADDRESS(0x1578b4, 0x22e)
MAC_ADDRESS(0x199e58, 0x384)
DC_LOC(5674, 66)
void combatManager::SpellTargetMessage(int spellId, int targetIndex,
                                       bool first_target)
{
    if (IsQuickCombat())
        return;

    army* target = NULL;
    hexcell* tcell = &cell[targetIndex];
    switch (spellId) {
    case eSpellSacrifice:
        if (first_target) {
            target = find_resurrection_target(currControl, targetIndex, eCasterHero);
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
//
// Evidence: Only those five spells reach this case from SetNextArmy.
// SoD 3.1 /Od 0x6a89cf branches past both assignments for other IDs,
// leaving the local unset. Complete reloads spellId at 0x5a8b6c on
// that unreachable path. An explicit default changes register allocation.
VA(0x005a8950, 0x999)
DC_ADDRESS(0x157ae4, 0x548)
MAC_ADDRESS(0x19a1dc, 0x7f0)
DC_LOC(5749, 102)
void combatManager::ShowSpellMessage(TSpellCasterType bIsMonsterSpell, int spellId,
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
            long lost = static_cast<long>(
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
    default:
        if (targetName)
            result = format_string((*GameText)[GENERAL_TEXT_HERO_CASTS_SPELL_ON_TARGET_FORMAT],
                                    Heroes[currControl]->name, spellName,
                                    targetName);
        else
            result = format_string((*GameText)[GENERAL_TEXT_HERO_CASTS_SPELL_FORMAT],
                                    Heroes[currControl]->name, spellName);
        break;
    }
    mainWindow->combat_message(result.c_str(), true, false);
}

// The effect sprite stays loaded until a different one is requested.
// Passing eSpellEffectNone releases it at the end of combat.
VA(0x005a92f0, 0x63)
DC_ADDRESS(0x15802c, 0x64)
MAC_ADDRESS(0x19a9cc, 0xa0)
OD_ADDRESS(0x6a8e60, 0x89)
DC_LOC(5858, 24)
CSprite* combatManager::LoadSpellEffect(int effect)
{
    if (gCurLoadedSpellEffect != effect) {
        if (gCurLoadedSpellIcon)
            ResourceManager::Dispose(gCurLoadedSpellIcon);
        if (effect != eSpellEffectNone)
            gCurLoadedSpellIcon = ResourceManager::GetSprite(
                akSpellEffectTraits[effect].m_name);
        else
            gCurLoadedSpellIcon = NULL;
        gCurLoadedSpellEffect = effect;
    }
    return gCurLoadedSpellIcon;
}

VA(0x005a9360, 0x3C)
DC_ADDRESS(0x158090, 0x32)
MAC_ADDRESS(0x19aa6c, 0x50)
OD_ADDRESS(0x6a8f10, 0x5e)
DC_LOC(5890, 14)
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

VA(0x005A93A0, 0xA4)
DC_ADDRESS(0x1580c4, 0x42)
MAC_ADDRESS(0x19aabc, 0x74)
OD_ADDRESS(0x6a8f90, 0x5d)
DC_LOC(5912, 6)
bool combatManager::AbleToSummonElemental(SpellID spell, long side)
{
    // Retail bug: numArmies never goes down. After 20 stacks no elemental
    // can be summoned, although AddArmy could reuse a dead one's slot.
    if (numArmies[side] >= MAX_COMBAT_ARMIES)
        return false;
    if (SummonedElemental[side] == eCreatureNone)
        return true;
    return get_elemental_type(spell) == SummonedElemental[side];
}

DC_ADDRESS(0x158108, 0x78)
MAC_ADDRESS(0x19ab30, 0x60)
DC_LOC(5928, 23)
int combatManager::GetSpellWallHex(int base_index, int row_offset, int side)
{
    // The first step goes diagonally toward the opposing side.
    // From Advanced mastery the second step comes back over the base.
    //
    //                   side 0      side 1
    //    two rows up       2           2
    //    one row up         1         1
    //    target            0           0
    int hex = base_index;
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

VA_COMPGEN(0x005a9450, 0x115, TREE_INSERT, SpellID_set)

VA_COMPGEN(0x005a9570, 0x2F9, TREE_NODE_INSERT, SpellID_set)

VA_COMPGEN(0x005a9870, 0xB3, TREE_CONST_ITERATOR_DEC, SpellID_set)
