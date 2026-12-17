#include "va.h"
#include "includes.h"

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
#include "homm3_quotient.h"
#include "inputmgr.h"
#include "kb.h"
#include "kbwin.h"
#include "misc.h"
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

// SpellCastWorkChance's board-wide ban: it refuses every spell of level
// 3 and up the moment EITHER combat hero wields artifact 0x53, walking
// heroes[0] then heroes[1] and answering a zero chance from either -
// which is exactly Recanter's Cloak's rule (eArtifactRecantersCloak), and
// the same identification ai_combat.cpp's cast_spell reaches from the
// other side.

static int handle_sacrifice_beneficiary(message& msg);
static int HandleCastSacrifice(message& msg);
static int HandleCastSpell(message& msg);
static int HandleCastWallSpell(message& msg);
static int HandleCastTeleport(message& msg);
static int HandleGetTeleportDestination(message& msg);
static void mark_area_highlights(SpellID spell, TSkillMastery mastery, long hex);
static int updateSpellTarget(long hex);

// Retail .bss 0x6a3cac, and every reference to it in the image is inside
// spells.obj - two in the 0x59ec50 body that drives a cast and one in
// SpellTargetMessage - so it is a file-scope static of this TU. Name
// provisional, from the one modelled consumer: with the byte set,
// SpellTargetMessage's Teleport arm stops naming the stack under the
// cursor and prints the fixed row instead, which is the second click of
// a two-click cast. No DC row carries it. Name fits retail's .bss order;
// no native spelling.
DATA(0x006a3cac)
static bool g_teleportOriginPicked;

// Dreamcast spells.cpp:176 supplies the source switch, the TPickANumber
// lifetime, and the retained helper boundaries; Complete adds the initial
// already-cast guard and the creatureSpell selector. Both callers
// (DoCommand's spell-book case and ProcessCombatMsg) pass `this` only,
// compare the result against -1 and forward it to InitiateSpell.

// The two refusal messages are asymmetric on purpose: the Orb of Inhibition
// line names the hero HOLDING it (heroes[i], the loop's own index) and puts
// the hero before the artifact, while the Recanter's Cloak line names the
// CASTING hero (heroes[currentSide]) and puts the artifact first.
VA(0x0059e900, 0x34F)
DC_ADDRESS(0x14ea14, 0x2a8)
MAC_ADDRESS(0x18ef48, 0x368)  // anchor-callee DoCommand's spell-book case and ProcessCombatMsg call it with `this` only and forward the result to InitiateSpell; anchor-callee TSpellbookWindow's ctor/DoModal/dtor triple; the row ends exactly where the claimed InitiateSpell begins, dc-order spells.cpp:97
DC_LOC(97, 69)
SpellID combatManager::ViewSpells() const
{
    int i;

    if (!Heroes[currControl])
        return eSpellNone;

    // SoD 3.1 (replaced in Complete): no already-cast test; the book opens
    // after a cast this round. English 3.2 and Complete return -1 first
    // unless the debug spell limit is off.
    if (bSpellsCast[currControl] && !DebugNoSpellLimit)
        return eSpellNone;

    if (OnAntiMagicGarrison) {
        NormalDialog((*GameText)[GENERAL_TEXT_ANTI_MAGIC_GARRISON],
                     NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1,
                     0, -1, 0);
        return eSpellNone;
    }

    for (i = 0; i < 2; ++i) {
        if (Heroes[i]
            && Heroes[i]->IsWieldingArtifact(eArtifactOrbOfInhibition)) {
            NormalDialog(
                format_string(
                    (*GameText)[GENERAL_TEXT_ANTI_MAGIC_ARTIFACT_FORMAT], Heroes[i]->name,
                    akArtifactTraits[eArtifactOrbOfInhibition].m_name)
                    .c_str(),
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            return eSpellNone;
        }
    }

    // The spellbook window is a block-scoped named local, not a temporary.

    // The last two arguments read the other way round from the declarator's
    // names: the CONTEXT is the literal eContextCombat and `magicTerrain`
    // receives the combat's spell-restriction code.
    {
        TSpellbookWindow spell_book_window(*Heroes[currControl],
                                   ArmyGroups[1 - currControl],
                                   TSpellbookWindow::eContextCombat,
                                   m_magicTerrain);
        spell_book_window.DoModal(false);
    }

    if (gpWindowManager->dialogReturn == DIALOG_RETURN_CANCEL)
        return eSpellNone;

    if (akSpellTraits[gpWindowManager->dialogReturn].m_level > 1
        && m_magicTerrain == MAGIC_TERRAIN_CURSED_GROUND) {
        NormalDialog((*GameText)[GENERAL_TEXT_CURSED_GROUND_HIGH_LEVEL_SPELL],
                     NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1,
                     0, -1, 0);
        return eSpellNone;
    }

    if (akSpellTraits[gpWindowManager->dialogReturn].m_level > 2) {
        for (int j = 0; j < 2; ++j) {
            if (Heroes[j]
                && Heroes[j]->IsWieldingArtifact(eArtifactRecantersCloak)) {
                std::string msg = format_string(
                    (*GameText)[GENERAL_TEXT_ARTIFACT_BLOCKS_HIGH_LEVEL_SPELLS_FORMAT],
                    akArtifactTraits[eArtifactRecantersCloak].m_name,
                    Heroes[currControl]->name);
                NormalDialog(msg.c_str(),
                             NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                return eSpellNone;
            }
        }
    }

    return SpellID(gpWindowManager->dialogReturn);
}

// E:\gamedcs\spells.cpp:2061
// THE AREA-SPELL ROLLOVER. The stack pass (Dreamcast line 2081's
// ValidSpellTargetArmy, inlined) flags every stack whose SpellCastWorkChance
// answers > 0, reading the collector's own
// `effected` byte back for each (a hit that CHANGES the flag is what
// earns the redraw). The hex pass only runs behind the "Show Combat
// Mouse Hex" preference, drops every hex whose stack was not flagged,
// and always redraws.

// The army-side collector call is the SpellID overload two screens below;
// the hex-side one is written out longhand, as the Dreamcast lines
// 2094..2102 have it. DC 2081/2082 and 2109/2110 prove independent
// rejection/invalid-hex continue scopes. Dreamcast emits mark_area_highlights
// as an S_LPROC32 file-static procedure, after HandleCastSacrifice; Complete
// moved it up: Mac retains it at 0x18f2b0 between ViewSpells and
// updateSpellTarget, and retail links the deferred file-static body right
// behind its first caller updateSpellTarget (0x59f700, 0x59f8a0).
VA(0x0059f8a0, 0x293)
DC_ADDRESS(0x152240, 0x242)
MAC_ADDRESS(0x18f2b0, 0x288)  // retail caller+CFG role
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
            long radius = spell == eSpellInferno ? 2 : 1;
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
        gpCombatManager->DrawFrame(true, true, false, 0, true, false);
}

// Retail reaches GetGridIndex through the global gpCombatManager at both
// of InitiateSpell's mouse-pick sites (`mov ecx,[0x6993d0]` at 0x59ee4f
// and 0x59eff6) rather than through `this`.
// Mac retains this no-argument helper at code 0:18f764, directly before
// InitiateSpell, and calls it in the single-army and area-spell paths.
// Windows expands the same mouse-coordinate and target-update sequence.
MAC_ADDRESS(0x18f764, 0x48)
static int updateSpellTargetFromMouse()
{
    int x;
    int y;
    gpMouseManager->MouseCoords(x, y);
    int hex = gpCombatManager->GetGridIndex(x, y);
    return updateSpellTarget(hex);
}

// Retail calls get_backlash_chance before random in the reflection test.
// In one comparison VC6 calls the heavier operand first, so random(1, 100)
// precedes the argument-free member call for both operand orders, negated
// or not, as its own nested if, and through an inline wrapper of either call
// (standalone probes at this unit's flags); only a named chance read before
// the roll gives retail's order, and it is exact. Mac 0x18facc/0x18fad8 calls random first, which one comparison
// would give CodeWarrior and this statement order cannot: the two builds'
// sources differ here, and Windows bytes decide the Windows source.
// The closing `default: break;` (DC
// 498..505 unrecorded before 506) flips VC6's cross-jump so the Frost
// Ring/Force Field and Remove Obstacle/Clone shared tails keep the earlier
// copy as retail does. The shared `giNextAction = COMBAT_ACTION_CAST_SPELL;
// giNextActionExtra = spellToCast` tail stays at the Quicksand arm: the
// elemental arm is DC 484..494's if/else (489 is the `else` jump), which
// keeps its own copy out of the cross-jump.
// DC 201..212 and 217..228 records explicit dialog/action if/else scope
// pairs for Land Mine and Earthquake. Complete Mac 0x18f8dc..0x18f9a4 keeps
// both action alternatives.
// Complete adds the integer creature selector to the Dreamcast interface.
// The finder still expands here while retail and Mac retain it; that
// ordinary-helper boundary is unresolved.
VA(0x0059ec50, 0xAA8)
DC_ADDRESS(0x14ecbc, 0x85e)
MAC_ADDRESS(0x18f7ac, 0x9b8)  // retail+dc-shape
DC_LOC(176, 335)
void combatManager::InitiateSpell(SpellID spellToCast, TSpellCasterType creatureSpell)
{
    // SoD 3.1 (replaced in Complete): no already-cast test. English 3.2 and
    // Complete return first unless the debug spell limit is off.
    if (bSpellsCast[currControl] && !DebugNoSpellLimit)
        return;
    if (spellToCast == -1)
        return;

    giNextAction = 0;
    giNextActionExtra = -1;
    giNextActionGridIndex = -1;
    giNextActionGridIndex2 = -1;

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
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0,
                         -1, 0, -1, 0, -1, 0);
        } else {
            giNextAction = COMBAT_ACTION_CAST_SPELL;
            giNextActionExtra = spellToCast;
        }
        break;

    case eSpellEarthquake:
        if (fortificationLevel <= 0) {
            NormalDialog((*GameText)[GENERAL_TEXT_EARTHQUAKE_NO_WALLS],
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0,
                         -1, 0, -1, 0, -1, 0);
        } else {
            giNextAction = COMBAT_ACTION_CAST_SPELL;
            giNextActionExtra = spellToCast;
        }
        break;

    case eSpellMagicArrow:
    case eSpellIceBolt:
    case eSpellLightningBolt:
    case eSpellImplosion:
    case eSpellChainLightning:
    case eSpellDeathRipple:
    case eSpellDestroyUndead:
    case eSpellArmageddon:
    case eSpellShield:
    case eSpellAirShield:
    case eSpellFireShield:
    case eSpellProtectionFromAir:
    case eSpellProtectionFromFire:
    case eSpellProtectionFromWater:
    case eSpellProtectionFromEarth:
    case eSpellAntiMagic:
    case eSpellDispel:
    case eSpellMagicMirror:
    case eSpellCure:
    case eSpellResurrection:
    case eSpellAnimateDead:
    case eSpellBless:
    case eSpellCurse:
    case eSpellBloodLust:
    case eSpellPrecision:
    case eSpellWeakness:
    case eSpellStoneSkin:
    case eSpellDisruptingRay:
    case eSpellPrayer:
    case eSpellMirth:
    case eSpellSorrow:
    case eSpellFortune:
    case eSpellMisfortune:
    case eSpellHaste:
    case eSpellSlow:
    case eSpellSlayer:
    case eSpellFrenzy:
    case eSpellTitansLightningBolt:
    case eSpellCounterstrike:
    case eSpellHypnotize:
    case eSpellForgetfulness:
    case eSpellBlind: {
        if (!HasValidSpellTarget(spellToCast, mastery, currControl, true, eCasterHero)) {
            NormalDialog((*GameText)[GENERAL_TEXT_SPELL_NO_VALID_TARGET],
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0,
                         -1, 0, -1, 0, -1, 0);
            break;
        }

        if (creatureSpell == eCasterCreature)
            giNextAction = COMBAT_ACTION_ARMY_CAST_SPELL;
        else
            giNextAction = COMBAT_ACTION_CAST_SPELL;
        giNextActionExtra = spellToCast;
        if (SpellTargetsASingleArmy(spellToCast, mastery)) {
            updateSpellTargetFromMouse();
            gpWindowManager->DoDialog(NULL, HandleCastSpell, 0);
            // SoD 3.1 /Od 0x69a829 skips the target test when no action was
            // chosen (`je` to the case's break); Complete's bytes are the same
            // either way.
            if (giNextAction) {
                army* target = find_spell_target(spellToCast, currControl,
                                                 giNextActionGridIndex, true, eCasterHero);
                if (target && spellToCast != eSpellDispel
                        && target->get_owning_side() != currControl
                        && !target->Is(creatureDead)) {
                    // The mirror chance is read before Random in every build:
                    // the Chinese /Od body keeps the result in ESI across the
                    // call with no stack slot, and English SoD 3.0, 3.1, 3.2
                    // and Complete call it first. This compile of Complete
                    // calls Random first and keeps the target in EDI across it
                    // (99.46% with find_spell_target called as retail calls it).
                    if (target->get_backlash_chance() >= Random(1, 100)) {
                        TPickANumber picker(0, numArmies[currControl] - 1);
                        int picked;
                        // Both retail builds test creature type (+0x34), not hex (+0x38).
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
    case eSpellFireball:
    case eSpellInferno:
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
        gpWindowManager->DoDialog(NULL, HandleCastSpell, 0);
        if (shadeLevel && gConfig.bCombatShowMouseHex)
            SetCombatGrid(gConfig.bCombatShowEntireGrid, 1, 1,
                          giNextAction == 0);
        break;
    }

    case eSpellForceField:
    case eSpellFireWall: {
        int shadeLevel = gConfig.iCombatGridLevel;
        giNextAction = COMBAT_ACTION_CAST_SPELL;
        giNextActionExtra = spellToCast;
        if (shadeLevel && gConfig.bCombatShowMouseHex)
            SetCombatGrid(gConfig.bCombatShowEntireGrid, 1, 0, true);
        gpWindowManager->DoDialog(NULL, HandleCastWallSpell, 0);
        if (shadeLevel && gConfig.bCombatShowMouseHex)
            SetCombatGrid(gConfig.bCombatShowEntireGrid, 1, 1,
                          giNextAction == 0);
        break;
    }

    case eSpellTeleport:
        g_teleportOriginPicked = false;
        if (!HasValidSpellTarget(spellToCast, mastery, currControl, true, eCasterHero)) {
            NormalDialog((*GameText)[GENERAL_TEXT_SPELL_NO_VALID_TARGET],
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0,
                         -1, 0, -1, 0, -1, 0);
            return;
        }
        giNextAction = COMBAT_ACTION_CAST_SPELL;
        giNextActionExtra = spellToCast;
        gpWindowManager->DoDialog(NULL, HandleCastTeleport, 0);
        if (!giNextAction)
            break;
        g_teleportOriginPicked = true;
        gpWindowManager->DoDialog(NULL, HandleGetTeleportDestination, 0);
        break;

    case eSpellSacrifice:
        if (!HasValidSpellTarget(spellToCast, mastery, currControl, true, eCasterHero)) {
            NormalDialog((*GameText)[GENERAL_TEXT_SPELL_NO_VALID_TARGET],
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0,
                         -1, 0, -1, 0, -1, 0);
            return;
        }
        if (!HasValidSpellTarget(spellToCast, mastery, currControl, false, eCasterHero)) {
            NormalDialog((*GameText)[GENERAL_TEXT_SPELL_NO_VALID_TARGET],
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0,
                         -1, 0, -1, 0, -1, 0);
            return;
        }
        giNextAction = COMBAT_ACTION_CAST_SPELL;
        giNextActionExtra = spellToCast;
        gpWindowManager->DoDialog(NULL, handle_sacrifice_beneficiary, 0);
        if (!giNextAction)
            break;
        gpWindowManager->DoDialog(NULL, HandleCastSacrifice, 0);
        break;

    case eSpellRemoveObstacle:
        if (!HasValidSpellTarget(spellToCast, mastery, currControl, true, eCasterHero)) {
            NormalDialog((*GameText)[GENERAL_TEXT_SPELL_WILL_NOT_AFFECT_ANYTHING],
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0,
                         -1, 0, -1, 0, -1, 0);
            return;
        }
        giNextAction = COMBAT_ACTION_CAST_SPELL;
        giNextActionExtra = spellToCast;
        gpWindowManager->DoDialog(NULL, HandleCastSpell, 0);
        break;

    case eSpellClone:
        if (numArmies[currControl] >= MAX_COMBAT_ARMIES) {
            sprintf(gText, (*GameText)[GENERAL_TEXT_SUMMON_ARMY_LIMIT_FORMAT],
                    numArmies[currControl]);
            NormalDialog(gText,
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            return;
        }
        if (!HasValidSpellTarget(spellToCast, mastery, currControl, true, eCasterHero)) {
            NormalDialog((*GameText)[GENERAL_TEXT_SPELL_NO_VALID_TARGET],
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0,
                         -1, 0, -1, 0, -1, 0);
            return;
        }
        giNextAction = COMBAT_ACTION_CAST_SPELL;
        giNextActionExtra = spellToCast;
        gpWindowManager->DoDialog(NULL, HandleCastSpell, 0);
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
                    GetArmyName(SummonedElemental[currControl], 2),
                    Heroes[currControl]->IsMale()
                        ? (*GameText)[GENERAL_TEXT_MALE_POSSESSIVE_PRONOUN]
                        : (*GameText)[GENERAL_TEXT_FEMALE_POSSESSIVE_PRONOUN]);
            NormalDialog(gText,
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        }
        break;

    // An empty default (DC 498..505 unrecorded) keeps the earlier copy of
    // each cross-jumped tail, as retail does.
    default:
        break;
    }

    gpMouseManager->SetPointer(CBT_ARROW_POINTER, mouseManager::COMBAT_SET);
}

// SoD 3.1 already factors the live rollover update out of InitiateSpell
// and the dialog handler (0x69b270). There is no Dreamcast counterpart, so
// the name is behaviour-derived; an out-of-range hex still reaches
// ValidSpellTarget, whose InInvisibleColumn helper rejects it.
VA(0x0059f700, 0x192)
MAC_ADDRESS(0x18f538, 0x22c)  // retail-only factored helper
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

    if (!combatManager::InInvisibleColumn(hex)
            && gpCombatManager->ValidSpellTarget(
                spell, mastery, hex, gpCombatManager->currControl, true,
                creatureSpell)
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
        result = -1;
        gpMouseManager->SetPointer(SELECT_NULL, mouseManager::COMBAT_SET);
        gpCombatManager->display_failure_reason(
            spell,
            (*GameText)[GENERAL_TEXT_SELECT_SPELL_TARGET], hex);
        gpCombatManager->TurnOffHighlighter(true);
    }
    if (markArea)
        mark_area_highlights(
            spell,
            static_cast<TSkillMastery>(mastery) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */,
            hex);
    return result;
}

// Complete forwards the walking flag from the bool obstacle worker.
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
        WaitEndSample(mine_sample, -1);

    if (current_army->numTroops > 0 && is_walking)
        current_army->play_sample(army::WALK_SAMPLE);
    checkRebirth();
    return true;
}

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

