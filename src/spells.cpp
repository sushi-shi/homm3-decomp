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
#include "game.h"
#include "hero.h"
#include "herospec.h"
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
// a two-click cast. No DC row carries it.
DATA(0x006a3cac)
static unsigned char g_teleportSourcePicked;

// One row per spell effect (spelleffect_type.h): its .def sprite, its
// Immersion effect and its overlay placement word. spells.obj's .rdata
// opens with it (0x641e08, 83 rows of 12 bytes up to g_magicArrowSprites).
DATA(0x00641e08) const TSpellEffectTraits akSpellEffectTraits[kNumSpellEffects] = {
    { "C10spW.def", "Prayer", 256 },
    { "C11spA0.def", "Lightning_Bolt", 2 },
    { "C01spA0.def", "AirShield", 1 },
    { "C02spA0.def", "Backlash", 1 },
    { "C01spE0.def", "AnimateDead", 1 },
    { "C02spE0.def", "AntiMagic", 1 },
    { "C02spF0.def", "Blind", 1 },
    { "C04spA0.def", "Counterstroke", 1 },
    { "C04spE0.def", "DeathRipple", 1 },
    { "C04spF0.def", "Fireblast", 1 },
    { "C05spE0.def", "Decay", 0 },
    { "C05spF0.def", "FireShield", 1 },
    { "C06spF0.def", "Firestorm", 15 },
    { "C07spA0.def", "DisruptiveRay_Ray", 15 },
    { "C07spA1.def", "DisruptiveRay_Burst", 257 },
    { "C0fear.def", "Fear", 257 },
    { "C08spE0.def", "MeteorShower", 1 },
    { "C08spF0.def", "Frenzy", 1 },
    { "C09spA0.def", "Fortune", 1 },
    { "C09spE0.def", "MuckAndMire", 0 },
    { "C09spW0.def", "Mirth", 1 },
    { "C10spA0.def", "Hypnotize", 1 },
    { "C11spE0.def", "ProtectionFromAir", 0 },
    { "C11spF0.def", "ProtectionFromWater", 0 },
    { "C11spW0.def", "ProtectionFromFire", 0 },
    { "C12spA0.def", "Precision", 1 },
    { "C13spA0.def", "ProtectionFromEarth", 0 },
    { "C13spE0.def", "Shield", 1 },
    { "C13spW0.def", "Slayer", 1 },
    { "C14spA0.def", "SacredBreath", 257 },
    { "C14spE0.def", "Sorrow", 1 },
    { "C15spA0.def", "TailWind", 0 },
    { "C15spE0.def", "Forcefield_2", 0 },
    { "C15spE9.def", "Forcefield_3", 0 },
    { "C18spW0.def", "RemoveObstacle", 0 },
    { "C01spF0.def", "Berserk", 1 },
    { "C01spW0.def", "Bless", 1 },
    { "C03spA0.def", "ChainLightning_Bolt", 2 },
    { "C03spA1.def", "ChainLightning_Dust", 1 },
    { "C03spW0.def", "Cure", 1 },
    { "C04spW0.def", "Curse", 1 },
    { "C05spW0.def", "Dispel", 1 },
    { "C06spW0.def", "Forgetfulness", 1 },
    { "C07spF0.def", "Firewall_2", 4 },
    { "C07spF9.def", "Firewall_3", 4 },
    { "C07spW0.def", "FrostRing", 1 },
    { "C08spW5.def", "IceRay_Burst", 257 },
    { "C09spF0.def", "LandMine", 4 },
    { "C10spF0.def", "Misfortune", 1 },
    { "C11spA1.def", "Lightning_Dust", 0 },
    { "C12spE0.def", "Resurrection", 257 },
    { "C12spF0.def", "Sacrifice_Slay", 1 },
    { "C12spF1.def", "Sacrifice_Resurrect", 257 },
    { "C13spF.def", "SpontaneousCombustion", 1 },
    { "C16spE0.def", "ToughSkin", 1 },
    { "C17spE0.def", "Quicksand", 4 },
    { "C17spW0.def", "Weakness", 1 },
    { "C09spF3.def", "LandMineExplosion", 0 },
    { "C17spE2.def", "DispelQuicksand", 4 },
    { "C09spF2.def", "DispelLandMine", 4 },
    { "C15spE2.def", "DispelForcefield_2", 4 },
    { "C15spE11.def", "DispelForcefield_3", 4 },
    { "C07spF2.def", "DispelFirewall_2", 4 },
    { "C07spF11.def", "DispelFirewall_3", 4 },
    { "C20SPX.DEF", "MagicBolt_Burst", 1 },
    { "C07spF60.def", "Firewall_1", 4 },
    { "C07spF62.def", "DispelFirewall_1", 4 },
    { "sp11_.def", "Poison", 1 },
    { "sp02_.def", "Bind", 0 },
    { "sp05_.def", "Disease", 1 },
    { "sp10_.def", "Paralyze", 0 },
    { "sp01_.def", "Age", 1 },
    { "sp04_.def", "DeathCloud", 271 },
    { "sp03_.def", "DeathBlow", 1 },
    { "sp06_.def", "DrainLife", 257 },
    { "sp07_A.def", "MagicChannel_Suck", 1 },
    { "sp07_B.def", "MagicChannel_Spew", 1 },
    { "sp08_.def", "MagicDrain", 0 },
    { "sp09_.def", "MagicResistance", 3 },
    { "sp12_.def", "Regenerate", 257 },
    { "c07spe0.def", "DeathStare", 1 },
    { "c0acid.def", "AcidBreath", 1 },
    { "poof.def", "Poof", 0 }
};

// CastSpell's projectile tables. Retail fixes the five-entry extents through
// ShootAnimatedMissile's `nsprites` argument and Dreamcast lines 1028/1056
// prove their source roles. The first row of each pair is visibly five image
// pointers in retail; the second is five IEEE-754 angles.
DATA(0x006421ec) const char* const g_magicArrowSprites[5] = { "c20spx0.def", "c20spx1.def", "c20spx2.def", "c20spx3.def", "c20spx4.def" };
DATA(0x00642200) const float g_magicArrowAngles[5] = { 0.0f, -16.0f, -34.0f, -56.0f, -83.0f };

// The two mastery-indexed placement counts immediately following the Magic
// Arrow tables. CastSpell's retail switch reads the first for Quicksand and
// the second for Land Mine; both rows are exactly {4, 4, 6, 8}.
DATA(0x00642214)
static const int g_quicksandCountByMastery[kNumMasteries] = { 4, 4, 6, 8 };
DATA(0x00642224)
static const int g_landMineCountByMastery[kNumMasteries] = { 4, 4, 6, 8 };

DATA(0x00642234) const char* const g_iceBoltSprites[5] = { "c08spw0.def", "c08spw1.def", "c08spw2.def", "c08spw3.def", "c08spw4.def" };
DATA(0x00642248) const float g_iceBoltAngles[5] = { 0.0f, -16.0f, -34.0f, -56.0f, -83.0f };