// DC spells.cpp:849/925/962/996 proves all four obstacle push_back calls;
// their native vector expansions retain retail's count-insert boundaries.
// Mac 0x190c58/0x190ee8/0x191074/0x1911a4 copies a complete constant
// TObstacle before evaluating each aggregate's dynamic initializers.
// Retail reuses [ebp-0x5c] for all four obstacles; [ebp-0x90] is the picker.
// Do not introduce an extra obstacle lifetime to explain the frame residual.
//
// Switch arm order is already correct; reordered cases and moving Fire Wall's
// local out of its loop did not recover the remaining shared-tail differences.
// Preserve ResourceManager::Dispose (DC 860/936, expanded on Complete Mac)
// and the mass Dispel/Cure army reference locals (DC 1452/1517).
// The [town][sex] sprite subscript (DC sCmbtHero[][2]) is byte-identical to
// the flattened index; the castX ecx/edx swap is register choice, not shape.
// DC 850/926 passes `obstacles.size() - 1` straight to PlaceObstacle (no
// slot local); retail's in-place `dec edx` agrees. Fire Wall's counter and
// the red-colouring side loop are signed (DC cmp/gt, retail jl/jle).
// The closing `default: break;` (DC 1704..1710 unrecorded) makes every
// shared switch tail keep the earlier copy as retail does; moving it to the
// top of the switch is byte-flat, and reordering the Force Field/Fire Wall
// arms only moves the layout.
// Per-arm castY (DC 726/727, 731/732) fixes the castX/castY stack homes.
// Fire Wall passes SpellEffect a copy of targetIndex: Dreamcast loads the
// parameter into r13 at the loop header (line 979) and hands r13 to
// SpellEffect while GetSpellWallHex rereads the parameter (line 988); retail
// keeps the copy at [ebp+0x18] and rereads [ebp+0xc] the same way. Without
// the copy four frame bins rotate (99.45%).
// Stone and Bloodlust leave on `if (IsQuickCombat()) break;` (DC 1296/1297,
// 1324/1325, 1354/1355: the test with an unbraced statement one scope level
// down that branches to the switch end), and Bloodlust's two paths share
// one closing DrawFrame after the if/else (DC 1413). That is why retail's
// single-target clear is `and [mem],imm` followed by a jump into Stone's
// DrawFrame tail: nested under `!IsQuickCombat()` with a DrawFrame per path,
// the store itself cross-jumps and cannot fold. Dreamcast's loops sit
// directly at their block's depth, so the frame and side counters are
// declared once and reused, which also puts them in retail's parameter
// slots.
// Death Ripple and Destroy Undead: DC CodeView names their counters
// iGroup/iIndex and flags bAnyEffects/multiple_victims. The fallback
// message tests `multiple_victims || !bAnyEffects` first (DC 1166..1173,
// SoD 3.1 /Od). DC and the /Od build pass ComputeSpellDamage straight to
// sprintf. Complete computes it before the GameText lookup, so reuse
// each arm's damage local. Passing the expression directly gives 98.48%.
// A second local shadows damage and reverses the address operands at
// +0x24a9 with the shared resource disposal helper. DC's two const
// damage locals belong to Land Mine and Fire Wall.
// SoD 3.1 /Od 0x69bcb0 forms (2026-12-11, lane OG2): power declared ahead
// of castX/castY and castX's `GetWidth() + 693 - castX` order; one
// function-scope damage for the Magic Arrow, Ice Bolt, Lightning Bolt and
// Implosion arms; each obstacle arm holds its TObstacleInfo row in a local
// and Force Field and Fire Wall name the duration (`const int duration =
// 2;`, the /Od build's dead stores); Sacrifice leaves early on an invalid
// hex, sums power + bonus + hit points, multiplies numTroops * hitPoints
// and sets the sacrificed flag before the pow effect. 99.9966 -> 99.9972.
// The rest of the /Od body (2026-12-11, lane OT) makes it exact: Force
// Field takes the address of the ternary row (`&(c ? row0 : row1)`, the
// /Od temporary copy), Bloodlust's mass arm shares one side and one index
// for its four loops and passes `target` to its message, Dispel walks the
// obstacles with an iterator and a separate obstacle reference, Teleport
// keeps a dead copy of the target hex, Remove Obstacle passes -1, Quicksand
// and Land Mine test the sample before disposing it, the Eagle Eye skill,
// the spell times and the obstacle row are read directly, and
// ComputeSpellDamage (expanded in every damage arm) is the /Od
// `power_factor * power + bonus` with its result assigned back. With
// everything else /Od-equal, the expanded ComputeSpellDamage alone, the
// Force Field address, the Bloodlust index, the Dispel iterator, the
// Teleport copy or the direct spell-time reads each still move one
// `[base + index]` operand order (the erase in the message tail or the
// Berserk ArmyEffected store); the other forms are byte-flat. The base and
// index order is the operand-rank sort over C2's symbol keys, so every
// local and expanded temporary before the site counts (regalloc.md 6n).
VA(0x0059fe30, 0x2A4F)
DC_ADDRESS(0x14f7dc, 0x2366)
MAC_ADDRESS(0x190540, 0x29f4)  // retail largest-unadmitted row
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
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0,
                         -1, 0, -1, 0);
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
        // CastSpell -> find_spell_target: Dreamcast line 696
        // records the helper call and retail +0x276 retains its REL32.
        // VC6 still expands both source calls; Complete Mac retains them.
        target = find_spell_target(
            spellId, currControl, targetIndex, true, bIsMonsterSpell);
    } else {
        target = NULL;
    }

    // DC 705..714 assigns a separate power local in both arms (707 copies
    // monster_power); Mac 0x19088c keeps the `mr r31,r18` copy, and retail
    // +0x2db shows the coalesced param-home self-copy on the monster path.
    // Mac's hero-first arm order matches retail's layout. The /Od SoD 3.1
    // frame declares it ahead of castX and castY.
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

    // Dreamcast line 721 has the original `!bIsMonsterSpell` hero arm.
    // Complete extends that exact arm for artifact casts; retail +0x2db
    // tests the already-nonzero value against eCasterArtifact.
    if (!bIsMonsterSpell || bIsMonsterSpell == eCasterArtifact) {
        // DC 726/727 and 731/732 assign castY inside each side's arm;
        // retail cross-jumps the two copies.
        if (currControl == 0) {
            castX = sCmbtHero[akHeroClassTraits[castingHero->hero_class].m_townType][
                akHeroTraits[castingHero->id].m_sex].castX - 43;
            castY = sCmbtHero[akHeroClassTraits[castingHero->hero_class].m_townType][
                akHeroTraits[castingHero->id].m_sex].castY - 19;
        } else {
            castX = cmbtHero[1]->GetWidth() + 693
                - sCmbtHero[akHeroClassTraits[castingHero->hero_class].m_townType][
                akHeroTraits[castingHero->id].m_sex].castX;
            castY = sCmbtHero[akHeroClassTraits[castingHero->hero_class].m_townType][
                akHeroTraits[castingHero->id].m_sex].castY - 19;
        }

        cmbtHeroFrameType[currControl] = chs_cast;
        for (int frame = 0;
             frame < sCmbtHero[akHeroClassTraits[castingHero->hero_class].m_townType][
                akHeroTraits[castingHero->id].m_sex].castFrame; frame++) {
            cmbtHeroFrameIndex[currControl] = frame;
            DrawFrame(true, false, false, 100, true, true);
        }
    } else {
        army* caster = get_current_army();
        if (!IsQuickCombat()) {
            castX = caster->MidX();
            castY = caster->MidY();
        }
    }

    bool redirected;
    if (secondaryIndex != -1 && spellId != eSpellTeleport
        && spellId != eSpellSacrifice) {
        SpellEffect(akSpellTraits[eSpellMagicMirror].m_effect, target, 100,
                    false);
        // CastSpell -> find_spell_target: Dreamcast line 759
        // records this redirected-target call and retail +0x478 retains it.
        // Windows inlining state remains the same unfinished lead as above.
        target = find_spell_target(
            spellId, other_side, secondaryIndex, false, bIsMonsterSpell);
        redirected = true;
    } else {
        redirected = false;
    }

    // Dreamcast lines 771..779 assign the cast decision before testing it;
    // retail +0x4e2 corroborates the byte lifetime with `setle al; test al`.
    // Keeping the expression fused into this `if` makes VC6 branch directly
    // and pulls the expanded failure helper in front of the spell switch.
    bool spellWorks;
    int damage;
    if (bIsMonsterSpell == eCasterCreature || !target)
        spellWorks = true;
    else
        spellWorks = SpellCastWorks(spellId, currControl, target, redirected,
                                     bIsMonsterSpell);

    if (spellWorks) {
        if (!IsQuickCombat())
            launch_sample(traits->m_sample, -1, 3);

        switch (spellId) {
    // DC 814/819/823 and 890/895/899 record the picker assignment,
    // guarded repeat, then a separate exhaustion test. Retain those two
    // source stages; fusing the exhaustion test into the repeat changes
    // the native control flow.
    case eSpellQuicksand: {
        DATA(0x00642214) static const int hex_count[kNumMasteries] = { 4, 4, 6, 8 };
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

            SpellEffect(traits->m_effect, hex, 100, true);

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
            DrawFrame(true, false, false, 0, true, false);

            if (!IsQuickCombat())
                gpSoundManager->WaitSample(place_sample, -1);
        }
        ShowSpellMessage(bIsMonsterSpell, spellId, NULL);
        // DC 859/860 and SoD 3.1 /Od test the sample before
        // ResourceManager::Dispose; Complete Mac 0x190d64/0x190ff8 expands
        // the virtual disposal.
        if (!IsQuickCombat() && sample2b)
            ResourceManager::Dispose(sample2b);
        break;
    }

    case eSpellLandMine: {
        DATA(0x00642224) static const int hex_count[kNumMasteries] = { 4, 4, 6, 8 };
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

            SpellEffect(traits->m_effect, hex, 100, true);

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
            DrawFrame(true, false, false, 0, true, false);

            if (!IsQuickCombat())
                gpSoundManager->WaitSample(place_sample, -1);
        }
        ShowSpellMessage(bIsMonsterSpell, spellId, NULL);
        // DC 859/860 and SoD 3.1 /Od test the sample before
        // ResourceManager::Dispose; Complete Mac 0x190d64/0x190ff8 expands
        // the virtual disposal.
        if (!IsQuickCombat() && sample2b)
            ResourceManager::Dispose(sample2b);
        break;
    }

    case eSpellForceField: {
        const int duration = 2;
        SpellEffect(mastery >= eMasteryAdvanced ? eSpellEffectForcefield_3
                                               : eSpellEffectForcefield_2,
                    targetIndex, 100, true);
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
        for (int i = 0; i < n_hexes; ++i) {
            SpellEffect(traits->m_effect, hex, 100, true);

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
            // Placement rereads the stored byte after push_back:
            // retail +0xb0a, Mac 0x191228, DC 0x1502e0.
            PlaceObstacle(new_wall, Obstacles.size() - 1, new_wall.grid_index, hexcell::IS_FIREWALL);
            DrawFrame(true, false, false, 0, true, false);
        }
        ShowSpellMessage(bIsMonsterSpell, spellId, NULL);
        break;
    }

    case eSpellEarthquake:
        Earthquake(mastery);
        break;

    case eSpellMagicArrow: {
        // Mac retains the helper at 0:0x1904c8 and calls it from cast_spell
        // at 0:0x1912a0. VC6 expands this ordinary same-TU call; the older
        // Dreamcast source spells out its quick-combat/missile body here.
        shoot_magic_arrow(castX, castY, target);
        damage = ComputeSpellDamage(eSpellMagicArrow, power,
                                    mastery, castingHero, other_hero,
                                    target, true);
        int deaths = target->Damage(damage);
        target->bShowPowEffect = true;
        PowEffect(traits->m_effect, 1);
        damage_message(traits->m_name, 1, damage, target, deaths);
        checkRebirth();
        break;
    }

    case eSpellIceBolt: {
        DATA(0x00642234) static const char* const iceray_files[5] = { "c08spw0.def", "c08spw1.def", "c08spw2.def", "c08spw3.def", "c08spw4.def" };
        DATA(0x00642248) static const float angles[5] = { 0.0f, -16.0f, -34.0f, -56.0f, -83.0f };
        if (!IsQuickCombat()) {
            ShootAnimatedMissile(castX, castY, target->MidX(), target->MidY(),
                                 5, angles, iceray_files);
        }
        damage = ComputeSpellDamage(eSpellIceBolt, power,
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
            WaitEndSample(iceray_sample, -1);
        }
        checkRebirth();
        break;
    }

    // The LIGHTNING_BOLT arm passes the spellId PARAMETER, not the literal:
    // retail computes this arm's akSpellTraits row from `[ebp+8]` at
    // fn+0x1e4e (`mov eax,[ebp+8] / shl ecx,4 / add ecx,eax`) where every
    // neighbouring arm folds its own constant row offset. The literal is
    // also what let VC6 cross-jump this arm's damage_message/CheckRebirth
    // tail into IMPLOSION's identical one - retail emits both copies.
    // 90.7105 -> 91.2759 on the one token.
    // Retail's spell-10 selector maps 17 and 57 to the same arm;
    // Mac's table at data1+0x5311c maps both to code0+0x191420.
    case eSpellTitansLightningBolt:
    case eSpellLightningBolt: {
        SpellEffect(eSpellEffectLightning_Bolt, target, 10, false);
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

    case eSpellImplosion: {
        damage = ComputeSpellDamage(eSpellImplosion, power,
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

    case eSpellFireball:
        AreaEffect(targetIndex, eSpellFireball, mastery, power);
        break;

    case eSpellInferno:
        AreaEffect(targetIndex, eSpellInferno, mastery, power);
        break;

    case eSpellMeteorShower:
        AreaEffect(targetIndex, eSpellMeteorShower, mastery, power);
        break;

    // Mac 0x191620 and 0x191814 retain SpellCastWorks in both mass-damage
    // arms; preserve the shared roll/chance helper instead of its expansion.
    // SoD 3.1 /Od 0x69bcb0 passes the fallback ComputeSpellDamage straight
    // to sprintf in both arms.
    case eSpellDeathRipple: {
        ShowSpellMessage(eCasterHero, eSpellDeathRipple, NULL);
        ClearEffects();
        bool bAnyEffects = false;
        int damage;
        bool multiple_victims = false;
        for (int iGroup = 0; iGroup < 2; ++iGroup) {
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
        DrawFrame(true, false, false, 0, true, false);
        checkRebirth();
        break;
    }

    case eSpellDestroyUndead: {
        ShowSpellMessage(eCasterHero, eSpellDestroyUndead, NULL);
        ClearEffects();
        bool bAnyEffects = false;
        int damage;
        bool multiple_victims = false;
        for (int iGroup = 0; iGroup < 2; ++iGroup) {
            for (int iIndex = 0; iIndex < numArmies[iGroup]; ++iIndex) {
                army* targetArmy = &Armies[iGroup][iIndex];
                if (SpellCastWorks(eSpellDestroyUndead, currControl,
                                   targetArmy, false, bIsMonsterSpell)) {
                    ArmyEffected[iGroup][iIndex] = true;
                    damage = ComputeSpellDamage(
                        eSpellDestroyUndead, power, mastery,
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
                        ComputeSpellDamage(eSpellDestroyUndead, power, mastery,
                                           castingHero, NULL, NULL, false));
            } else {
                sprintf(gText, (*GameText)[GENERAL_TEXT_DESTROY_UNDEAD_DAMAGE_FORMAT], traits->m_name, damage);
            }
            mainWindow->combat_message(gText, true, false);
            DrawFrame(true, false, false, 0, true, false);
        }
        checkRebirth();
        break;
    }

    case eSpellArmageddon:
        Armageddon(mastery, power);
        break;

    // Dreamcast spells.cpp:1275..1289 preserves this as one shared
    // single-target/mass-enchantment arm. Retail's local index table maps
    // every label below to the same +0x124f body.
    case eSpellShield:
    case eSpellAirShield:
    case eSpellFireShield:
    case eSpellProtectionFromAir:
    case eSpellProtectionFromFire:
    case eSpellProtectionFromWater:
    case eSpellProtectionFromEarth:
    case eSpellAntiMagic:
    case eSpellMagicMirror:
    case eSpellBless:
    case eSpellCurse:
    case eSpellPrecision:
    case eSpellWeakness:
    case eSpellStoneSkin:
    case eSpellPrayer:
    case eSpellMirth:
    case eSpellSorrow:
    case eSpellFortune:
    case eSpellMisfortune:
    case eSpellHaste:
    case eSpellSlow:
    case eSpellSlayer:
    case eSpellFrenzy:
    case eSpellCounterstrike:
    case eSpellHypnotize:
    case eSpellForgetfulness:
    case eSpellBlind:
    case eSpellDisease:
    case eSpellParalyze:
        if (target) {
            target->SetSpellInfluence(spellId, power, mastery,
                                      castingHero);
            ShowSpellMessage(bIsMonsterSpell, spellId, target);
            SpellEffect(traits->m_effect, target, 100, false);
        } else {
            SetMassSpellInfluence(castingHero, spellId, mastery,
                                  power, currControl,
                                  bIsMonsterSpell);
            ShowSpellMessage(bIsMonsterSpell, spellId, NULL);
            ShowMassSpell(ArmyEffected, traits->m_effect, false);
        }
        break;

    case eSpellStone: {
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
            DrawFrame(true, true, false, 100, true, true);
        }
        target->sMonInfo.attributes &= ~creatureGreyColoring;
        DrawFrame(true, true, false, 0, true, false);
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
                DrawFrame(true, true, false, 100, true, true);
            }
            for (frame = 10; frame > 0; --frame) {
                target->PaletteEffect = frame * 0.1;
                DrawFrame(true, true, false, 100, true, true);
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
                DrawFrame(true, true, false, 100, true, true);
            }
            for (frame = 10; frame > 0; --frame) {
                for (side = 0; side < NUM_SIDES; ++side) {
                    for (index = 0; index < numArmies[side]; ++index) {
                        if (ArmyEffected[side][index])
                            Armies[side][index].PaletteEffect = frame * 0.1;
                    }
                }
                DrawFrame(true, true, false, 100, true, true);
            }
            for (side = 0; side < NUM_SIDES; ++side) {
                for (index = 0; index < numArmies[side]; ++index) {
                    if (ArmyEffected[side][index])
                        Armies[side][index].sMonInfo.attributes &= ~creatureRedColoring;
                }
            }
        }
        DrawFrame(true, true, false, 0, true, false);
        break;

    case eSpellPoison:
        target->SetSpellInfluence(spellId, power, mastery, NULL);
        ShowSpellMessage(bIsMonsterSpell, spellId, target);
        SpellEffect(traits->m_effect, target, 100, true);
        break;

    case eSpellBind:
    case eSpellAge:
        target->SetSpellInfluence(spellId, power, mastery, NULL);
        ShowSpellMessage(bIsMonsterSpell, spellId, target);
        SpellEffect(traits->m_effect, target, 100, false);
        break;

    // Dreamcast spells.cpp:1432..1484 preserves both helper boundaries:
    // ClearEffects starts the mass arm and ValidSpellTargetArmy is the
    // per-stack predicate. Complete expands both here; the retail body
    // consequently contains the same inline memset and direct
    // SpellCastWorkChance comparison.
    case eSpellDispel:
        if (target) {
            SpellEffect(traits->m_effect, target, 100, false);
            for (int dispelledSpell = 0; dispelledSpell < kNumSpellsAndCreatureEffects;
                 ++dispelledSpell) {
                if (dispelledSpell != eSpellPoison)
                    target->CancelIndividualSpell(dispelledSpell);
            }
            ShowSpellMessage(bIsMonsterSpell, spellId, target);
        } else {
            ClearEffects();
            for (int side = 0; side < NUM_SIDES; ++side) {
                for (int index = 0; index < numArmies[side]; ++index) {
                    // DC this_army is army& in the lexical scope at
                    // 0x151080..0x1510e2, spells.cpp:1452.
                    army& this_army = Armies[side][index];
                    if (ValidSpellTargetArmy(spellId, currControl,
                                             &this_army, true,
                                             bIsMonsterSpell)) {
                        for (int dispelledSpell = 0;
                             dispelledSpell < kNumSpellsAndCreatureEffects; ++dispelledSpell) {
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
                                    100, false);
                }
            }
        }
        break;

    // Dreamcast spells.cpp:1490..1500 retains this creature ability as
    // a separate arm: only positive (helpful) influences are removed.
    // Complete independently narrows the loop to shared spell rows 10..69;
    // the later creature-effect rows are not part of this helpful-spell scan.
    case eSpellDispelHelpful: {
        for (int dispelledSpell = 10; dispelledSpell < kNumSpells;
             ++dispelledSpell) {
            if (target->spellInfluence[dispelledSpell]
                && akSpellTraits[dispelledSpell].m_karma > 0) {
                target->CancelIndividualSpell(dispelledSpell);
            }
        }
        ShowSpellMessage(bIsMonsterSpell, spellId, target);
        SpellEffect(traits->m_effect, target, 100, false);
        break;
    }

    // Dreamcast spells.cpp:1505..1530 supplies the single/mass split,
    // ClearEffects boundary, hypnotized-stack guard and
    // ValidSpellTargetArmy predicate. Retail expands the two tiny helpers
    // but keeps the same statement order and current-side-only walk.
    case eSpellCure:
        if (target) {
            target->Cure(mastery, power, castingHero);
            SpellEffect(traits->m_effect, target, 100, false);
            ShowSpellMessage(bIsMonsterSpell, eSpellCure, target);
        } else {
            ClearEffects();
            for (int index = 0; index < numArmies[currControl]; ++index) {
                // DC this_army is army& in the lexical scope at
                // 0x15126e..0x1512da, spells.cpp:1517.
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

    // Dreamcast spells.cpp:1534 proves this shared source-level helper
    // call. Complete expands the helper, including its smaller
    // find_resurrection_target selector, into the retail switch arm.
    case eSpellResurrection:
    case eSpellAnimateDead:
        Resurrect(spellId, target->gridIndex, power, mastery,
                  castingHero);
        break;

    // Dreamcast spells.cpp:1540..1558 fixes this as a guarded secondary
    // stack lookup followed by the sacrifice, message/effect, and
    // resurrection in that order. Retail proves the hit-point formula and
    // the two stack-state writes independently.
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

    // Dreamcast spells.cpp:1571..1597 proves the projectile, named
    // const int previous_skill local (sp+0x60 at dc 0x151432), hero-bonus
    // call, influence update and quick-
    // combat message guard. Retail fixes the defense arithmetic and the
    // one-entry projectile tables.
    case eSpellDisruptingRay: {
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
                eSpellDisruptingRay, target->sMonInfo.level,
                traits->m_mastery_bonus[mastery]);
        }
        if (target->sMonInfo.defenseSkill < 0)
            target->sMonInfo.defenseSkill = 0;
        SpellEffect(traits->m_effect, target, 100, false);
        target->SetSpellInfluence(spellId, power, mastery,
                                  castingHero);
        if (!IsQuickCombat()) {
            sprintf(gText, (*GameText)[GENERAL_TEXT_COMBAT_DISRUPTING_RAY_FORMAT],
                    previous_skill - target->sMonInfo.defenseSkill);
            mainWindow->combat_message(gText, true, false);
        }
        break;
    }

    // Dreamcast spells.cpp:1602..1627 retains the two window-manager
    // helper boundaries and the whole move sequence. Complete inlines only
    // army::Is; the remaining ten calls and their order are independently
    // visible in retail.
    case eSpellTeleport:
        targetIndex = secondaryIndex;
        DrawFrame(true, false, false, 0, true, false);
        gpWindowManager->SaveFizzleSourceX(0, 0, 0x320, 0x22c);
        target->remove_aura();
        target->remove_binding();
        target->CancelIndividualSpell(eSpellBind);
        RemoveArmyFromGrid(*target);
        if (target->Is(creatureDoubleWide)) {
            // Dead in retail (never read; SoD 3.1 /Od 0x69bcb0, confirmed
            // in Complete): the hex before CanFit moves a wide stack.
            //
            // Evidence: /Od stores it at [ebp-0x1c4]; without it two
            // ArmyEffected stores in CastSpell take the other operand
            // order. Name not recorded.
            int previous_hex = targetIndex;
            target->CanFit(targetIndex, 1, &targetIndex);
        }
        PlaceArmyInGrid(*target, targetIndex);
        target->gridIndex = targetIndex;
        target->add_aura();
        DrawFrame(false, false, false, 0, true, false);
        gpWindowManager->FizzleForwardX(0, 0, 0x320, 0x22c, -1);
        break;

    // Dreamcast spells.cpp:1632..1660 preserves the obstacle lookup,
    // secondary-effect split, drawing-limit capture and the two fizzle
    // helper boundaries; 1649/1652 call the SLimitData overloads with
    // Extent, whose expansion matches retail's load order (97.43 ->
    // 97.64). Retail fixes both the cell's obstacle index and the
    // obstacle's optional replacement effect (dispel_effect).
    case eSpellRemoveObstacle: {
        int obstacleIndex = cell[targetIndex].obstacleIndex;
        int replacementEffect = Obstacles[obstacleIndex].dispel_effect;
        SpellEffect(traits->m_effect, targetIndex, 100, false);
        if (replacementEffect == -1) {
            SaveBiggestExtent = true;
            ComputeExtentOnly = 1;
            DrawObstacle(cell[targetIndex]);
            ComputeExtentOnly = 0;
            SaveBiggestExtent = false;
            gpWindowManager->SaveFizzleSourceX(Extent);
            RemoveObstacle(obstacleIndex);
            DrawFrame(false, false, false, 0, true, false);
            gpWindowManager->FizzleForwardX(Extent, -1);
        } else {
            RemoveObstacle(obstacleIndex);
            SpellEffect(replacementEffect, targetIndex, 100, false);
        }
        break;
    }

    // Dreamcast spells.cpp:1664 keeps the clone operation as this named
    // helper boundary; Complete likewise emits one out-of-line call.
    case eSpellClone:
        MirrorImage(target->gridIndex, mastery);
        break;

    // Dreamcast spells.cpp:1668..1681 has one source arm per elemental,
    // all joining at the same four-argument helper call. Retail preserves
    // the four calls and fixes the Complete creature IDs independently.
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

    // Dreamcast spells.cpp:1685..1703 proves the vector lifetime, named
    // collector, SpellCastWorks boundary, per-stack influence update and
    // final mass animation. Complete expands SpellCastWorks here while
    // retaining its separate retail body at 0x5a8640.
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

    // Complete-only Rust Dragon pseudo-spell. The Dreamcast spell table
    // stops one row earlier, so retail is the sole source oracle here:
    // CastSpell+0x2040 fixes the three-point reduction, zero clamp, dead
    // legacy sprintf and the temporary format_string message in this order.
    case eSpellAcidBreathDefense: {
        const int previous_skill = target->sMonInfo.defenseSkill;
        target->sMonInfo.defenseSkill -= 3;
        if (target->sMonInfo.defenseSkill < 0)
            target->sMonInfo.defenseSkill = 0;
        SpellEffect(traits->m_effect, target, 100, false);
        if (!IsQuickCombat()) {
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

    // DC 1704..1710 leave room for this empty default; it keeps the
    // earlier copy of each cross-jumped arm tail, as retail does.
    default:
        break;
        }
    } else {
        // Dreamcast spells.cpp:1713 and the separately emitted helper at
        // dc 0x156aec prove this trailing source boundary. Complete VC6
        // expands the helper here; retail reaches it from the failed
        // SpellCastWorks test at CastSpell+0x4e2.
        ShowSpellCastFailure(target, spellId);
    }

    // Dreamcast spells.cpp:1718..1728 preserves this as the shared join
    // after both successful casts and ShowSpellCastFailure. Complete's
    // +0x2228 walk proves the four surviving reset stores and omits two
    // older Dreamcast-only animation flags.
    for (int side = 0; side < NUM_SIDES; ++side) {
        for (int index = 0; index < numArmies[side]; ++index) {
            army* currentArmy = &Armies[side][index];
            currentArmy->bSomeUnitsDamaged = false;
            currentArmy->iDrawPriority = DP_NORMAL;
            currentArmy->bShowAttackFrames = false;
            currentArmy->numTroopsToShowOverride = -1;
        }
    }

    // The Dreamcast statement groups retain GetNumFrames and the hero-row
    // lookup as source boundaries. Retail folds GetNumFrames but preserves
    // the same completion loop, state reset, final DrawFrame, and selector
    // update in this order.
    if (!bIsMonsterSpell || bIsMonsterSpell == eCasterArtifact) {
        int nframes = cmbtHero[currControl]->GetNumFrames(4);
        for (int frame = sCmbtHero[akHeroClassTraits[castingHero->hero_class].m_townType][
                akHeroTraits[castingHero->id].m_sex].castFrame;
             frame < nframes; ++frame) {
            cmbtHeroFrameIndex[currControl] = frame;
            DrawFrame(true, false, false, 100, true, true);
        }
        cmbtHeroFrameType[currControl] = chs_stand;
        cmbtHeroFrameIndex[currControl] = 0;
        DrawFrame(true, false, false, 0, true, false);
    }
    CheckChangeSelector();

    // Dreamcast spells.cpp:1753..1796 exposes the otherwise anonymous
    // Familiar scan, message-string lifetime, two channel effects, and
    // sample ordering. Complete corroborates every predicate and operand;
    // only the x86 compiler's lowering of the inline name/side helpers is
    // architecture-specific.
    if (other_hero && bIsMonsterSpell == eCasterHero
        && mana_cost >= 5) {
        int manaRecovered = mana_cost / 5;
        int numFamiliars = 0;
        // Both row scans use the opposing side's count (DC line 1760,
        // retail +0x2382), even though the army row advances separately.
        for (int side = 0; side < NUM_SIDES; ++side) {
            for (int index = 0; index < numArmies[other_side]; ++index) {
                army* currentArmy = &Armies[side][index];
                if (currentArmy->armyType == eCreatureFamiliar
                    && currentArmy->get_controlling_side() != currControl) {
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
                                        GetArmyName(eCreatureFamiliar, 1),
                                        manaRecovered);
                } else {
                    msg = format_string((*GameText)[GENERAL_TEXT_MANA_ABSORBED_MANY_FORMAT],
                                        GetArmyName(eCreatureFamiliar, 2),
                                        manaRecovered);
                }
                mainWindow->combat_message(msg.c_str(), true, false);
                SAMPLE2 drainSample = LoadPlaySample(DATA_COMPGEN(
                    0x00688430, magicChannelDrainSampleName,
                    "MagChDrn.wav"));
                SpellEffect(eSpellEffectMagicChannel_Spew,
                            currControl ? 16 : 0, 100, false);
                SAMPLE2 fillSample = LoadPlaySample(DATA_COMPGEN(
                    0x00688420, magicChannelFillSampleName,
                    "MagChFil.wav"));
                SpellEffect(eSpellEffectMagicChannel_Suck,
                            currControl ? 0 : 16, 100, false);
                WaitEndSample(drainSample, -1);
                WaitEndSample(fillSample, -1);
            }
        }
    }
}

// The four `return msg;` sites are each one basic_string(const char*)
// construction.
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
                                     spell_traits.m_name, target->GetName(2));
            else
                return format_string((*GameText)[GENERAL_TEXT_SPELL_IMMUNITY_FORMAT],
                                     target->GetName(2), spell_traits.m_name);
        }
        return msg;
    } else {
        if (spell == eSpellFireWall || spell == eSpellForceField)
            return format_string((*GameText)[GENERAL_TEXT_SUMMON_NO_ROOM_FORMAT],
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

// THE TWO-CLICK CASTS' PER-HANDLER STATE is each handler's own
// function-local statics, as Dreamcast declares them (`last_index` /
// `valid_target` in the beneficiary picker, `last_index` /
// `index_is_valid` in the sacrifice picker, `indexToCastOn` in the plain
// and wall casts, `army_hex` / `previous_hex` in the teleport pick-up,
// `destination_hex` / `previous_hex` in the destination pick); retail's
// .data run 0x68831c..0x688338 is their -1 initialisers in handler order.
// The wall cast's stays at file scope (see HandleCastWallSpell).

VA(0x005a2d00, 0x184)
DC_ADDRESS(0x151e94, 0x1c6)
MAC_ADDRESS(0x1932a8, 0x238)
OD_ADDRESS(0x69fbc0, 0x21b)
DC_LOC(1862, 90)
static int handle_sacrifice_beneficiary(message& msg)
{
    DATA(0x0068831c) static int last_index = -1;
    // valid_target and HandleCastSacrifice's index_is_valid are defined with
    // a zero: retail lays them out behind spells' walk-ordered .bss in this
    // order (docs/vc6/data-layout.md), as Dreamcast's .data keeps them.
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
            last_index = -1;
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
        gpCombatManager->giNextAction = 0;
        last_index = -1;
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
    DATA(0x00688320) static int last_index = -1;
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
            last_index = -1;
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
        gpCombatManager->giNextAction = 0;
        last_index = -1;
        index_is_valid = 0;
        msg.id = MESSAGE_WIDGET;
        msg.codeX = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    }
    return MESSAGE_DISPATCH_CONSUME;
}

// Inlined at both of its Complete call sites (the two exit arms of
// HandleCastSpell).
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
    DATA(0x00688324) static int indexToCastOn = -1;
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
        if (indexToCastOn != -1) {
            gpCombatManager->giNextActionGridIndex = indexToCastOn;
            msg.id = MESSAGE_WIDGET;
            msg.codeX = widget::WIDGET_END_DIALOG;
            clear_area_highlights();
            indexToCastOn = -1;
            return MESSAGE_DISPATCH_FORWARD;
        }
        break;
    case MESSAGE_KEY_DOWN:
        if (msg.codeX != KEYCODE_ESCAPE)
            break;
    case MESSAGE_RIGHT_BUTTON_DOWN:
        gpCombatManager->giNextAction = 0;
        msg.id = MESSAGE_WIDGET;
        msg.codeX = widget::WIDGET_END_DIALOG;
        indexToCastOn = -1;
        clear_area_highlights();
        return MESSAGE_DISPATCH_FORWARD;
    }
    return MESSAGE_DISPATCH_CONSUME;
}

// THE WALL CASTS (Force Field / Fire Wall). The spell comes from the pending
// order's giNextActionExtra; a valid hex draws the wall's own hexes on the
// mouse grid behind the "Show Combat Mouse Hex" preference, and Force Field
// is exempt from that; the refusal arm shows the failure reason.
// The refusal arm passes a temporary vector, binding it to the mutable
// reference as VC6 and the CE compiler allow (CodeWarrior and Clang reject the
// binding); DC line 2328 attributes its construction, UpdateMouseGrid and
// both destructors to one row.
VA(0x005a3250, 0x31C)
DC_ADDRESS(0x1527bc, 0x258)
MAC_ADDRESS(0x193928, 0x2a8)  // retail order+handler call
DC_LOC(2266, 91)
static int HandleCastWallSpell(message& msg)
{
    DATA(0x00688328) static int indexToCastOn = -1;
    SpellID spell = static_cast<SpellID>(gpCombatManager->giNextActionExtra) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */;
    // Dead in retail (never read; SoD 3.1 /Od 0x6a042e, unconfirmed in
    // Complete): the spell's flag word, named as in ValidSpellTarget.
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
                && spell != eSpellForceField) {
                std::vector<long> hexes;
                gpCombatManager->mark_wall_area_effect(hex, mastery, hexes);
                gpCombatManager->UpdateMouseGrid(hex, hexes, false);
            }
        } else {
            indexToCastOn = -1;
            gpMouseManager->SetPointer(SELECT_NULL, mouseManager::COMBAT_SET);
            gpCombatManager->display_failure_reason(
                spell,
                (*GameText)[GENERAL_TEXT_SELECT_SPELL_TARGET], hex);
            if (gConfig.bCombatShowMouseHex
                && spell != eSpellForceField) {
#if defined(HOMM3_TARGET_MAC) || defined(__clang__)
                std::vector<long> hexes;
                gpCombatManager->UpdateMouseGrid(hex, hexes, false);
#else
                gpCombatManager->UpdateMouseGrid(hex, std::vector<long>(), 0);
#endif
            }
        }
        break;
    }
    case MESSAGE_LEFT_BUTTON_DOWN:
        if (indexToCastOn != -1) {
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
        gpCombatManager->giNextAction = 0;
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
    DATA(0x0068832c) static int army_hex = -1;
    DATA(0x00688330) static int previous_hex = -1;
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
                army_hex = -1;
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
        if (army_hex != -1) {
            gpCombatManager->giNextActionGridIndex = army_hex;
            army_hex = previous_hex = -1;
            msg.id = MESSAGE_WIDGET;
            msg.codeX = widget::WIDGET_END_DIALOG;
            return MESSAGE_DISPATCH_FORWARD;
        }
        break;
    case MESSAGE_KEY_DOWN:
        if (msg.codeX != KEYCODE_ESCAPE)
            break;
    case MESSAGE_RIGHT_BUTTON_DOWN:
        gpCombatManager->giNextAction = 0;
        army_hex = previous_hex = -1;
        msg.id = MESSAGE_WIDGET;
        msg.codeX = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    }
    return MESSAGE_DISPATCH_CONSUME;
}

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
    int mastery = castingHero
        ? castingHero->get_spell_level(eSpellTeleport, m_magicTerrain) : 0;

    bool hasLineOfSight = InLineOfSight(oldHex, new_hex);
    bool crossesMoat = bMoatOn
        && LeftOfMoat(oldHex) != LeftOfMoat(new_hex);
    if (mastery < eMasteryAdvanced && crossesMoat)
        return false;
    if (mastery < eMasteryExpert && !hasLineOfSight)
        return false;
    return true;
}