// Disrupting Ray has the same source-level projectile pair as the two
// five-frame missiles above, but retail's call fixes both extents to one.
DATA(0x0064225c) const char* const g_disruptingRaySprites[1] = { "c07spA0.def" };
DATA(0x00642260) const float g_disruptingRayAngles[1] = { 0.0f };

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
int combatManager::ViewSpells() const
{
    int i;

    if (!Heroes[currControl])
        return -1;

    if (bSpellsCast[currControl] && !DebugNoSpellLimit)
        return -1;

    if (OnAntiMagicGarrison) {
        NormalDialog(g_generalText->GetText(GENERAL_TEXT_GARRISON_ADVENTURE_SPELL),
                     NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1,
                     0, -1, 0);
        return -1;
    }

    for (i = 0; i < 2; ++i) {
        if (Heroes[i]
            && Heroes[i]->IsWieldingArtifact(eArtifactOrbOfInhibition)) {
            NormalDialog(
                format_string(
                    g_generalText->GetText(GENERAL_TEXT_ANTI_MAGIC_ARTIFACT_FORMAT), Heroes[i]->name,
                    akArtifactTraits[eArtifactOrbOfInhibition].m_name)
                    .c_str(),
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            return -1;
        }
    }

    // The spellbook window is a block-scoped named local, not a temporary.

    // The last two arguments read the other way round from the declarator's
    // names: the CONTEXT is the literal eContextCombat and `magicTerrain`
    // receives the combat's spell-restriction code.
    {
        TSpellbookWindow spellbook(*Heroes[currControl],
                                   ArmyGroups[1 - currControl],
                                   TSpellbookWindow::eContextCombat,
                                   m_magicTerrain);
        spellbook.DoModal(false);
    }

    if (gpWindowManager->dialogReturn == DIALOG_RETURN_CANCEL)
        return -1;

    int level = akSpellTraits[gpWindowManager->dialogReturn].m_level;
    if (level > 1 && m_magicTerrain == COMBAT_SPELL_RESTRICTION_NO_CREATURE_SPELLS) {
        NormalDialog(g_generalText->GetText(GENERAL_TEXT_CURSED_GROUND_HIGH_LEVEL_SPELL),
                     NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1,
                     0, -1, 0);
        return -1;
    }

    if (level > 2) {
        for (i = 0; i < 2; ++i) {
            if (Heroes[i]
                && Heroes[i]->IsWieldingArtifact(eArtifactRecantersCloak)) {
                std::string message = format_string(
                    g_generalText->GetText(GENERAL_TEXT_ARTIFACT_BLOCKS_HIGH_LEVEL_SPELLS_FORMAT),
                    akArtifactTraits[eArtifactRecantersCloak].m_name,
                    Heroes[currControl]->name);
                NormalDialog(message.c_str(),
                             NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                return -1;
            }
        }
    }

    return gpWindowManager->dialogReturn;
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
static void mark_area_highlights(SpellID spell, TSkillMastery mastery, long hex)
{
    std::vector<army*> targets;
    unsigned char changed = 0;
    gpCombatManager->mark_area_effect(spell, hex, mastery, targets);
    for (int side = 0; side < 2; side++) {
        army* thisArmy = gpCombatManager->Armies[side];
        for (int i = 0; i < gpCombatManager->numArmies[side];
             i++, thisArmy++) {
            if (thisArmy->Is(creatureImmobilized))
                continue;
            if (!gpCombatManager->ValidSpellTargetArmy(
                    spell, gpCombatManager->currControl, thisArmy, true, 0))
                continue;
            if (thisArmy->set_inside_area_effect(
                    gpCombatManager->ArmyEffected[side][i]))
                changed = 1;
        }
    }
    if (gConfig.bCombatShowMouseHex) {
        std::vector<long> hexes;
        if (spell == eSpellBerserk) {
            gpCombatManager->mark_berserk_area_effect(hex, mastery, hexes);
        } else {
            long radius = spell == eSpellInferno ? 2 : 1;
            unsigned char includeCenter = spell != eSpellFrostRing;
            gpCombatManager->mark_area_effect(hex, radius, includeCenter,
                                              hexes);
        }
        int i = hexes.size();
        while (i--) {
            if (!combatManager::ValidHex(hexes[i]))
                continue;
            army* target = gpCombatManager->cell[hexes[i]].get_army();
            if (target && !target->is_in_area_highlight())
                hexes.erase(hexes.begin() + i);
        }
        gpCombatManager->UpdateMouseGrid(hex, hexes, 1);
        changed = 1;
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
    return updateSpellTarget(gpCombatManager->GetGridIndex(x, y));
}

// Retail calls getMagicMirrorChance before random in the reflection test.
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
// Original ?InitiateSpell@combatManager@@QAAXW4SpellID@@@Z proves
// the canonical spell enum; Complete adds the integer creature selector.
// Focused VC6 enum restoration preserves all 2784 emitted section bytes.
// The finder still expands here while retail and Mac retain it; the enum
// fact fixes the interface without resolving that ordinary-helper boundary.
VA(0x0059ec50, 0xAA8)
DC_ADDRESS(0x14ecbc, 0x85e)
MAC_ADDRESS(0x18f7ac, 0x9b8)  // retail+dc-shape
void combatManager::InitiateSpell(ESpellId spellToCast, int creatureSpell)
{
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
            NormalDialog(g_generalText->GetText(GENERAL_TEXT_SPELL_NO_VALID_TARGET),
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0,
                         -1, 0, -1, 0, -1, 0);
        } else {
            giNextAction = COMBAT_ACTION_CAST_SPELL;
            giNextActionExtra = spellToCast;
        }
        break;

    case eSpellEarthquake:
        if (fortificationLevel <= 0) {
            NormalDialog(g_generalText->GetText(GENERAL_TEXT_EARTHQUAKE_NO_WALLS),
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
        if (!HasValidSpellTarget(spellToCast, mastery, currControl, true, 0)) {
            NormalDialog(g_generalText->GetText(GENERAL_TEXT_SPELL_NO_VALID_TARGET),
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0,
                         -1, 0, -1, 0, -1, 0);
            break;
        }

        giNextAction = creatureSpell == 1 ? COMBAT_ACTION_ARMY_CAST_SPELL
                                      : COMBAT_ACTION_CAST_SPELL;
        giNextActionExtra = spellToCast;
        if (SpellTargetsASingleArmy(spellToCast, mastery)) {
            updateSpellTargetFromMouse();
            gpWindowManager->DoDialog(NULL, HandleCastSpell, 0);
            if (!giNextAction)
                break;

            army* target = find_spell_target(spellToCast, currControl,
                                             giNextActionGridIndex, true, 0);
            if (target && spellToCast != eSpellDispel
                    && target->get_owning_side() != currControl
                    && !target->Is(creatureImmobilized)) {
                int mirrorChance = target->getMagicMirrorChance();
                if (mirrorChance >= Random(1, 100)) {
                    TPickANumber picker(0, numArmies[currControl] - 1);
                    int picked;
                    // Both retail builds test creature type (+0x34), not hex (+0x38).
                    do {
                        picked = picker.Pick();
                    } while (picked >= 0
                             && (Armies[currControl][picked].Is(creatureImmobilized)
                                 || Armies[currControl][picked].armyType
                                        == eCreatureArrowTower));
                    giNextActionGridIndex2 = Armies[currControl][picked].gridIndex;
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
        giNextAction = creatureSpell == 1 ? COMBAT_ACTION_ARMY_CAST_SPELL
                                      : COMBAT_ACTION_CAST_SPELL;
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
        g_teleportSourcePicked = 0;
        if (!HasValidSpellTarget(spellToCast, mastery, currControl, true, 0)) {
            NormalDialog(g_generalText->GetText(GENERAL_TEXT_SPELL_NO_VALID_TARGET),
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0,
                         -1, 0, -1, 0, -1, 0);
            return;
        }
        giNextAction = COMBAT_ACTION_CAST_SPELL;
        giNextActionExtra = spellToCast;
        gpWindowManager->DoDialog(NULL, HandleCastTeleport, 0);
        if (!giNextAction)
            break;
        g_teleportSourcePicked = 1;
        gpWindowManager->DoDialog(NULL, HandleGetTeleportDestination, 0);
        break;

    case eSpellSacrifice:
        if (!HasValidSpellTarget(spellToCast, mastery, currControl, true, 0)) {
            NormalDialog(g_generalText->GetText(GENERAL_TEXT_SPELL_NO_VALID_TARGET),
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0,
                         -1, 0, -1, 0, -1, 0);
            return;
        }
        if (!HasValidSpellTarget(spellToCast, mastery, currControl, false, 0)) {
            NormalDialog(g_generalText->GetText(GENERAL_TEXT_SPELL_NO_VALID_TARGET),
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
        if (!HasValidSpellTarget(spellToCast, mastery, currControl, true, 0)) {
            NormalDialog(g_generalText->GetText(GENERAL_TEXT_SPELL_WILL_NOT_AFFECT_ANYTHING),
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0,
                         -1, 0, -1, 0, -1, 0);
            return;
        }
        giNextAction = COMBAT_ACTION_CAST_SPELL;
        giNextActionExtra = spellToCast;
        gpWindowManager->DoDialog(NULL, HandleCastSpell, 0);
        break;

    case eSpellClone:
        if (numArmies[currControl] >= 20) {
            sprintf(gText, g_generalText->GetText(GENERAL_TEXT_SUMMON_ARMY_LIMIT_FORMAT),
                    numArmies[currControl]);
            NormalDialog(gText,
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            return;
        }
        if (!HasValidSpellTarget(spellToCast, mastery, currControl, true, 0)) {
            NormalDialog(g_generalText->GetText(GENERAL_TEXT_SPELL_NO_VALID_TARGET),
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
    case eSpellSummonAirElemental: {
        int side = currControl;
        if (AbleToSummonElemental(spellToCast, side)) {
            giNextAction = COMBAT_ACTION_CAST_SPELL;
            giNextActionExtra = spellToCast;
        } else {
            hero* castingHero = Heroes[side];
            const char* gender;
            if (castingHero->IsMale())
                gender = g_generalText->GetText(GENERAL_TEXT_MALE_POSSESSIVE_PRONOUN);
            else
                gender = g_generalText->GetText(GENERAL_TEXT_FEMALE_POSSESSIVE_PRONOUN);
            const char* creatureNameText = GetArmyName(SummonedElemental[side], 2);
            sprintf(gText, g_generalText->GetText(GENERAL_TEXT_ELEMENTAL_SUMMON_LIMIT_FORMAT), castingHero->name,
                    creatureNameText, gender);
            NormalDialog(gText,
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        }
        break;
    }

    // An empty default (DC 498..505 unrecorded) keeps the earlier copy of
    // each cross-jumped tail, as retail does.
    default:
        break;
    }

    gpMouseManager->SetPointer(CBT_ARROW_POINTER, mouseManager::COMBAT_SET);
}

// Complete factors the live rollover update out of InitiateSpell and the
// dialog handler. There is no Dreamcast counterpart, so the name is
// behaviour-derived; an out-of-range hex still reaches ValidSpellTarget,
// whose InInvisibleColumn helper rejects it.
VA(0x0059f700, 0x192)
MAC_ADDRESS(0x18f538, 0x22c)  // retail-only factored helper
static int updateSpellTarget(long hex)
{
    combatManager* manager = gpCombatManager;
    unsigned char markArea = 0;
    SpellID spell = manager->giNextActionExtra;
    hero* castingHero = manager->Heroes[manager->currControl];
    int creatureSpell = manager->giNextAction == COMBAT_ACTION_ARMY_CAST_SPELL;
    unsigned int spellFlags = akSpellTraits[spell].m_flags;
    TSkillMastery mastery;
    if (!castingHero)
        mastery = eMasteryNone;
    else
        mastery = castingHero->get_spell_level(spell, manager->m_magicTerrain);

    if ((spellFlags & SPELL_TARGET_MARK_AREA) == SPELL_TARGET_MARK_AREA
            || spell == eSpellBerserk)
        markArea = 1;

    int result;
    if (!combatManager::InInvisibleColumn(hex)
            && gpCombatManager->ValidSpellTarget(
                static_cast<ESpellId>(spell), mastery, hex, gpCombatManager->currControl, true,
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
            static_cast<ESpellId>(spell) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */,
            g_generalText->GetText(GENERAL_TEXT_SELECT_SPELL_TARGET), hex);
        gpCombatManager->TurnOffHighlighter(true);
    }
    if (markArea)
        mark_area_highlights(
            spell,
            static_cast<TSkillMastery>(mastery) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */,
            hex);
    return result;
}

// Original check_landmine public QAA_NJPAVarmy@@_N proves result and
// walking flag; Complete forwards that flag from the bool obstacle worker.
VA(0x0059fb40, 0x182)
DC_ADDRESS(0x14f51c, 0x18e)
MAC_ADDRESS(0x190164, 0x1f4)
bool combatManager::check_landmine(long hex, army* current_army,
                                      bool is_walking)
{
    if (!current_army->numTroops)
        return false;
    if ((cell[hex].attributes & hexcell::IS_LANDMINE) == 0)
        return false;

    TObstacle* obstacle = &GetObstacle(cell[hex].obstacleIndex);

    if (obstacle->IsVisible(current_army->get_owning_side()))
        return false;

    if (SpellCastWorkChance(eSpellLandMine, obstacle->m_owner, current_army,
                            false, true, 0) <= 0.0f)
        return false;

    if (is_walking)
        current_army->stop_sample(army::TSampleID(0));

    long base = obstacle->m_damage;
    long damage = ModifySpellDamage(base, eSpellLandMine,
                                    Heroes[obstacle->m_owner],
                                    current_army->get_controller(),
                                    current_army, 1);
    int deaths = current_army->Damage(damage);

    damage_message(akSpellTraits[eSpellLandMine].m_name, 1, damage,
                   current_army, deaths);
    RemoveObstacle(cell[hex].obstacleIndex);

    SAMPLE2 sample;

    if (!IsQuickCombat()) {
        sample = LoadPlaySample(
            DATA_COMPGEN(0x00688410, landMineSoundName, "landkill.wav"));
        current_army->bShowPowEffect = 1;
    }
    PowEffect(eSpellEffectLandMineExplosion, 1);
    if (!IsQuickCombat())
        WaitEndSample(sample, -1);

    if (current_army->numTroops > 0 && is_walking)
        current_army->play_sample(army::TSampleID(0));
    checkRebirth();
    return true;
}

// Original check_fire_wall public QAA_NJPAVarmy@@_N proves both
// boolean domains, matching the landmine predicate in the same chain.
VA(0x0059fcd0, 0x10E)
DC_ADDRESS(0x14f6ac, 0x12e)
MAC_ADDRESS(0x190358, 0x170)
bool combatManager::check_fire_wall(long hex, army* current_army,
                                      bool is_walking)
{
    if (!current_army->numTroops)
        return false;
    if ((cell[hex].attributes & hexcell::IS_FIREWALL) == 0)
        return false;

    TObstacle* obstacle = &GetObstacle(cell[hex].obstacleIndex);

    if (SpellCastWorkChance(eSpellFireWall, obstacle->m_owner, current_army,
                            false, true, 0) <= 0.0f)
        return false;

    if (is_walking)
        current_army->stop_sample(army::TSampleID(0));

    long base = obstacle->m_damage;
    long damage = ModifySpellDamage(base, eSpellFireWall,
                                    Heroes[obstacle->m_owner],
                                    current_army->get_controller(),
                                    current_army, 1);
    int deaths = current_army->Damage(damage);

    damage_message(akSpellTraits[eSpellFireWall].m_name, 1, damage,
                   current_army, deaths);
    PowEffect(eSpellEffectNone, 1);

    if (current_army->numTroops > 0 && is_walking)
        current_army->play_sample(army::TSampleID(0));
    checkRebirth();
    return true;
}

VA(0x0059fde0, 0x44)
MAC_ADDRESS(0x1904c8, 0x78)
void combatManager::animateMagicArrow(int x, int y, army* target)
{
    if (!IsQuickCombat()) {
        ShootAnimatedMissile(x, y, target->MidX(), target->MidY(), 5,
                             g_magicArrowAngles, g_magicArrowSprites);
    }
}

// DC spells.cpp:849/925/962/996 proves all four obstacle push_back calls;
// their native vector expansions retain retail's count-insert boundaries.
// Mac 0x190c58/0x190ee8/0x191074/0x1911a4 copies a complete constant
// TObstacle before evaluating each aggregate's dynamic initializers.
// Retail reuses [ebp-0x5c] for all four obstacles; [ebp-0x90] is the picker.
// Do not introduce an extra obstacle lifetime to explain the frame residual.
//
// The ordinary find_spell_target calls still expand where retail retains them.
// Switch arm order is already correct; reordered cases and moving Fire Wall's
// local out of its loop did not recover the remaining shared-tail differences.
// Preserve ResourceManager::dispose (DC 860/936, expanded on Complete Mac)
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
// iGroup/iIndex and flags bAnyEffects/multiple_victims, and lists two
// `const int damage` locals besides the two arm-level `int damage`: each
// arm's fallback message declares its own const damage (99.98 -> 99.99%).
// Residual (99.99%): the Destroy Undead `ArmyEffected[iGroup][iIndex]` store
// adds the row pointer and iIndex in the other order, as does the inlined
// MarkCreatureEffect in the mass Bloodlust loop. Local renames and hoisting
// side and index declarations in any order are flat.
VA(0x0059fe30, 0x2A4F)
DC_ADDRESS(0x14f7dc, 0x2366)
MAC_ADDRESS(0x190540, 0x29f4)  // retail largest-unadmitted row
void combatManager::CastSpell(SpellID spellId, int targetIndex,
                              int isMonsterSpell,
                              int secondaryIndex, TSkillMastery monsterSkill,
                              long monsterPower)
{
    const int otherSide = 1 - currControl;
    hero* castingHero = isMonsterSpell == SPELL_CASTER_CREATURE
        ? NULL : Heroes[currControl];
    hero* const otherHero = Heroes[otherSide];
    const TSpellTraits* traits = &akSpellTraits[spellId];

    TSkillMastery mastery;
    if (!isMonsterSpell) {
        mastery = castingHero->get_spell_level(spellId, m_magicTerrain);
    } else {
        mastery = monsterSkill;
        if (m_magicTerrain == MAGIC_TERRAIN_MAGIC_PLAINS)
            mastery = eMasteryExpert;
    }

    int manaCost = 0;
    if (!isMonsterSpell) {
        if (!can_cast_spells(currControl, true)) {
            sprintf(gText, g_generalText->GetText(GENERAL_TEXT_SPELL_INCANTATION_NO_EFFECT_FORMAT), castingHero->name);
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0,
                         -1, 0, -1, 0);
            return;
        }

        if (otherHero
            && otherHero->get_secondary_skill(eSecSkillEagleEye) > eMasteryNone
            && !otherHero->is_in_spellbook(spellId)
            && otherHero->get_secondary_skill(eSecSkillEagleEye) + 1
                >= traits->m_level) {
            if (SRandom(1, 100)
                <= static_cast<int>(otherHero->GetEagleEyeChance()
                                    * 100.0f))
                EagleEyeSpellLearned[otherSide].insert(spellId);
        }

        manaCost = castingHero->GetManaCost(spellId,
                                              ArmyGroups[otherSide],
                                              m_magicTerrain);
        castingHero->UseSpell(manaCost);
        bSpellsCast[currControl] = 1;
        if (gpGame->IsHuman(iPlayer[currControl]) && !DebugNoSpellLimit
            && !IsQuickCombat())
            mainWindow->WidgetSetStatus(
                TCombatWindow::COMBAT_RIGHT_COMMAND_0_ID,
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
            static_cast<ESpellId>(spellId), currControl, targetIndex, true, isMonsterSpell);
    } else {
        target = NULL;
    }

    int castX;
    int castY;
    // DC 705..714 assigns a separate power local in both arms (707 copies
    // monster_power); Mac 0x19088c keeps the `mr r31,r18` copy, and retail
    // +0x2db shows the coalesced param-home self-copy on the monster path.
    // Mac's hero-first arm order matches retail's layout.
    long power;
    if (!isMonsterSpell) {
        power = iSideSpellPower[currControl];
        if (traits->m_flags & SPELL_FLAG_DURATION)
            power += castingHero->GetSpellDurationBonus();
    } else {
        power = monsterPower;
    }

    // Dreamcast line 721 has the original `!bIsMonsterSpell` hero arm.
    // Complete extends that exact arm for artifact casts; retail +0x2db
    // tests the already-nonzero value against SPELL_CASTER_ARTIFACT.
    if (!isMonsterSpell || isMonsterSpell == SPELL_CASTER_ARTIFACT) {
        // DC 726/727 and 731/732 assign castY inside each side's arm;
        // retail cross-jumps the two copies.
        if (currControl == 0) {
            castX = g_combatHeroSprites[akHeroClassTraits[castingHero->hero_class].m_townType][
                akHeroTraits[castingHero->id].m_sex].m_castX - 43;
            castY = g_combatHeroSprites[akHeroClassTraits[castingHero->hero_class].m_townType][
                akHeroTraits[castingHero->id].m_sex].m_castY - 19;
        } else {
            castX = cmbtHero[1]->GetWidth()
                - g_combatHeroSprites[akHeroClassTraits[castingHero->hero_class].m_townType][
                akHeroTraits[castingHero->id].m_sex].m_castX + 693;
            castY = g_combatHeroSprites[akHeroClassTraits[castingHero->hero_class].m_townType][
                akHeroTraits[castingHero->id].m_sex].m_castY - 19;
        }

        cmbtHeroFrameType[currControl] = chs_cast;
        for (int frame = 0;
             frame < g_combatHeroSprites[akHeroClassTraits[castingHero->hero_class].m_townType][
                akHeroTraits[castingHero->id].m_sex].m_castFrame; frame++) {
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
            static_cast<ESpellId>(spellId), otherSide, secondaryIndex, false, isMonsterSpell);
        redirected = true;
    } else {
        redirected = false;
    }

    // Dreamcast lines 771..779 assign the cast decision before testing it;
    // retail +0x4e2 corroborates the byte lifetime with `setle al; test al`.
    // Keeping the expression fused into this `if` makes VC6 branch directly
    // and pulls the expanded failure helper in front of the spell switch.
    // SpellCastWorks' public _N contract supports the bool result/redirect
    // locals.
    bool spellWorks;
    if (isMonsterSpell == SPELL_CASTER_CREATURE || !target)
        spellWorks = true;
    else
        spellWorks = SpellCastWorks(spellId, currControl, target, redirected,
                                     isMonsterSpell);

    if (spellWorks) {
        if (!IsQuickCombat())
            launch_sample(traits->m_sample, -1, 3);

        switch (spellId) {
    // DC 814/819/823 and 890/895/899 record the picker assignment,
    // guarded repeat, then a separate exhaustion test. Retain those two
    // source stages; fusing the exhaustion test into the repeat changes
    // the native control flow.
    case eSpellQuicksand: {
        const int nhexes = g_quicksandCountByMastery[mastery];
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

            ds_memsample* placeSample;
            if (!IsQuickCombat())
                placeSample = gpSoundManager->MemorySample(sample2b);

            SpellEffect(traits->m_effect, hex, 100, true);

            TObstacle newQuicksand = {
                ResourceManager::GetSprite(s_quicksandInfo[0].m_spriteName),
                &s_quicksandInfo[0],
                static_cast<unsigned char>(hex),
                static_cast<signed char>(currControl),
                OnNativeTerrain[1 - currControl],
                0,
                0,
                eSpellEffectDispelQuicksand
            };
            Obstacles.push_back(newQuicksand);
            PlaceObstacle(newQuicksand, Obstacles.size() - 1, hex, hexcell::IS_QUICKSAND);
            DrawFrame(true, false, false, 0, true, false);

            if (!IsQuickCombat())
                gpSoundManager->WaitSample(placeSample, -1);
        }
        ShowSpellMessage(isMonsterSpell, spellId, NULL);
        // DC 860/936 names ResourceManager::Dispose. Complete Mac
        // 0x190d64/0x190ff8 expands its null-guarded virtual disposal.
        if (!IsQuickCombat())
            ResourceManager::Dispose(sample2b);
        break;
    }

    case eSpellLandMine: {
        const int nhexes = g_landMineCountByMastery[mastery];
        const int damage = ComputeSpellDamage(eSpellLandMine, power,
                                              mastery, NULL, NULL, NULL, 0);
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

            ds_memsample* placeSample;
            if (!IsQuickCombat())
                placeSample = gpSoundManager->MemorySample(sample2b);

            SpellEffect(traits->m_effect, hex, 100, true);

            TObstacle newLandmine = {
                ResourceManager::GetSprite(s_landMineInfo[0].m_spriteName),
                &s_landMineInfo[0],
                static_cast<unsigned char>(hex),
                static_cast<signed char>(currControl),
                OnNativeTerrain[1 - currControl],
                damage,
                0,
                eSpellEffectDispelLandMine
            };
            Obstacles.push_back(newLandmine);
            PlaceObstacle(newLandmine, Obstacles.size() - 1, hex, hexcell::IS_LANDMINE);
            DrawFrame(true, false, false, 0, true, false);

            if (!IsQuickCombat())
                gpSoundManager->WaitSample(placeSample, -1);
        }
        ShowSpellMessage(isMonsterSpell, spellId, NULL);
        // DC 860/936 names ResourceManager::Dispose. Complete Mac
        // 0x190d64/0x190ff8 expands its null-guarded virtual disposal.
        if (!IsQuickCombat())
            ResourceManager::Dispose(sample2b);
        break;
    }

    case eSpellForceField: {
        SpellEffect(mastery >= eMasteryAdvanced ? eSpellEffectForcefield_3
                                               : eSpellEffectForcefield_2,
                    targetIndex, 100, true);
        const TObstacleInfo* shape = &s_wallObstacleInfo[0];
        if (mastery >= eMasteryAdvanced)
            shape = &s_wallObstacleInfo[1];

        TObstacle newWall = {
            ResourceManager::GetSprite(shape->m_spriteName),
            shape,
            static_cast<unsigned char>(targetIndex),
            static_cast<signed char>(currControl),
            1,
            0,
            2,
            mastery >= eMasteryAdvanced ? eSpellEffectDispelForcefield_3
                                       : eSpellEffectDispelForcefield_2
        };
        Obstacles.push_back(newWall);
        PlaceObstacle(newWall, Obstacles.size() - 1, targetIndex, hexcell::IS_STONEWALL | hexcell::IS_BLOCKED);
        ShowSpellMessage(isMonsterSpell, spellId, NULL);
        break;
    }

    case eSpellFireWall: {
        const int damage = ComputeSpellDamage(eSpellFireWall, power,
                                              mastery, NULL, NULL, NULL, 0);
        const int nHexes = (mastery >= eMasteryAdvanced) + 2;
        int hex = targetIndex;
        for (int i = 0; i < nHexes; ++i) {
            SpellEffect(traits->m_effect, hex, 100, true);

            TObstacle newWall = {
                ResourceManager::GetSprite(s_wallObstacleInfo[4].m_spriteName),
                &s_wallObstacleInfo[4],
                static_cast<unsigned char>(
                    GetSpellWallHex(targetIndex, i, currControl)),
                static_cast<signed char>(currControl),
                1,
                damage,
                2,
                eSpellEffectDispelFirewall_1
            };
            Obstacles.push_back(newWall);
            // Placement rereads the stored byte after push_back:
            // retail +0xb0a, Mac 0x191228, DC 0x1502e0.
            PlaceObstacle(newWall, Obstacles.size() - 1, newWall.m_hex, hexcell::IS_FIREWALL);
            DrawFrame(true, false, false, 0, true, false);
        }
        ShowSpellMessage(isMonsterSpell, spellId, NULL);
        break;
    }

    case eSpellEarthquake:
        Earthquake(mastery);
        break;

    case eSpellMagicArrow: {
        // Mac retains the helper at 0:0x1904c8 and calls it from cast_spell
        // at 0:0x1912a0. VC6 expands this ordinary same-TU call; the older
        // Dreamcast source spells out its quick-combat/missile body here.
        animateMagicArrow(castX, castY, target);
        int damage = ComputeSpellDamage(eSpellMagicArrow, power,
                                        mastery, castingHero, otherHero,
                                        target, 1);
        int deaths = target->Damage(damage);
        target->bShowPowEffect = 1;
        PowEffect(traits->m_effect, 1);
        damage_message(traits->m_name, 1, damage, target, deaths);
        checkRebirth();
        break;
    }

    case eSpellIceBolt: {
        if (!IsQuickCombat()) {
            ShootAnimatedMissile(castX, castY, target->MidX(), target->MidY(),
                                 5, g_iceBoltAngles, g_iceBoltSprites);
        }
        int damage = ComputeSpellDamage(eSpellIceBolt, power,
                                        mastery, castingHero, otherHero,
                                        target, 1);
        int deaths = target->Damage(damage);
        SAMPLE2 iceraySample;
        if (!IsQuickCombat()) {
            iceraySample = LoadPlaySample(
                DATA_COMPGEN(0x00688480, iceRaySampleName,
                             "IceRayEx.wav"));
            target->bShowPowEffect = 1;
        }
        PowEffect(traits->m_effect, 1);
        if (!IsQuickCombat()) {
            damage_message(traits->m_name, 1, damage, target, deaths);
            WaitEndSample(iceraySample, -1);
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
        int damage = ComputeSpellDamage(spellId, power,
                                        mastery, castingHero, otherHero,
                                        target, 1);
        int deaths = target->Damage(damage);
        target->bShowPowEffect = 1;
        PowEffect(traits->m_effect, 1);
        damage_message(traits->m_name, 1, damage, target, deaths);
        checkRebirth();
        break;
    }

    case eSpellImplosion: {
        int damage = ComputeSpellDamage(eSpellImplosion, power,
                                        mastery, castingHero, otherHero,
                                        target, 1);
        int deaths = target->Damage(damage);
        target->bShowPowEffect = 1;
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
    case eSpellDeathRipple: {
        ShowSpellMessage(0, eSpellDeathRipple, NULL);
        ClearEffects();
        unsigned char bAnyEffects = 0;
        unsigned char multiple_victims = 0;
        int damage;
        for (int iGroup = 0; iGroup < 2; ++iGroup) {
            for (int iIndex = 0; iIndex < numArmies[iGroup]; ++iIndex) {
                army* targetArmy = &Armies[iGroup][iIndex];
                if (SpellCastWorks(eSpellDeathRipple, currControl,
                                   targetArmy, false, isMonsterSpell)) {
                    ArmyEffected[iGroup][iIndex] = true;
                    damage = ComputeSpellDamage(
                        eSpellDeathRipple, power, mastery,
                        castingHero, targetArmy->get_controller(),
                        targetArmy, 0);
                    targetArmy->Damage(damage);
                    if (bAnyEffects)
                        multiple_victims = 1;
                    bAnyEffects = 1;
                }
            }
        }
        if (!IsQuickCombat()) {
            if (!multiple_victims && bAnyEffects) {
                sprintf(gText, g_generalText->GetText(GENERAL_TEXT_DEATH_RIPPLE_DAMAGE_FORMAT), damage);
            } else {
                const int damage = ComputeSpellDamage(
                    eSpellDeathRipple, power, mastery,
                    castingHero, NULL, NULL, 0);
                sprintf(gText, g_generalText->GetText(GENERAL_TEXT_DEATH_RIPPLE_DAMAGE_FORMAT), damage);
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
        ShowSpellMessage(0, eSpellDestroyUndead, NULL);
        ClearEffects();
        unsigned char bAnyEffects = 0;
        unsigned char multiple_victims = 0;
        int damage;
        for (int iGroup = 0; iGroup < 2; ++iGroup) {
            for (int iIndex = 0; iIndex < numArmies[iGroup]; ++iIndex) {
                army* targetArmy = &Armies[iGroup][iIndex];
                if (SpellCastWorks(eSpellDestroyUndead, currControl,
                                   targetArmy, false, isMonsterSpell)) {
                    ArmyEffected[iGroup][iIndex] = true;
                    damage = ComputeSpellDamage(
                        eSpellDestroyUndead, power, mastery,
                        castingHero, targetArmy->get_controller(),
                        targetArmy, 0);
                    targetArmy->Damage(damage);
                    if (bAnyEffects)
                        multiple_victims = 1;
                    bAnyEffects = 1;
                }
            }
        }
        if (bAnyEffects)
            ShowMassSpell(ArmyEffected, traits->m_effect, true);
        if (!IsQuickCombat()) {
            if (!multiple_victims && bAnyEffects) {
                sprintf(gText, g_generalText->GetText(GENERAL_TEXT_DESTROY_UNDEAD_DAMAGE_FORMAT), traits->m_name,
                        damage);
            } else {
                const int damage = ComputeSpellDamage(
                    eSpellDestroyUndead, power, mastery,
                    castingHero, NULL, NULL, 0);
                sprintf(gText, g_generalText->GetText(GENERAL_TEXT_DESTROY_UNDEAD_DAMAGE_FORMAT), traits->m_name,
                        damage);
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
            ShowSpellMessage(isMonsterSpell, spellId, target);
            SpellEffect(traits->m_effect, target, 100, false);
        } else {
            SetMassSpellInfluence(castingHero, spellId, mastery,
                                  power, currControl,
                                  isMonsterSpell);
            ShowSpellMessage(isMonsterSpell, spellId, NULL);
            ShowMassSpell(ArmyEffected, traits->m_effect, false);
        }
        break;

    case eSpellStone: {
        target->SetSpellInfluence(spellId, power, mastery,
                                  castingHero);
        ShowSpellMessage(isMonsterSpell, spellId, target);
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
            ShowSpellMessage(isMonsterSpell, spellId, target);
            if (IsQuickCombat())
                break;
            target->sMonInfo.attributes |= creatureRedColoring;
            ResetLimitCreature();
            MarkCreatureEffect(target->group, target->index);
            ComputeMaxExtent();
            for (int frame = 0; frame < 10; ++frame) {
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
                                  isMonsterSpell);
            ShowSpellMessage(isMonsterSpell, spellId, NULL);
            if (IsQuickCombat())
                break;
            ResetLimitCreature();
            for (int side = 0; side < 2; ++side) {
                for (int index = 0; index < numArmies[side]; ++index) {
                    if (ArmyEffected[side][index]) {
                        Armies[side][index].sMonInfo.attributes |= creatureRedColoring;
                        MarkCreatureEffect(side, index);
                    }
                }
            }
            ComputeMaxExtent();

            for (int frame = 0; frame < 10; ++frame) {
                for (side = 0; side < 2; ++side) {
                    for (int index = 0; index < numArmies[side]; ++index) {
                        if (ArmyEffected[side][index])
                            Armies[side][index].PaletteEffect = frame * 0.1;
                    }
                }
                DrawFrame(true, true, false, 100, true, true);
            }
            for (frame = 10; frame > 0; --frame) {
                for (side = 0; side < 2; ++side) {
                    for (int index = 0; index < numArmies[side]; ++index) {
                        if (ArmyEffected[side][index])
                            Armies[side][index].PaletteEffect = frame * 0.1;
                    }
                }
                DrawFrame(true, true, false, 100, true, true);
            }
            for (side = 0; side < 2; ++side) {
                for (int index = 0; index < numArmies[side]; ++index) {
                    if (ArmyEffected[side][index])
                        Armies[side][index].sMonInfo.attributes &= ~creatureRedColoring;
                }
            }
        }
        DrawFrame(true, true, false, 0, true, false);
        break;

    case eSpellPoison:
        target->SetSpellInfluence(spellId, power, mastery, NULL);
        ShowSpellMessage(isMonsterSpell, spellId, target);
        SpellEffect(traits->m_effect, target, 100, true);
        break;

    case eSpellBind:
    case eSpellAge:
        target->SetSpellInfluence(spellId, power, mastery, NULL);
        ShowSpellMessage(isMonsterSpell, spellId, target);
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
            ShowSpellMessage(isMonsterSpell, spellId, target);
        } else {
            ClearEffects();
            for (int side = 0; side < 2; ++side) {
                for (int index = 0; index < numArmies[side]; ++index) {
                    // DC this_army is army& in the lexical scope at
                    // 0x151080..0x1510e2, spells.cpp:1452.
                    army& thisArmy = Armies[side][index];
                    if (ValidSpellTargetArmy(spellId, currControl,
                                             &thisArmy, true,
                                             isMonsterSpell)) {
                        for (int dispelledSpell = 0;
                             dispelledSpell < kNumSpellsAndCreatureEffects; ++dispelledSpell) {
                            if (dispelledSpell != eSpellPoison)
                                thisArmy.CancelIndividualSpell(
                                    dispelledSpell);
                        }
                        ArmyEffected[side][index] = true;
                    }
                }
            }
            ShowSpellMessage(isMonsterSpell, spellId, NULL);
            ShowMassSpell(ArmyEffected, traits->m_effect, false);

            for (TObstacle* obstacle = Obstacles.begin();
                 obstacle != Obstacles.end(); ++obstacle) {
                if (obstacle->m_sprite
                    && (cell[obstacle->m_hex].attributes & hexcell::IS_MAGIC_OBSTACLE)) {
                    RemoveObstacle(obstacle - Obstacles.begin());
                    if (obstacle->m_dispelEffect != -1)
                        SpellEffect(obstacle->m_dispelEffect, obstacle->m_hex,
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
            if (target->get_spell_time(dispelledSpell)
                && akSpellTraits[dispelledSpell].m_karma > 0) {
                target->CancelIndividualSpell(dispelledSpell);
            }
        }
        ShowSpellMessage(isMonsterSpell, spellId, target);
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
            ShowSpellMessage(isMonsterSpell, eSpellCure, target);
        } else {
            ClearEffects();
            for (int index = 0; index < numArmies[currControl]; ++index) {
                // DC this_army is army& in the lexical scope at
                // 0x15126e..0x1512da, spells.cpp:1517.
                army& thisArmy = Armies[currControl][index];
                if (!thisArmy.get_spell_time(eSpellHypnotize)
                    && ValidSpellTargetArmy(eSpellCure, currControl,
                                             &thisArmy, true,
                                             isMonsterSpell)) {
                    thisArmy.Cure(mastery, power,
                                      castingHero);
                    ArmyEffected[currControl][index] = true;
                }
            }
            ShowSpellMessage(isMonsterSpell, eSpellCure, NULL);
            ShowMassSpell(ArmyEffected, traits->m_effect, false);
        }
        break;

    // Dreamcast spells.cpp:1534 proves this shared source-level helper
    // call. Complete expands the helper, including its smaller
    // find_resurrection_target selector, into the retail switch arm.
    case eSpellResurrection:
    case eSpellAnimateDead:
        Resurrect(static_cast<ESpellId>(spellId), target->gridIndex, power, mastery,
                  castingHero);
        break;

    // Dreamcast spells.cpp:1540..1558 fixes this as a guarded secondary
    // stack lookup followed by the sacrifice, message/effect, and
    // resurrection in that order. Retail proves the hit-point formula and
    // the two stack-state writes independently.
    case eSpellSacrifice:
        if (ValidHex(secondaryIndex)) {
            army* sacrificeArmy = cell[secondaryIndex].get_army();
            long hitPointsResurrected =
                (akCreatureTypeTraits[sacrificeArmy->armyType].hitPoints
                 + traits->m_mastery_bonus[mastery] + power)
                * sacrificeArmy->numTroops;
            sacrificeArmy->Damage(sacrificeArmy->sMonInfo.hitPoints
                                   * sacrificeArmy->numTroops);
            sacrificeArmy->bShowPowEffect = 1;
            sacrificeArmy->sMonInfo.attributes |= creatureSacrificed;
            ShowSpellMessage(isMonsterSpell, spellId, sacrificeArmy);
            PowEffect(eSpellEffectSacrifice_Slay, 1);
            Resurrect(target, hitPointsResurrected, false);
        }
        break;

    // Dreamcast spells.cpp:1571..1597 proves the projectile, named
    // const int previous_skill local (sp+0x60 at dc 0x151432), hero-bonus
    // call, influence update and quick-
    // combat message guard. Retail fixes the defense arithmetic and the
    // one-entry projectile tables.
    case eSpellDisruptingRay: {
        if (!IsQuickCombat()) {
            ShootAnimatedMissile(castX, castY, target->MidX(),
                                 target->MidY(), 1,
                                 g_disruptingRayAngles,
                                 g_disruptingRaySprites);
        }
        const int previousSkill = target->sMonInfo.defenseSkill;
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
            sprintf(gText, g_generalText->GetText(GENERAL_TEXT_COMBAT_DISRUPTING_RAY_FORMAT),
                    previousSkill - target->sMonInfo.defenseSkill);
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
        if (target->Is(creatureDoubleWide))
            target->CanFit(targetIndex, 1, &targetIndex);
        PlaceArmyInGrid(*target, targetIndex);
        target->gridIndex = targetIndex;
        target->add_aura();
        DrawFrame(false, false, false, 0, true, false);
        gpWindowManager->FizzleForwardX(0, 0, 0x320, 0x22c, -1);
        break;

    // Dreamcast spells.cpp:1632..1660 preserves the obstacle lookup,
    // secondary-effect split, drawing-limit capture and the two fizzle
    // helper boundaries; 1649/1652 call the SLimitData overloads with
    // m_extent, whose expansion matches retail's load order (97.43 ->
    // 97.64). Retail fixes both the cell's obstacle index and the
    // obstacle's optional replacement effect (m_dispelEffect).
    case eSpellRemoveObstacle: {
        int obstacleIndex = cell[targetIndex].obstacleIndex;
        int replacementEffect = GetObstacle(obstacleIndex).m_dispelEffect;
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
            gpWindowManager->FizzleForwardX(Extent, replacementEffect);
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
        std::vector<army*> targets;
        mark_berserk_area_effect(targetIndex, mastery, targets);
        for (std::vector<army*>::iterator it = targets.begin();
             it != targets.end(); ++it) {
            army* thisArmy = *it;
            if (!SpellCastWorks(spellId, currControl, thisArmy, false,
                                isMonsterSpell)) {
                ArmyEffected[thisArmy->group][thisArmy->index] = false;
            } else {
                thisArmy->SetSpellInfluence(spellId, power,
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
        int previousSkill = target->sMonInfo.defenseSkill;
        target->sMonInfo.defenseSkill -= 3;
        if (target->sMonInfo.defenseSkill < 0)
            target->sMonInfo.defenseSkill = 0;
        SpellEffect(traits->m_effect, target, 100, false);
        if (!IsQuickCombat()) {
            sprintf(gText, g_generalText->GetText(GENERAL_TEXT_COMBAT_DISRUPTING_RAY_FORMAT),
                    previousSkill - target->sMonInfo.defenseSkill);
            mainWindow->combat_message(
                format_string(DATA_COMPGEN(
                                  0x00688450, acidBreathDefenseFormat,
                                  "Acid breath reduces the defense of the %s by %i"),
                              target->GetName(),
                              previousSkill - target->sMonInfo.defenseSkill)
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
    for (int side = 0; side < 2; ++side) {
        for (int index = 0; index < numArmies[side]; ++index) {
            army* currentArmy = &Armies[side][index];
            currentArmy->bSomeUnitsDamaged = 0;
            currentArmy->iDrawPriority = DP_NORMAL;
            currentArmy->bShowAttackFrames = 0;
            currentArmy->numTroopsToShowOverride = -1;
        }
    }

    // The Dreamcast statement groups retain GetNumFrames and the hero-row
    // lookup as source boundaries. Retail folds GetNumFrames but preserves
    // the same completion loop, state reset, final DrawFrame, and selector
    // update in this order.
    if (!isMonsterSpell || isMonsterSpell == SPELL_CASTER_ARTIFACT) {
        int nframes = cmbtHero[currControl]->GetNumFrames(4);
        for (int frame = g_combatHeroSprites[akHeroClassTraits[castingHero->hero_class].m_townType][
                akHeroTraits[castingHero->id].m_sex].m_castFrame;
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
    if (otherHero && isMonsterSpell == SPELL_CASTER_HERO
        && manaCost >= 5) {
        int manaRecovered = manaCost / 5;
        int numFamiliars = 0;
        // Both row scans use the opposing side's count (DC line 1760,
        // retail +0x2382), even though the army row advances separately.
        for (int side = 0; side < 2; ++side) {
            for (int index = 0; index < numArmies[otherSide]; ++index) {
                army* currentArmy = &Armies[side][index];
                if (currentArmy->armyType == eCreatureFamiliar
                    && currentArmy->get_controlling_side() != currControl) {
                    numFamiliars += currentArmy->numTroops;
                }
            }
        }

        if (numFamiliars > 0) {
            otherHero->mana += manaRecovered;
            if (!IsQuickCombat()) {
                std::string msg;
                if (numFamiliars == 1) {
                    msg = format_string(g_generalText->GetText(GENERAL_TEXT_MANA_ABSORBED_ONE_FORMAT),
                                        GetArmyName(eCreatureFamiliar, 1),
                                        manaRecovered);
                } else {
                    msg = format_string(g_generalText->GetText(GENERAL_TEXT_MANA_ABSORBED_MANY_FORMAT),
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
// Original DC public at file 0x5d8827 proves the private SpellID enum formal;
// DisplayFailureReason's public at 0x5b8e63 carries the same enum domain.
VA(0x005a2880, 0x3D5)
DC_ADDRESS(0x151b44, 0x310)
MAC_ADDRESS(0x192f34, 0x304)
std::string combatManager::get_failure_reason(ESpellId spell, const char* msg,
                                              long hex)
{
    const TSpellTraits* spellTraits = &akSpellTraits[spell];
    if (spellTraits->m_flags
            & (SPELL_TARGET_ALWAYS_SINGLE | SPELL_TARGET_MASS_AT_ADVANCED
               | SPELL_TARGET_MASS_AT_EXPERT)) {
        if (!ValidHex(hex))
            return msg;
        army* target = cell[hex].get_army();
        if (!target)
            return msg;
        if (target->get_spell_time(eSpellAntiMagic)
            && spellTraits->m_level < target->antiMagicSpellLevel)
            return format_string((*g_generalText)[GENERAL_TEXT_SPELL_PROTECTS_TARGET_FORMAT],
                                 akSpellTraits[eSpellAntiMagic].m_name,
                                 target->GetName());
        if (spellTraits->m_karma < 0
            && target->get_owning_side() == currControl)
            return format_string((*g_generalText)[GENERAL_TEXT_SPELL_HOSTILE_TARGET_ONLY_FORMAT],
                                 spellTraits->m_name);
        if (spellTraits->m_karma > 0
            && target->get_owning_side() != currControl)
            return format_string((*g_generalText)[GENERAL_TEXT_SPELL_FRIENDLY_TARGET_ONLY_FORMAT],
                                 spellTraits->m_name);
        if (get_spell_work_chance(spell, target->armyType,
                                  Heroes[currControl], NULL) <= 0.0) {
            if (spell == eSpellResurrection || spell == eSpellAnimateDead
                || spell == eSpellSacrifice)
                return format_string((*g_generalText)[GENERAL_TEXT_SPELL_NO_EFFECT_ON_TARGET_FORMAT],
                                     spellTraits->m_name, target->GetName(2));
            else
                return format_string((*g_generalText)[GENERAL_TEXT_SPELL_IMMUNITY_FORMAT],
                                     target->GetName(2), spellTraits->m_name);
        }
        return msg;
    } else {
        if (spell == eSpellFireWall || spell == eSpellForceField)
            return format_string((*g_generalText)[GENERAL_TEXT_SUMMON_NO_ROOM_FORMAT],
                                 spellTraits->m_name);
        return msg;
    }
}

VA(0x005a2c60, 0x9B)
DC_ADDRESS(0x151e54, 0x40)
MAC_ADDRESS(0x193238, 0x70)
void combatManager::display_failure_reason(ESpellId spell, const char* msg,
                                           long hex)
{
    mainWindow->combat_message(get_failure_reason(spell, msg, hex).c_str(),
                                 false, false);
}

// THE TWO-CLICK CASTS' PER-HANDLER STATE. The Dreamcast dump names every
// one of these as a function-local static (`last_index` / `valid_target`
// in the beneficiary picker, `last_index` / `index_is_valid` in the
// sacrifice picker, `indexToCastOn` in the plain and wall casts,
// `army_hex` / `previous_hex` in the teleport pick-up); retail's .data
// run 0x68831c..0x688338 is the -1 initialisers in exactly that handler
// order, with HandleGetTeleportDestination's pair (declared above) last.
// They are spelled at file scope, like that pair, so the DATA claims can
// name them; the storage and codegen are identical.
DATA(0x0068831c)
static long g_sacrificeBeneficiaryLastIndex = -1;
DATA(0x006a3cd4)
static unsigned char g_sacrificeBeneficiaryValidTarget;

VA(0x005a2d00, 0x184)
DC_ADDRESS(0x151e94, 0x1c6)
MAC_ADDRESS(0x1932a8, 0x238)
static int handle_sacrifice_beneficiary(message& msg)
{
    hero* castingHero =
        gpCombatManager->Heroes[gpCombatManager->currControl];
    switch (msg.id) {
    case MESSAGE_MOUSE_MOVE: {
        long hex = gpCombatManager->GetGridIndex(msg.codeX, msg.codeY);
        if (hex == g_sacrificeBeneficiaryLastIndex)
            break;
        TSkillMastery mastery = castingHero->get_spell_level(
            eSpellSacrifice, gpCombatManager->m_magicTerrain);
        g_sacrificeBeneficiaryLastIndex = hex;
        if (gpCombatManager->ValidSpellTarget(eSpellSacrifice, mastery, hex,
                                              gpCombatManager->currControl,
                                              true, 0)) {
            g_sacrificeBeneficiaryValidTarget = 1;
            gpMouseManager->SetPointer(eSpellSacrifice + 1,
                                       mouseManager::SPELL_SET);
            gpCombatManager->SpellTargetMessage(eSpellSacrifice, hex, true);
            gpCombatManager->CheckChangeHighlighter(hex);
        } else {
            g_sacrificeBeneficiaryValidTarget = 0;
            gpMouseManager->SetPointer(SELECT_NULL, mouseManager::COMBAT_SET);
            gpCombatManager->display_failure_reason(
                eSpellSacrifice, (*g_generalText)[GENERAL_TEXT_CHOOSE_RESURRECTION_TARGET], hex);
            gpCombatManager->TurnOffHighlighter(true);
        }
        break;
    }
    case MESSAGE_LEFT_BUTTON_DOWN:
        if (!g_sacrificeBeneficiaryValidTarget)
            break;
        gpCombatManager->giNextActionGridIndex = g_sacrificeBeneficiaryLastIndex;
        g_sacrificeBeneficiaryLastIndex = -1;
        g_sacrificeBeneficiaryValidTarget = 0;
        msg.id = MESSAGE_WIDGET;
        msg.codeX = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    case MESSAGE_KEY_DOWN:
        if (msg.codeX != KEYCODE_ESCAPE)
            break;
    case MESSAGE_RIGHT_BUTTON_DOWN:
        gpCombatManager->giNextAction = 0;
        g_sacrificeBeneficiaryLastIndex = -1;
        g_sacrificeBeneficiaryValidTarget = 0;
        msg.id = MESSAGE_WIDGET;
        msg.codeX = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    }
    return MESSAGE_DISPATCH_CONSUME;
}

DATA(0x00688320)
static long g_sacrificeLastIndex = -1;
DATA(0x006a3cd8)
static int g_sacrificeIndexIsValid;

VA(0x005a2e90, 0x1D4)
DC_ADDRESS(0x15205c, 0x1e2)
MAC_ADDRESS(0x1934e0, 0x270)
static int HandleCastSacrifice(message& msg)
{
    hero* castingHero =
        gpCombatManager->Heroes[gpCombatManager->currControl];
    switch (msg.id) {
    case MESSAGE_MOUSE_MOVE: {
        long hex = gpCombatManager->GetGridIndex(msg.codeX, msg.codeY);
        if (hex == g_sacrificeLastIndex)
            break;
        TSkillMastery mastery = castingHero->get_spell_level(
            eSpellSacrifice, gpCombatManager->m_magicTerrain);
        g_sacrificeLastIndex = hex;
        if (gpCombatManager->ValidSpellTarget(eSpellSacrifice, mastery, hex,
                                              gpCombatManager->currControl,
                                              false, 0)
            && gpCombatManager->cell[hex].get_army()
                != gpCombatManager->cell[gpCombatManager->giNextActionGridIndex]
                       .get_army()) {
            g_sacrificeIndexIsValid = 1;
            gpMouseManager->SetPointer(SELECT_SACRIFICE, mouseManager::COMBAT_SET);
            gpCombatManager->SpellTargetMessage(eSpellSacrifice, hex, false);
            gpCombatManager->CheckChangeHighlighter(hex);
        } else {
            g_sacrificeIndexIsValid = 0;
            gpMouseManager->SetPointer(SELECT_NULL, mouseManager::COMBAT_SET);
            gpCombatManager->display_failure_reason(
                eSpellSacrifice, (*g_generalText)[GENERAL_TEXT_CHOOSE_SACRIFICE_TARGET], hex);
            gpCombatManager->TurnOffHighlighter(true);
        }
        break;
    }
    case MESSAGE_LEFT_BUTTON_DOWN:
        if (!g_sacrificeIndexIsValid)
            break;
        gpCombatManager->giNextActionGridIndex2 = g_sacrificeLastIndex;
        g_sacrificeLastIndex = -1;
        g_sacrificeIndexIsValid = 0;
        msg.id = MESSAGE_WIDGET;
        msg.codeX = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    case MESSAGE_KEY_DOWN:
        if (msg.codeX != KEYCODE_ESCAPE)
            break;
    case MESSAGE_RIGHT_BUTTON_DOWN:
        gpCombatManager->giNextAction = 0;
        g_sacrificeLastIndex = -1;
        g_sacrificeIndexIsValid = 0;
        msg.id = MESSAGE_WIDGET;
        msg.codeX = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    }
    return MESSAGE_DISPATCH_CONSUME;
}

// E:\gamedcs\spells.cpp:2133
// Inlined at both of its Complete call sites (the two exit arms of
// HandleCastSpell).
DC_ADDRESS(0x152484, 0xd4)
MAC_ADDRESS(0x193750, 0x90)
static void clear_area_highlights()
{
    for (int side = 0; side < 2; side++) {
        army* thisArmy = gpCombatManager->Armies[side];
        for (int i = 0; i < gpCombatManager->numArmies[side];
             i++, thisArmy++) {
            if (!thisArmy->Is(creatureImmobilized))
                thisArmy->set_inside_area_effect(0);
        }
    }
}

DATA(0x00688324)
static long g_castSpellIndexToCastOn = -1;

VA(0x005a3070, 0x1D8)
DC_ADDRESS(0x152558, 0x262)
MAC_ADDRESS(0x1937e0, 0x148)
static int HandleCastSpell(message& msg)
{
    gpCombatManager->do_animations();
    switch (msg.id) {
    case MESSAGE_MOUSE_MOVE: {
        if (gpInputManager->PeekEvent().id == MESSAGE_MOUSE_MOVE)
            break;
        long hex = gpCombatManager->GetGridIndex(msg.codeX, msg.codeY);
        if (hex != g_castSpellIndexToCastOn)
            g_castSpellIndexToCastOn = updateSpellTarget(hex);
        break;
    }
    case MESSAGE_LEFT_BUTTON_DOWN:
        if (g_castSpellIndexToCastOn == -1)
            break;
        gpCombatManager->giNextActionGridIndex = g_castSpellIndexToCastOn;
        msg.id = MESSAGE_WIDGET;
        msg.codeX = widget::WIDGET_END_DIALOG;
        clear_area_highlights();
        g_castSpellIndexToCastOn = -1;
        return MESSAGE_DISPATCH_FORWARD;
    case MESSAGE_KEY_DOWN:
        if (msg.codeX != KEYCODE_ESCAPE)
            break;
    case MESSAGE_RIGHT_BUTTON_DOWN:
        gpCombatManager->giNextAction = 0;
        msg.id = MESSAGE_WIDGET;
        msg.codeX = widget::WIDGET_END_DIALOG;
        g_castSpellIndexToCastOn = -1;
        clear_area_highlights();
        return MESSAGE_DISPATCH_FORWARD;
    }
    return MESSAGE_DISPATCH_CONSUME;
}

DATA(0x00688328)
static long g_castWallIndexToCastOn = -1;

// E:\gamedcs\spells.cpp:2266
// THE WALL CASTS (Force Field / Fire Wall). The spell comes from the pending
// order's giNextActionExtra; a valid hex draws the wall's own hexes on the
// mouse grid behind the "Show Combat Mouse Hex" preference, and Force Field
// is exempt from that; the refusal arm shows the failure reason.
// The refusal arm passes a temporary vector, binding it to the mutable
// reference as VC6 and the CE compiler allow (CodeWarrior rejects the
// binding); DC line 2328 attributes its construction, UpdateMouseGrid and
// both destructors to one row.
VA(0x005a3250, 0x31C)
DC_ADDRESS(0x1527bc, 0x258)
MAC_ADDRESS(0x193928, 0x2a8)  // retail order+handler call
static int HandleCastWallSpell(message& msg)
{
    hero* castingHero =
        gpCombatManager->Heroes[gpCombatManager->currControl];
    SpellID spell = static_cast<SpellID>(gpCombatManager->giNextActionExtra) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */;
    gpCombatManager->do_animations();
    switch (msg.id) {
    case MESSAGE_MOUSE_MOVE: {
        if (gpInputManager->PeekEvent().id == MESSAGE_MOUSE_MOVE)
            break;
        long hex = gpCombatManager->GetGridIndex(msg.codeX, msg.codeY);
        if (hex == g_castWallIndexToCastOn)
            break;
        TSkillMastery mastery = castingHero->get_spell_level(
            spell, gpCombatManager->m_magicTerrain);
        if (gpCombatManager->ValidSpellTarget(static_cast<ESpellId>(spell), mastery, hex,
                                              gpCombatManager->currControl,
                                              true, 0)) {
            g_castWallIndexToCastOn = hex;
            gpMouseManager->SetPointer(spell + 1, mouseManager::SPELL_SET);
            gpCombatManager->SpellTargetMessage(spell, hex, true);
            if (gConfig.bCombatShowMouseHex
                && spell != eSpellForceField) {
                std::vector<long> hexes;
                gpCombatManager->mark_wall_area_effect(hex, mastery, hexes);
                gpCombatManager->UpdateMouseGrid(hex, hexes, 0);
            }
        } else {
            g_castWallIndexToCastOn = -1;
            gpMouseManager->SetPointer(SELECT_NULL, mouseManager::COMBAT_SET);
            gpCombatManager->display_failure_reason(
                static_cast<ESpellId>(spell) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */,
                (*g_generalText)[GENERAL_TEXT_SELECT_SPELL_TARGET], hex);
            if (gConfig.bCombatShowMouseHex
                && spell != eSpellForceField) {
#if defined(HOMM3_TARGET_MAC)
                std::vector<long> hexes;
                gpCombatManager->UpdateMouseGrid(hex, hexes, 0);
#else
                gpCombatManager->UpdateMouseGrid(hex, std::vector<long>(), 0);
#endif
            }
        }
        break;
    }
    case MESSAGE_LEFT_BUTTON_DOWN:
        if (g_castWallIndexToCastOn == -1)
            break;
        gpCombatManager->giNextActionGridIndex = g_castWallIndexToCastOn;
        msg.id = MESSAGE_WIDGET;
        msg.codeX = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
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

DATA(0x0068832c)
static long g_castTeleportArmyHex = -1;
DATA(0x00688330)
static long g_castTeleportPreviousHex = -1;
// Retail .data 0x688334/0x688338, both initialised to -1 and each with
// exactly FOUR references in the whole image, all eight of them inside
// HandleGetTeleportDestination - so both are file-scope statics of this
// TU. Names are provisional, from that one consumer: 0x688334 holds the
// destination the pointer is currently standing on (the hex, or -1 when
// the cell under the cursor is not a legal landing), and the left-click
// arm hands exactly it to the pending order; 0x688338 is the hover
// cache the mouse-move arm compares against first so a stationary
// pointer does not re-issue the message every frame.
DATA(0x00688334)
static long g_teleportDestinationHex = -1;
DATA(0x00688338)
static long g_teleportHoverHex = -1;

VA(0x005a3570, 0x184)
DC_ADDRESS(0x152a14, 0x166)
MAC_ADDRESS(0x193bd0, 0x228)
static int HandleCastTeleport(message& msg)
{
    switch (msg.id) {
    case MESSAGE_MOUSE_MOVE: {
        long hex = gpCombatManager->GetGridIndex(msg.codeX, msg.codeY);
        if (hex == g_castTeleportPreviousHex)
            break;
        hero* currentHero =
            gpCombatManager->Heroes[gpCombatManager->currControl];
        if (gpCombatManager->ValidSpellTarget(
                eSpellTeleport,
                currentHero->get_spell_level(eSpellTeleport,
                                              gpCombatManager->m_magicTerrain),
                hex, gpCombatManager->currControl, true, 0)) {
            g_castTeleportArmyHex = hex;
            gpMouseManager->SetPointer(eSpellTeleport + 1,
                                       mouseManager::SPELL_SET);
            gpCombatManager->SpellTargetMessage(eSpellTeleport, hex, true);
            gpCombatManager->CheckChangeHighlighter(hex);
        } else {
            g_castTeleportArmyHex = -1;
            gpMouseManager->SetPointer(SELECT_NULL, mouseManager::COMBAT_SET);
            gpCombatManager->display_failure_reason(
                eSpellTeleport, (*g_generalText)[GENERAL_TEXT_SELECT_SPELL_TARGET], hex);
            gpCombatManager->TurnOffHighlighter(true);
        }
        g_castTeleportPreviousHex = hex;
        break;
    }
    case MESSAGE_LEFT_BUTTON_DOWN:
        if (g_castTeleportArmyHex == -1)
            break;
        gpCombatManager->giNextActionGridIndex = g_castTeleportArmyHex;
        g_castTeleportPreviousHex = -1;
        g_castTeleportArmyHex = -1;
        msg.id = MESSAGE_WIDGET;
        msg.codeX = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    case MESSAGE_KEY_DOWN:
        if (msg.codeX != KEYCODE_ESCAPE)
            break;
    case MESSAGE_RIGHT_BUTTON_DOWN:
        gpCombatManager->giNextAction = 0;
        g_castTeleportPreviousHex = -1;
        g_castTeleportArmyHex = -1;
        msg.id = MESSAGE_WIDGET;
        msg.codeX = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    }
    return MESSAGE_DISPATCH_CONSUME;
}

VA(0x005a3700, 0xC3)
DC_ADDRESS(0x152b7c, 0x102)
MAC_ADDRESS(0x193df8, 0x114)
bool combatManager::is_valid_teleport(const army* this_army, long new_hex)
{
    int oldHex = this_army->gridIndex;
    if (new_hex == oldHex)
        return false;
    if (!this_army->CanFit(new_hex, 0, NULL))
        return false;

    int mastery;
    hero* castingHero = Heroes[currControl];
    if (castingHero)
        mastery = castingHero->get_spell_level(eSpellTeleport, m_magicTerrain);
    else
        mastery = 0;

    unsigned char hasLineOfSight = InLineOfSight(oldHex, new_hex);
    unsigned char crossesMoat = bMoatOn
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
static int HandleGetTeleportDestination(message& msg)
{
    switch (msg.id) {
    case MESSAGE_MOUSE_MOVE: {
        long hex = gpCombatManager->GetGridIndex(msg.codeX, msg.codeY);
        if (hex == g_teleportHoverHex)
            break;
        long sourceHex = gpCombatManager->giNextActionGridIndex;
        const hexcell* sourceCell = &gpCombatManager->cell[sourceHex];
        if (!gpCombatManager->ValidHex(sourceHex))
            break;
        army* sourceArmy = sourceCell->get_army();
        if (gpCombatManager->is_valid_teleport(sourceArmy, hex)) {
            g_teleportDestinationHex = hex;
            gpMouseManager->SetPointer(SELECT_TELEPORT, mouseManager::COMBAT_SET);
            gpCombatManager->SpellTargetMessage(eSpellTeleport, hex, true);
        } else {
            g_teleportDestinationHex = -1;
            gpMouseManager->SetPointer(SELECT_NULL, mouseManager::COMBAT_SET);
            gpCombatManager->mainWindow->combat_message(
                (*g_generalText)[GENERAL_TEXT_INVALID_TELEPORT_DESTINATION], false, false);
        }
        g_teleportHoverHex = hex;
        break;
    }
    case MESSAGE_LEFT_BUTTON_DOWN:
        if (g_teleportDestinationHex == -1)
            break;
        gpCombatManager->giNextActionGridIndex2 = g_teleportDestinationHex;
        g_teleportHoverHex = -1;
        g_teleportDestinationHex = -1;
        msg.id = MESSAGE_WIDGET;
        msg.codeX = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    case MESSAGE_KEY_DOWN:
        // Escape falls into the right-click cancel below.
        if (msg.codeX != KEYCODE_ESCAPE)
            break;
    case MESSAGE_RIGHT_BUTTON_DOWN:
        gpCombatManager->giNextAction = 0;
        g_teleportHoverHex = -1;
        g_teleportDestinationHex = -1;
        msg.id = MESSAGE_WIDGET;
        msg.codeX = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    }
    return MESSAGE_DISPATCH_CONSUME;
}

// Original DC public ?find_spell_target@combatManager@@AAAPAVarmy@@W4SpellID@@JJ_N1@Z
// proves the private enum parameter; Complete creatureSpell remains long.
// DC 2614..2618 has Sacrifice's explicit two arms, then Resurrection
// (2621), Animate Dead (2625), and the default GetArmy (2629); every arm's
// result goes through one named result with a final return. The named
// result's zero initializer (DC gap 2608..2611) keeps this function out of
// line in its callers.
VA(0x005a3950, 0x68)
DC_ADDRESS(0x152dec, 0xee)
MAC_ADDRESS(0x194120, 0xd8)
army* combatManager::find_spell_target(ESpellId spell, long side, long hex,
                                     bool firstTarget,
                                     long creatureSpell)
{
    if (!ValidHex(hex))
        return NULL;
    army* target = NULL;
    switch (spell) {
    case eSpellSacrifice:
        if (firstTarget)
            target = find_resurrection_target(side, hex, creatureSpell);
        else
            target = cell[hex].get_army();
        break;
    case eSpellResurrection:
        target = find_resurrection_target(side, hex, creatureSpell);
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

// E:\gamedcs\spells.cpp:2645
// "Could this spell be aimed at this cell": three independent rules over
// one shared pair of exits.
// - The stack-targeting family (flag bits 4/5/6 and 17, the spells that
//   need a live or a dead stack): the finder plus a non-zero work chance
//   through ValidSpellTargetArmy.
// - The obstacle family (flag bit 8): its mastery ladder is a real switch
//   (retail's four-entry jump table: none/basic share one arm, advanced
//   has its own, expert accepts unconditionally). The advanced arm loads
//   the cell's attributes once and tests two bits.
// - The two wall spells walk their cells through the same screen: in
//   range, in neither invisible column, no obstacle on the cell, nobody
//   standing there. Force Field takes its cells from the obstacle-shape
//   rows (basic/expert picked by address); Fire Wall's come from
//   GetSpellWallHex.
// DC proves the ValidSpellTargetArmy, GetSpellWallHex, InInvisibleColumn,
// HasArmy, GridY and RowIsOdd calls and records only `attributes` and
// `base_row_is_odd` as locals, so both flag tests index
// akSpellTraits[spellId] in place. Each wall arm returns inside its own
// block (DC 2718/2751, scope depth 3); with those returns the Fire Wall
// count `mastery < eMasteryAdvanced ? 2 : 3` takes retail's setge and
// register allocation, and the force-field shape uses the same less-than
// test. The cell pointer is named above the guards because retail
// computes &cell[hex] before the range and column tests. Mac retains
// find_spell_target, ValidSpellTargetArmy and GetSpellWallHex in this order.
// The original ValidSpellTarget/HasValidSpellTarget DC publics encode
// W4SpellID@@ and int index/side (H), unlike find_spell_target's long
// side/hex (JJ); the bool result and firstTarget are native.
// Rejected: `2 + (mastery > eMasteryBasic)` for the Fire Wall count
// (99.74%, setg for setge). Before the function was exact, Mac's
// zero-or-one normalization as a nested `return callee(...) != 0` or as a
// conditional expression also scored lower.
VA(0x005a39c0, 0x2B4)
DC_ADDRESS(0x152edc, 0x228)
MAC_ADDRESS(0x1941f8, 0x3a4)  // order-map+arity
bool combatManager::ValidSpellTarget(ESpellId spellId, TSkillMastery mastery,
                                     int targetIndex,
                                     int castingSide,
                                     bool firstTarget,
                                     long creatureSpell)
{
    if (!ValidHex(targetIndex))
        return false;
    if (akSpellTraits[spellId].m_flags & 0x20070) {
        army* target = find_spell_target(spellId, castingSide, targetIndex,
                                         firstTarget, creatureSpell);
        return target && ValidSpellTargetArmy(spellId, castingSide, target,
                                              firstTarget, creatureSpell);
    }
    if (akSpellTraits[spellId].m_flags & SPELL_TARGET_OBSTACLE) {
        if (cell[targetIndex].obstacleIndex >= 0) {
            switch (mastery) {
            case eMasteryNone:
            case eMasteryBasic:
                if (!(cell[targetIndex].attributes & hexcell::IS_MAGIC_OBSTACLE))
                    return true;
                break;
            case eMasteryAdvanced: {
                const unsigned int attributes = cell[targetIndex].attributes;
                if (!(attributes & hexcell::IS_MAGIC_OBSTACLE) || (attributes & hexcell::IS_FIREWALL))
                    return true;
                break;
            }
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
            ? &s_wallObstacleInfo[0] : &s_wallObstacleInfo[1];
        const unsigned char baseRowIsOdd = RowIsOdd(GridY(targetIndex));
        for (long i = 0; i < shape->m_extraHexCount; i++) {
            long hex = targetIndex + shape->m_extraHexOffsets[i];
            if (baseRowIsOdd && !RowIsOdd(GridY(hex)))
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
bool combatManager::ValidSpellTargetArmy(SpellID spellId,
                                         int castingSide,
                                         const army* targetArmy,
                                         bool firstTarget,
                                         long creatureSpell) const
{
    return SpellCastWorkChance(spellId, castingSide, targetArmy, false,
                               firstTarget, creatureSpell) > 0.0;
}

// DC's sole local is const hexcell& tcell.
VA(0x005a3cc0, 0x175)
DC_ADDRESS(0x153158, 0x1a0)
MAC_ADDRESS(0x1945d8, 0x1b0)
army* combatManager::find_resurrection_target(int side, int hex,
                                              long creatureSpell)
{
    if (!ValidHex(hex))
        return NULL;
    const hexcell& tcell = cell[hex];
    if (tcell.HasArmy()) {
        army* target = tcell.get_army();
        if (target->get_owning_side() != side)
            return NULL;
        if (!target->Is(creatureAlive))
            return NULL;
        if (target->numTroops >= target->origNumTroops)
            return NULL;
        if (ValidSpellTargetArmy(eSpellResurrection, side, target, true,
                                 creatureSpell))
            return target;
        return NULL;
    }
    if (tcell.attributes & hexcell::IS_BLOCKED)
        return NULL;
    for (int i = tcell.iBodiesInHex - 1; i >= 0; --i) {
        army* corpse = &Armies[tcell.deadArmyGroup[i]]
                              [tcell.deadArmyIndex[i]];
        if (tcell.deadArmyGroup[i] != side)
            continue;
        if (!corpse->Is(creatureAlive))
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
        if (ValidSpellTargetArmy(eSpellResurrection, side, corpse, true,
                                 creatureSpell))
            return corpse;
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
army* combatManager::find_demonic_resurrection_target(int iArmyGroup, int targetIndex)
{
    if (!ValidHex(targetIndex))
        return NULL;
    hexcell* tcell = &cell[targetIndex];
    if (tcell->attributes & hexcell::IS_BLOCKED)
        return NULL;
    if (tcell->HasArmy())
        return NULL;
    for (int i = tcell->iBodiesInHex - 1; i >= 0; i--) {
        int deadSide = tcell->deadArmyGroup[i];
        int deadSlot = tcell->deadArmyIndex[i];
        if (deadSide != iArmyGroup)
            continue;
        if (!(Armies[deadSide][deadSlot].Is(creatureAlive)))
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
army* combatManager::find_animate_dead_target(int iArmyGroup, int targetIndex)
{
    if (!ValidHex(targetIndex))
        return NULL;
    hexcell* tcell = &cell[targetIndex];
    if (tcell->HasArmy()) {
        army* target = tcell->get_army();
        if (target->get_owning_side() != iArmyGroup)
            return NULL;
        if (!target->Is(creatureUndead))
            return NULL;
        if (target->numTroops >= target->origNumTroops)
            return NULL;
        if (ValidSpellTargetArmy(eSpellAnimateDead, iArmyGroup, target, true, 0))
            return target;
        return NULL;
    }
    if (tcell->attributes & hexcell::IS_BLOCKED)
        return NULL;
    for (int i = tcell->iBodiesInHex - 1; i >= 0; --i) {
        army* corpse = &Armies[tcell->deadArmyGroup[i]]
                              [tcell->deadArmyIndex[i]];
        if (tcell->deadArmyGroup[i] != iArmyGroup)
            continue;
        if (!corpse->Is(creatureUndead))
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
        if (ValidSpellTargetArmy(eSpellAnimateDead, iArmyGroup, corpse, true, 0))
            return corpse;
    }
    return NULL;
}

// The Chain Lightning arm skips a cell already holding one of the
// CASTER'S OWN stacks: the spell is the one that walks from target to
// target, so a friendly occupant is not an aim point.
VA(0x005a40d0, 0x9B)
DC_ADDRESS(0x153580, 0xb8)
MAC_ADDRESS(0x194a34, 0x114)
bool combatManager::HasValidSpellTarget(ESpellId spellId, TSkillMastery mastery,
                                        int castingSide,
                                        bool firstTarget,
                                        long creatureSpell)
{
    for (int i = 0; i < COMBAT_GRID_CELLS; i++) {
        if (InInvisibleColumn(i))
            continue;
        if (spellId == eSpellChainLightning && cell[i].HasArmy()
            && cell[i].get_army()->get_owning_side() == castingSide)
            continue;
        if (ValidSpellTarget(spellId, mastery, i, castingSide, firstTarget,
                             creatureSpell))
            return true;
    }
    return false;
}

// The full CodeView class field lists mark these methods static.
// E:\gamedcs\spells.cpp:3103
DC_ADDRESS(0x153638, 0x54)
MAC_ADDRESS(0x194b48, 0x64)
tagPOINT combatManager::hex_to_point(long hex)
{
    long col = GridX(hex);
    long row = GridY(hex);
    tagPOINT point;
    point.x = col - (row + 1) / 2;
    point.y = col + row / 2;
    return point;
}

// E:\gamedcs\spells.cpp:3121
DC_ADDRESS(0x15368c, 0x48)
MAC_ADDRESS(0x194bac, 0x5c)
long combatManager::point_to_hex(tagPOINT point)
{
    long col = (point.x + point.y + 1) / 2;
    long row = point.y - point.x;
    if (col > 0 && col < COMBAT_GRID_LAST_COLUMN && row >= 0
            && row < COMBAT_GRID_CELLS / COMBAT_GRID_ROW_STRIDE)
        return GetHexIndex(col, row);
    return -1;
}

// E:\gamedcs\spells.cpp:3138
DC_ADDRESS(0x1536d4, 0x60)
MAC_ADDRESS(0x194c08, 0xd0)
long combatManager::get_distance(tagPOINT start, tagPOINT stop)
{
    long dx = stop.x - start.x;
    long dy = stop.y - start.y;
    if ((dx < 0) == (dy < 0))
        return max(abs(dx), abs(dy));  // DC 0x153712: includes.h wrapper.
    return abs(dx) + abs(dy);
}

VA(0x005a4170, 0x2B4)
DC_ADDRESS(0x153734, 0xa4)
MAC_ADDRESS(0x194cd8, 0x170)
void combatManager::mark_area_effect(long target_hex, long radius,
                                     unsigned char include_center,
                                     std::vector<long>& result)
{
    tagPOINT center = hex_to_point(target_hex);
    tagPOINT point;
    for (point.x = center.x - radius; point.x <= center.x + radius; point.x++) {
        for (point.y = center.y - radius; point.y <= center.y + radius;
             point.y++) {
            if (get_distance(point, center) > radius)
                continue;
            long marked = point_to_hex(point);
            if (!ValidHex(marked))
                continue;
            if (!include_center && marked == target_hex)
                continue;
            result.push_back(marked);
        }
    }
}

// Berserk's own hex sweep, and the ONLY thing that separates it from the
// generic collector above is where the radius comes from and that it
// never spares the centre: the four-entry table below replaces the
// `radius` parameter, and there is no include_center test at the tail.

// The table's values are the spell's own rule - none and Basic reach
// only the target hex, Advanced one ring, Expert two.
DATA(0x00642264) static const long g_berserkRadius[kNumMasteries] = { 0, 0, 1, 2 };

VA(0x005a4430, 0x2B8)
DC_ADDRESS(0x1537d8, 0xac)
MAC_ADDRESS(0x194e48, 0x184)
void combatManager::mark_berserk_area_effect(long hex, long mastery,
                                             std::vector<long>& hexes)
{
    tagPOINT center = hex_to_point(hex);
    tagPOINT point;
    for (point.x = center.x - g_berserkRadius[mastery];
         point.x <= center.x + g_berserkRadius[mastery]; point.x++) {
        for (point.y = center.y - g_berserkRadius[mastery];
             point.y <= center.y + g_berserkRadius[mastery]; point.y++) {
            if (get_distance(point, center) > g_berserkRadius[mastery])
                continue;
            long marked = point_to_hex(point);
            if (!ValidHex(marked))
                continue;
            hexes.push_back(marked);
        }
    }
}

// E:\gamedcs\spells.cpp:3214
// The wall's own hex list: the target row, the row above (side-shifted
// by the hex grid's odd/even stagger) and, from Advanced mastery, the
// row above that. Inlined into HandleCastWallSpell, its only caller;
// GetSpellWallHex is inlined inside it in turn.
DC_ADDRESS(0x153884, 0x80)
MAC_ADDRESS(0x194fcc, 0xdc)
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
void combatManager::mark_area_effect(long target_hex, long radius,
                                         unsigned char include_center,
                                         std::vector<army*>& result)
{
    std::vector<long> hexes;
    mark_area_effect(target_hex, radius, include_center, hexes);
    ClearEffects();
    int i = hexes.size();
    while (i-- > 0) {
        if (!ValidHex(hexes[i]))
            continue;
        army* target = cell[hexes[i]].get_army();
        if (target == NULL)
            continue;
        if (target->Is(creatureImmobilized))
            continue;
        if (ArmyEffected[target->group][target->index])
            continue;
        ArmyEffected[target->group][target->index] = true;
        result.push_back(target);
    }
}

VA(0x005a4810, 0x10F)
DC_ADDRESS(0x1539fc, 0xee)
MAC_ADDRESS(0x195238, 0x188)
void combatManager::mark_berserk_area_effect(long hex, long mastery,
                                             std::vector<army*>& targets)
{
    std::vector<long> hexes;
    mark_berserk_area_effect(hex, mastery, hexes);
    ClearEffects();
    int i = hexes.size();
    while (i-- > 0) {
        if (!ValidHex(hexes[i]))
            continue;
        army* target = cell[hexes[i]].get_army();
        if (target == NULL)
            continue;
        if (target->Is(creatureImmobilized))
            continue;
        if (ArmyEffected[target->group][target->index])
            continue;
        ArmyEffected[target->group][target->index] = true;
        targets.push_back(target);
    }
}

VA(0x005a4920, 0x42)
DC_ADDRESS(0x153aec, 0x72)
MAC_ADDRESS(0x1953c0, 0x64)
void combatManager::mark_area_effect(SpellID spell, long hex, long mastery,
                                     std::vector<army*>& targets)
{
    if (spell == eSpellBerserk) {
        mark_berserk_area_effect(hex, mastery, targets);
        return;
    }
    long radius = (spell == eSpellInferno) + 1;
    unsigned char includeCenter = spell != eSpellFrostRing;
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

// The loop is `while (i--)`, not `while (i-- > 0)`. Deaths and victim are
// initialised before casting_hero is loaded, and `damage` is never
// initialised at all.
VA(0x005a4970, 0x249)
DC_ADDRESS(0x153b60, 0x1cc)
MAC_ADDRESS(0x195424, 0x21c)  // order-map+arity
void combatManager::AreaEffect(long targetCell, SpellID spellType,
                               long mastery, long power)
{
    hero* castingHero;
    unsigned char multipleTargets;
    SpellEffect(akSpellTraits[spellType].m_effect, targetCell, 100, false);
    std::vector<army*> targets;
    int damage;
    mark_area_effect(spellType, targetCell, mastery, targets);
    long deaths = 0;
    army* victim = NULL;
    castingHero = Heroes[currControl];
    multipleTargets = 0;
    int i = targets.size();
    while (i--) {
        army* target = targets[i];
        if (!SpellCastWorks(spellType, currControl, target, false, 0)) {
            ArmyEffected[target->group][target->index] = false;
            continue;
        }
        damage = ComputeSpellDamage(spellType, power, mastery, castingHero,
                                    target->get_controller(), target, 0);
        deaths += target->Damage(damage);
        if (!victim)
            victim = target;
        else
            multipleTargets = 1;
    }
    if (victim) {
        if (multipleTargets) {
            damage = ComputeSpellDamage(spellType, power, mastery,
                                        castingHero, NULL, NULL, 0);
            damage_message(akSpellTraits[spellType].m_name, 1, damage, NULL,
                           deaths);
        } else {
            damage_message(akSpellTraits[spellType].m_name, 1, damage, victim,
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
// DC const locals `dy` and `sh`, derived from the loop indices; the total
// damage is named.

// CodeView type 0x1F67 proves `spell_traits` is an lvalue reference to const
// TSpellTraits, not a pointer. The normalized source name is spellTraits.
VA(0x005a4bc0, 0x699)
DC_ADDRESS(0x153d2c, 0x588)
MAC_ADDRESS(0x195640, 0x6e0)  // order-map+arity
void combatManager::Armageddon(int level, int power)
{
    const TSpellTraits& spellTraits = akSpellTraits[eSpellArmageddon];
    unsigned char damageDone;
    int i;
    ClearEffects();
    damageDone = 0;

    { for (int side = 0; side < 2; side++) {
        { for (i = 0; i < numArmies[side]; i++) {
            if (SpellCastWorks(eSpellArmageddon, currControl,
                               &Armies[side][i], false, 0)) {
                Armies[side][i].Damage(ComputeSpellDamage(
                    eSpellArmageddon, power, level, Heroes[currControl],
                    Armies[side][i].get_controller(), &Armies[side][i], 0));
                damageDone = 1;
                ArmyEffected[side][i] = true;
            }
        } }
    } }

    if (!IsQuickCombat()) {
        LoadSpellEffect(spellTraits.m_effect);
        int maxFrames;
        if (gCurLoadedSpellIcon)
            maxFrames = gCurLoadedSpellIcon->GetNumFrames(0);
        else
            maxFrames = 0;

        // Every stack the spell landed on drops into its wince or its
        // death sequence, and the animation runs for however many frames
        // the LONGEST of them needs - the fire sheet included.
        { for (int side = 0; side < 2; side++) {
            { for (i = 0; i < numArmies[side]; i++) {
                army* currentArmy = &Armies[side][i];
                if (ArmyEffected[side][i]) {
                    if (currentArmy->numTroops <= 0) {
                        if (currentArmy->stdIcon->GetNumFrames(cs_death)
                            > maxFrames)
                            maxFrames =
                                currentArmy->stdIcon->GetNumFrames(cs_death);
                        currentArmy->currFrameType = cs_death;
                        currentArmy->play_sample(army::DIE_SAMPLE);
                    } else {
                        if (currentArmy->stdIcon->GetNumFrames(cs_wince)
                            > maxFrames)
                            maxFrames =
                                currentArmy->stdIcon->GetNumFrames(cs_wince);
                        currentArmy->currFrameType = cs_wince;
                        currentArmy->play_sample(army::WINCE_SAMPLE);
                    }
                    currentArmy->currFrameIndex = 0;
                }
            } }
        } }

        const int twidth = gCurLoadedSpellIcon->GetWidth();
        const int theight = gCurLoadedSpellIcon->GetHeight();
        const int xtiles = (twidth + 799) / twidth;
        const int ytiles = (theight + 599) / theight;
        { for (int frame = 0; frame < maxFrames; frame++) {
            { for (int side = 0; side < 2; side++) {
                { for (i = 0; i < numArmies[side]; i++) {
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
                } }
            } }
            DrawFrame(false, false, false, 100, true, true);
            if (gCurLoadedSpellIcon && frame < gCurLoadedSpellIcon->GetNumFrames(0)) {
                { for (int ty = 0; ty < ytiles; ty++) {
                    const int dy = ty * theight;
                    const int sh = theight <= 556 - dy
                        ? theight : 556 - dy;
                    { for (int tx = 0; tx < xtiles; tx++) {
                        const int dx = tx * twidth;
                        const int sw = twidth > 800 - dx
                            ? 800 - dx : twidth;
                        gCurLoadedSpellIcon->DrawSpellEffect(
                            0, frame, 0, 0, sw, sh,
                            gpWindowManager->screenBitmap, dx, dy, false, false);
                    } }
                } }
            }
            UpdateCombatArea();
        } }
    }

    { for (int side = 0; side < 2; side++) {
        { for (i = 0; i < numArmies[side]; i++)
            Armies[side][i].bShowPowEffect = 0; }
    } }

    memset(bCreatureVanish, 0, sizeof(bCreatureVanish));
    bSomeCreaturesVanish = 0;
    unsigned char deaths = 0;
    { for (int side = 0; side < 2; side++) {
        { for (i = 0; i < numArmies[side]; i++) {
            army* currentArmy = &Armies[side][i];
            if (ArmyEffected[side][i] && currentArmy->numTroops == 0) {
                currentArmy->ProcessDeath(0);
                // A siege weapon (creatureSiegeWeapon) killed here also
                // destroys the artifact its owner carries it as.
                if (currentArmy->Is(creatureSiegeWeapon))
                    Heroes[side]->DestroySiegeWeaponArtifact(
                        currentArmy->armyType);
                deaths = 1;
            }
        } }
    } }
    if (deaths)
        DrawFrame(true, false, false, 0, true, false);
    if (bSomeCreaturesVanish)
        MakeCreaturesVanish();
    if (damageDone
        && !IsQuickCombat()) {
        long totalDamage = ComputeSpellDamage(
            eSpellArmageddon, power, level, NULL, NULL, NULL, 0);
        sprintf(gText, (*g_generalText)[GENERAL_TEXT_COMBAT_ARMAGEDDON_DAMAGE_FORMAT], totalDamage);
        mainWindow->combat_message(gText, true, false);
    }
    checkRebirth();
}

// E:\gamedcs\spells.cpp:3572
// Mac retains the same five direct calls as this source (abs twice, sqrt,
// atan2, random). Windows differs first in the FPU spill order for the
// progress fraction; naming its numerator and denominator, or naming only
// the numerator, was byte-flat at 97.3158%.
// Mac 0x195fec/0x19601c divides distortion by 100 in each selector arm.
// Restoring those expressions raises Windows to 98.5146%; all 20 blocks,
// 10 branches and five calls then agree. The remaining 20 instruction rows
// are float spill/reload scheduling and slot selection. A reproduced
// 12-state cast/declaration-lifetime family emits three objects but leaves
// this target flat; compound progress update and direct angle-field reuse
// also fail to improve it. The register model finds no binding divergence.
VA(0x005a5260, 0x1DC)
DC_ADDRESS(0x1542b4, 0x3ca)
MAC_ADDRESS(0x195d20, 0x348)  // order-map+arity
void combatManager::ResetBoltAngle(SBolt* psBolt)
{
    float wobble = 0;
    float angle;

    if (psBolt->m_done)
        return;

    long dx = abs(psBolt->m_destX - psBolt->m_pixelX);
    long dy = abs(psBolt->m_destY - psBolt->m_pixelY);
    long remaining = static_cast<long>(sqrt(static_cast<double>(dx * dx + dy * dy)));
    if (remaining > psBolt->m_totalLength) {
        psBolt->m_progress = 0;
    } else {
        float progress;
        psBolt->m_progress = (progress = static_cast<float>(psBolt->m_totalLength - remaining))
            / static_cast<float>(psBolt->m_totalLength);
    }

    if (psBolt->m_startThickness != psBolt->m_endThickness) {
        // The +-1 nudge is retail's: it biases the interpolation away
        // from zero so a taper of one pixel still moves.
        long span = psBolt->m_endThickness - psBolt->m_startThickness;
        if (span > 0)
            span++;
        else
            span--;
        long thickness = static_cast<long>(static_cast<float>(span)
                                           * psBolt->m_progress)
            + psBolt->m_startThickness;
        if (thickness < 1)
            thickness = 1;
        psBolt->m_thickness = thickness;
    }

    psBolt->m_spanFirst = -(psBolt->m_thickness >> 1);
    psBolt->m_spanLast = psBolt->m_spanFirst + psBolt->m_thickness - 1;

    long toX = psBolt->m_destX - psBolt->m_pixelX;
    long toY = psBolt->m_destY - psBolt->m_pixelY;
    angle = static_cast<float>(atan2(static_cast<double>(toX),
                                     static_cast<double>(toY)));
    psBolt->m_angle = angle;
    wobble = static_cast<float>((psBolt->m_angleDistortMin
                                 + psBolt->m_angleDistortMax) / 200);
    wobble = (2.5 - psBolt->m_progress) / 2.0 * wobble;
    psBolt->m_distortedAngle = angle + wobble;

    if (psBolt->m_angleDistortMin == 0 && psBolt->m_angleDistortMax == 0)
        return;

    // A bolt only wanders once it has further to go than one and a
    // half segments - unless it was asked to wander always.
    if (static_cast<double>(remaining)
            > static_cast<double>(psBolt->m_segmentLength) * 1.5
        || psBolt->m_distortAlways) {
        float scaled;
        if (psBolt->m_angleDistortMin == psBolt->m_angleDistortMax)
            scaled = static_cast<float>(psBolt->m_angleDistortMin) / 100.0f;
        else
            scaled = static_cast<float>(
                Random(psBolt->m_angleDistortMin,
                       psBolt->m_angleDistortMax)) / 100.0f;
        float step = (2.0f - psBolt->m_progress) / 1.5 * scaled;
        psBolt->m_angle = step + psBolt->m_angle;
    }
}

// The two FIVE-row tables are indexed by the DISTANCE FROM THE NEARER
// EDGE of the drawn span, so row 0 paints both rims and the last row
// the middle. The FIFTEEN-row one is indexed by the span position
// itself, forwards for BOLT_COLOR_SPECTRUM and backwards from row 14 for
// BOLT_COLOR_SPECTRUM_REVERSED - the same ramp read in both directions, which is what
// the two colours are FOR.
// The bolt RASTERISER: step the pen one pixel along the bolt's current
// heading drawLength times and, at every position it actually moved
// to, paint a thickness-wide span straight into the screen bitmap.

// THE ARRIVAL LATCH is two-stage and reads off the last block. m_done is
// raised the first time the remaining manhattan distance drops under
// 15, and m_closestDistance then tracks the CLOSEST approach; once the bolt
// is either within 2 pixels or has started moving AWAY again (further than
// m_closestDistance + 1), m_atDestination goes up and DoBolt stops
// re-aiming it.

// The pixel store uses the fixed 800-pixel stride (Mac reads the bitmap
// pitch).
VA(0x005a5440, 0x64C)
DC_ADDRESS(0x154680, 0x440)
MAC_ADDRESS(0x196068, 0x51c)
void combatManager::DrawBolt(SBolt* psBolt, int iDrawLength)
{
    int useThicknessStopOffset;
    int remaining;
    int unusedBoltWord6;
    int unusedDrawWord1;
    int k;
    int x;
    int i;
    int y;
    unsigned short color;
    int spanFirst;
    int lastX;
    int lastY;
    int spanLast;
    int fromEdge;

    lastX = static_cast<long>(psBolt->m_x);
    lastY = static_cast<long>(psBolt->m_y);
    spanFirst = psBolt->m_spanFirst;
    spanLast = psBolt->m_spanLast;
    useThicknessStopOffset = Random(7, 12);

    { for (i = 0; i < iDrawLength; i++) {
        psBolt->m_x = static_cast<float>(
            sin(static_cast<double>(psBolt->m_angle)) + psBolt->m_x);
        psBolt->m_y = static_cast<float>(
            cos(static_cast<double>(psBolt->m_angle)) + psBolt->m_y);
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
        if (psBolt->m_pixelX == lastX) {
            if (psBolt->m_pixelY == lastY)
                continue;
        }
        lastX = psBolt->m_pixelX;
        lastY = psBolt->m_pixelY;
        for (k = spanFirst; k <= spanLast; k++) {
            if (psBolt->m_shallow)
                y = psBolt->m_pixelY + k;
            else
                x = psBolt->m_pixelX + k;
            if (!InCombatArea(x, y))
                continue;
            if (k < 0)
                fromEdge = k - spanFirst;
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
            case BOLT_COLOR_CHAIN_LIGHTNING:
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
            default:
                // Anything outside the six special values is a raw
                // 16-bit pixel, written straight through.
                (gpWindowManager->screenBitmap->GetMap(0, 0) + y * 800)[x] =
                    static_cast<unsigned short>(psBolt->m_color);
                break;
            }
        }

        remaining = abs(psBolt->m_destY - psBolt->m_pixelY)
            + abs(psBolt->m_destX - psBolt->m_pixelX);
        if (psBolt->m_done) {
            if (remaining > psBolt->m_closestDistance + 1 || remaining <= 2) {
                psBolt->m_atDestination = 1;
                return;
            } else if (remaining < psBolt->m_closestDistance) {
                psBolt->m_closestDistance = remaining;
            }
        } else if (remaining < 15) {
            psBolt->m_done = 1;
            psBolt->m_closestDistance = remaining;
        }
    } }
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
void combatManager::AddBolt(SBolt* psBolt, int iSourceX, int iSourceY,
                            int iDestX, int iDestY, int iSplitFrequency,
                            int iStartThickness, int iEndThickness,
                            int iColor, int iAngleDistortMin,
                            int iAngleDistortMax, int iSegmentLength,
                            int bDistortAlways)
{
    if (iSourceX < 0)
        iSourceX = 0;
    else if (iSourceX > 799)
        iSourceX = 799;
    if (iSourceY < 0)
        iSourceY = 0;
    else if (iSourceY > 555)
        iSourceY = 555;
    if (iDestX < 0)
        iDestX = 0;
    else if (iDestX > 799)
        iDestX = 799;
    if (iDestY < 0)
        iDestY = 0;
    else if (iDestY > 555)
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
    psBolt->m_startX = iSourceX;
    psBolt->m_startY = iSourceY;
    psBolt->m_atDestination = 0;
    psBolt->m_done = 0;
    psBolt->m_progress = 0;
    psBolt->m_distortAlways = bDistortAlways;

    if (iColor == BOLT_COLOR_SPECTRUM || iColor == BOLT_COLOR_SPECTRUM_REVERSED) {
        if (iSourceX > 0 && iSourceX < 799)
            psBolt->m_shallow = 0;
        else
            psBolt->m_shallow = 1;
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
VA(0x005a5c20, 0x5C2)
DC_ADDRESS(0x154c50, 0x82c)
MAC_ADDRESS(0x196794, 0x80c)
void combatManager::DoBolt(int bHandleResets, int iSourceX, int iSourceY,
                           int iDestX, int iDestY, int iSplitFrequency,
                           int iMaxSplitLength, int iStartThickness,
                           int iEndThickness, int iColor,
                           int iAngleDistortMin, int iAngleDistortMax,
                           int iSegmentLength, int iDrawsPerSegment,
                           int bDistortAlways, int iDelay, int bFlashLighten)
{
    if (IsQuickCombat())
        return;

    if (bHandleResets)
        gpMouseManager->HidePointer();

    int complete = 0;
    // Quirk: drawsPerSegment is never read; this is 1 for every positive
    // segment length.
    int drawsPerSeg = (iSegmentLength - 1) / iSegmentLength + 1;
    int splitChanceTimes100 = iSplitFrequency * 100 / iSegmentLength;

    // A bolt fired leftwards wanders the other way, and the band is
    // normalised so the Random() below always gets a low-high pair.
    if (iSourceX > iDestX) {
        iAngleDistortMin = -iAngleDistortMin;
        iAngleDistortMax = -iAngleDistortMax;
    }
    if (iAngleDistortMin > iAngleDistortMax) {
        int swap = iAngleDistortMax;
        iAngleDistortMax = iAngleDistortMin;
        iAngleDistortMin = swap;
    }

    SBolt* bolts = new SBolt[25];
    // Dreamcast spells.cpp:3998 records the project max helper.
    int halfThickness = max(iStartThickness, iEndThickness) >> 1;

    AddBolt(bolts, iSourceX, iSourceY, iDestX, iDestY, iSplitFrequency,
            iStartThickness, iEndThickness, iColor, iAngleDistortMin,
            iAngleDistortMax, iSegmentLength, bDistortAlways);

    iDelay = static_cast<long>(
        static_cast<float>(iDelay)
        * combatManager::CombatSpeedMod[gConfig.iCombatSpeed]);
    unsigned long delayTil = GameTime::Get() + iDelay;
    int maxBolt = 1;

    long i;
    do {
        { for (int j = 0; j < drawsPerSeg; j++) {
            complete = 1;
            long updTLY = 9999;
            long updTLX = 9999;
            int updBRY = -1;
            long updBRX = -1;

            // The extremes are taken BOTH SIDES of the draw because
            // DrawBolt advances the pen: the segment just drawn runs
            // from where the bolt was to where it now is, so both ends
            // have to enter the union.
            for (i = 0; i < maxBolt; i++) {
                if (!bolts[i].m_atDestination) {
                    if (bolts[i].m_pixelX > updBRX)
                        updBRX = bolts[i].m_pixelX;
                    if (bolts[i].m_pixelX < updTLX)
                        updTLX = bolts[i].m_pixelX;
                    if (bolts[i].m_pixelY > updBRY)
                        updBRY = bolts[i].m_pixelY;
                    if (bolts[i].m_pixelY < updTLY)
                        updTLY = bolts[i].m_pixelY;
                    DrawBolt(&bolts[i], iSegmentLength);
                    if (bolts[i].m_pixelX > updBRX)
                        updBRX = bolts[i].m_pixelX;
                    if (bolts[i].m_pixelX < updTLX)
                        updTLX = bolts[i].m_pixelX;
                    if (bolts[i].m_pixelY > updBRY)
                        updBRY = bolts[i].m_pixelY;
                    if (bolts[i].m_pixelY < updTLY)
                        updTLY = bolts[i].m_pixelY;
                }
            }

            updTLX -= halfThickness;
            updBRX += halfThickness;
            updBRY += halfThickness;
            updTLY -= halfThickness;
            if (updTLX < 0)
                updTLX = 0;
            if (updTLY < 0)
                updTLY = 0;
            if (updBRX > 799)
                updBRX = 799;
            if (updBRY > 555)
                updBRY = 555;

            GameTime::DelayTil(delayTil);
            delayTil = GameTime::NextFrameTime(delayTil, iDelay);
            // DC 0x154ed8/0x154eec retain these facades.
            if (!gpCombatManager->ScrollTo(updTLX, updTLY,
                    updBRX - updTLX + 1, updBRY - updTLY + 1,
                    true, true, true))
                gpCombatManager->UpdateCombatArea(updTLX, updTLY,
                    updBRX - updTLX + 1, updBRY - updTLY + 1);

            for (i = 0; i < maxBolt; i++)
                if (!bolts[i].m_atDestination)
                    complete = 0;
            if (complete)
                goto done;

            if (iSplitFrequency) {
                int maxBoltForThisCycle = maxBolt;
                for (i = 0; i < maxBoltForThisCycle; i++) {
                    if (!bolts[i].m_atDestination) {
                        int absDist = abs(bolts[i].m_destX - bolts[i].m_pixelX)
                            + abs(bolts[i].m_destY - bolts[i].m_pixelY);
                        if (maxBolt < 25 && absDist > iSegmentLength * 2
                            && Random(0, splitChanceTimes100) < 100) {
                            // m_startX is the last fork's position, so the
                            // second test throttles how often one bolt can
                            // fork; a bolt that has never forked from the
                            // screen's left edge skips it outright.
                            if (bolts[i].m_startX == 0
                                || abs(bolts[i].m_startY - bolts[i].m_pixelY)
                                        + abs(bolts[i].m_startX
                                              - bolts[i].m_pixelX)
                                    >= iSplitFrequency * 0.75) {
                                bolts[i].m_startX = bolts[i].m_pixelX;
                                bolts[i].m_startY = bolts[i].m_pixelY;
                                float offset =
                                    static_cast<float>(Random(50, 80))
                                    / 100.0f;
                                if (Random(0, 1))
                                    offset = -offset;
                                float angle = bolts[i].m_distortedAngle;
                                angle += offset;
                                int drawLength = Random(iMaxSplitLength >> 1,
                                                        iMaxSplitLength);
                                if (drawLength > (absDist >> 1))
                                    drawLength = absDist >> 1;
                                long splitX = static_cast<long>(
                                    sin(static_cast<double>(angle))
                                        * drawLength
                                    + bolts[i].m_pixelX);
                                long splitY = static_cast<long>(
                                    cos(static_cast<double>(angle))
                                        * drawLength
                                    + bolts[i].m_pixelY);
                                long splitThickness = bolts[i].m_thickness;
                                if (bolts[i].m_endThickness
                                    < bolts[i].m_startThickness)
                                    splitThickness--;
                                AddBolt(&bolts[maxBolt], bolts[i].m_pixelX,
                                        bolts[i].m_pixelY, splitX, splitY,
                                        iSplitFrequency, splitThickness, 1,
                                        iColor,
                                        static_cast<long>(
                                            iAngleDistortMin * 0.66 - 20),
                                        static_cast<long>(
                                            iAngleDistortMax * 0.66 + 20),
                                        iSegmentLength,
                                        bolts[i].m_distortAlways);
                                maxBolt++;
                            }
                        }
                    }
                }
            }
        } }

        for (i = 0; i < maxBolt; i++)
            if (!bolts[i].m_atDestination)
                ResetBoltAngle(&bolts[i]);
    } while (!complete);

done:
    delete [] bolts;

    if (bHandleResets) {
        DrawFrame(true, false, false, 0, true, false);
        // The caster's own attack animation is flushed to its last
        // frame before the pointer comes back, so the stack is not
        // left frozen mid-swing behind the bolt.
        army* currentArmy = get_current_army();
        if (currentArmy->sMonFrameInfo.iAttackFrames) {
            long frames;
            CSprite* icon = currentArmy->stdIcon;
            frames = icon->GetNumFrames(currentArmy->currFrameType);
            long frameDelay = currentArmy->sMonFrameInfo.iAttackStartCycleTime / frames;
            while (currentArmy->currFrameIndex < frames) {
                if (currentArmy->currFrameIndex == frames - 1)
                    DrawFrame(false, true, false, frameDelay, true, true);
                else
                    DrawFrame(true, true, false, frameDelay, true, true);
                currentArmy->currFrameIndex++;
            }
            {
                CSprite* icon = currentArmy->stdIcon;
                currentArmy->currFrameIndex =
                    icon->GetNumFrames(currentArmy->currFrameType) - 1;
            }
        }
        gpMouseManager->ShowPointer(false);
    }
}

VA(0x005a61f0, 0x163)
DC_ADDRESS(0x15547c, 0x1e8)
MAC_ADDRESS(0x196fa0, 0x198)
int combatManager::GetNextChainLightningTarget(army* lastTargetArmy,
                                                int bUseSRandom)
{
    int bestDist = 999999;
    int bestIndex = -1;
    int curX = lastTargetArmy->MidX();
    int curY = lastTargetArmy->MidY();
    for (int side = 0; side < 2; side++) {
        for (int i = 0; i < numArmies[side]; i++) {
            army* target = &Armies[side][i];
            if (ArmyEffected[side][i])
                continue;
            if (bUseSRandom) {
                if (!SpellCastWorks(eSpellChainLightning, 1 - side, target, false, 0))
                    continue;
            } else {
                if (SpellCastWorkChance(eSpellChainLightning, 1 - side,
                                       target, false, true, 0) <= 0.0f)
                    continue;
            }
            int dx = abs(target->MidX() - curX);
            int dy = abs(target->MidY() - curY);
            int distance = static_cast<int>(
                sqrt(static_cast<double>(dy * dy + dx * dx)));
            if (distance < bestDist) {
                bestDist = distance;
                bestIndex = target->gridIndex;
            }
        }
    }
    return bestIndex;
}

// How many stacks Chain Lightning reaches, by mastery: .rdata 0x642274,
// read straight from the hash-verified image and referenced from exactly
// two sites, both inside ChainLightning (the loop's entry test and its
// back edge), which is what makes it spells.obj's own file static. The
// bound is FOUR because the next dword, 0x642284, belongs to Earthquake
// (0x5a7cef reaches it and nothing reaches it from here).
DATA(0x00642274)
static const int g_chainLightningTargets[kNumMasteries] = { 4, 4, 5, 5 };

// Earthquake's screen-shake path, .rdata 0x642284: fifteen (dx, dy)
// pairs the whole framebuffer is blitted back at, three times over.
// Referenced from exactly two sites, both inside Earthquake (the loop's
// reset and its back edge), so it is spells.obj's own file static, and
// the dword AFTER the run belongs to a different table - which is what
// bounds it at fifteen. Read straight from the hash-verified image.
// Spelled as an int[15][2] rather than a record because a .cpp-local
// struct definition is a cleanliness floor at zero; the stride and the
// two loads are the same either way.
DATA(0x00642284)
static const int g_earthquakeShakeOffsets[15][2] = {
    {  2,  2 }, {  4,  1 }, {  3, -2 }, {  0, -6 }, {  2, -2 },
    { -1,  3 }, { -5,  4 }, { -8,  6 }, { -4,  2 }, { -1,  1 },
    { -3, -3 }, { -7, -5 }, { -5, -7 }, { -2, -3 }, {  0,  0 }
};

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
void combatManager::ChainLightning(int index, int level, int power)
{
    ClearEffects();
    gpMouseManager->HidePointer();

    long baseDamage = ComputeSpellDamage(eSpellChainLightning, power, level,
                                         NULL, NULL, NULL, 0);
    int currentDamage = baseDamage;
    int totalKilled = 0;
    // Not initialised: the pen is only ever read on an iteration after the
    // one that stamps it.
    int curX;
    int curY;

    { for (int i = 0; i < g_chainLightningTargets[level]; i++) {
        if (ValidHex(index)) {
            army* target = cell[index].get_army();
            if (!IsQuickCombat()) {
                if (i == 0) {
                    SpellEffect(eSpellEffectChainLightning_Bolt, target, 0,
                                false);
                    curX = target->MidX();
                    curY = target->MidY();
                } else {
                    const int destX = target->MidX();
                    long destY = target->MidY();
                    const int dx = destX - curX;
                    const int dy = destY - curY;
                    long distance = static_cast<long>(
                        sqrt(static_cast<double>(
                            dx * dx + dy * dy)))
                        / 10;
                    const int segmentLength = limit(8, distance, 30);
                    DoBolt(0, curX, curY, destX, destY, 0, 80, 9, 2,
                           BOLT_COLOR_CHAIN_LIGHTNING, 10, 80,
                           segmentLength, (segmentLength > 20) + 2, 0, 0,
                           0);
                    curX = destX;
                    curY = destY;
                    GameTime::Delay(static_cast<long>(
                        combatManager::CombatSpeedMod[gConfig.iCombatSpeed]
                        * 100.0f));
                    DrawFrame(true, false, false, 0, true, false);
                }
                if (i <= 2 && target->get_owning_side() == currControl)
                    PlayDoh[currControl] = 1;
            }
            totalKilled += target->Damage(ModifySpellDamage(
                currentDamage, eSpellChainLightning, Heroes[currControl],
                target->get_controller(), target, 0));
            ArmyEffected[target->get_owning_side()][target->index] = true;
            index = GetNextChainLightningTarget(target, 1);
            if (index == -1)
                break;
            currentDamage /= 2;
        }
    } }

    { for (int side = 0; side < 2; side++) {
        { for (int i = 0; i < numArmies[side]; i++)
            Armies[side][i].bShowPowEffect = ArmyEffected[side][i]; }
    } }

    long shownDamage = ModifySpellDamage(
        baseDamage, eSpellChainLightning, Heroes[currControl],
        Heroes[1 - currControl], NULL, 0);
    PowEffect(akSpellTraits[eSpellChainLightning].m_effect, 1);
    damage_message(akSpellTraits[eSpellChainLightning].m_name, 1,
                   shownDamage, NULL, totalKilled);
    DrawFrame(true, false, false, 0, true, false);
    gpMouseManager->ShowPointer(false);
}

VA(0x005a66b0, 0x14)
DC_ADDRESS(0x155a08, 0x18)
MAC_ADDRESS(0x1975a4, 0x28)
void combatManager::ClearEffects()
{
    memset(ArmyEffected, 0, sizeof(ArmyEffected));
}

// The mass-spell applier ClearEffects clears `effected` for, and the
// body is what slices that row: it rolls the cast separately per stack
// through SpellCastWorks and records the ones that took it.
// Original SetMassSpellInfluence public proves TSkillMastery for level.
// Complete retains its integer monster selector (including values 2/3).
VA(0x005a66d0, 0xE5)
DC_ADDRESS(0x155a20, 0x108)
MAC_ADDRESS(0x1975cc, 0xec)
void combatManager::SetMassSpellInfluence(const hero* castingHero, SpellID spell,
                                          TSkillMastery level, long power,
                                          long castingSide,
                                          long creatureSpell)
{
    ClearEffects();
    for (int side = 0; side < 2; side++) {
        for (int i = 0; i < numArmies[side]; i++) {
            if (Armies[side][i].get_spell_time(eSpellHypnotize))
                continue;
            if (SpellCastWorks(spell, castingSide, &Armies[side][i], false,
                               creatureSpell)) {
                Armies[side][i].SetSpellInfluence(spell, power, level,
                                                  castingHero);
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
// arm order a `> 0` spelling cannot produce. The frame count is assigned
// in both arms of the sprite null test, as retail writes the slot;
// `int frames = 0; if (sprite) ...` emits an earlier redundant store, and
// `frames = sprite ? sprite->GetNumFrames(0) : 0` merges the null test
// into GetNumFrames' own zero returns (rejected, 91.54%).

// Original DC ?ShowMassSpell@combatManager@@QAAXAAY11BE@_NH_N@Z
// proves bool [2][20] and bool showWince; CodeView's byte primitive is their
// lowered encoding. All callers pass ArmyEffected, preserving its bool domain.
// DC records iMaxFrames in procedure scope, outside the animation block.
// Its assignment follows LoadSpellEffect; it is not initialized on entry.
// Complete uses a dword death latch before clearing the vanish state.
VA(0x005a67c0, 0x4AC)
DC_ADDRESS(0x155b28, 0x3e2)
MAC_ADDRESS(0x1976b8, 0x588)  // order-map+arity
void combatManager::ShowMassSpell(bool (&bEffected)[2][20],
                                  int spellEffect, bool bShowWince)
{
    int frames;
    if (!IsQuickCombat()) {
        LoadSpellEffect(spellEffect);
        if (gCurLoadedSpellIcon)
            frames = gCurLoadedSpellIcon->GetNumFrames(0);
        else
            frames = 0;
        for (int side = 0; side < 2; side++) {
            for (int i = 0; i < numArmies[side]; i++) {
                army& stack = Armies[side][i];
                if (bEffected[side][i] && gCurLoadedSpellIcon)
                    stack.bShowPowEffect = 1;
                if (bShowWince && bEffected[side][i]
                    && stack.currFrameType != cs_wince) {
                    if (stack.numTroops <= 0) {
                        if (stack.stdIcon->GetNumFrames(cs_death) > frames)
                            frames = stack.stdIcon->GetNumFrames(cs_death);
                        stack.play_sample(army::DIE_SAMPLE);
                    } else {
                        if (stack.stdIcon->GetNumFrames(cs_wince) > frames)
                            frames = stack.stdIcon->GetNumFrames(cs_wince);
                        stack.play_sample(army::WINCE_SAMPLE);
                    }
                }
            }
        }
        { for (int side = 0; side < 2; side++) {
            for (int i = 0; i < numArmies[side]; i++) {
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
        } }
        playImmEffect(akSpellEffectTraits[spellEffect].m_immName, 1);
        { for (int frame = 0; frame < frames; frame++) {
            { for (int side = 0; side < 2; side++) {
                for (int i = 0; i < numArmies[side]; i++) {
                    army& stack = Armies[side][i];
                    if (bShowWince && bEffected[side][i]) {
                        int sequence = stack.currFrameType;
                        if (stack.currFrameIndex
                            < stack.stdIcon->GetNumFrames(sequence) - 1) {
                            stack.currFrameIndex++;
                        } else if (sequence == cs_wince) {
                            stack.currFrameType = cs_wait;
                            stack.currFrameIndex = 0;
                        }
                    }
                    if (gCurLoadedSpellIcon
                        && frame + 1 < gCurLoadedSpellIcon->GetNumFrames(0))
                        gCurSpellEffectFrame = frame;
                }
            } }
            DrawFrame(true, false, false, 100, true, true);
        } }
        { for (int side = 0; side < 2; side++) {
            for (int i = 0; i < numArmies[side]; i++)
                Armies[side][i].bShowPowEffect = 0;
        } }
    }

    int anyDied = 0;
    memset(bCreatureVanish, 0, sizeof(bCreatureVanish));
    bSomeCreaturesVanish = 0;
    for (int side = 0; side < 2; side++) {
        for (int i = 0; i < numArmies[side]; i++) {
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

VA(0x005a6c70, 0x405)
DC_ADDRESS(0x155f0c, 0x370)
MAC_ADDRESS(0x197c40, 0x4c4)
void combatManager::MirrorImage(int targetIndex, int level)
{
    if (!ValidHex(targetIndex))
        return;
    army* source = cell[targetIndex].get_army();
    long hex;
    {
        for (int distance = 1; distance < 11; distance++) {
            {
                for (int sourceHexCount = 0; sourceHexCount < 2; sourceHexCount++) {
                    int sourceHexIndex;
                    if (sourceHexCount == 0) {
                        sourceHexIndex = source->gridIndex;
                    } else {
                        if (!source->Is(creatureDoubleWide))
                            continue;
                        sourceHexIndex =
                            source->gridIndex + source->OffsetToFront(-1);
                    }
                    {
                        for (int dirCount = 0; dirCount < COMBAT_DIRECTION_COUNT;
                             dirCount++) {
                            int dir;
                            if (source->facing == 1)
                                dir = dirCount;
                            else
                                dir = 5 - dirCount;
                            if (source->facing == 1 && dir == COMBAT_DIRECTION_EAST &&
                                sourceHexCount == 0 && distance == 1)
                                continue;
                            if (source->facing == 1 && dir == COMBAT_DIRECTION_WEST &&
                                sourceHexCount == 0 && distance == 1)
                                continue;
                            if (source->facing == 1 && dir == COMBAT_DIRECTION_WEST &&
                                sourceHexCount == 1 && distance <= 2)
                                continue;
                            if (source->facing == 0 && dir == COMBAT_DIRECTION_WEST &&
                                sourceHexCount == 0 && distance == 1)
                                continue;
                            if (source->facing == 0 && dir == COMBAT_DIRECTION_EAST &&
                                sourceHexCount == 0 && distance == 1)
                                continue;
                            if (source->facing == 0 && dir == COMBAT_DIRECTION_EAST &&
                                sourceHexCount == 1 && distance <= 2)
                                continue;
                            hex = sourceHexIndex;
                            {
                                for (int hexCount = 0; hexCount < distance;
                                     hexCount++) {
                                    hex = GetAdjacentCellIndexNoArmy(hex, dir);
                                    if (ValidHex(hex) && !InInvisibleColumn(hex) &&
                                        source->CanFit(hex, 0, NULL)) {
                                        AddArmy(currControl, source->armyType,
                                                source->numTroops, hex,
                                                creatureClone, 0);
                                        army* mirror = cell[hex].get_army();
                                        mirror->sMonInfo.attributes |= creatureSummoned;
                                        mirror->iRoundsLeftBeforeVanish =
                                            Heroes[currControl]->GetSpellDurationBonus()
                                            + iSideSpellPower[currControl];
                                        source->iMirrorDestIndex = mirror->index;
                                        mirror->iMirrorSourceIndex = source->index;
                                        long dx = cell[source->gridIndex].refX
                                            - cell[mirror->gridIndex].refX;
                                        long dy = cell[source->gridIndex].refY
                                            - cell[mirror->gridIndex].refY;
                                        ResetLimitCreature();
                                        MarkCreatureEffect(cell[hex].armyGroup,
                                                           cell[hex].armyIndex);
                                        MarkCreatureEffect(cell[targetIndex].armyGroup,
                                                           cell[targetIndex].armyIndex);
                                        ComputeMaxExtent();
                                        {
                                            for (int frame = 0; frame < 16; frame++) {
                                                mirror->xSpecialMod = dx * (16 - frame) / 16;
                                                mirror->ySpecialMod = dy * (16 - frame) / 16;
                                                DrawFrame(true, true, false, 50, true, true);
                                            }
                                        }
                                        mirror->xSpecialMod = 0;
                                        mirror->ySpecialMod = 0;
                                        UpdateGrid(0, 1);
                                        DrawFrame(true, false, false, 0, true, false);
                                        return;
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    NormalDialog((*g_generalText)[GENERAL_TEXT_MIRROR_IMAGE_FAILED],
                 NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    return;
}

// E:\gamedcs\spells.cpp:4705
// Summon Air/Earth/Fire/Water Elemental. The body builds a COMPLETE
// stack on the stack frame - a 0x548-byte `army` with its own
// constructor, InitClean and destructor - purely to ask CanFit where
// the new creature would stand, and then throws it away and lets
// AddArmy build the real one.

// The search is two nested loops with a no-repeat picker: the outer one
// walks columns INWARD from both edges (1,15 then 2,14 ...) picking the
// caster's own side's edge, the inner one draws rows 0..10 without
// repetition and takes the first that fits. The inner `hex != -1` break
// exits both loops, while the picker-exhausted break falls through to the
// column step.

// The traits copy uses the canonical sMonInfo aggregate assignment. DC's
// col/row_picker/hex scopes and lines 4729..4739 support the nested search
// with a found test inside the picker's lifetime; both loops are ordinary
// while(1) loops.

// The message is built on the temporary, not through a named local.
VA(0x005a7080, 0x29A)
DC_ADDRESS(0x15627c, 0x248)
MAC_ADDRESS(0x198104, 0x2d8)  // order-map+arity
void combatManager::SummonElemental(SpellID spell, TCreatureType iMonType,
                                    int iSpellPower, int level)
{
    army summoned;
    summoned.InitClean();
    summoned.sMonInfo = akCreatureTypeTraits[iMonType];
    int leftColumn = 1;
    int rightColumn = 15;
    summoned.group = currControl;
    summoned.index = -1;
    summoned.facing = 1 - currControl;
    int hex = -1;
    while (1) {
        int column = leftColumn;
        if (currControl)
            column = rightColumn;
        {
            TPickANumber picker(0, 10);
            while (1) {
                int pick = picker.Pick();
                const int candidate = GetHexIndex(column, pick);
                if (pick >= 0 && summoned.CanFit(candidate, 0, NULL))
                    hex = candidate;
                if (pick < 0 || hex != -1)
                    break;
            }
            if (hex != -1)
                break;
        }
        leftColumn++;
        rightColumn--;
        if (rightColumn <= 0)
            break;
    }
    SummonedElemental[currControl] = iMonType;
    if (should_lower_door(&summoned, hex)) {
        DrawFrame(true, false, false, 0, true, false);
        LowerDoor();
    }
    int count = akSpellTraits[spell].m_mastery_bonus[level] * iSpellPower;
    if (!IsQuickCombat()) {
        mainWindow->combat_message(
            format_string((*g_generalText)[GENERAL_TEXT_SUMMON_CREATURES_FORMAT],
                          Heroes[currControl]->name, count,
                          GetArmyName(iMonType, count))
                .c_str(),
            true, false);
    }
    AddArmy(currControl, iMonType, count, hex, creatureSummoned, 1);
}

// DC spells.cpp:4815 proves hexcell& with long group/index (side/slot here).
VA(0x005a7320, 0x68)
DC_ADDRESS(0x1565e4, 0xa8)
MAC_ADDRESS(0x1983dc, 0x90)
void combatManager::remove_corpse(hexcell& hex, long group, long index)
{
    int i;
    for (i = 0; i < hex.iBodiesInHex; i++) {
        if (hex.deadArmyGroup[i] == group && hex.deadArmyIndex[i] == index)
            break;
    }
    for (; i < hex.iBodiesInHex; i++) {
        hex.deadArmyGroup[i] = hex.deadArmyGroup[i + 1];
        hex.deadArmyIndex[i] = hex.deadArmyIndex[i + 1];
        hex.deadPartOfDouble[i] = hex.deadPartOfDouble[i + 1];
    }
    hex.deadArmyGroup[i] = -1;
    hex.deadArmyIndex[i] = -1;
    hex.iBodiesInHex--;
}

// Original: combatManager::remove_corpse; spells.cpp:4838
// Inlined in both resurrection paths.
DC_ADDRESS(0x15668c, 0x6a)
MAC_ADDRESS(0x19846c, 0x80)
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
void combatManager::demonic_resurrection(const army* caster, army* target)
{
    SAMPLE2 sound;
    if (!IsQuickCombat())
        sound = LoadPlaySample(
            DATA_COMPGEN(0x00660af4, resurrectSampleName, "Resurect.wav"));

    remove_corpse(target);

    long raised = caster->get_resurrection_size(target);
    long origPosition = target->origPos;
    army* demons = AddArmy(caster->get_controlling_side(),
                           eCreatureDemon, raised,
                           target->gridIndex, 0, 1);
    demons->origPos = origPosition;
    ResetLimitCreature();
    if (!IsQuickCombat()) {
        UpdateGrid(0, 1);
        DrawFrame(true, false, false, 0, true, false);
        if (raised != 1)
            sprintf(gText, g_generalText->GetText(GENERAL_TEXT_UNDEAD_RISE_MANY_FORMAT), raised,
                    demons->GetName(raised));
        else
            sprintf(gText, g_generalText->GetText(GENERAL_TEXT_UNDEAD_RISE_ONE_FORMAT), raised,
                    demons->GetName(raised));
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

// Dreamcast attributes the name lookup to army::GetName. Original DC
// ?Resurrect@combatManager@@QAAXPAVarmy@@J_N@Z proves bool temporary.
VA(0x005a7560, 0x32F)
DC_ADDRESS(0x156840, 0x228)
MAC_ADDRESS(0x1986ec, 0x3b4)  // order-map+arity
void combatManager::Resurrect(army* target_army, long hit_points_resurrected,
                              bool temporary)
{
    long hex = target_army->gridIndex;
    long oldCount = target_army->numTroops;
    long total = hit_points_resurrected
                 + (oldCount == 0 ? 0 : target_army->get_total_hit_points(false));
    target_army->numTroops =
        (target_army->sMonInfo.hitPoints + total - 1) / target_army->sMonInfo.hitPoints;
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
            sprintf(gText, g_generalText->GetText(GENERAL_TEXT_UNDEAD_RISE_MANY_FORMAT),
                    target_army->numTroops - oldCount,
                    target_army->GetName(target_army->numTroops - oldCount));
        else
            sprintf(gText, g_generalText->GetText(GENERAL_TEXT_UNDEAD_RISE_ONE_FORMAT),
                    target_army->numTroops - oldCount,
                    target_army->GetName(target_army->numTroops - oldCount));
        mainWindow->combat_message(gText, true, false);

        int effect = akSpellTraits[eSpellResurrection].m_effect;
        LoadSpellEffect(effect);
        long powFrames = gCurLoadedSpellIcon ? gCurLoadedSpellIcon->GetNumFrames(0) : 0;
        long deathFrames =
            target_army->stdIcon->GetNumFrames(cs_death);
        long frames = max(powFrames, deathFrames);
        target_army->bShowPowEffect = 1;
        playImmEffect(akSpellEffectTraits[effect].m_immName, 1);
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

    target_army->sMonInfo.attributes &= ~creatureImmobilized;
    target_army->bShowPowEffect = 0;
    DrawFrame(true, false, false, 0, true, false);
}

// E:\gamedcs\spells.cpp:4984
// Dreamcast's helper boundary and nine-statement body are preserved here;
// inlined into CastSpell. The original DC public encodes W4SpellID and
// W4TSkillMastery.
DC_ADDRESS(0x156a68, 0x84)
MAC_ADDRESS(0x198aa0, 0xd8)
inline void combatManager::Resurrect(ESpellId spell, int targetHex,
                                     int power, TSkillMastery mastery,
                                     const hero* castingHero)
{
    army* targetArmy =
        find_resurrection_target(spell, currControl, targetHex, false);
    if (targetArmy) {
        long hitPointsResurrected =
            akSpellTraits[spell].m_mastery_bonus[mastery]
            + akSpellTraits[spell].m_power_factor * power;
        hitPointsResurrected += castingHero->GetHeroSpellBonus(
            spell, targetArmy->sMonInfo.level, hitPointsResurrected);
        bool temporary =
            spell == eSpellResurrection && mastery < eMasteryAdvanced;
        Resurrect(targetArmy, hitPointsResurrected, temporary);
    }
}

// E:\gamedcs\spells.cpp:5041
// Dreamcast emits this inline helper separately and CastSpell calls it at
// line 1713; Complete inlines it. The unused spellId parameter is kept
// because CodeView and the decorated Dreamcast signature both prove it.
// Retail loads the singular/plural noun in two branch arms (cast_spell
// +0x2178), so the ternary selects between two GetText calls.
DC_ADDRESS(0x156aec, 0xa8)
MAC_ADDRESS(0x198b78, 0x144)
inline void combatManager::ShowSpellCastFailure(army* targetArmy, int spellId)
{
    if (!IsQuickCombat()) {
        SAMPLE2 sample = LoadPlaySample(DATA_COMPGEN(
            0x00688440, magicResistanceSampleName, "MagicRes.wav"));
        sprintf(gText, g_generalText->GetText(GENERAL_TEXT_MAGIC_RESISTANCE_FORMAT),
                targetArmy->GetName(),
                targetArmy->numTroops == 1 ? g_generalText->GetText(145)
                                             : g_generalText->GetText(144));
        mainWindow->combat_message(gText, true, false);
        SpellEffect(eSpellEffectMagicResistance, targetArmy, 100, false);
        WaitEndSample(sample, -1);
    }
}

VA(0x005a7890, 0x4D)
DC_ADDRESS(0x156b94, 0x9c)
MAC_ADDRESS(0x198cbc, 0x5c)
long combatManager::ComputeSpellDamage(SpellID spell, long spellPower, long mastery,
                                       hero* castingHero, hero* targetHero,
                                       const army* target, unsigned char printResult) const
{
    long damage = akSpellTraits[spell].m_mastery_bonus[mastery]
        + akSpellTraits[spell].m_power_factor * spellPower;
    return ModifySpellDamage(damage, spell, castingHero, targetHero, target,
                             printResult);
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
long combatManager::ModifySpellDamage(long baseDamage, SpellID spellType,
                                      const hero* castingHero,
                                      const hero* affectedHero,
                                      const army* targetArmy,
                                      unsigned char printResult) const
{
    long damage = baseDamage;
    if (castingHero)
        damage = const_cast<hero*>(castingHero)->modify_spell_damage(
            spellType, baseDamage, targetArmy);
    if (targetArmy) {
        // Native ModifySpellDamage keeps its int spell formal; the creature
        // modifier independently takes the SpellID enum.
        damage = ::modify_spell_damage(
            damage, static_cast<ESpellId>(spellType) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */,
                                     targetArmy->armyType);
        damage = ModifySpellDamageForSpells(damage, spellType, targetArmy);
        if (printResult && damage != baseDamage
            && !IsQuickCombat()) {
            std::string message;
            long delta = damage - baseDamage;
            if (delta < 0) {
                if (targetArmy->numTroops == 1)
                    message = format_string(
                        (*g_generalText)[GENERAL_TEXT_COMBAT_SPELL_DAMAGE_LOWERED_ONE_FORMAT],
                        targetArmy->GetName(),
                        -delta);
                else
                    message = format_string(
                        (*g_generalText)[GENERAL_TEXT_COMBAT_SPELL_DAMAGE_LOWERED_MANY_FORMAT],
                        targetArmy->GetName(),
                        -delta);
            } else {
                if (targetArmy->numTroops == 1)
                    message = format_string(
                        (*g_generalText)[GENERAL_TEXT_COMBAT_SPELL_DAMAGE_RAISED_ONE_FORMAT],
                        targetArmy->GetName(),
                        delta);
                else
                    message = format_string(
                        (*g_generalText)[GENERAL_TEXT_COMBAT_SPELL_DAMAGE_RAISED_MANY_FORMAT],
                        targetArmy->GetName(),
                        delta);
            }
            mainWindow->combat_message(message.c_str(), true, false);
        }
    }
    return damage;
}

VA(0x005a7bb0, 0xC5)
DC_ADDRESS(0x156dc4, 0xfe)
MAC_ADDRESS(0x199074, 0x15c)
long combatManager::ModifySpellDamageForSpells(long damage, SpellID spell,
                                               const army* target) const
{
    if (!target)
        return damage;
    if ((akSpellTraits[spell].m_schoolBits & eSchoolEarth)
        && target->get_spell_time(eSpellProtectionFromEarth))
        return static_cast<long>(static_cast<float>(damage)
                                 * target->protectionFromEarthFactor);
    if ((akSpellTraits[spell].m_schoolBits & eSchoolAir)
        && target->get_spell_time(eSpellProtectionFromAir))
        return static_cast<long>(static_cast<float>(damage)
                                 * target->protectionFromAirFactor);
    if ((akSpellTraits[spell].m_schoolBits & eSchoolFire)
        && target->get_spell_time(eSpellProtectionFromFire))
        return static_cast<long>(static_cast<float>(damage)
                                 * target->protectionFromFireFactor);
    if ((akSpellTraits[spell].m_schoolBits & eSchoolWater)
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

// THEN the wall sections are drawn by lot. `counts[i]` accumulates how
// many levels each of wallTargets' eight segments takes; each round
// censuses the segments that still have more strength than they have
// already been dealt, rolls Random(1, that), and walks the table again
// to the roll-th STANDING segment. The two walks disagree - the census
// tests `strength > counts[i]` and the picker tests `strength != 0` -
// and that is retail's, not a transcription slip.

// LAST the SGEXPL explosion plays over every segment that drew a level,
// and DamageWall is called from inside frame 5 of that animation, one
// call per segment. When there is nothing to draw, or the combat is
// quick, the same eight DamageWall calls happen in one sweep instead.

// Each frame rectangle is built straight in m_extent; DC 5271..5293
// records no bounds local either.
VA(0x005a7c80, 0x408)
DC_ADDRESS(0x156ec4, 0x490)
MAC_ADDRESS(0x1991d0, 0x688)  // order-map+arity
void combatManager::Earthquake(int level)
{
    // DC records damage[8] at procedure scope; initialization follows the shake.
    int counts[kNumWallTargets];
    if (!IsQuickCombat()) {
        gpMouseManager->HidePointer();
        SaveScreenPostGrid->Grab(gpWindowManager->screenBitmap, 0, 0);
        const int shakeDelay = static_cast<int>(
            combatManager::CombatSpeedMod[gConfig.iCombatSpeed] * 15.0f);
        for (int pass = 0; pass < 3; ++pass) {
            for (int step = 0; step < 15; step++) {
                unsigned long shakeTil = GameTime::Get() + shakeDelay;
                PollSound();
                SaveScreenPostGrid->Draw(0, 0, SaveScreenPostGrid->GetWidth(), SaveScreenPostGrid->GetHeight(),
                                 gpWindowManager->screenBitmap,
                                 g_earthquakeShakeOffsets[step][0],
                                 g_earthquakeShakeOffsets[step][1], false);
                UpdateCombatArea();
                GameTime::DelayTil(shakeTil);
            }
        }
        bBackgroundDrawn = 0;
        DrawFrame(true, false, false, 0, true, false);
    }

    int remaining = akSpellTraits[eSpellEarthquake].m_mastery_bonus[level];
    int drawn = 0;
    memset(counts, 0, sizeof counts);
    while (remaining-- > 0) {
        int candidates = 0;
        for (int i = 0; i < kNumWallTargets; i++) {
            if (get_wall_strength(static_cast<TWallTargetId>(i)) > counts[i])
                candidates++;
        }
        if (candidates == 0)
            break;
        // DC calls Random here.
        int roll = Random(1, candidates);
        int chosen;
        for (chosen = 0; chosen < kNumWallTargets; chosen++) {
            if (get_wall_strength(static_cast<TWallTargetId>(chosen)) != 0) {
                roll--;
                if (roll == 0)
                    break;
            }
        }
        if (counts[chosen] == 0)
            drawn++;
        counts[chosen]++;
    }

    if (drawn != 0
        && !IsQuickCombat()) {
        const int frameDelay = static_cast<int>(
            combatManager::CombatSpeedMod[gConfig.iCombatSpeed] * 15.0f);
        CSprite* blast = ResourceManager::GetSprite("SGEXPL.DEF");
        launch_sample("WallHit.82m", -1, 3);
        for (int frame = 0; frame < blast->GetNumFrames(0); frame++) {
            unsigned long frameTil = GameTime::Get() + frameDelay;
            DrawFrame(false, false, true, 0, false, false);
            for (int i = 0; i < kNumWallTargets; i++) {
                if (counts[i] == 0)
                    continue;
                long x = wallTargets[i].m_hitX;
                long y = wallTargets[i].m_hitY;
                Extent = SLimitData(
                    x - blast->GetWidth() / 2,
                    y - blast->GetHeight() / 2,
                    x - blast->GetWidth() / 2 + blast->GetWidth() - 1,
                    y - blast->GetHeight() / 2 + blast->GetHeight() - 1);
                Extent.Clip(combatManager::CombatAreaLimits);
                if (frame == g_earthquakeImpactFrame) {
                    DamageWall(H3_ENUM_DECODE(TWallTargetId, i), counts[i]);
                }
                blast->Draw(0, frame, 0, 0,
                            Extent.Width(), Extent.Height(),
                            gpWindowManager->screenBitmap,
                            x - blast->GetWidth() / 2, y - blast->GetHeight() / 2,
                            false, true);
                // DC spells.cpp:5292/5293 passes the extent by value through
                // the global combat manager.
                if (!gpCombatManager->ScrollTo(Extent, true, true, true))
                    gpCombatManager->UpdateCombatArea(Extent);
            }
            GameTime::DelayTil(frameTil);
        }
        ResourceManager::Dispose(blast);
        DrawFrame(true, false, false, 0, true, false);
    } else {
        for (int i = 0; i < kNumWallTargets; i++) {
            DamageWall(H3_ENUM_DECODE(TWallTargetId, i), counts[i]);
        }
    }
    gpMouseManager->ShowPointer(false);
}

VA(0x005a8090, 0x5A4)
DC_ADDRESS(0x157354, 0x4d2)
MAC_ADDRESS(0x199858, 0x5a0)
float combatManager::SpellCastWorkChance(SpellID spell, long side,
                                         const army* target,
                                         bool redirected,
                                         bool firstTarget,
                                         long creatureSpell) const
{
    const hero* const castingHero = Heroes[side];
    hero* targetHero = target->get_controller();
    TCreatureType creature = target->armyType;
    const TSpellTraits* traits = &akSpellTraits[spell];

    if (m_magicTerrain == MAGIC_TERRAIN_CURSED_GROUND && traits->m_level > 1)
        return 0.0f;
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
        int mastery = castingHero->get_spell_level(eSpellDispel, m_magicTerrain);
        if (mastery < eMasteryAdvanced && target->get_owning_side() != side)
            return 0.0f;
        if (mastery < eMasteryExpert) {
            for (int i = 10; i < kNumSpellsAndCreatureEffects; i++) {
                if (target->get_spell_time(i))
                    return 1.0f;
            }
            return 0.0f;
        }
        return 1.0f;
    }
    if (spell == eSpellDispelHelpful) {
        if (targetHero
            && targetHero->IsWieldingArtifact(eArtifactSphereOfPermanence))
            return 0.0f;
        for (int i = 10; i < kNumSpellsAndCreatureEffects; i++) {
            if (target->get_spell_time(i) && akSpellTraits[i].m_karma > 0)
                return 1.0f;
        }
        return 0.0f;
    }
    if (target->get_spell_time(eSpellAntiMagic)
        && traits->m_level < target->antiMagicSpellLevel
        && !(traits->m_flags & SPELL_FLAG_CREATURE_EFFECT))
        return 0.0f;
    if (target->Is(creatureImmobilized) && spell != eSpellResurrection
        && spell != eSpellAnimateDead && spell != eSpellSacrifice)
        return 0.0f;
    if (target->bAllUnitsKilled)
        return 0.0f;
    if (spell == eSpellSacrifice && !firstTarget
        && target->get_controlling_side() != side)
        return 0.0f;
    int benefit = traits->m_karma;
    if (!redirected) {
        if (benefit < 0 && target->get_owning_side() == side
            && spell != eSpellBerserk)
            return 0.0f;
        if (benefit > 0 && target->get_owning_side() != side)
            return 0.0f;
    }

    switch (spell) {
    case eSpellHypnotize: {
        int mastery = castingHero->get_spell_level(eSpellHypnotize,
                                                    m_magicTerrain);
        int value = iSideSpellPower[side]
                * akSpellTraits[eSpellHypnotize].m_power_factor
            + akSpellTraits[eSpellHypnotize].m_mastery_bonus[mastery];
        value += castingHero->GetHeroSpellBonus(eSpellHypnotize,
                                                 target->sMonInfo.level, value);
        if (target->get_spell_time(eSpellMagicMirror)
            || target->sMonInfo.hitPoints * target->numTroops > value)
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
        if (target->sMonInfo.level + 1
            > akSpellTraits[eSpellClone].m_mastery_bonus[
                  castingHero->get_spell_level(eSpellClone, m_magicTerrain)])
            return 0.0f;
        break;
    case eSpellResurrection:
    case eSpellAnimateDead: {
        int value;
        if (creatureSpell == 1) {
            const army* caster = get_current_army();
            if (caster->armyType == eCreatureArchangel)
                value = caster->numTroops * 100;
            else
                value = caster->numTroops * 50;
        } else {
            int mastery = castingHero->get_spell_level(spell, m_magicTerrain);
            value = iSideSpellPower[side] * akSpellTraits[spell].m_power_factor
                + akSpellTraits[spell].m_mastery_bonus[mastery];
            value += castingHero->GetHeroSpellBonus(spell,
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
        if (firstTarget) {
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
        static_cast<ESpellId>(spell) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */,
            creature, castingHero,
                                     targetHero)
            * 0.8f;
    return get_spell_work_chance(
        static_cast<ESpellId>(spell) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */,
        creature, castingHero, targetHero);
}

VA(0x005a8640, 0x49)
DC_ADDRESS(0x157828, 0x8c)
MAC_ADDRESS(0x199df8, 0x60)
bool combatManager::SpellCastWorks(SpellID spell, long side,
                                   const army* target,
                                   bool redirected,
                                   long creatureSpell) const
{
    return SRandom(1, 100)
        <= static_cast<long>(SpellCastWorkChance(
               spell, side, target, redirected, true, creatureSpell)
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
void combatManager::SpellTargetMessage(SpellID spellId, int targetIndex,
                                       bool first_target)
{
    if (IsQuickCombat())
        return;

    hexcell* tcell = &cell[targetIndex];
    army* target;
    switch (spellId) {
    case eSpellSacrifice:
        if (first_target) {
            target = find_resurrection_target(currControl, targetIndex, 0);
            sprintf(gText, (*g_generalText)[GENERAL_TEXT_COMBAT_RESURRECT_TARGET_FORMAT],
                    target->GetName());
        } else {
            target = tcell->get_army();
            sprintf(gText, (*g_generalText)[GENERAL_TEXT_COMBAT_SACRIFICE_TARGET_FORMAT],
                    target->GetName());
        }
        mainWindow->combat_message(gText, false, false);
        return;
    case eSpellTeleport:
        // The destination half of the two-click teleport: once a source
        // stack is latched the rollover stops naming stacks and prints
        // the fixed "pick a destination" row instead.
        if (g_teleportSourcePicked) {
            mainWindow->combat_message((*g_generalText)[GENERAL_TEXT_TELEPORT_HERE], false, false);
            return;
        }
        target = tcell->get_army();
        break;
    case eSpellRemoveObstacle:
        strcpy(gText, (*g_generalText)[GENERAL_TEXT_COMBAT_REMOVE_OBSTACLE_TARGET]);
        mainWindow->combat_message(gText, false, false);
        return;
    case eSpellResurrection:
        target = find_resurrection_target(currControl, targetIndex, 0);
        break;
    case eSpellAnimateDead:
        target = find_animate_dead_target(currControl, targetIndex);
        break;
    case eSpellForceField:
    case eSpellFireWall:
    case eSpellFrostRing:
    case eSpellFireball:
    case eSpellInferno:
    case eSpellMeteorShower:
        target = NULL;
        break;
    default:
        target = tcell->get_army();
        break;
    }

    if (target)
        sprintf(gText, (*g_generalText)[GENERAL_TEXT_CAST_SPELL_ON_TARGET_FORMAT], akSpellTraits[spellId].m_name,
                target->GetName());
    else
        sprintf(gText, (*g_generalText)[GENERAL_TEXT_CAST_SPELL_FORMAT], akSpellTraits[spellId].m_name);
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

// ITS `default:` IS A RETAIL BUG, TRANSCRIBED. When the artifact arm is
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
void combatManager::ShowSpellMessage(int bIsMonsterSpell, SpellID spellId,
                                     army* targetArmy)
{
    if (IsQuickCombat())
        return;

    const char* targetName;
    if (targetArmy)
        targetName = targetArmy->GetName();
    else
        targetName = NULL;
    const char* spellName = akSpellTraits[spellId].m_name;
    std::string message;
    switch (bIsMonsterSpell) {
    case SPELL_CASTER_CREATURE:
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
                message = format_string(g_generalText->GetText(GENERAL_TEXT_AGE_ONE_FORMAT),
                                        targetName, lost);
            else
                message = format_string(g_generalText->GetText(GENERAL_TEXT_AGE_MANY_FORMAT),
                                        targetName, lost);
            break;
        }
        case eSpellDisease:
            if (targetArmy->numTroops == 1)
                message = format_string(g_generalText->GetText(GENERAL_TEXT_DISEASE_ONE_FORMAT), targetName);
            else
                message = format_string(g_generalText->GetText(GENERAL_TEXT_DISEASE_MANY_FORMAT), targetName);
            break;
        case eSpellDispelHelpful:
            message = format_string(g_generalText->GetText(GENERAL_TEXT_DISPEL_BENEFICIAL_SPELLS_FORMAT), targetName);
            break;
        case eSpellBlind:
            message = format_string(g_generalText->GetText(GENERAL_TEXT_BLIND_FORMAT), targetName);
            break;
        case eSpellCurse:
            message = format_string(g_generalText->GetText(GENERAL_TEXT_MISFORTUNE_FORMAT), targetName);
            break;
        case eSpellStone:
            if (targetArmy->numTroops == 1)
                message = format_string(g_generalText->GetText(GENERAL_TEXT_PETRIFY_ONE_FORMAT), targetName);
            else
                message = format_string(g_generalText->GetText(GENERAL_TEXT_PETRIFY_MANY_FORMAT), targetName);
            break;
        case eSpellBind:
            message = format_string(g_generalText->GetText(GENERAL_TEXT_BIND_FORMAT), targetName);
            break;
        case eSpellPoison:
            if (targetArmy->numTroops == 1)
                message = format_string(g_generalText->GetText(GENERAL_TEXT_POISON_ONE_FORMAT), targetName);
            else
                message = format_string(g_generalText->GetText(GENERAL_TEXT_POISON_MANY_FORMAT), targetName);
            break;
        case eSpellParalyze:
            if (targetArmy->numTroops == 1)
                message = format_string(g_generalText->GetText(GENERAL_TEXT_PARALYZE_ONE_FORMAT), targetName);
            else
                message = format_string(g_generalText->GetText(GENERAL_TEXT_PARALYZE_MANY_FORMAT), targetName);
            break;
        default: {
            // Every OTHER creature ability names its own caster - the
            // stack whose turn it is - and then appends the target
            // clause only if there is a target to name.
            const army* caster = get_current_army();
            const char* casterName = caster->GetName();
            if (caster->numTroops == 1)
                message = format_string(g_generalText->GetText(GENERAL_TEXT_CREATURE_CASTS_SPELL_ONE_FORMAT),
                                        casterName, spellName);
            else
                message = format_string(g_generalText->GetText(GENERAL_TEXT_CREATURE_CASTS_SPELL_MANY_FORMAT),
                                        casterName, spellName);
            if (targetName)
                message += format_string(g_generalText->GetText(GENERAL_TEXT_SPELL_TARGET_SUFFIX_FORMAT),
                                         targetName);
            break;
        }
        }
        break;
    case SPELL_CASTER_ARTIFACT: {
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
        message = format_string(g_generalText->GetText(GENERAL_TEXT_HERO_CASTS_SPELL_FORMAT),
                                akArtifactTraits[artifact].m_name, spellName);
        break;
    }
    default:
        if (targetName)
            message = format_string(g_generalText->GetText(GENERAL_TEXT_HERO_CASTS_SPELL_ON_TARGET_FORMAT),
                                    Heroes[currControl]->name, spellName,
                                    targetName);
        else
            message = format_string(g_generalText->GetText(GENERAL_TEXT_HERO_CASTS_SPELL_FORMAT),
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
bool combatManager::AbleToSummonElemental(SpellID spell, long side)
{
    if (numArmies[side] >= 20)
        return false;
    if (SummonedElemental[side] == -1)
        return true;
    return get_elemental_type(spell) == SummonedElemental[side];
}

// DC line 5934 calls the canonical GridY and RowIsOdd header helpers. One
// result variable, defaulted before the row test.
// E:\gamedcs\spells.cpp:5928
DC_ADDRESS(0x158108, 0x78)
MAC_ADDRESS(0x19ab30, 0x60)
int combatManager::GetSpellWallHex(int base_index, int row_offset, int side)
{
    int hex = base_index;
    if (row_offset == 1) {
        hex = base_index - COMBAT_GRID_ROW_STRIDE;
        if (RowIsOdd(GridY(base_index))) {
            if (side == 1)
                --hex;
        } else if (side == 0) {
            ++hex;
        }
    } else if (row_offset == SPELL_WALL_SECOND_ROW) {
        hex = base_index - 2 * COMBAT_GRID_ROW_STRIDE;
    }
    return hex;
}

// COMDAT pairing: _Tree<int, int, set>::insert.
VA_COMPGEN(0x005a9450, 0x115, TREE_INSERT, int_set)

VA_COMPGEN(0x005a9570, 0x2F9, TREE_NODE_INSERT, int_set)

VA_COMPGEN(0x005a9870, 0xB3, TREE_CONST_ITERATOR_DEC, int_set)