// giNextActionGridIndex already holds the hex the first click picked,
// so the cell pointer here is the SOURCE stack; `hex` is the candidate
// landing under the cursor.
VA(0x005a37d0, 0x17C)
DC_ADDRESS(0x152c80, 0x16c)
MAC_ADDRESS(0x193f0c, 0x214)
DC_LOC(2497, 94)
static int HandleGetTeleportDestination(message& msg)
{
    DATA(0x00688334) static int destination_hex = -1;
    DATA(0x00688338) static int previous_hex = -1;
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
                destination_hex = -1;
                gpMouseManager->SetPointer(SELECT_NULL, mouseManager::COMBAT_SET);
                gpCombatManager->mainWindow->combat_message(
                    (*GameText)[GENERAL_TEXT_INVALID_TELEPORT_DESTINATION], false, false);
            }
            previous_hex = hex;
        }
        break;
    }
    case MESSAGE_LEFT_BUTTON_DOWN:
        if (destination_hex != -1) {
            gpCombatManager->giNextActionGridIndex2 = destination_hex;
            destination_hex = previous_hex = -1;
            msg.id = MESSAGE_WIDGET;
            msg.codeX = widget::WIDGET_END_DIALOG;
            return MESSAGE_DISPATCH_FORWARD;
        }
        break;
    case MESSAGE_KEY_DOWN:
        // Escape falls into the right-click cancel below.
        if (msg.codeX != KEYCODE_ESCAPE)
            break;
    case MESSAGE_RIGHT_BUTTON_DOWN:
        gpCombatManager->giNextAction = 0;
        destination_hex = previous_hex = -1;
        msg.id = MESSAGE_WIDGET;
        msg.codeX = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    }
    return MESSAGE_DISPATCH_CONSUME;
}

// Dreamcast types creature_spell bool; Complete takes the caster type.
// DC 2614..2618 has Sacrifice's explicit two arms, then Resurrection
// (2621), Animate Dead (2625), and the default GetArmy (2629); every arm's
// result goes through one named result with a final return. SoD 3.1 /Od
// 0x6a0e50 declares that result without an initializer.
// The hex test's body and both Sacrifice arms are braced: Dreamcast gives
// each of them its own lexical scope (2607, 2615, 2617) and leaves the
// closing brace at 2608 unrecorded. With them the body costs 179 tuples,
// past the auto-inline save limit (175), so every caller calls it as the game
// does (ValidSpellTarget 72.65% -> 100%, CastSpell 97.59% -> 99.99%,
// InitiateSpell 95.96% -> 99.46%).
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

// "Could this spell be aimed at this cell": three independent rules over
// one shared pair of exits.
// - The stack-targeting family (flag bits 4/5/6 and 17, the spells that
//   need a live or a dead stack): the finder plus a non-zero work chance
//   through ValidSpellTargetArmy.
// - The obstacle family (flag bit 8): its mastery ladder is a real switch
//   (retail's four-entry jump table: none/basic share one arm, advanced
//   has its own, expert accepts unconditionally). The advanced arm tests
//   two bits of the cell's attributes.
// - The two wall spells walk their cells through the same screen: in
//   range, in neither invisible column, no obstacle on the cell, nobody
//   standing there. Force Field takes its cells from the obstacle-shape
//   rows (basic/expert picked by address); Fire Wall's come from
//   GetSpellWallHex.
// DC proves the ValidSpellTargetArmy, GetSpellWallHex, InInvisibleColumn,
// HasArmy, GridY and RowIsOdd calls and records only `attributes` and
// `base_row_is_odd` as locals; `attributes` is the spell's flag word, which
// DC loads once before the first flag test and SoD 3.1 /Od 0x6a0f9b keeps
// in its first slot. Each wall arm returns inside its own
// block (DC 2718/2751, scope depth 3); with those returns the Fire Wall
// count `mastery < eMasteryAdvanced ? 2 : 3` takes retail's setge and
// register allocation, and the force-field shape uses the same less-than
// test. The cell pointer is named above the guards because retail
// computes &cell[hex] before the range and column tests. Mac retains
// find_spell_target, ValidSpellTargetArmy and GetSpellWallHex in this order.
// Rejected: `2 + (mastery > eMasteryBasic)` for the Fire Wall count
// (99.74%, setg for setge). Before the function was exact, Mac's
// zero-or-one normalization as a nested `return callee(...) != 0` or as a
// conditional expression also scored lower.
VA(0x005a39c0, 0x2B4)
DC_ADDRESS(0x152edc, 0x228)
MAC_ADDRESS(0x1941f8, 0x3a4)  // order-map+arity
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
    if (attributes & 0x20070) {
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
            case eMasteryExpert:
                return true;
            }
        }
        return false;
    } else if (spellId == eSpellFireWall) {
        long wallCells = mastery < eMasteryAdvanced ? 2 : 3;
        for (long i = 0; i < wallCells; i++) {
            long hex = GetSpellWallHex(targetIndex, i, currControl);
            const hexcell* tcell = &cell[hex];
            if (!ValidHex(hex) || InInvisibleColumn(hex)
                || (tcell->attributes & hexcell::IS_OBSTACLIZED) || tcell->HasArmy())
                return false;
        }
        return true;
    } else if (spellId == eSpellForceField) {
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

// DC's sole local is const hexcell& tcell.
VA(0x005a3cc0, 0x175)
DC_ADDRESS(0x153158, 0x1a0)
MAC_ADDRESS(0x1945d8, 0x1b0)
DC_LOC(2781, 77)
army* combatManager::find_resurrection_target(int side, int hex,
                                              TSpellCasterType creature_spell)
{
    if (!ValidHex(hex))
        return NULL;
    const hexcell& tcell = cell[hex];
    if (tcell.HasArmy()) {
        army* target = tcell.get_army();
        if (target->get_owning_side() == side
            && target->Is(creatureAlive)
            && target->numTroops < target->origNumTroops
            && ValidSpellTargetArmy(eSpellResurrection, side, target, true,
                                    creature_spell))
            return target;
    } else {
        if (tcell.attributes & hexcell::IS_BLOCKED)
            return NULL;
        for (int i = tcell.iBodiesInHex - 1; i >= 0; i--) {
            int group = tcell.deadArmyGroup[i];
            int index = tcell.deadArmyIndex[i];
            army* corpse = &Armies[group][index];
            if (group != side || !corpse->Is(creatureAlive))
                continue;
            if (tcell.deadPartOfDouble[i] == 0) {
                if (cell[hex + 1].HasArmy())
                    continue;
                if (cell[hex + 1].attributes & hexcell::IS_BLOCKED)
                    continue;
            }
            if (tcell.deadPartOfDouble[i] == 1) {
                if (cell[hex - 1].HasArmy())
                    continue;
                if (cell[hex - 1].attributes & hexcell::IS_BLOCKED)
                    continue;
            }
            if (!ValidSpellTargetArmy(eSpellResurrection, side, corpse, true,
                                      creature_spell))
                continue;
            return corpse;
        }
    }
    return NULL;
}

// The Vampire Lord's drain, and the one of the three that rolls NO
// chance: it has no SpellCastWorkChance call at all, and it refuses a
// cell that holds a live stack outright rather than offering it as a
// target.
VA(0x005a3e40, 0x10D)
DC_ADDRESS(0x1532f8, 0x108)
MAC_ADDRESS(0x194788, 0x100)
DC_LOC(2866, 51)
army* combatManager::find_demonic_resurrection_target(int iArmyGroup, int targetIndex)
{
    if (!ValidHex(targetIndex))
        return NULL;
    hexcell* tcell = &cell[targetIndex];
    if ((tcell->attributes & hexcell::IS_BLOCKED) || tcell->HasArmy())
        return NULL;
    for (int i = tcell->iBodiesInHex - 1; i >= 0; i--) {
        int deadSide = tcell->deadArmyGroup[i];
        int deadSlot = tcell->deadArmyIndex[i];
        if (deadSide != iArmyGroup
            || !Armies[deadSide][deadSlot].Is(creatureAlive))
            continue;
        if (tcell->deadPartOfDouble[i] == 0) {
            if (cell[targetIndex + 1].HasArmy())
                continue;
            if (cell[targetIndex + 1].attributes & hexcell::IS_BLOCKED)
                continue;
        }
        if (tcell->deadPartOfDouble[i] == 1) {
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
    hexcell* tcell = &cell[targetIndex];
    army* target = NULL;
    if (tcell->HasArmy()) {
        target = tcell->get_army();
        if (target->get_owning_side() == iArmyGroup
            && target->Is(creatureUndead)
            && target->numTroops < target->origNumTroops
            && ValidSpellTargetArmy(eSpellAnimateDead, iArmyGroup, target,
                                    true, eCasterHero))
            return target;
    } else {
        if (tcell->attributes & hexcell::IS_BLOCKED)
            return NULL;
        for (int i = tcell->iBodiesInHex - 1; i >= 0; i--) {
            int group = tcell->deadArmyGroup[i];
            int index = tcell->deadArmyIndex[i];
            target = &Armies[group][index];
            if (group != iArmyGroup)
                continue;
            if (!target->Is(creatureUndead))
                continue;
            if (tcell->deadPartOfDouble[i] == 0) {
                if (cell[targetIndex + 1].HasArmy())
                    continue;
                if (cell[targetIndex + 1].attributes & hexcell::IS_BLOCKED)
                    continue;
            }
            if (tcell->deadPartOfDouble[i] == 1) {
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

// The Chain Lightning arm skips a cell already holding one of the
// CASTER'S OWN stacks: the spell is the one that walks from target to
// target, so a friendly occupant is not an aim point.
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
        if (!InInvisibleColumn(i)
            && !(spellId == eSpellChainLightning && cell[i].HasArmy()
                 && cell[i].get_army()->get_owning_side() == casting_side)
            && ValidSpellTarget(spellId, mastery, i, casting_side,
                                first_target, creature_spell))
            return true;
    }
    return false;
}

// The full CodeView class field lists mark these methods static.
DC_ADDRESS(0x153638, 0x54)
MAC_ADDRESS(0x194b48, 0x64)
DC_LOC(3103, 12)
tagPOINT combatManager::hex_to_point(long hex)
{
    long col = GridX(hex);
    long row = GridY(hex);
    tagPOINT point;
    point.x = col - (row + 1) / 2;
    point.y = col + row / 2;
    return point;
}

DC_ADDRESS(0x15368c, 0x48)
MAC_ADDRESS(0x194bac, 0x5c)
DC_LOC(3121, 10)
long combatManager::point_to_hex(tagPOINT point)
{
    long col = (point.x + point.y + 1) / 2;
    long row = point.y - point.x;
    if (col <= 0 || col >= COMBAT_GRID_LAST_COLUMN)
        return -1;
    if (row < 0 || row >= COMBAT_GRID_ROW_COUNT)
        return -1;
    return GetHexIndex(col, row);
}

DC_ADDRESS(0x1536d4, 0x60)
MAC_ADDRESS(0x194c08, 0xd0)
DC_LOC(3138, 13)
long combatManager::get_distance(tagPOINT start, tagPOINT stop)
{
    long dx = stop.x - start.x;
    long dy = stop.y - start.y;
    if ((dx < 0) == (dy < 0))
        return max(abs(dx), abs(dy));  // DC 0x153712: includes.h wrapper.
    return abs(dx) + abs(dy);
}

// Dreamcast spells.cpp:3170 -> 3172 is a positive distance test with a
// braced body (scope depth 5 -> 7); 3173 tests ValidHex, include_center and
// the centre hex in one condition and 3174 is its unbraced push_back (depth
// 8 -> 9). No `continue`.
VA(0x005a4170, 0x2B4)
DC_ADDRESS(0x153734, 0xa4)
MAC_ADDRESS(0x194cd8, 0x170)
OD_ADDRESS(0x6a1df0, 0xe2)
DC_LOC(3159, 18)
void combatManager::mark_area_effect(long target_hex, long radius,
                                     bool include_center,
                                     std::vector<long>& result)
{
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

// Berserk's own hex sweep, and the ONLY thing that separates it from the
// generic collector above is where the radius comes from and that it
// never spares the centre: the local four-entry table replaces the
// `radius` parameter, and there is no include_center test at the tail.
VA(0x005a4430, 0x2B8)
DC_ADDRESS(0x1537d8, 0xac)
MAC_ADDRESS(0x194e48, 0x184)
DC_LOC(3185, 21)
void combatManager::mark_berserk_area_effect(long target_hex, TSkillMastery mastery,
                                             std::vector<long>& result)
{
    // The spell's own rule - none and Basic reach only the target hex,
    // Advanced one ring, Expert two.
    DATA(0x00642264) static const int radius[kNumMasteries] = { 0, 0, 1, 2 };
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

// The wall's own hex list: the target row, the row above (side-shifted
// by the hex grid's odd/even stagger) and, from Advanced mastery, the
// row above that. Inlined into HandleCastWallSpell, its only caller;
// GetSpellWallHex is inlined inside it in turn.
DC_ADDRESS(0x153884, 0x80)
MAC_ADDRESS(0x194fcc, 0xdc)
DC_LOC(3214, 5)
void combatManager::mark_wall_area_effect(long target_hex,
                                          TSkillMastery mastery,
                                          std::vector<long>& result)
{
    int rows = mastery < eMasteryAdvanced ? 2 : 3;
    for (int i = 0; i < rows; i++) {
        long hex = GetSpellWallHex(target_hex, i, currControl);
        result.push_back(hex);
    }
}

// THE TWO STACK COLLECTORS, and each is a thin shell over its own
// hex-collecting overload: build a local std::vector<long>, let the
// inner call fill it with cell indices, then map each cell to the stack
// standing on it and hand the distinct ones to the caller.
VA(0x005a46f0, 0x113)
DC_ADDRESS(0x153904, 0xf8)
MAC_ADDRESS(0x1950a8, 0x190)
OD_ADDRESS(0x6a20d0, 0x154)
DC_LOC(3227, 33)
void combatManager::mark_area_effect(long target_hex, long radius,
                                         bool include_center,
                                         army_array& result)
{
    std::vector<long> hexes;
    mark_area_effect(target_hex, radius, include_center, hexes);
    ClearEffects();
    int i = hexes.size();
    while (i-- > 0) {
        if (!ValidHex(hexes[i]))
            continue;
        army* target = cell[hexes[i]].get_army();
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
void combatManager::mark_berserk_area_effect(long hex, TSkillMastery mastery,
                                             army_array& targets)
{
    std::vector<long> hexes;
    mark_berserk_area_effect(hex, mastery, hexes);
    ClearEffects();
    int i = hexes.size();
    while (i-- > 0) {
        if (!ValidHex(hexes[i]))
            continue;
        army* target = cell[hexes[i]].get_army();
        if (target != NULL) {
            if (target->Is(creatureDead))
                continue;
            if (!ArmyEffected[target->group][target->index]) {
                ArmyEffected[target->group][target->index] = true;
                targets.push_back(target);
            }
        }
    }
}

VA(0x005a4920, 0x42)
DC_ADDRESS(0x153aec, 0x72)
MAC_ADDRESS(0x1953c0, 0x64)
DC_LOC(3303, 13)
void combatManager::mark_area_effect(SpellID spell, long hex, TSkillMastery mastery,
                                     army_array& targets)
{
    if (spell == eSpellBerserk) {
        mark_berserk_area_effect(hex, mastery, targets);
        return;
    }
    long radius = spell == eSpellInferno ? 2 : 1;
    bool includeCenter = spell != eSpellFrostRing;
    mark_area_effect(hex, radius, includeCenter, targets);
}

// EVERY AREA DAMAGE SPELL'S BODY. The sprite effect goes over the centre
// hex first, the collector two rows above fills the stack list, and then
// each stack is rolled SEPARATELY - a failed roll clears that stack's
// `effected` byte again, which is how the caller's animation pass learns
// the spell missed it.

// THE `victim` / `multiple_targets` PAIR IS THE MESSAGE SELECTOR. Retail keeps
// the FIRST stack it damaged and a byte saying whether more stacks remained
// than one, and the two arms of the tail differ in exactly two
// arguments: with one victim the message names that stack and reports
// the damage the loop last computed, with several it names none and
// recomputes the damage with NO target hero and NO target - i.e. the
// unmodified figure, since ModifySpellDamage's hero and creature
// adjustments both need a target.

// The Dreamcast CodeView local roster is `casting_hero`, `multiple_targets`,
// `targets`, `damage`, in that order; its statement rows prove SpellEffect,
// vector construction, mark_area_effect, per-target damage, victim
// selection, the multiple-target tail and PowEffect in that order. Complete
// adds the failed-target clear. Dreamcast line 3348 calls SpellCastWorks.

// The recomputed figure goes through `damage` first, as a temporary in
// source, not a nested argument.

// The loop is `while (i--)`, not `while (i-- > 0)`, and `damage` is never
// initialised at all.
//
// Evidence: SoD 3.1 /Od 0x6a24b0 declares the targets, damage, deaths, the
// counter, casting_hero, the loop's target, victim and multiple_targets in
// that order (Dreamcast's roster puts casting_hero and multiple_targets
// first) and sets the counter after the flags.
VA(0x005a4970, 0x249)
DC_ADDRESS(0x153b60, 0x1cc)
MAC_ADDRESS(0x195424, 0x21c)  // order-map+arity
DC_LOC(3324, 56)
void combatManager::AreaEffect(int targetCell, SpellID iSpellType,
                               TSkillMastery mastery, int power)
{
    SpellEffect(akSpellTraits[iSpellType].m_effect, targetCell, 100, false);
    army_array targets;
    int damage;
    mark_area_effect(iSpellType, targetCell, mastery, targets);
    long deaths = 0;
    int i;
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

// Armageddon: roll the spell against EVERY stack on the field, damage
// the ones it lands on, play the whole burning-field animation over the
// combat screen, and then bury whatever it killed.

// The local names are the Dreamcast roster's own (variables.csv):
// bDamageDone, spell_traits, iMaxFrames, twidth, theight,
// xtiles, ytiles, sh and dy are all attested rows, and the parameters
// are `level` and `power` - `level` is what indexes the spell's
// mastery_bonus row, i.e. it is the mastery.

// FIVE SEPARATE 2x21 SWEEPS, each `for (side) for (i < numArmies[side])`,
// not merged: roll+damage, then set up each hit stack's wince/death
// animation, advance those animations in the frame loop, clear their
// effect flags, then process the dead stacks. One function-local `i` is
// reused by all five.

// LoadSpellEffect's return is discarded and powSprite re-read.

// THE SPRITE IS TILED over the whole 800x556 combat screen -
// `(twidth + 799) / twidth` by `(theight + 599) / theight` copies, each
// clipped against what is left of the row or column. The 599 against a
// 556-pixel clip is retail's own inconsistency; transcribed.

// DC also preserves the original helper boundaries ClearEffects,
// SpellCastWorks and CSprite::DrawSpellEffect. The tile coordinates are the
// DC const locals `dy` and `sh`, derived from the loop indices.
//
// Evidence: SoD 3.1 /Od 0x6a2770 declares the side and index counters and
// the per-stack damage at function level, keeps a stack pointer in each
// walk, initializes the frame budget with a conditional expression and
// passes the total damage straight to sprintf.

// CodeView type 0x1F67 proves `spell_traits` is an lvalue reference to const
// TSpellTraits, not a pointer.
VA(0x005a4bc0, 0x699)
DC_ADDRESS(0x153d2c, 0x588)
MAC_ADDRESS(0x195640, 0x6e0)  // order-map+arity
DC_LOC(3389, 168)
void combatManager::Armageddon(int level, int power)
{
    const TSpellTraits& spell_traits = akSpellTraits[eSpellArmageddon];
    bool bDamageDone;
    int side;
    int i;
    int damage;
    ClearEffects();
    bDamageDone = false;

    for (side = 0; side < NUM_SIDES; side++) {
        for (i = 0; i < numArmies[side]; i++) {
            army* currentArmy = &Armies[side][i];
            if (SpellCastWorks(eSpellArmageddon, currControl,
                               currentArmy, false, eCasterHero)) {
                damage = ComputeSpellDamage(
                    eSpellArmageddon, power, level, Heroes[currControl],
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
            ? gCurLoadedSpellIcon->GetNumFrames(0) : 0;

        // Every stack the spell landed on drops into its wince or its
        // death sequence, and the animation runs for however many frames
        // the LONGEST of them needs - the fire sheet included.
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
        const int xtiles = (twidth + 799) / twidth;
        const int ytiles = (theight + 599) / theight;
        for (int frame = 0; frame < iMaxFrames; frame++) {
            for (side = 0; side < NUM_SIDES; side++) {
                for (i = 0; i < numArmies[side]; i++) {
                    army* currentArmy = &Armies[side][i];
                    if (ArmyEffected[side][i]) {
                        // A wincing stack falls back to cs_wait once its
                        // sequence runs out; a dying one holds its last
                        // frame, which is why only cs_wince is reset.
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
            DrawFrame(false, false, false, 100, true, true);
            if (gCurLoadedSpellIcon && frame < gCurLoadedSpellIcon->GetNumFrames(0)) {
                for (int ty = 0; ty < ytiles; ty++) {
                    const int dy = ty * theight;
                    const int sh = theight <= 556 - dy
                        ? theight : 556 - dy;
                    for (int tx = 0; tx < xtiles; tx++) {
                        const int dx = tx * twidth;
                        const int sw = twidth <= 800 - dx
                            ? twidth : 800 - dx;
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
                // A siege weapon (creatureSiegeWeapon) killed here also
                // destroys the artifact its owner carries it as.
                if (currentArmy->Is(creatureSiegeWeapon))
                    Heroes[side]->DestroySiegeWeaponArtifact(
                        currentArmy->armyType);
                deaths = true;
            }
        }
    }
    if (deaths)
        DrawFrame(true, false, false, 0, true, false);
    if (bSomeCreaturesVanish)
        MakeCreaturesVanish();
    if (bDamageDone
        && !IsQuickCombat()) {
        sprintf(gText, (*GameText)[GENERAL_TEXT_COMBAT_ARMAGEDDON_DAMAGE_FORMAT],
                ComputeSpellDamage(eSpellArmageddon, power, level,
                                   NULL, NULL, NULL, false));
        mainWindow->combat_message(gText, true, false);
    }
    checkRebirth();
}

// Mac retains the same five direct calls as this source (abs twice, sqrt,
// atan2, random). Mac 0x195fec/0x19601c divides distortion by 100 in each
// selector arm.
//
// Evidence: SoD 3.1 /Od 0x6a3040 declares every local ahead of the first
// test, in this order, with no initial values. It loads the progress
// divisor separately (`fild; fild; fdivp` at 0x6a30d9, the checked
// quotient; docs/vc6/regalloc.md, x87 rounding temporaries), stores
// atan2's result straight into the angle and scales the stored wobble
// and step in place (`fst` at 0x6a31ce).
VA(0x005a5260, 0x1DC)
DC_ADDRESS(0x1542b4, 0x3ca)
MAC_ADDRESS(0x195d20, 0x348)  // order-map+arity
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
        psBolt->m_progress = checked_quotient(
            static_cast<float>(psBolt->m_totalLength - remaining),
            static_cast<float>(psBolt->m_totalLength));
    }

    if (psBolt->m_startThickness != psBolt->m_endThickness) {
        // The +-1 nudge is retail's: it biases the interpolation away
        // from zero so a taper of one pixel still moves.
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
    wobble = (psBolt->m_angleDistortMin + psBolt->m_angleDistortMax) / 200;
    wobble = wobble * ((2.5 - psBolt->m_progress) / 2.0);
    psBolt->m_distortedAngle = wobble + psBolt->m_angle;

    if (psBolt->m_angleDistortMin == 0 && psBolt->m_angleDistortMax == 0)
        return;

    // A bolt only wanders once it has further to go than one and a
    // half segments - unless it was asked to wander always.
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

// The two FIVE-row tables are indexed by the DISTANCE FROM THE NEARER
// EDGE of the drawn span, so row 0 paints both rims and the last row
// the middle. The FIFTEEN-row one is indexed by the span position
// itself, forwards for BOLT_COLOR_SPECTRUM and backwards from row 14 for
// BOLT_COLOR_SPECTRUM_REVERSED - the same ramp read in both directions, which is what
// the two colours are FOR.
// The bolt RASTERISER: step the pen one pixel along the bolt's current
// heading iDrawLength times and, at every position it actually moved
// to, paint a thickness-wide span straight into the screen bitmap.

// THE ARRIVAL LATCH is two-stage and reads off the last block.
// m_nearDestination is raised the first time the remaining manhattan
// distance drops under 15, and m_closestDistance then tracks the CLOSEST
// approach; once the bolt is either within 2 pixels or has started
// moving AWAY again (further than m_closestDistance + 1),
// m_atDestination goes up and DoBolt stops re-aiming it.

// The pixel store uses the fixed 800-pixel stride (Mac reads the bitmap
// pitch).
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
        if (psBolt->m_pixelX > 799) {
            psBolt->m_pixelX = 799;
            psBolt->m_x = 799;
        }
        if (psBolt->m_pixelY < 0) {
            psBolt->m_pixelY = 0;
            psBolt->m_y = 0;
        }
        if (psBolt->m_pixelY > 555) {
            psBolt->m_pixelY = 555;
            psBolt->m_y = 555;
        }

        x = psBolt->m_pixelX;
        y = psBolt->m_pixelY;
        if (psBolt->m_pixelX == iLastX) {
            if (psBolt->m_pixelY == iLastY)
                continue;
        }
        iLastX = psBolt->m_pixelX;
        iLastY = psBolt->m_pixelY;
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
                (gpWindowManager->screenBitmap->GetMap(0, 0) + y * 800)[x] =
                    static_cast<unsigned short>(
                        RGBto16(rgb[0], rgb[1], rgb[2]));
                break;
            }
            case BOLT_COLOR_GREEN: {
                unsigned char* rgb = g_boltGreenSpanColors[fromEdge];
                (gpWindowManager->screenBitmap->GetMap(0, 0) + y * 800)[x] =
                    static_cast<unsigned short>(
                        RGBto16(rgb[0], rgb[1], rgb[2]));
                break;
            }
            case BOLT_COLOR_SPECTRUM: {
                unsigned char* rgb = g_boltSpectrumColors[k - spanFirst];
                (gpWindowManager->screenBitmap->GetMap(0, 0) + y * 800)[x] =
                    static_cast<unsigned short>(RGBto16(
                        rgb[0], rgb[1], rgb[2]));
                break;
            }
            case BOLT_COLOR_SPECTRUM_REVERSED: {
                unsigned char* rgb = g_boltSpectrumColors[14 - (k - spanFirst)];
                (gpWindowManager->screenBitmap->GetMap(0, 0) + y * 800)[x] =
                    static_cast<unsigned short>(RGBto16(
                        rgb[0], rgb[1], rgb[2]));
                break;
            }
            case BOLT_COLOR_CHAIN_LIGHTNING: {
                unsigned short color;
                if (fromEdge == BOLT_SPAN_DEPTH_0)
                    color = RGBto16(255, 255, 255);
                else if (fromEdge == BOLT_SPAN_DEPTH_1)
                    color = RGBto16(240, 240, 255);
                else if (fromEdge == BOLT_SPAN_DEPTH_2)
                    color = RGBto16(224, 224, 255);
                else if (fromEdge == BOLT_SPAN_DEPTH_3)
                    color = RGBto16(216, 216, 255);
                else if (fromEdge == BOLT_SPAN_DEPTH_4)
                    color = RGBto16(200, 200, 255);
                else
                    color = RGBto16(192, 192, 255);
                (gpWindowManager->screenBitmap->GetMap(0, 0) + y * 800)[x] = color;
                break;
            }
            default:
                // Anything outside the six special values is a raw
                // 16-bit pixel, written straight through.
                (gpWindowManager->screenBitmap->GetMap(0, 0) + y * 800)[x] =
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

// The bolt constructor: clamp both endpoints into the screen, stamp the
// whole record from the thirteen parameters, decide whether the run is
// drawn along x or along y, measure it, and hand it to ResetBoltAngle
// for the first heading. Its parameter list is what NAMES most of
// SBolt - twenty-four field writes, thirteen of them a parameter going
// straight into a slot.

// THE TWO SPECIAL COLOURS DECIDE THE ORIENTATION DIFFERENTLY. An
// ordinary bolt is drawn along whichever axis it runs further on
// (`abs(dx) > abs(dy)`); BOLT_COLOR_SPECTRUM and BOLT_COLOR_SPECTRUM_REVERSED instead ask
// whether the source x is strictly inside the screen, i.e. they are the
// two that are drawn as screen-edge flashes.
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
    if (iSourceX > 799)
        iSourceX = 799;
    if (iSourceY < 0)
        iSourceY = 0;
    if (iSourceY > 555)
        iSourceY = 555;
    if (iDestX < 0)
        iDestX = 0;
    if (iDestX > 799)
        iDestX = 799;
    if (iDestY < 0)
        iDestY = 0;
    if (iDestY > 555)
        iDestY = 555;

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
        if (iSourceX <= 0 || iSourceX >= 799)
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

// The bolt ANIMATOR: seed one bolt from the thirteen shape parameters,
// then repeatedly draw every live bolt, push the union of what moved to
// the screen, fork the bolts that still have room, and re-aim them all,
// until every one of them has reached its destination.

// THE WORKING SET is `new SBolt[25]` (SBolt has no destructor, so no array
// cookie).

// Both retail builds use sin(angle) for the fork's X offset and
// cos(angle) for Y, matching DrawBolt's coordinate convention.
//
// Dead in retail (never read; SoD 3.1 /Od 0x6a3cd0, unconfirmed in
// Complete): two zeros after the split chance; their meaning is unknown.
// SoD 3.1 /Od 0x6a3cd0 form: the segment length's copy that DrawBolt is
// given, the locals declared at the top, the swap through i, the while
// loop, the fork test's continue and the frame loop.
// SoD 3.1 (replaced in Complete): /Od 0x6a3cd0 pushes each step's union
// with gpWindowManager->UpdateScreen; Complete scrolls the combat area to
// it first and repaints through UpdateCombatArea only when ScrollTo did not.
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
    int iUnusedA;
    int iUnusedB;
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
    // Quirk: iDrawsPerSeg is never read; this is 1 for every positive
    // segment length.
    iDrawsPerSeg = (iSegmentLength - 1) / iStepLength + 1;
    iSplitChanceTimes100 = iSplitFrequency * 100 / iSegmentLength;
    iUnusedA = 0;
    iUnusedB = 0;

    // A bolt fired leftwards wanders the other way, and the band is
    // normalised so the Random() below always gets a low-high pair.
    if (iSourceX > iDestX) {
        iAngleDistortMin = -iAngleDistortMin;
        iAngleDistortMax = -iAngleDistortMax;
    }
    if (iAngleDistortMin > iAngleDistortMax) {
        i = iAngleDistortMax;
        iAngleDistortMax = iAngleDistortMin;
        iAngleDistortMin = i;
    }

    bolts = new SBolt[25];
    // Dreamcast spells.cpp:3998 records the project max helper.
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

            // The extremes are taken BOTH SIDES of the draw because
            // DrawBolt advances the pen: the segment just drawn runs
            // from where the bolt was to where it now is, so both ends
            // have to enter the union.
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
            if (updBRX > 799)
                updBRX = 799;
            if (iUpdBRY > 555)
                iUpdBRY = 555;

            GameTime::DelayTil(iDelayTil);
            iDelayTil = GameTime::NextFrameTime(iDelayTil, iDelay);
            // DC 0x154ed8/0x154eec scroll and present through the combat
            // manager; the game calls the window manager directly (SoD 3.1
            // /Od 0x6a3cd0).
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
                    if (!bolts[i].m_atDestination) {
                        iAbsDist = abs(bolts[i].m_destX - bolts[i].m_pixelX)
                            + abs(bolts[i].m_destY - bolts[i].m_pixelY);
                        if (iMaxBolt < 25 && iAbsDist > iSegmentLength * 2
                            && Random(0, iSplitChanceTimes100) < 100) {
                            // m_startX is the last fork's position, so this
                            // throttles how often one bolt can fork; a bolt
                            // that has never forked from the screen's left
                            // edge skips the test outright.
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
            }
        }

        for (i = 0; i < iMaxBolt; i++)
            if (!bolts[i].m_atDestination)
                ResetBoltAngle(&bolts[i]);
    }

done:
    delete [] bolts;

    if (bHandleResets) {
        DrawFrame(true, false, false, 0, true, false);
        // The caster's own attack animation is flushed to its last
        // frame before the pointer comes back, so the stack is not
        // left frozen mid-swing behind the bolt.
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
    int bestIndex = -1;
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

// The frame of the SGEXPL explosion at which Earthquake actually brings
// the wall section down. Retail tests the animation counter against a
// bare 5; named here because a literal in an `==` is a cleanliness floor
// at zero, and because the value IS a domain point - the impact frame of
// one particular DEF - rather than a count.
const int g_earthquakeImpactFrame = 5;

// Chain Lightning: hit the aimed stack, then bounce to the nearest stack
// not yet hit, halving the damage each time, for as many stacks as the
// caster's mastery buys. Every jump after the first is drawn as a real
// animated bolt.

// Local names are the Dreamcast roster's own (variables.csv):
// the parameters are index/level/power and total_killed,
// current_damage, iCurX, iCurY, dest_x and iSegmentLength are attested
// rows. The base damage kept for the closing message has no roster row
// (SH4 held it in a register), so it is named from its one use.

// THE BOLT IS SHAPED BY THE DISTANCE IT HAS TO COVER:
// `_cpp_min(_cpp_max(distance / 10, 8), 30)` sets the segment length and
// a bolt longer than twenty segments is drawn with three passes instead
// of two. Both clamps are the address-selecting templates this file already
// carries.

// THE PEN CARRIES FORWARD: iCurX/iCurY start at the first stack's screen
// midpoint and are re-stamped to each stack as the chain moves, so every
// bolt is drawn from the stack just hit to the next one.

// `effected` IS COPIED OUT to every stack's bShowPowEffect at the end
// rather than being read there, which is how the single PowEffect call
// that follows knows which stacks to flash.
// Dreamcast and Mac retain ClearEffects and ComputeSpellDamage, and DC
// records ValidHex and army::get_owning_side. The dx and dy locals follow
// Mac's source order.
VA(0x005a6360, 0x34A)
DC_ADDRESS(0x155664, 0x3a4)
MAC_ADDRESS(0x197138, 0x46c)  // order-map+arity
DC_LOC(4255, 124)
void combatManager::ChainLightning(int index, int level, int power)
{
    // How many stacks Chain Lightning reaches, by mastery (Dreamcast's local
    // static; .rdata 0x642274, bounded by Earthquake's iOff behind it).
    DATA(0x00642274) static const int max_affected[kNumMasteries] = { 4, 4, 5, 5 };
    ClearEffects();
    gpMouseManager->HidePointer();

    long baseDamage = ComputeSpellDamage(eSpellChainLightning, power, level,
                                         NULL, NULL, NULL, false);
    int total_killed = 0;
    int current_damage = baseDamage;
    int i;
    // Not initialised: the pen is only ever read on an iteration after the
    // one that stamps it.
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
                DrawFrame(true, false, false, 0, true, false);
            }
            if (i <= 2 && target->get_owning_side() == currControl)
                PlayDoh[currControl] = 1;
        }
        total_killed += target->Damage(ModifySpellDamage(
            current_damage, eSpellChainLightning, Heroes[currControl],
            target->get_controller(), target, false));
        ArmyEffected[target->group][target->index] = true;
        index = GetNextChainLightningTarget(target, 1);
        if (index == -1)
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
    DrawFrame(true, false, false, 0, true, false);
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

// The mass-spell applier ClearEffects clears `effected` for, and the
// body is what slices that row: it rolls the cast separately per stack
// through SpellCastWorks and records the ones that took it.
// Original SetMassSpellInfluence public proves TSkillMastery for level.
// Complete widens the monster selector to the caster type.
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

// E:\gamedcs\spells.cpp:4424
// The MASS twin of cmbtmgr's PowEffect (0x468990), and it reads as one:
// five walks of armies[side][slot], gated on the caller's `effected` row.
//   1. arm the pow sprite on every affected stack, and budget the frame
//      count - the effect's own, raised to the longest wince or death
//      sequence any affected stack will play;
//   2. put those stacks INTO that sequence, wince or death by whether
//      the stack still has troops;
//   3. fire the force-feedback effect, then run the frame loop: advance
//      every affected stack's animation, park a finished wince back on
//      cs_wait, track the pow sprite's own frame, DrawFrame;
//   4. disarm the pow sprite;
//   5. after all of that - and this half runs even in QUICK COMBAT -
//      sweep the dead, hand any siege weapon back to its hero to
//      destroy, and redraw once if anything died.

// LoadSpellEffect (0x5a92f0, below) is EXPANDED here, not called:
// retail carries its whole dispose/GetSprite/cache-store body inline at
// the top, which is the /Ob2 single-TU rule doing its job.

// Both numTroops tests are `<= 0` with the death arm first: retail jumps
// `jg` into the wince arm and falls through to death in both walks, the
// arm order a `> 0` spelling cannot produce.

// Complete uses a dword death latch before clearing the vanish state.
//
// Evidence: SoD 3.1 /Od 0x6a4f40 declares the side, index and frame
// counters ahead of the quick-combat test and the frame budget after
// LoadSpellEffect, initialized by a conditional expression (temporary at
// EBP - 0x2c). Each walk has its own stack reference; the frame walk reads
// the sequence from the stack each time. (An earlier state of the TU took
// the conditional expression to 91.54% in Complete; it now matches.)
VA(0x005a67c0, 0x4AC)
DC_ADDRESS(0x155b28, 0x3e2)
MAC_ADDRESS(0x1976b8, 0x588)  // order-map+arity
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
            ? gCurLoadedSpellIcon->GetNumFrames(0) : 0;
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
                        && frame + 1 < gCurLoadedSpellIcon->GetNumFrames(0))
                        gCurSpellEffectFrame = frame;
                }
            }
            DrawFrame(true, false, false, 100, true, true);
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
        DrawFrame(true, false, false, 0, true, false);
    if (bSomeCreaturesVanish)
        MakeCreaturesVanish();
    checkRebirth();
}

// Dead in retail (never read; SoD 3.1 /Od 0x6a5630, unconfirmed in
// Complete): the slide's delay scaled by the combat speed (the frames pass
// the base period).
// SoD 3.1 /Od 0x6a5630 form: the goto out of the search and the clone's
// code after the failure message.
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
                    source->gridIndex + source->OffsetToFront(-1);
            }
            for (int iDirCount = 0; iDirCount < COMBAT_DIRECTION_COUNT;
                 iDirCount++) {
                int dir;
                if (source->facing == FACING_RIGHT)
                    dir = iDirCount;
                else
                    dir = 5 - iDirCount;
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
                    if (source->CanFit(hex, 0, NULL))
                        goto found;
                }
            }
        }
    }
    NormalDialog((*GameText)[GENERAL_TEXT_MIRROR_IMAGE_FAILED],
                 NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    return;

found:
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
    DrawFrame(true, false, false, 0, true, false);
}

// E:\gamedcs\spells.cpp:4705
// Summon Air/Earth/Fire/Water Elemental. The body builds a COMPLETE
// stack on the stack frame - a 0x548-byte `army` with its own
// constructor, InitClean and destructor - purely to ask CanFit where
// the new creature would stand, and then throws it away and lets
// AddArmy build the real one.

// The search is two nested loops with a no-repeat picker: the outer one
// walks columns INWARD from the caster's own edge (1, 2 ... or 15, 14 ...),
// the inner one draws rows 0..10 without repetition and takes the first
// that fits. A found hex ends both loops; an exhausted picker moves on to
// the next column.

// The traits copy uses the canonical sMonInfo aggregate assignment. DC's
// col/row_picker/hex scopes and lines 4729..4739 support the nested search
// with a found test inside the picker's lifetime.
//
// Evidence: SoD 3.1 /Od 0x6a5c00 counts col from 1 to 15, selects the
// column with a conditional expression, declares pick ahead of the picker
// and repeats the draw while the pick is valid and nothing fits.

// The message is built on the temporary, not through a named local.
VA(0x005a7080, 0x29A)
DC_ADDRESS(0x15627c, 0x248)
MAC_ADDRESS(0x198104, 0x2d8)  // order-map+arity
DC_LOC(4705, 53)
void combatManager::SummonElemental(SpellID spell, TCreatureType iMonType,
                                    int iSpellPower, int level)
{
    army test_army;
    test_army.InitClean();
    test_army.sMonInfo = akCreatureTypeTraits[iMonType];
    test_army.group = currControl;
    test_army.index = -1;
    test_army.facing = 1 - currControl;
    int hex = -1;
    for (int col = 1; col < 16; col++) {
        int column = currControl == 0 ? col : 16 - col;
        int pick;
        TPickANumber row_picker(0, 10);
        do {
            pick = row_picker.Pick();
            const int candidate = GetHexIndex(column, pick);
            if (pick >= 0 && test_army.CanFit(candidate, 0, NULL))
                hex = candidate;
        } while (pick >= 0 && hex == -1);
        if (hex != -1)
            break;
    }
    SummonedElemental[currControl] = iMonType;
    if (should_lower_door(&test_army, hex)) {
        DrawFrame(true, false, false, 0, true, false);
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
    AddArmy(currControl, iMonType, count, hex, creatureSummoned, 1);
}

// Dead in retail (never called; SoD 3.1 /Od 0x6a5fd0, unconfirmed in
// Complete): nothing calls it, so the linker drops its body.
// Unreferenced in every build that keeps it (SoD 3.1 /Od, Dreamcast) and
// linked out of Complete: a lightning bolt onto the target stack, from
// the side of the screen it faces, or from the battlefield's left or
// right edge when the stack stands near the top. army::CheckLuck shows
// good luck with the Fortune effect instead.
DC_ADDRESS(0x1564c4, 0x11e)
OD_ADDRESS(0x6a5fd0, 0x15c)
DC_LOC(4765, 44)
void combatManager::DoLuck(int iTargetGroup, int iTargetIndex)
{
    army* target = &Armies[iTargetGroup][iTargetIndex];
    int targetX = target->MidX();
    int targetY = target->TopY();
    if (targetY < 50)
        targetY = 50;
    int startX;
    int startY = 0;
    if (target->facing == 1) {
        if (targetX < 600)
            startX = targetX + targetY / 2 + 150;
        else
            startX = targetX - 150 - targetY / 2;
    } else {
        if (targetX > 200)
            startX = targetX - 150 - targetY / 2;
        else
            startX = targetX + targetY / 2 + 150;
    }
    if (targetY < 140) {
        startX = iTargetGroup ? 799 : 0;
        startY = targetY + 75;
    }
    if (startX < 0)
        startX = 0;
    if (startX > 799)
        startX = 799;
    DoBolt(0, startX, startY, targetX, targetY, 0, 0, 15, 15,
           startX > targetX ? 300 : 303, 40, 40, 10, 1, 1, 30, 0);
}

// DC spells.cpp:4815 proves hexcell& with long group/index (side/slot here).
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
    hex.deadArmyGroup[i] = -1;
    hex.deadArmyIndex[i] = -1;
    hex.iBodiesInHex--;
}

// Inlined in both resurrection paths.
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

// The Pit Lord's raise: the corpse leaves the grid and a fresh Demon
// stack takes its cell. DC records the SAMPLE2 local as sound; quick combat
// leaves it uninitialized. DC spells.cpp:4858..4859 calls
// get_resurrection_size before loading the corpse's original index.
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
    target = AddArmy(caster->get_controlling_side(),
                     eCreatureDemon, raised,
                     target->gridIndex, 0, 1);
    target->origPos = origPosition;
    ResetLimitCreature();
    if (!IsQuickCombat()) {
        UpdateGrid(0, 1);
        DrawFrame(true, false, false, 0, true, false);
        if (raised != 1)
            sprintf(gText, (*GameText)[GENERAL_TEXT_RISE_FROM_DEAD_MANY_FORMAT], raised,
                    target->GetName(raised));
        else
            sprintf(gText, (*GameText)[GENERAL_TEXT_RISE_FROM_DEAD_ONE_FORMAT], raised,
                    target->GetName(raised));
        mainWindow->combat_message(gText, true, false);
        WaitEndSample(sound, -1);
    }
}

// Resurrect: turn a pile of hit points back into whole creatures, put
// the stack back on the grid if it was dead, and play its death
// sequence BACKWARDS while the resurrection effect runs over it.

// Parameter and local names are the Dreamcast roster's own
// (variables.csv): target_army, hit_points_resurrected,
// temporary and the one local `hex`.

// THE COUNT ROUNDS UP AND THE REMAINDER BECOMES DAMAGE:
// `(hitPoints + total - 1) / hitPoints` creatures, and whatever the top
// one is short of full health lands in topCreatureDamage - which is why
// a resurrection that does not quite pay for the last creature still
// raises it, wounded. origNumTroops caps both.

// THE HIT-POINT BASE IS THE STACK'S OWN NUMTROOPS WHEN IT IS ZERO: a dead
// stack skips get_total_hit_points and its zero flows into the sum.

// THE DEATH SEQUENCE RUNS BACKWARDS: the frame index counts DOWN from
// its last frame for as long as the death sequence lasts, and the stack
// drops to cs_wait once the (possibly longer) effect sprite outlives it.

// Dreamcast attributes the name lookup to army::GetName.
VA(0x005a7560, 0x32F)
DC_ADDRESS(0x156840, 0x228)
MAC_ADDRESS(0x1986ec, 0x3b4)  // order-map+arity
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
        // DC's only named local is hex: each use recomputes the raised count.
        if (target_army->numTroops - oldCount != 1)
            sprintf(gText, (*GameText)[GENERAL_TEXT_RISE_FROM_DEAD_MANY_FORMAT],
                    target_army->numTroops - oldCount,
                    target_army->GetName(target_army->numTroops - oldCount));
        else
            sprintf(gText, (*GameText)[GENERAL_TEXT_RISE_FROM_DEAD_ONE_FORMAT],
                    target_army->numTroops - oldCount,
                    target_army->GetName(target_army->numTroops - oldCount));
        mainWindow->combat_message(gText, true, false);

        int effect = akSpellTraits[eSpellResurrection].m_effect;
        LoadSpellEffect(effect);
        long powFrames = gCurLoadedSpellIcon ? gCurLoadedSpellIcon->GetNumFrames(0) : 0;
        long deathFrames =
            target_army->stdIcon->GetNumFrames(cs_death);
        long frames = max(powFrames, deathFrames);
        target_army->bShowPowEffect = true;
        force_feedback::start_effect(akSpellEffectTraits[effect].m_immName, 1);
        for (long i = 0; i < frames; i++) {
            gCurSpellEffectFrame = i;
            if (target_army->currFrameType == cs_death) {
                if (i < deathFrames) {
                    target_army->currFrameIndex = deathFrames - i - 1;
                } else {
                    target_army->currFrameType = cs_wait;
                    target_army->currFrameIndex = 0;
                }
            }
            DrawFrame(true, false, false, 100, true, true);
        }
    }

    target_army->bShowPowEffect = false;
    target_army->sMonInfo.attributes &= ~creatureDead;
    DrawFrame(true, false, false, 0, true, false);
}

// Dreamcast's helper boundary and nine-statement body are preserved here;
// inlined into CastSpell.
DC_ADDRESS(0x156a68, 0x84)
MAC_ADDRESS(0x198aa0, 0xd8)
DC_LOC(4984, 22)
inline void combatManager::Resurrect(SpellID spell, int target_hex,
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

// Dreamcast emits this inline helper separately and CastSpell calls it at
// line 1713; Complete inlines it. The unused spellId parameter is kept
// because CodeView and the decorated Dreamcast signature both prove it.
// Retail loads the singular/plural noun in two branch arms (cast_spell
// +0x2178), so the ternary selects between two GetText calls.
DC_ADDRESS(0x156aec, 0xa8)
MAC_ADDRESS(0x198b78, 0x144)
DC_LOC(5041, 13)
inline void combatManager::ShowSpellCastFailure(army* targetArmy, int spellId)
{
    if (IsQuickCombat())
        return;
    SAMPLE2 sample = LoadPlaySample(DATA_COMPGEN(
        0x00688440, magicResistanceSampleName, "MagicRes.wav"));
    sprintf(gText, (*GameText)[GENERAL_TEXT_MAGIC_RESISTANCE_FORMAT],
            targetArmy->GetName(),
            targetArmy->numTroops == 1 ? (*GameText)[145]
                                         : (*GameText)[144]);
    mainWindow->combat_message(gText, true, false);
    SpellEffect(eSpellEffectMagicResistance, targetArmy, 100, false);
    WaitEndSample(sample, -1);
}

// SoD 3.1 /Od 0x6a6b00: the power product before the mastery bonus, and
// the modified damage assigned back before it is returned. Byte-flat here;
// CastSpell's expanded copies need it (see the note there).
VA(0x005a7890, 0x4D)
DC_ADDRESS(0x156b94, 0x9c)
MAC_ADDRESS(0x198cbc, 0x5c)
OD_ADDRESS(0x6a6b00, 0x6d)
DC_LOC(5065, 7)
int combatManager::ComputeSpellDamage(SpellID spell, int spellPower, int mastery,
                                      const hero* casting_hero, const hero* targetHero,
                                      const army* target, bool print_result) const
{
    long damage = akSpellTraits[spell].m_power_factor * spellPower
        + akSpellTraits[spell].m_mastery_bonus[mastery];
    damage = ModifySpellDamage(damage, spell, casting_hero, targetHero, target,
                               print_result);
    return damage;
}

// THE THREE MODIFIER STAGES, in the order the pushes fix them: the
// CASTER's own bonuses (hero::modify_spell_damage, artifacts and
// specialities), then the TARGET's creature traits
// (armygrp's free modify_spell_damage, keyed on creatureType), then the
// Protection-from-<school> row two functions below. `affectedHero` is
// DEAD - retail never reads [ebp+0x14] - which is why the parameter is
// still in the list: it is transcribed, not used.

// The message ladder is (lowered vs raised) x (one creature vs several),
// each arm formatting the stack's name and the ABSOLUTE difference.

// The difference is a named `long delta = damage - base_damage`.

// DC's line table closes the caster scope at 5092 and opens the whole
// target-dependent region at 5094, kept under `if (targetArmy)`.
VA(0x005a78e0, 0x2CD)
DC_ADDRESS(0x156c30, 0x192)
MAC_ADDRESS(0x198d18, 0x35c)  // anchor-callee+arity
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
        damage = const_cast<hero*>(castingHero)->modify_spell_damage(
            SpellID(iSpellType), damage, targetArmy);
    if (targetArmy) {
        // Native ModifySpellDamage keeps its int spell formal; the creature
        // modifier independently takes the SpellID enum.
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

VA(0x005a7bb0, 0xC5)
DC_ADDRESS(0x156dc4, 0xfe)
MAC_ADDRESS(0x199074, 0x15c)
DC_LOC(5134, 20)
int combatManager::ModifySpellDamageForSpells(int damage, int spell,
                                              const army* target) const
{
    if (!target)
        return damage;
    TSpellSchool school = akSpellTraits[spell].m_school;
    if ((school & eSchoolEarth)
        && target->get_spell_time(eSpellProtectionFromEarth))
        return static_cast<long>(static_cast<float>(damage)
                                 * target->protectionFromEarthFactor);
    if ((school & eSchoolAir)
        && target->get_spell_time(eSpellProtectionFromAir))
        return static_cast<long>(static_cast<float>(damage)
                                 * target->protectionFromAirFactor);
    if ((school & eSchoolFire)
        && target->get_spell_time(eSpellProtectionFromFire))
        return static_cast<long>(static_cast<float>(damage)
                                 * target->protectionFromFireFactor);
    if ((school & eSchoolWater)
        && target->get_spell_time(eSpellProtectionFromWater))
        return static_cast<long>(static_cast<float>(damage)
                                 * target->protectionFromWaterFactor);
    return damage;
}

// E:\gamedcs\spells.cpp:5164
// Earthquake, and it is three passes in one body.

// FIRST the screen SHAKES: the whole framebuffer is grabbed into the
// combat back-buffer and blitted back fifteen times at the offsets in
// the table above, three times over.

// THEN the wall sections are drawn by lot. `damage[i]` accumulates how
// many levels each of wallTargets' eight segments takes; each round
// censuses the segments that still have more strength than they have
// already been dealt, rolls Random(1, that), and walks the table again
// to the roll-th STANDING segment. The two walks disagree - the census
// tests `strength > damage[i]` and the picker tests `strength != 0` -
// and that is retail's, not a transcription slip.

// LAST the SGEXPL explosion plays over every segment that drew a level,
// and DamageWall is called from inside frame 5 of that animation, one
// call per segment. When there is nothing to draw, or the combat is
// quick, the same eight DamageWall calls happen in one sweep instead.

// Each frame rectangle is built straight in Extent; DC 5271..5293
// records no bounds local either.
//
// SoD 3.1 /Od 0x6a6ff0 form: EARTHQUAKE_FRAMES (Dreamcast's constant) in
// the first slot, damage and the draw's locals declared after the shake,
// one i for every walk and the roll kept in candidates.
// SoD 3.1 (replaced in Complete): /Od 0x6a6ff0 pushes each blast rectangle
// with gpWindowManager->UpdateScreen; Complete scrolls to it first.
VA(0x005a7c80, 0x408)
DC_ADDRESS(0x156ec4, 0x490)
MAC_ADDRESS(0x1991d0, 0x688)  // order-map+arity
DC_LOC(5164, 148)
void combatManager::Earthquake(int level)
{
    // The screen-shake path (Dreamcast's local static; .rdata 0x642284):
    // fifteen (dx, dy) pairs the framebuffer is blitted back at, three
    // times over.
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
        DrawFrame(true, false, false, 0, true, false);
    }

    int damage[kNumWallTargets];
    int remaining = akSpellTraits[eSpellEarthquake].m_mastery_bonus[level];
    int candidates;
    int drawn = 0;
    int i;
    memset(damage, 0, sizeof damage);
    while (remaining-- > 0) {
        candidates = 0;
        for (i = 0; i < kNumWallTargets; i++) {
            if (get_wall_strength(static_cast<TWallTargetId>(i)) > damage[i])
                candidates++;
        }
        if (candidates == 0)
            break;
        // DC calls Random here.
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
        launch_sample("WallHit.82m", -1, 3);
        for (int frame = 0; frame < blast->GetNumFrames(0); frame++) {
            unsigned long iDelayTil = GameTime::Get() + FRAME_PERIOD;
            DrawFrame(false, false, true, 0, false, false);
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
                if (frame == g_earthquakeImpactFrame) {
                    DamageWall(H3_ENUM_DECODE(TWallTargetId, i), damage[i]);
                }
                blast->Draw(0, frame, 0, 0,
                            Extent.Width(), Extent.Height(),
                            gpWindowManager->screenBitmap,
                            destX - blast->GetWidth() / 2, destY - blast->GetHeight() / 2,
                            false, true);
                // DC spells.cpp:5292/5293 scrolls and presents the extent
                // through the global combat manager; the game calls the
                // window manager directly (SoD 3.1 /Od 0x6a6ff0).
                gpWindowManager->UpdateScreen(Extent);
            }
            GameTime::DelayTil(iDelayTil);
        }
        ResourceManager::Dispose(blast);
        DrawFrame(true, false, false, 0, true, false);
    } else {
        for (i = 0; i < kNumWallTargets; i++) {
            DamageWall(H3_ENUM_DECODE(TWallTargetId, i), damage[i]);
        }
    }
    gpMouseManager->ShowPointer(false);
}

// Dead in retail (never read; SoD 3.1 /Od 0x7ccf00, confirmed in Complete):
// Earthquake uses iOff directly.
//
// Dreamcast's spells.obj ends 52 bytes past iOff and SoD's incremental
// link allows 49..52 samples. The seven zeroes at either end follow the
// symmetry of the ramp. The bound, name and type are inferred.
DATA(0x006422fc) extern const unsigned char g_earthquakeShakeAmplitudes[] = {
    0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 4, 5, 6, 6, 6,
    7, 7, 7, 7, 7,
    6, 6, 6, 5, 4, 3, 3, 2, 2, 2, 2, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0
};

VA(0x005a8090, 0x5A4)
DC_ADDRESS(0x157354, 0x4d2)
MAC_ADDRESS(0x199858, 0x5a0)
DC_LOC(5419, 229)
float combatManager::SpellCastWorkChance(SpellID spell, int side,
                                         const army* target,
                                         bool redirected,
                                         bool first_target,
                                         TSpellCasterType creature_spell) const
{
    const hero* const casting_hero = Heroes[side];
    hero* targetHero = target->get_controller();
    TCreatureType target_army_type = target->armyType;
    const TSpellTraits* traits = &akSpellTraits[spell];

    if (m_magicTerrain == MAGIC_TERRAIN_CURSED_GROUND) {
        int maxLevel = 1;
        if (traits->m_level > maxLevel)
            return 0.0f;
    }
    if (traits->m_level > 2) {
        if ((Heroes[0]
             && Heroes[0]->IsWieldingArtifact(eArtifactRecantersCloak))
            || (Heroes[1]
                && Heroes[1]->IsWieldingArtifact(eArtifactRecantersCloak)))
            return 0.0f;
    }
    if (spell == eSpellDispel) {
        if (targetHero
            && targetHero->IsWieldingArtifact(eArtifactSphereOfPermanence))
            return 0.0f;
        int mastery = casting_hero->get_spell_level(eSpellDispel, m_magicTerrain);
        if (mastery < eMasteryAdvanced && target->get_owning_side() != side)
            return 0.0f;
        if (mastery < eMasteryExpert) {
            bool found = false;
            for (int i = 10; i < kNumSpellsAndCreatureEffects; i++) {
                if (target->get_spell_time(SpellID(i))) {
                    found = true;
                    break;
                }
            }
            if (!found)
                return 0.0f;
        }
        return 1.0f;
    }
    if (spell == eSpellDispelHelpful) {
        if (targetHero
            && targetHero->IsWieldingArtifact(eArtifactSphereOfPermanence))
            return 0.0f;
        for (int i = 10; i < kNumSpellsAndCreatureEffects; i++) {
            if (target->get_spell_time(SpellID(i)) && akSpellTraits[i].m_karma > 0)
                return 1.0f;
        }
        return 0.0f;
    }
    if (target->get_spell_time(eSpellAntiMagic)
        && traits->m_level < target->antiMagicSpellLevel
        && !(traits->m_flags & SPELL_FLAG_CREATURE_EFFECT))
        return 0.0f;
    if (target->Is(creatureDead) && spell != eSpellResurrection
        && spell != eSpellAnimateDead && spell != eSpellSacrifice)
        return 0.0f;
    if (target->bAllUnitsKilled)
        return 0.0f;
    if (spell == eSpellSacrifice && !first_target
        && target->get_controlling_side() != side)
        return 0.0f;
    int benefit = traits->m_karma;
    if (!redirected && benefit < 0 && target->get_owning_side() == side
        && spell != eSpellBerserk)
        return 0.0f;
    if (!redirected && benefit > 0 && target->get_owning_side() != side)
        return 0.0f;

    switch (spell) {
    case eSpellHypnotize: {
        int mastery = casting_hero->get_spell_level(eSpellHypnotize,
                                                    m_magicTerrain);
        int value = iSideSpellPower[side]
                * akSpellTraits[eSpellHypnotize].m_power_factor
            + akSpellTraits[eSpellHypnotize].m_mastery_bonus[mastery];
        value += casting_hero->GetHeroSpellBonus(eSpellHypnotize,
                                                 target->sMonInfo.level, value);
        if (target->get_spell_time(eSpellMagicMirror)
            || target->numTroops * target->sMonInfo.hitPoints > value)
            return 0.0f;
        break;
    }
    case eSpellArmageddon:
        if (targetHero
            && targetHero->IsWieldingArtifact(eArtifactArmageddonsBlade))
            return 0.0f;
        break;
    case eSpellAntiMagic:
        if (target->Is(creatureClone))
            return 0.0f;
        break;
    case eSpellClone:
        if (target->Is(creatureClone) || target->iMirrorDestIndex != -1)
            return 0.0f;
        {
            int mastery = casting_hero->get_spell_level(eSpellClone,
                                                        m_magicTerrain);
            if (target->sMonInfo.level + 1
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
                value = caster->numTroops * 100;
            else
                value = caster->numTroops * 50;
        } else {
            int mastery = casting_hero->get_spell_level(spell, m_magicTerrain);
            int power_factor = akSpellTraits[spell].m_power_factor;
            value = iSideSpellPower[side] * power_factor
                + akSpellTraits[spell].m_mastery_bonus[mastery];
            value += casting_hero->GetHeroSpellBonus(spell,
                                                     target->sMonInfo.level,
                                                     value);
        }
        if (target->numTroops >= target->origNumTroops
            || target->sMonInfo.hitPoints > value)
            return 0.0f;
        break;
    }
    case eSpellSacrifice:
        if (!target->Is(creatureAlive))
            return 0.0f;
        if (target->Is(creatureSummoned))
            return 0.0f;
        if (first_target) {
            if (target->numTroops >= target->origNumTroops)
                return 0.0f;
        } else if (target->Is(creatureUndead) || target->numTroops <= 0) {
            return 0.0f;
        }
        break;
    }

    // Native SpellCastWorkChance takes int; get_spell_work_chance takes
    // the SpellID enum, so this is an actual interface boundary.
    if (benefit <= 0 && target->is_in_aura())
        return get_spell_work_chance(
        static_cast<SpellID>(spell) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */,
            target_army_type, casting_hero,
                                     targetHero)
            * 0.8f;
    return get_spell_work_chance(
        static_cast<SpellID>(spell) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */,
        target_army_type, casting_hero, targetHero);
}

VA(0x005a8640, 0x49)
DC_ADDRESS(0x157828, 0x8c)
MAC_ADDRESS(0x199df8, 0x60)
OD_ADDRESS(0x6a7e80, 0x55)
DC_LOC(5660, 4)
bool combatManager::SpellCastWorks(SpellID spell, int side,
                                   const army* target,
                                   bool redirected,
                                   TSpellCasterType creature_spell) const
{
    return SRandom(1, 100)
        <= static_cast<long>(SpellCastWorkChance(
               spell, side, target, redirected, true, creature_spell)
                             * 100.0f);
}

// The spell cursor's rollover line: what would this cast hit if it
// landed here. Eleven of the fifty-three ids in the 0xc..0x40 window get
// their own answer and everything else names the stack standing on the
// hex; the byte/jump table pair enumerates them, and its TOP entry proves
// eSpellRemoveObstacle 0x40.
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
        // The destination half of the two-click teleport: once a source
        // stack is latched the rollover stops naming stacks and prints
        // the fixed "pick a destination" row instead.
        if (g_teleportOriginPicked) {
            mainWindow->combat_message((*GameText)[GENERAL_TEXT_TELEPORT_HERE], false, false);
            return;
        }
        target = tcell->get_army();
        break;
    case eSpellRemoveObstacle:
        strcpy(gText, (*GameText)[GENERAL_TEXT_COMBAT_REMOVE_OBSTACLE_TARGET]);
        mainWindow->combat_message(gText, false, false);
        return;
    case eSpellForceField:
    case eSpellFireWall:
    case eSpellFrostRing:
    case eSpellFireball:
    case eSpellInferno:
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

// The line that goes up when a spell RESOLVES, and its first parameter
// is a three-way "who cast this": a hero (0), a creature ability (1) or
// an ARTIFACT (2). The artifact arm is what proves akArtifactTraits is
// the table behind 0x660b68's reference cell from this side - it names
// the caster out of that 32-byte-stride roster, keyed by spell, and the
// two keys it special-cases are exactly the two auto-cast combination
// artifacts SetNextArmy (0x465330) already pairs with the same spells:
// 0x81 Angelic Alliance for Prayer, 0x84 Armor of the Damned for the
// Slow / Curse / Weakness / Misfortune group. Read forwards there, read
// backwards here.

// ITS `default:` IS A Retail bug, TRANSCRIBED. When the artifact arm is
// reached with any spell outside those five it indexes akArtifactTraits
// with the SPELL id - `mov eax, [ebp+0xc]` sitting at the jump table's
// default target, past both constant arms. Nothing in the image can
// reach it (only those five spells auto-cast), so it never fires; it is
// still what the source says, and the load has to be at the default
// label rather than ahead of the switch for the bytes to come out.

// DC spells.cpp:5824/5825 calls get_current_army and army::GetName for
// the caster, just as 5754 calls GetName for the target. Keep both canonical
// boundaries and the text-resource getters. Restoring these source calls
// is byte-flat at 98.7602%; their retail expansion decisions belong to VC6.

// The artifact arm's selector: retail RELOADS `[ebp+0xc]` at that arm's
// default label where plain source lets CL keep the switch selector live
// from the dispatch, promoting it from EDX to ESI and rescheduling the
// akArtifactTraits subscript. A volatile reference once forced that reload,
// but it was not source evidence; MAX/history retains the negative control.
// Earlier spellings measured before that fix were all neutral or worse:
//   `int artifact = spellId;` with no default arm            88.90
//   the three format_string calls written out per arm        70.97
//   `int artifact;` hoisted to function scope       98.76 (neutral)
// Nine typed-index/traits/name lifetimes give six objects, all flat or worse.
// Reusing spellId as the artifact selector falls to 84.74%, despite the Mac
// register reuse; that allocation does not establish the source variable.
// The last one proved the promotion was global CSE rather than scope.

// Everything else in the body is byte-exact, INCLUDING both /Ob2
// asymmetries this function carries: of the nineteen
// `message = format_string(...)` sites retail calls basic_string::assign
// at eighteen and expands it at one (the hero arm's no-target half), and
// of their temporaries it calls _Tidy at seventeen and expands the
// destructor at two. Neither needed a pragma - writing the arms
// longhand in source order reproduces both.
VA(0x005a8950, 0x999)
DC_ADDRESS(0x157ae4, 0x548)
MAC_ADDRESS(0x19a1dc, 0x7f0)  // order-map+arity
DC_LOC(5749, 102)
void combatManager::ShowSpellMessage(TSpellCasterType bIsMonsterSpell, int spellId,
                                     army* targetArmy)
{
    if (IsQuickCombat())
        return;

    const char* targetName = targetArmy ? targetArmy->GetName() : NULL;
    const char* spellName = akSpellTraits[spellId].m_name;
    std::string message;
    switch (bIsMonsterSpell) {
    case eCasterCreature:
        switch (spellId) {
        case eSpellAge: {
            // The hit points the stack has just lost: its recomputed
            // maximum - origHitPoints rescaled by the same poisonPenalty
            // multiplier ResetRound keeps - minus what it has left. The
            // cast is to `float`, not double: retail spills the widened
            // integer back through the spellId parameter's OWN stack
            // slot as a 32-bit `fstp dword ptr [ebp+0xc]` before
            // reloading it for the multiply.
            long lost = static_cast<long>(
                            static_cast<float>(targetArmy->origHitPoints)
                            * targetArmy->poison_penalty + 0.95f)
                - targetArmy->sMonInfo.hitPoints;
            if (targetArmy->numTroops == 1)
                message = format_string((*GameText)[GENERAL_TEXT_AGE_ONE_FORMAT],
                                        targetName, lost);
            else
                message = format_string((*GameText)[GENERAL_TEXT_AGE_MANY_FORMAT],
                                        targetName, lost);
            break;
        }
        case eSpellDisease:
            if (targetArmy->numTroops == 1)
                message = format_string((*GameText)[GENERAL_TEXT_DISEASE_ONE_FORMAT], targetName);
            else
                message = format_string((*GameText)[GENERAL_TEXT_DISEASE_MANY_FORMAT], targetName);
            break;
        case eSpellDispelHelpful:
            message = format_string((*GameText)[GENERAL_TEXT_DISPEL_BENEFICIAL_SPELLS_FORMAT], targetName);
            break;
        case eSpellBlind:
            message = format_string((*GameText)[GENERAL_TEXT_BLIND_FORMAT], targetName);
            break;
        case eSpellCurse:
            message = format_string((*GameText)[GENERAL_TEXT_MISFORTUNE_FORMAT], targetName);
            break;
        case eSpellStone:
            if (targetArmy->numTroops == 1)
                message = format_string((*GameText)[GENERAL_TEXT_PETRIFY_ONE_FORMAT], targetName);
            else
                message = format_string((*GameText)[GENERAL_TEXT_PETRIFY_MANY_FORMAT], targetName);
            break;
        case eSpellBind:
            message = format_string((*GameText)[GENERAL_TEXT_BIND_FORMAT], targetName);
            break;
        case eSpellPoison:
            if (targetArmy->numTroops == 1)
                message = format_string((*GameText)[GENERAL_TEXT_POISON_ONE_FORMAT], targetName);
            else
                message = format_string((*GameText)[GENERAL_TEXT_POISON_MANY_FORMAT], targetName);
            break;
        case eSpellParalyze:
            if (targetArmy->numTroops == 1)
                message = format_string((*GameText)[GENERAL_TEXT_PARALYZE_ONE_FORMAT], targetName);
            else
                message = format_string((*GameText)[GENERAL_TEXT_PARALYZE_MANY_FORMAT], targetName);
            break;
        default: {
            // Every OTHER creature ability names its own caster - the
            // stack whose turn it is - and then appends the target
            // clause only if there is a target to name.
            const army* caster = get_current_army();
            const char* casterName = caster->GetName();
            if (caster->numTroops == 1)
                message = format_string((*GameText)[GENERAL_TEXT_CREATURE_CASTS_SPELL_ONE_FORMAT],
                                        casterName, spellName);
            else
                message = format_string((*GameText)[GENERAL_TEXT_CREATURE_CASTS_SPELL_MANY_FORMAT],
                                        casterName, spellName);
            if (targetName)
                message += format_string((*GameText)[GENERAL_TEXT_SPELL_TARGET_SUFFIX_FORMAT],
                                         targetName);
            break;
        }
        }
        break;
    case eCasterArtifact: {
        int artifact;
        switch (spellId) {
        case eSpellPrayer:
            artifact = eArtifactAngelicAlliance;
            break;
        case eSpellCurse:
        case eSpellWeakness:
        case eSpellMisfortune:
        case eSpellSlow:
            artifact = eArtifactArmorOfTheDamned;
            break;
        }
        message = format_string((*GameText)[GENERAL_TEXT_HERO_CASTS_SPELL_FORMAT],
                                akArtifactTraits[artifact].m_name, spellName);
        break;
    }
    default:
        if (targetName)
            message = format_string((*GameText)[GENERAL_TEXT_HERO_CASTS_SPELL_ON_TARGET_FORMAT],
                                    Heroes[currControl]->name, spellName,
                                    targetName);
        else
            message = format_string((*GameText)[GENERAL_TEXT_HERO_CASTS_SPELL_FORMAT],
                                    Heroes[currControl]->name, spellName);
        break;
    }
    mainWindow->combat_message(message.c_str(), true, false);
}

// The spell-effect sprite cache: it keys on powSpellEffect, releases the held
// sprite through vtable slot 1
// (CSprite::Dispose) and reloads from akSpellEffectTraits' 12-byte rows.
// -1 is the sentinel Close() uses to drop the cache without reloading.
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
        if (effect != -1)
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
    if (numArmies[side] >= MAX_COMBAT_ARMIES)
        return false;
    if (SummonedElemental[side] == eCreatureNone)
        return true;
    return get_elemental_type(spell) == SummonedElemental[side];
}

// DC line 5934 calls the canonical GridY and RowIsOdd header helpers. One
// result variable, defaulted before the row test.
DC_ADDRESS(0x158108, 0x78)
MAC_ADDRESS(0x19ab30, 0x60)
DC_LOC(5928, 23)
int combatManager::GetSpellWallHex(int base_index, int row_offset, int side)
{
    int hex = base_index;
    if (row_offset == 1) {
        hex -= COMBAT_GRID_ROW_STRIDE;
        if (RowIsOdd(GridY(base_index))) {
            if (side == 1)
                --hex;
        } else if (side == 0) {
            ++hex;
        }
    } else if (row_offset == SPELL_WALL_SECOND_ROW) {
        hex -= 2 * COMBAT_GRID_ROW_STRIDE;
    }
    return hex;
}

// COMDAT pairing: _Tree<SpellID, SpellID, set>::insert.
VA_COMPGEN(0x005a9450, 0x115, TREE_INSERT, SpellID_set)

VA_COMPGEN(0x005a9570, 0x2F9, TREE_NODE_INSERT, SpellID_set)

VA_COMPGEN(0x005a9870, 0xB3, TREE_CONST_ITERATOR_DEC, SpellID_set)
