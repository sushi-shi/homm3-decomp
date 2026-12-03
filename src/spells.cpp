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

static int handleSacrificeBeneficiary(message& msg);
static int handleCastSacrifice(message& msg);
static int handleCastSpell(message& msg);
static int handleCastWallSpell(message& msg);
static int handleCastTeleport(message& msg);
static int handleGetTeleportDestination(message& msg);
static void markAreaHighlights(SpellID spell, TSkillMastery mastery, long hex);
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
DATA(0x00641e08) const TSpellEffectTraits g_spellEffectTraits[kNumSpellEffects] = {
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
int combatManager::viewSpells() const
{
    int i;

    if (!Heroes[m_currentSide])
        return -1;

    if (m_spellsCast[m_currentSide] && !DebugNoSpellLimit)
        return -1;

    if (OnAntiMagicGarrison) {
        normalDialog(g_generalText->GetText(GENERAL_TEXT_GARRISON_ADVENTURE_SPELL),
                     NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1,
                     0, -1, 0);
        return -1;
    }

    for (i = 0; i < 2; ++i) {
        if (Heroes[i]
            && Heroes[i]->isWieldingArtifact(eArtifactOrbOfInhibition)) {
            normalDialog(
                formatString(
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
        TSpellbookWindow spellbook(*Heroes[m_currentSide],
                                   ArmyGroups[1 - m_currentSide],
                                   TSpellbookWindow::eContextCombat,
                                   m_magicTerrain);
        spellbook.doModal(false);
    }

    if (gpWindowManager->dialogReturn == DIALOG_RETURN_CANCEL)
        return -1;

    int level = akSpellTraits[gpWindowManager->dialogReturn].m_level;
    if (level > 1 && m_magicTerrain == COMBAT_SPELL_RESTRICTION_NO_CREATURE_SPELLS) {
        normalDialog(g_generalText->GetText(GENERAL_TEXT_CURSED_GROUND_HIGH_LEVEL_SPELL),
                     NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1,
                     0, -1, 0);
        return -1;
    }

    if (level > 2) {
        for (i = 0; i < 2; ++i) {
            if (Heroes[i]
                && Heroes[i]->isWieldingArtifact(eArtifactRecantersCloak)) {
                std::string message = formatString(
                    g_generalText->GetText(GENERAL_TEXT_ARTIFACT_BLOCKS_HIGH_LEVEL_SPELLS_FORMAT),
                    akArtifactTraits[eArtifactRecantersCloak].m_name,
                    Heroes[m_currentSide]->name);
                normalDialog(message.c_str(),
                             NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                return -1;
            }
        }
    }

    return gpWindowManager->dialogReturn;
}

// Retail reaches GetGridIndex through the global gpCombatManager at both
// of initiateSpell's mouse-pick sites (`mov ecx,[0x6993d0]` at 0x59ee4f
// and 0x59eff6) rather than through `this`.
// Mac retains this no-argument helper at code 0:18f764, directly before
// initiateSpell, and calls it in the single-army and area-spell paths.
// Windows expands the same mouse-coordinate and target-update sequence.
MAC_ADDRESS(0x18f764, 0x48)
static int updateSpellTargetFromMouse()
{
    int x;
    int y;
    gpMouseManager->mouseCoords(x, y);
    return updateSpellTarget(gpCombatManager->getGridIndex(x, y));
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
// copy as retail does. The shared `m_nextAction = AI_ORDER_CAST_SPELL;
// m_nextActionExtra = spellToCast` tail stays at the Quicksand arm: the
// elemental arm is DC 484..494's if/else (489 is the `else` jump), which
// keeps its own copy out of the cross-jump.
// DC 201..212 and 217..228 records explicit dialog/action if/else scope
// pairs for Land Mine and Earthquake. Complete Mac 0x18f8dc..0x18f9a4 keeps
// both action alternatives.
VA(0x0059ec50, 0xAA8)
DC_ADDRESS(0x14ecbc, 0x85e)
MAC_ADDRESS(0x18f7ac, 0x9b8)  // retail+dc-shape
// Original ?InitiateSpell@combatManager@@QAAXW4SpellID@@@Z proves
// the canonical spell enum; Complete adds the integer creature selector.
// Focused VC6 enum restoration preserves all 2784 emitted section bytes.
// The finder still expands here while retail and Mac retain it; the enum
// fact fixes the interface without resolving that ordinary-helper boundary.
void combatManager::initiateSpell(ESpellId spellToCast, int creatureSpell)
{
    if (m_spellsCast[m_currentSide] && !DebugNoSpellLimit)
        return;
    if (spellToCast == -1)
        return;

    m_nextAction = 0;
    m_nextActionExtra = -1;
    m_nextActionGridIndex = -1;
    m_nextActionGridIndex2 = -1;

    TSkillMastery mastery = Heroes[m_currentSide]->getSpellLevel(spellToCast,
                                                        m_magicTerrain);
    switch (spellToCast) {
    case SPELL_QUICKSAND:
        m_nextAction = AI_ORDER_CAST_SPELL;
        m_nextActionExtra = spellToCast;
        break;

    case SPELL_LAND_MINE:
        if (OnNativeTerrain[1 - m_currentSide]) {
            normalDialog(g_generalText->GetText(GENERAL_TEXT_SPELL_NO_VALID_TARGET),
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0,
                         -1, 0, -1, 0, -1, 0);
        } else {
            m_nextAction = AI_ORDER_CAST_SPELL;
            m_nextActionExtra = spellToCast;
        }
        break;

    case SPELL_EARTHQUAKE:
        if (fortificationLevel <= 0) {
            normalDialog(g_generalText->GetText(GENERAL_TEXT_EARTHQUAKE_NO_WALLS),
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0,
                         -1, 0, -1, 0, -1, 0);
        } else {
            m_nextAction = AI_ORDER_CAST_SPELL;
            m_nextActionExtra = spellToCast;
        }
        break;

    case SPELL_MAGIC_ARROW:
    case SPELL_ICE_BOLT:
    case SPELL_LIGHTNING_BOLT:
    case SPELL_IMPLOSION:
    case SPELL_CHAIN_LIGHTNING:
    case SPELL_DEATH_RIPPLE:
    case SPELL_DESTROY_UNDEAD:
    case SPELL_ARMAGEDDON:
    case SPELL_SHIELD:
    case SPELL_AIR_SHIELD:
    case SPELL_FIRE_SHIELD:
    case SPELL_PROTECTION_FROM_AIR:
    case SPELL_PROTECTION_FROM_FIRE:
    case SPELL_PROTECTION_FROM_WATER:
    case SPELL_PROTECTION_FROM_EARTH:
    case SPELL_ANTI_MAGIC:
    case SPELL_DISPEL:
    case SPELL_MAGIC_MIRROR:
    case SPELL_CURE:
    case SPELL_RESURRECTION:
    case SPELL_ANIMATE_DEAD:
    case SPELL_BLESS:
    case SPELL_CURSE:
    case SPELL_BLOODLUST:
    case SPELL_PRECISION:
    case SPELL_WEAKNESS:
    case SPELL_STONE_SKIN:
    case SPELL_DISRUPTING_RAY:
    case SPELL_PRAYER:
    case SPELL_MIRTH:
    case SPELL_SORROW:
    case SPELL_FORTUNE:
    case SPELL_MISFORTUNE:
    case SPELL_HASTE:
    case SPELL_SLOW:
    case SPELL_SLAYER:
    case SPELL_FRENZY:
    case SPELL_TITANS_LIGHTNING_BOLT:
    case SPELL_COUNTERSTRIKE:
    case SPELL_HYPNOTIZE:
    case SPELL_FORGETFULNESS:
    case SPELL_BLIND: {
        if (!hasValidSpellTarget(spellToCast, mastery, m_currentSide, true, 0)) {
            normalDialog(g_generalText->GetText(GENERAL_TEXT_SPELL_NO_VALID_TARGET),
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0,
                         -1, 0, -1, 0, -1, 0);
            break;
        }

        m_nextAction = creatureSpell == 1 ? AI_ORDER_CREATURE_SPELL
                                      : AI_ORDER_CAST_SPELL;
        m_nextActionExtra = spellToCast;
        if (spellTargetsASingleArmy(spellToCast, mastery)) {
            updateSpellTargetFromMouse();
            gpWindowManager->doDialog(NULL, handleCastSpell, 0);
            if (!m_nextAction)
                break;

            army* target = findSpellTarget(spellToCast, m_currentSide,
                                             m_nextActionGridIndex, true, 0);
            if (target && spellToCast != SPELL_DISPEL
                    && target->getOwningSide() != m_currentSide
                    && !target->is(creatureImmobilized)) {
                int mirrorChance = target->getMagicMirrorChance();
                if (mirrorChance >= random(1, 100)) {
                    TPickANumber picker(0, numArmies[m_currentSide] - 1);
                    int picked;
                    // Both retail builds test creature type (+0x34), not hex (+0x38).
                    do {
                        picked = picker.pick();
                    } while (picked >= 0
                             && (Armies[m_currentSide][picked].is(creatureImmobilized)
                                 || Armies[m_currentSide][picked].armyType
                                        == eCreatureArrowTower));
                    m_nextActionGridIndex2 = Armies[m_currentSide][picked].gridIndex;
                }
            }
        }
        break;
    }

    case SPELL_FROST_RING:
    case SPELL_FIREBALL:
    case SPELL_INFERNO:
    case SPELL_METEOR_SHOWER:
    case SPELL_BERSERK: {
        int shadeLevel = gConfig.m_combatShadeLevel;
        m_nextAction = creatureSpell == 1 ? AI_ORDER_CREATURE_SPELL
                                      : AI_ORDER_CAST_SPELL;
        m_nextActionExtra = spellToCast;
        if (shadeLevel && gConfig.m_showCombatMouseHex)
            setCombatGrid(gConfig.m_showCombatGrid, 1, 0, true);
        updateSpellTargetFromMouse();
        gpWindowManager->doDialog(NULL, handleCastSpell, 0);
        if (shadeLevel && gConfig.m_showCombatMouseHex)
            setCombatGrid(gConfig.m_showCombatGrid, 1, 1,
                          m_nextAction == 0);
        break;
    }

    case SPELL_FORCE_FIELD:
    case SPELL_FIRE_WALL: {
        int shadeLevel = gConfig.m_combatShadeLevel;
        m_nextAction = AI_ORDER_CAST_SPELL;
        m_nextActionExtra = spellToCast;
        if (shadeLevel && gConfig.m_showCombatMouseHex)
            setCombatGrid(gConfig.m_showCombatGrid, 1, 0, true);
        gpWindowManager->doDialog(NULL, handleCastWallSpell, 0);
        if (shadeLevel && gConfig.m_showCombatMouseHex)
            setCombatGrid(gConfig.m_showCombatGrid, 1, 1,
                          m_nextAction == 0);
        break;
    }

    case SPELL_TELEPORT:
        g_teleportSourcePicked = 0;
        if (!hasValidSpellTarget(spellToCast, mastery, m_currentSide, true, 0)) {
            normalDialog(g_generalText->GetText(GENERAL_TEXT_SPELL_NO_VALID_TARGET),
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0,
                         -1, 0, -1, 0, -1, 0);
            return;
        }
        m_nextAction = AI_ORDER_CAST_SPELL;
        m_nextActionExtra = spellToCast;
        gpWindowManager->doDialog(NULL, handleCastTeleport, 0);
        if (!m_nextAction)
            break;
        g_teleportSourcePicked = 1;
        gpWindowManager->doDialog(NULL, handleGetTeleportDestination, 0);
        break;

    case SPELL_SACRIFICE:
        if (!hasValidSpellTarget(spellToCast, mastery, m_currentSide, true, 0)) {
            normalDialog(g_generalText->GetText(GENERAL_TEXT_SPELL_NO_VALID_TARGET),
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0,
                         -1, 0, -1, 0, -1, 0);
            return;
        }
        if (!hasValidSpellTarget(spellToCast, mastery, m_currentSide, false, 0)) {
            normalDialog(g_generalText->GetText(GENERAL_TEXT_SPELL_NO_VALID_TARGET),
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0,
                         -1, 0, -1, 0, -1, 0);
            return;
        }
        m_nextAction = AI_ORDER_CAST_SPELL;
        m_nextActionExtra = spellToCast;
        gpWindowManager->doDialog(NULL, handleSacrificeBeneficiary, 0);
        if (!m_nextAction)
            break;
        gpWindowManager->doDialog(NULL, handleCastSacrifice, 0);
        break;

    case SPELL_REMOVE_OBSTACLE:
        if (!hasValidSpellTarget(spellToCast, mastery, m_currentSide, true, 0)) {
            normalDialog(g_generalText->GetText(GENERAL_TEXT_SPELL_WILL_NOT_AFFECT_ANYTHING),
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0,
                         -1, 0, -1, 0, -1, 0);
            return;
        }
        m_nextAction = AI_ORDER_CAST_SPELL;
        m_nextActionExtra = spellToCast;
        gpWindowManager->doDialog(NULL, handleCastSpell, 0);
        break;

    case SPELL_CLONE:
        if (numArmies[m_currentSide] >= 20) {
            sprintf(gText, g_generalText->GetText(GENERAL_TEXT_SUMMON_ARMY_LIMIT_FORMAT),
                    numArmies[m_currentSide]);
            normalDialog(gText,
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            return;
        }
        if (!hasValidSpellTarget(spellToCast, mastery, m_currentSide, true, 0)) {
            normalDialog(g_generalText->GetText(GENERAL_TEXT_SPELL_NO_VALID_TARGET),
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0,
                         -1, 0, -1, 0, -1, 0);
            return;
        }
        m_nextAction = AI_ORDER_CAST_SPELL;
        m_nextActionExtra = spellToCast;
        gpWindowManager->doDialog(NULL, handleCastSpell, 0);
        break;

    case SPELL_SUMMON_FIRE_ELEMENTAL:
    case SPELL_SUMMON_EARTH_ELEMENTAL:
    case SPELL_SUMMON_WATER_ELEMENTAL:
    case SPELL_SUMMON_AIR_ELEMENTAL: {
        int side = m_currentSide;
        if (ableToSummonElemental(spellToCast, side)) {
            m_nextAction = AI_ORDER_CAST_SPELL;
            m_nextActionExtra = spellToCast;
        } else {
            hero* castingHero = Heroes[side];
            const char* gender;
            if (castingHero->isMale())
                gender = g_generalText->GetText(GENERAL_TEXT_MALE_POSSESSIVE_PRONOUN);
            else
                gender = g_generalText->GetText(GENERAL_TEXT_FEMALE_POSSESSIVE_PRONOUN);
            const char* creatureNameText = getArmyName(SummonedElemental[side], 2);
            sprintf(gText, g_generalText->GetText(GENERAL_TEXT_ELEMENTAL_SUMMON_LIMIT_FORMAT), castingHero->name,
                    creatureNameText, gender);
            normalDialog(gText,
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        }
        break;
    }

    // An empty default (DC 498..505 unrecorded) keeps the earlier copy of
    // each cross-jumped tail, as retail does.
    default:
        break;
    }

    gpMouseManager->setPointer(CBT_ARROW_POINTER, mouseManager::COMBAT_SET);
}

// Complete factors the live rollover update out of InitiateSpell and the
// dialog handler. There is no Dreamcast counterpart, so the name is
// behaviour-derived; an out-of-range hex still reaches validSpellTarget,
// whose inInvisibleColumn helper rejects it.
VA(0x0059f700, 0x192)
MAC_ADDRESS(0x18f538, 0x22c)  // retail-only factored helper
static int updateSpellTarget(long hex)
{
    combatManager* manager = gpCombatManager;
    unsigned char markArea = 0;
    SpellID spell = manager->m_nextActionExtra;
    hero* castingHero = manager->Heroes[manager->m_currentSide];
    int creatureSpell = manager->m_nextAction == AI_ORDER_CREATURE_SPELL;
    unsigned int spellFlags = akSpellTraits[spell].m_flags;
    TSkillMastery mastery;
    if (!castingHero)
        mastery = eMasteryNone;
    else
        mastery = castingHero->getSpellLevel(spell, manager->m_magicTerrain);

    if ((spellFlags & SPELL_TARGET_MARK_AREA) == SPELL_TARGET_MARK_AREA
            || spell == SPELL_BERSERK)
        markArea = 1;

    int result;
    if (!combatManager::inInvisibleColumn(hex)
            && gpCombatManager->validSpellTarget(
                static_cast<ESpellId>(spell), mastery, hex, gpCombatManager->m_currentSide, true,
                creatureSpell)
            && (spell != SPELL_CHAIN_LIGHTNING
                || !gpCombatManager->cell[hex].hasArmy()
                || gpCombatManager->cell[hex].getArmy()->getOwningSide()
                    != gpCombatManager->m_currentSide)) {
        result = hex;
        gpMouseManager->setPointer(spell + 1, mouseManager::SPELL_SET);
        gpCombatManager->spellTargetMessage(spell, hex, true);
        if (!markArea)
            gpCombatManager->checkChangeHighlighter(hex);
    } else {
        result = -1;
        gpMouseManager->setPointer(SELECT_NULL, mouseManager::COMBAT_SET);
        gpCombatManager->displayFailureReason(
            static_cast<ESpellId>(spell) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */,
            g_generalText->GetText(GENERAL_TEXT_SELECT_SPELL_TARGET), hex);
        gpCombatManager->turnOffHighlighter(true);
    }
    if (markArea)
        markAreaHighlights(
            spell,
            static_cast<TSkillMastery>(mastery) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */,
            hex);
    return result;
}

// Emitted before CastSpell; the function stays at its Dreamcast-proven
// source location below.
VA(0x0059f8a0, 0x293)
MAC_ADDRESS(0x18f2b0, 0x288)  // retail caller+CFG role
static void markAreaHighlights(SpellID spell, TSkillMastery mastery, long hex);

VA(0x0059fb40, 0x182)
DC_ADDRESS(0x14f51c, 0x18e)
MAC_ADDRESS(0x190164, 0x1f4)
// Original check_landmine public QAA_NJPAVarmy@@_N proves result and
// walking flag; Complete forwards that flag from the bool obstacle worker.
bool combatManager::checkLandmine(long hex, army* currentArmy,
                                      bool isWalking)
{
    if (!currentArmy->numTroops)
        return false;
    if ((cell[hex].attributes & hexcell::IS_LANDMINE) == 0)
        return false;

    TObstacle* obstacle = &getObstacle(cell[hex].obstacleIndex);

    if (obstacle->isVisible(currentArmy->getOwningSide()))
        return false;

    if (spellCastWorkChance(SPELL_LAND_MINE, obstacle->m_owner, currentArmy,
                            false, true, 0) <= 0.0f)
        return false;

    if (isWalking)
        currentArmy->stopSample(army::TSampleID(0));

    long base = obstacle->m_damage;
    long damage = modifySpellDamage(base, SPELL_LAND_MINE,
                                    Heroes[obstacle->m_owner],
                                    currentArmy->getController(),
                                    currentArmy, 1);
    int deaths = currentArmy->damage(damage);

    damageMessage(akSpellTraits[SPELL_LAND_MINE].m_name, 1, damage,
                   currentArmy, deaths);
    removeObstacle(cell[hex].obstacleIndex);

    SAMPLE2 sample;

    if (!isQuickCombat()) {
        sample = loadPlaySample(
            DATA_COMPGEN(0x00688410, landMineSoundName, "landkill.wav"));
        currentArmy->m_showPowEffect = 1;
    }
    powEffect(eSpellEffectLandMineExplosion, 1);
    if (!isQuickCombat())
        waitEndSample(sample, -1);

    if (currentArmy->numTroops > 0 && isWalking)
        currentArmy->playSample(army::TSampleID(0));
    checkRebirth();
    return true;
}

VA(0x0059fcd0, 0x10E)
DC_ADDRESS(0x14f6ac, 0x12e)
MAC_ADDRESS(0x190358, 0x170)
// Original check_fire_wall public QAA_NJPAVarmy@@_N proves both
// boolean domains, matching the landmine predicate in the same chain.
bool combatManager::checkFireWall(long hex, army* currentArmy,
                                      bool isWalking)
{
    if (!currentArmy->numTroops)
        return false;
    if ((cell[hex].attributes & hexcell::IS_FIREWALL) == 0)
        return false;

    TObstacle* obstacle = &getObstacle(cell[hex].obstacleIndex);

    if (spellCastWorkChance(SPELL_FIRE_WALL, obstacle->m_owner, currentArmy,
                            false, true, 0) <= 0.0f)
        return false;

    if (isWalking)
        currentArmy->stopSample(army::TSampleID(0));

    long base = obstacle->m_damage;
    long damage = modifySpellDamage(base, SPELL_FIRE_WALL,
                                    Heroes[obstacle->m_owner],
                                    currentArmy->getController(),
                                    currentArmy, 1);
    int deaths = currentArmy->damage(damage);

    damageMessage(akSpellTraits[SPELL_FIRE_WALL].m_name, 1, damage,
                   currentArmy, deaths);
    powEffect(eSpellEffectNone, 1);

    if (currentArmy->numTroops > 0 && isWalking)
        currentArmy->playSample(army::TSampleID(0));
    checkRebirth();
    return true;
}

VA(0x0059fde0, 0x44)
MAC_ADDRESS(0x1904c8, 0x78)
void combatManager::animateMagicArrow(int x, int y, army* target)
{
    if (!isQuickCombat()) {
        shootAnimatedMissile(x, y, target->midX(), target->midY(), 5,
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
// The ordinary findSpellTarget calls still expand where retail retains them.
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
// DrawFrame tail: nested under `!isQuickCombat()` with a DrawFrame per path,
// the store itself cross-jumps and cannot fold. Dreamcast's loops sit
// directly at their block's depth, so the frame and side counters are
// declared once and reused, which also puts them in retail's parameter
// slots.
// Residual (99.98%): the two frame loads ahead of the mass-damage
// `ArmyEffected[group][index]` store come in the other order, and three
// base+index operands in the mass Bloodlust loops are commuted. Hoisting
// side and index declarations in any order is flat.
VA(0x0059fe30, 0x2A4F)
DC_ADDRESS(0x14f7dc, 0x2366)
MAC_ADDRESS(0x190540, 0x29f4)  // retail largest-unadmitted row
void combatManager::castSpell(SpellID spellId, int targetIndex,
                              int isMonsterSpell,
                              int secondaryIndex, TSkillMastery monsterSkill,
                              long monsterPower)
{
    const int otherSide = 1 - m_currentSide;
    hero* castingHero = isMonsterSpell == SPELL_CASTER_CREATURE
        ? NULL : Heroes[m_currentSide];
    hero* const otherHero = Heroes[otherSide];
    const TSpellTraits* traits = &akSpellTraits[spellId];

    TSkillMastery mastery;
    if (!isMonsterSpell) {
        mastery = castingHero->getSpellLevel(spellId, m_magicTerrain);
    } else {
        mastery = monsterSkill;
        if (m_magicTerrain == MAGIC_TERRAIN_MAGIC_PLAINS)
            mastery = eMasteryExpert;
    }

    int manaCost = 0;
    if (!isMonsterSpell) {
        if (!canCastSpells(m_currentSide, true)) {
            sprintf(gText, g_generalText->GetText(GENERAL_TEXT_SPELL_INCANTATION_NO_EFFECT_FORMAT), castingHero->name);
            normalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0,
                         -1, 0, -1, 0);
            return;
        }

        if (otherHero
            && otherHero->getSecondarySkill(eSecSkillEagleEye) > eMasteryNone
            && !otherHero->isInSpellbook(spellId)
            && otherHero->getSecondarySkill(eSecSkillEagleEye) + 1
                >= traits->m_level) {
            if (sRandom(1, 100)
                <= static_cast<int>(otherHero->getEagleEyeChance()
                                    * 100.0f))
                m_eagleEyeData[otherSide].insert(spellId);
        }

        manaCost = castingHero->getManaCost(spellId,
                                              ArmyGroups[otherSide],
                                              m_magicTerrain);
        castingHero->useSpell(manaCost);
        m_spellsCast[m_currentSide] = 1;
        if (gpGame->isHuman(m_playerIds[m_currentSide]) && !DebugNoSpellLimit
            && !isQuickCombat())
            m_combatWindow->widgetSetStatus(
                TCombatWindow::COMBAT_RIGHT_COMMAND_0_ID,
                widget::WIDGET_DIMMED | widget::WIDGET_UPDATE);
    }

    turnOffSelector(true);
    turnOffHighlighter(true);

    army* target;
    if (validHex(targetIndex) && spellTargetsASingleArmy(spellId, mastery)) {
        // CastSpell -> find_spell_target: Dreamcast line 696
        // records the helper call and retail +0x276 retains its REL32.
        // VC6 still expands both source calls; Complete Mac retains them.
        target = findSpellTarget(
            static_cast<ESpellId>(spellId), m_currentSide, targetIndex, true, isMonsterSpell);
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
        power = m_spellPower[m_currentSide];
        if (traits->m_flags & SPELL_FLAG_DURATION)
            power += castingHero->getSpellDurationBonus();
    } else {
        power = monsterPower;
    }

    // Dreamcast line 721 has the original `!bIsMonsterSpell` hero arm.
    // Complete extends that exact arm for artifact casts; retail +0x2db
    // tests the already-nonzero value against SPELL_CASTER_ARTIFACT.
    if (!isMonsterSpell || isMonsterSpell == SPELL_CASTER_ARTIFACT) {
        // DC 726/727 and 731/732 assign castY inside each side's arm;
        // retail cross-jumps the two copies.
        if (m_currentSide == 0) {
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

        cmbtHeroFrameType[m_currentSide] = 4;
        for (int frame = 0;
             frame < g_combatHeroSprites[akHeroClassTraits[castingHero->hero_class].m_townType][
                akHeroTraits[castingHero->id].m_sex].m_castFrame; frame++) {
            cmbtHeroFrameIndex[m_currentSide] = frame;
            drawFrame(true, false, false, 100, true, true);
        }
    } else {
        army* caster = getCurrentArmy();
        if (!isQuickCombat()) {
            castX = caster->midX();
            castY = caster->midY();
        }
    }

    bool redirected;
    if (secondaryIndex != -1 && spellId != SPELL_TELEPORT
        && spellId != SPELL_SACRIFICE) {
        spellEffect(akSpellTraits[SPELL_MAGIC_MIRROR].m_effect, target, 100,
                    false);
        // CastSpell -> find_spell_target: Dreamcast line 759
        // records this redirected-target call and retail +0x478 retains it.
        // Windows inlining state remains the same unfinished lead as above.
        target = findSpellTarget(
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
        spellWorks = spellCastWorks(spellId, m_currentSide, target, redirected,
                                     isMonsterSpell);

    if (spellWorks) {
        if (!isQuickCombat())
            launchSample(traits->m_sample, -1, 3);

        switch (spellId) {
    // DC 814/819/823 and 890/895/899 record the picker assignment,
    // guarded repeat, then a separate exhaustion test. Retain those two
    // source stages; fusing the exhaustion test into the repeat changes
    // the native control flow.
    case SPELL_QUICKSAND: {
        const int nhexes = g_quicksandCountByMastery[mastery];
        sample* sample2b;
        if (!isQuickCombat())
            sample2b = ResourceManager::GetSample(
                DATA_COMPGEN(0x006884a0, quicksandSampleName,
                             "Quiksand.wav"));

        TPickANumber picker(0, COMBAT_GRID_CELLS - 1);
        for (int i = 0; i < nhexes; ++i) {
            int hex;
            do {
                hex = picker.pick();
            } while (hex >= 0
                     && (inInvisibleColumn(hex)
                         || (cell[hex].attributes & hexcell::IS_OBSTACLIZED)
                         || cell[hex].hasArmy()
                         || cell[hex].m_bodiesInHex > 0));
            if (hex < 0)
                break;

            ds_memsample* placeSample;
            if (!isQuickCombat())
                placeSample = gpSoundManager->memorySample(sample2b);

            spellEffect(traits->m_effect, hex, 100, true);

            TObstacle newQuicksand = {
                ResourceManager::GetSprite(s_quicksandInfo[0].m_spriteName),
                &s_quicksandInfo[0],
                static_cast<unsigned char>(hex),
                static_cast<signed char>(m_currentSide),
                OnNativeTerrain[1 - m_currentSide],
                0,
                0,
                eSpellEffectDispelQuicksand
            };
            Obstacles.push_back(newQuicksand);
            placeObstacle(newQuicksand, Obstacles.size() - 1, hex, hexcell::IS_QUICKSAND);
            drawFrame(true, false, false, 0, true, false);

            if (!isQuickCombat())
                gpSoundManager->waitSample(placeSample, -1);
        }
        showSpellMessage(isMonsterSpell, spellId, NULL);
        // DC 860/936 names ResourceManager::Dispose. Complete Mac
        // 0x190d64/0x190ff8 expands its null-guarded virtual disposal.
        if (!isQuickCombat())
            ResourceManager::Dispose(sample2b);
        break;
    }

    case SPELL_LAND_MINE: {
        const int nhexes = g_landMineCountByMastery[mastery];
        const int damage = computeSpellDamage(SPELL_LAND_MINE, power,
                                              mastery, NULL, NULL, NULL, 0);
        sample* sample2b;
        if (!isQuickCombat())
            sample2b = ResourceManager::GetSample(
                DATA_COMPGEN(0x00688490, landMineSampleName,
                             "landmine.wav"));

        TPickANumber picker(0, COMBAT_GRID_CELLS - 1);
        for (int i = 0; i < nhexes; ++i) {
            int hex;
            do {
                hex = picker.pick();
            } while (hex >= 0
                     && (inInvisibleColumn(hex)
                         || (cell[hex].attributes & hexcell::IS_OBSTACLIZED)
                         || cell[hex].hasArmy()
                         || cell[hex].m_bodiesInHex > 0));
            if (hex < 0)
                break;

            ds_memsample* placeSample;
            if (!isQuickCombat())
                placeSample = gpSoundManager->memorySample(sample2b);

            spellEffect(traits->m_effect, hex, 100, true);

            TObstacle newLandmine = {
                ResourceManager::GetSprite(s_landMineInfo[0].m_spriteName),
                &s_landMineInfo[0],
                static_cast<unsigned char>(hex),
                static_cast<signed char>(m_currentSide),
                OnNativeTerrain[1 - m_currentSide],
                damage,
                0,
                eSpellEffectDispelLandMine
            };
            Obstacles.push_back(newLandmine);
            placeObstacle(newLandmine, Obstacles.size() - 1, hex, hexcell::IS_LANDMINE);
            drawFrame(true, false, false, 0, true, false);

            if (!isQuickCombat())
                gpSoundManager->waitSample(placeSample, -1);
        }
        showSpellMessage(isMonsterSpell, spellId, NULL);
        // DC 860/936 names ResourceManager::Dispose. Complete Mac
        // 0x190d64/0x190ff8 expands its null-guarded virtual disposal.
        if (!isQuickCombat())
            ResourceManager::Dispose(sample2b);
        break;
    }

    case SPELL_FORCE_FIELD: {
        spellEffect(mastery >= eMasteryAdvanced ? eSpellEffectForcefield_3
                                               : eSpellEffectForcefield_2,
                    targetIndex, 100, true);
        const TObstacleInfo* shape = &s_wallObstacleInfo[0];
        if (mastery >= eMasteryAdvanced)
            shape = &s_wallObstacleInfo[1];

        TObstacle newWall = {
            ResourceManager::GetSprite(shape->m_spriteName),
            shape,
            static_cast<unsigned char>(targetIndex),
            static_cast<signed char>(m_currentSide),
            1,
            0,
            2,
            mastery >= eMasteryAdvanced ? eSpellEffectDispelForcefield_3
                                       : eSpellEffectDispelForcefield_2
        };
        Obstacles.push_back(newWall);
        placeObstacle(newWall, Obstacles.size() - 1, targetIndex, hexcell::IS_STONEWALL | hexcell::IS_BLOCKED);
        showSpellMessage(isMonsterSpell, spellId, NULL);
        break;
    }

    case SPELL_FIRE_WALL: {
        const int damage = computeSpellDamage(SPELL_FIRE_WALL, power,
                                              mastery, NULL, NULL, NULL, 0);
        const int nHexes = (mastery >= eMasteryAdvanced) + 2;
        int hex = targetIndex;
        for (int i = 0; i < nHexes; ++i) {
            spellEffect(traits->m_effect, hex, 100, true);

            TObstacle newWall = {
                ResourceManager::GetSprite(s_wallObstacleInfo[4].m_spriteName),
                &s_wallObstacleInfo[4],
                static_cast<unsigned char>(
                    getSpellWallHex(targetIndex, i, m_currentSide)),
                static_cast<signed char>(m_currentSide),
                1,
                damage,
                2,
                eSpellEffectDispelFirewall_1
            };
            Obstacles.push_back(newWall);
            // Placement rereads the stored byte after push_back:
            // retail +0xb0a, Mac 0x191228, DC 0x1502e0.
            placeObstacle(newWall, Obstacles.size() - 1, newWall.m_hex, hexcell::IS_FIREWALL);
            drawFrame(true, false, false, 0, true, false);
        }
        showSpellMessage(isMonsterSpell, spellId, NULL);
        break;
    }

    case SPELL_EARTHQUAKE:
        earthquake(mastery);
        break;

    case SPELL_MAGIC_ARROW: {
        // Mac retains the helper at 0:0x1904c8 and calls it from castSpell
        // at 0:0x1912a0. VC6 expands this ordinary same-TU call; the older
        // Dreamcast source spells out its quick-combat/missile body here.
        animateMagicArrow(castX, castY, target);
        int damage = computeSpellDamage(SPELL_MAGIC_ARROW, power,
                                        mastery, castingHero, otherHero,
                                        target, 1);
        int deaths = target->damage(damage);
        target->m_showPowEffect = 1;
        powEffect(traits->m_effect, 1);
        damageMessage(traits->m_name, 1, damage, target, deaths);
        checkRebirth();
        break;
    }

    case SPELL_ICE_BOLT: {
        if (!isQuickCombat()) {
            shootAnimatedMissile(castX, castY, target->midX(), target->midY(),
                                 5, g_iceBoltAngles, g_iceBoltSprites);
        }
        int damage = computeSpellDamage(SPELL_ICE_BOLT, power,
                                        mastery, castingHero, otherHero,
                                        target, 1);
        int deaths = target->damage(damage);
        SAMPLE2 iceraySample;
        if (!isQuickCombat()) {
            iceraySample = loadPlaySample(
                DATA_COMPGEN(0x00688480, iceRaySampleName,
                             "IceRayEx.wav"));
            target->m_showPowEffect = 1;
        }
        powEffect(traits->m_effect, 1);
        if (!isQuickCombat()) {
            damageMessage(traits->m_name, 1, damage, target, deaths);
            waitEndSample(iceraySample, -1);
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
    case SPELL_TITANS_LIGHTNING_BOLT:
    case SPELL_LIGHTNING_BOLT: {
        spellEffect(eSpellEffectLightning_Bolt, target, 10, false);
        int damage = computeSpellDamage(spellId, power,
                                        mastery, castingHero, otherHero,
                                        target, 1);
        int deaths = target->damage(damage);
        target->m_showPowEffect = 1;
        powEffect(traits->m_effect, 1);
        damageMessage(traits->m_name, 1, damage, target, deaths);
        checkRebirth();
        break;
    }

    case SPELL_IMPLOSION: {
        int damage = computeSpellDamage(SPELL_IMPLOSION, power,
                                        mastery, castingHero, otherHero,
                                        target, 1);
        int deaths = target->damage(damage);
        target->m_showPowEffect = 1;
        powEffect(traits->m_effect, 1);
        damageMessage(traits->m_name, 1, damage, target, deaths);
        checkRebirth();
        break;
    }

    case SPELL_CHAIN_LIGHTNING:
        chainLightning(target->gridIndex, mastery, power);
        checkRebirth();
        break;

    case SPELL_FROST_RING:
        areaEffect(targetIndex, SPELL_FROST_RING, mastery, power);
        break;

    case SPELL_FIREBALL:
        areaEffect(targetIndex, SPELL_FIREBALL, mastery, power);
        break;

    case SPELL_INFERNO:
        areaEffect(targetIndex, SPELL_INFERNO, mastery, power);
        break;

    case SPELL_METEOR_SHOWER:
        areaEffect(targetIndex, SPELL_METEOR_SHOWER, mastery, power);
        break;

    // Mac 0x191620 and 0x191814 retain spellCastWorks in both mass-damage
    // arms; preserve the shared roll/chance helper instead of its expansion.
    case SPELL_DEATH_RIPPLE: {
        showSpellMessage(0, SPELL_DEATH_RIPPLE, NULL);
        clearEffects();
        unsigned char anyEffects = 0;
        unsigned char multipleVictims = 0;
        int damage;
        for (int group = 0; group < 2; ++group) {
            for (int index = 0; index < numArmies[group]; ++index) {
                army* targetArmy = &Armies[group][index];
                if (spellCastWorks(SPELL_DEATH_RIPPLE, m_currentSide,
                                   targetArmy, false, isMonsterSpell)) {
                    ArmyEffected[group][index] = true;
                    damage = computeSpellDamage(
                        SPELL_DEATH_RIPPLE, power, mastery,
                        castingHero, targetArmy->getController(),
                        targetArmy, 0);
                    targetArmy->damage(damage);
                    if (anyEffects)
                        multipleVictims = 1;
                    anyEffects = 1;
                }
            }
        }
        if (!isQuickCombat()) {
            if (!multipleVictims && anyEffects) {
                sprintf(gText, g_generalText->GetText(GENERAL_TEXT_DEATH_RIPPLE_DAMAGE_FORMAT), damage);
            } else {
                damage = computeSpellDamage(
                    SPELL_DEATH_RIPPLE, power, mastery,
                    castingHero, NULL, NULL, 0);
                sprintf(gText, g_generalText->GetText(GENERAL_TEXT_DEATH_RIPPLE_DAMAGE_FORMAT), damage);
            }
            m_combatWindow->combatMessage(gText, true, false);
        }
        if (anyEffects)
            showMassSpell(ArmyEffected, traits->m_effect, true);
        drawFrame(true, false, false, 0, true, false);
        checkRebirth();
        break;
    }

    case SPELL_DESTROY_UNDEAD: {
        showSpellMessage(0, SPELL_DESTROY_UNDEAD, NULL);
        clearEffects();
        unsigned char anyEffects = 0;
        unsigned char multipleVictims = 0;
        int damage;
        for (int group = 0; group < 2; ++group) {
            for (int index = 0; index < numArmies[group]; ++index) {
                army* targetArmy = &Armies[group][index];
                if (spellCastWorks(SPELL_DESTROY_UNDEAD, m_currentSide,
                                   targetArmy, false, isMonsterSpell)) {
                    ArmyEffected[group][index] = true;
                    damage = computeSpellDamage(
                        SPELL_DESTROY_UNDEAD, power, mastery,
                        castingHero, targetArmy->getController(),
                        targetArmy, 0);
                    targetArmy->damage(damage);
                    if (anyEffects)
                        multipleVictims = 1;
                    anyEffects = 1;
                }
            }
        }
        if (anyEffects)
            showMassSpell(ArmyEffected, traits->m_effect, true);
        if (!isQuickCombat()) {
            if (!multipleVictims && anyEffects) {
                sprintf(gText, g_generalText->GetText(GENERAL_TEXT_DESTROY_UNDEAD_DAMAGE_FORMAT), traits->m_name,
                        damage);
            } else {
                damage = computeSpellDamage(
                    SPELL_DESTROY_UNDEAD, power, mastery,
                    castingHero, NULL, NULL, 0);
                sprintf(gText, g_generalText->GetText(GENERAL_TEXT_DESTROY_UNDEAD_DAMAGE_FORMAT), traits->m_name,
                        damage);
            }
            m_combatWindow->combatMessage(gText, true, false);
            drawFrame(true, false, false, 0, true, false);
        }
        checkRebirth();
        break;
    }

    case SPELL_ARMAGEDDON:
        armageddon(mastery, power);
        break;

    // Dreamcast spells.cpp:1275..1289 preserves this as one shared
    // single-target/mass-enchantment arm. Retail's local index table maps
    // every label below to the same +0x124f body.
    case SPELL_SHIELD:
    case SPELL_AIR_SHIELD:
    case SPELL_FIRE_SHIELD:
    case SPELL_PROTECTION_FROM_AIR:
    case SPELL_PROTECTION_FROM_FIRE:
    case SPELL_PROTECTION_FROM_WATER:
    case SPELL_PROTECTION_FROM_EARTH:
    case SPELL_ANTI_MAGIC:
    case SPELL_MAGIC_MIRROR:
    case SPELL_BLESS:
    case SPELL_CURSE:
    case SPELL_PRECISION:
    case SPELL_WEAKNESS:
    case SPELL_STONE_SKIN:
    case SPELL_PRAYER:
    case SPELL_MIRTH:
    case SPELL_SORROW:
    case SPELL_FORTUNE:
    case SPELL_MISFORTUNE:
    case SPELL_HASTE:
    case SPELL_SLOW:
    case SPELL_SLAYER:
    case SPELL_FRENZY:
    case SPELL_COUNTERSTRIKE:
    case SPELL_HYPNOTIZE:
    case SPELL_FORGETFULNESS:
    case SPELL_BLIND:
    case SPELL_DISEASE:
    case SPELL_PARALYZE:
        if (target) {
            target->setSpellInfluence(spellId, power, mastery,
                                      castingHero);
            showSpellMessage(isMonsterSpell, spellId, target);
            spellEffect(traits->m_effect, target, 100, false);
        } else {
            setMassSpellInfluence(castingHero, spellId, mastery,
                                  power, m_currentSide,
                                  isMonsterSpell);
            showSpellMessage(isMonsterSpell, spellId, NULL);
            showMassSpell(ArmyEffected, traits->m_effect, false);
        }
        break;

    case SPELL_STONE: {
        target->setSpellInfluence(spellId, power, mastery,
                                  castingHero);
        showSpellMessage(isMonsterSpell, spellId, target);
        if (isQuickCombat())
            break;
        target->m_monInfo.attributes |= creatureGreyColoring;
        resetLimitCreature();
        markCreatureEffect(target->group, target->index);
        computeMaxExtent();
        for (int frame = 10; frame > 0; --frame) {
            target->PaletteEffect = frame * 0.1;
            drawFrame(true, true, false, 100, true, true);
        }
        target->m_monInfo.attributes &= ~creatureGreyColoring;
        drawFrame(true, true, false, 0, true, false);
        break;
    }

    case SPELL_BLOODLUST:
        if (target) {
            target->setSpellInfluence(spellId, power, mastery,
                                      castingHero);
            showSpellMessage(isMonsterSpell, spellId, target);
            if (isQuickCombat())
                break;
            target->m_monInfo.attributes |= creatureRedColoring;
            resetLimitCreature();
            markCreatureEffect(target->group, target->index);
            computeMaxExtent();
            for (int frame = 0; frame < 10; ++frame) {
                target->PaletteEffect = frame * 0.1;
                drawFrame(true, true, false, 100, true, true);
            }
            for (frame = 10; frame > 0; --frame) {
                target->PaletteEffect = frame * 0.1;
                drawFrame(true, true, false, 100, true, true);
            }
            target->m_monInfo.attributes &= ~creatureRedColoring;
        } else {
            setMassSpellInfluence(castingHero, spellId, mastery,
                                  power, m_currentSide,
                                  isMonsterSpell);
            showSpellMessage(isMonsterSpell, spellId, NULL);
            if (isQuickCombat())
                break;
            resetLimitCreature();
            for (int side = 0; side < 2; ++side) {
                for (int index = 0; index < numArmies[side]; ++index) {
                    if (ArmyEffected[side][index]) {
                        Armies[side][index].m_monInfo.attributes |= creatureRedColoring;
                        markCreatureEffect(side, index);
                    }
                }
            }
            computeMaxExtent();

            for (int frame = 0; frame < 10; ++frame) {
                for (side = 0; side < 2; ++side) {
                    for (int index = 0; index < numArmies[side]; ++index) {
                        if (ArmyEffected[side][index])
                            Armies[side][index].PaletteEffect = frame * 0.1;
                    }
                }
                drawFrame(true, true, false, 100, true, true);
            }
            for (frame = 10; frame > 0; --frame) {
                for (side = 0; side < 2; ++side) {
                    for (int index = 0; index < numArmies[side]; ++index) {
                        if (ArmyEffected[side][index])
                            Armies[side][index].PaletteEffect = frame * 0.1;
                    }
                }
                drawFrame(true, true, false, 100, true, true);
            }
            for (side = 0; side < 2; ++side) {
                for (int index = 0; index < numArmies[side]; ++index) {
                    if (ArmyEffected[side][index])
                        Armies[side][index].m_monInfo.attributes &= ~creatureRedColoring;
                }
            }
        }
        drawFrame(true, true, false, 0, true, false);
        break;

    case SPELL_POISON:
        target->setSpellInfluence(spellId, power, mastery, NULL);
        showSpellMessage(isMonsterSpell, spellId, target);
        spellEffect(traits->m_effect, target, 100, true);
        break;

    case SPELL_BIND:
    case SPELL_AGE:
        target->setSpellInfluence(spellId, power, mastery, NULL);
        showSpellMessage(isMonsterSpell, spellId, target);
        spellEffect(traits->m_effect, target, 100, false);
        break;

    // Dreamcast spells.cpp:1432..1484 preserves both helper boundaries:
    // ClearEffects starts the mass arm and ValidSpellTargetArmy is the
    // per-stack predicate. Complete expands both here; the retail body
    // consequently contains the same inline memset and direct
    // SpellCastWorkChance comparison.
    case SPELL_DISPEL:
        if (target) {
            spellEffect(traits->m_effect, target, 100, false);
            for (int dispelledSpell = 0; dispelledSpell < kNumSpellsAndCreatureEffects;
                 ++dispelledSpell) {
                if (dispelledSpell != SPELL_POISON)
                    target->cancelIndividualSpell(dispelledSpell);
            }
            showSpellMessage(isMonsterSpell, spellId, target);
        } else {
            clearEffects();
            for (int side = 0; side < 2; ++side) {
                for (int index = 0; index < numArmies[side]; ++index) {
                    // DC this_army is army& in the lexical scope at
                    // 0x151080..0x1510e2, spells.cpp:1452.
                    army& thisArmy = Armies[side][index];
                    if (validSpellTargetArmy(spellId, m_currentSide,
                                             &thisArmy, true,
                                             isMonsterSpell)) {
                        for (int dispelledSpell = 0;
                             dispelledSpell < kNumSpellsAndCreatureEffects; ++dispelledSpell) {
                            if (dispelledSpell != SPELL_POISON)
                                thisArmy.cancelIndividualSpell(
                                    dispelledSpell);
                        }
                        ArmyEffected[side][index] = true;
                    }
                }
            }
            showSpellMessage(isMonsterSpell, spellId, NULL);
            showMassSpell(ArmyEffected, traits->m_effect, false);

            for (TObstacle* obstacle = Obstacles.begin();
                 obstacle != Obstacles.end(); ++obstacle) {
                if (obstacle->m_sprite
                    && (cell[obstacle->m_hex].attributes & hexcell::IS_MAGIC_OBSTACLE)) {
                    removeObstacle(obstacle - Obstacles.begin());
                    if (obstacle->m_dispelEffect != -1)
                        spellEffect(obstacle->m_dispelEffect, obstacle->m_hex,
                                    100, false);
                }
            }
        }
        break;

    // Dreamcast spells.cpp:1490..1500 retains this creature ability as
    // a separate arm: only positive (helpful) influences are removed.
    // Complete independently narrows the loop to shared spell rows 10..69;
    // the later creature-effect rows are not part of this helpful-spell scan.
    case SPELL_DISPEL_HELPFUL: {
        for (int dispelledSpell = 10; dispelledSpell < hero::NUM_SPELLS;
             ++dispelledSpell) {
            if (target->getSpellTime(dispelledSpell)
                && akSpellTraits[dispelledSpell].m_karma > 0) {
                target->cancelIndividualSpell(dispelledSpell);
            }
        }
        showSpellMessage(isMonsterSpell, spellId, target);
        spellEffect(traits->m_effect, target, 100, false);
        break;
    }

    // Dreamcast spells.cpp:1505..1530 supplies the single/mass split,
    // ClearEffects boundary, hypnotized-stack guard and
    // ValidSpellTargetArmy predicate. Retail expands the two tiny helpers
    // but keeps the same statement order and current-side-only walk.
    case SPELL_CURE:
        if (target) {
            target->cure(mastery, power, castingHero);
            spellEffect(traits->m_effect, target, 100, false);
            showSpellMessage(isMonsterSpell, SPELL_CURE, target);
        } else {
            clearEffects();
            for (int index = 0; index < numArmies[m_currentSide]; ++index) {
                // DC this_army is army& in the lexical scope at
                // 0x15126e..0x1512da, spells.cpp:1517.
                army& thisArmy = Armies[m_currentSide][index];
                if (!thisArmy.getSpellTime(SPELL_HYPNOTIZE)
                    && validSpellTargetArmy(SPELL_CURE, m_currentSide,
                                             &thisArmy, true,
                                             isMonsterSpell)) {
                    thisArmy.cure(mastery, power,
                                      castingHero);
                    ArmyEffected[m_currentSide][index] = true;
                }
            }
            showSpellMessage(isMonsterSpell, SPELL_CURE, NULL);
            showMassSpell(ArmyEffected, traits->m_effect, false);
        }
        break;

    // Dreamcast spells.cpp:1534 proves this shared source-level helper
    // call. Complete expands the helper, including its smaller
    // find_resurrection_target selector, into the retail switch arm.
    case SPELL_RESURRECTION:
    case SPELL_ANIMATE_DEAD:
        resurrect(static_cast<ESpellId>(spellId), target->gridIndex, power, mastery,
                  castingHero);
        break;

    // Dreamcast spells.cpp:1540..1558 fixes this as a guarded secondary
    // stack lookup followed by the sacrifice, message/effect, and
    // resurrection in that order. Retail proves the hit-point formula and
    // the two stack-state writes independently.
    case SPELL_SACRIFICE:
        if (validHex(secondaryIndex)) {
            army* sacrificeArmy = cell[secondaryIndex].getArmy();
            long hitPointsResurrected =
                (akCreatureTypeTraits[sacrificeArmy->armyType].hitPoints
                 + traits->m_mastery_bonus[mastery] + power)
                * sacrificeArmy->numTroops;
            sacrificeArmy->damage(sacrificeArmy->m_monInfo.hitPoints
                                   * sacrificeArmy->numTroops);
            sacrificeArmy->m_showPowEffect = 1;
            sacrificeArmy->m_monInfo.attributes |= creatureSacrificed;
            showSpellMessage(isMonsterSpell, spellId, sacrificeArmy);
            powEffect(eSpellEffectSacrifice_Slay, 1);
            resurrect(target, hitPointsResurrected, false);
        }
        break;

    // Dreamcast spells.cpp:1571..1597 proves the projectile, named
    // const int previous_skill local (sp+0x60 at dc 0x151432), hero-bonus
    // call, influence update and quick-
    // combat message guard. Retail fixes the defense arithmetic and the
    // one-entry projectile tables.
    case SPELL_DISRUPTING_RAY: {
        if (!isQuickCombat()) {
            shootAnimatedMissile(castX, castY, target->midX(),
                                 target->midY(), 1,
                                 g_disruptingRayAngles,
                                 g_disruptingRaySprites);
        }
        const int previousSkill = target->m_monInfo.defenseSkill;
        target->m_monInfo.defenseSkill -= traits->m_mastery_bonus[mastery];
        if (castingHero) {
            target->m_monInfo.defenseSkill -= castingHero->getHeroSpellBonus(
                SPELL_DISRUPTING_RAY, target->m_monInfo.level,
                traits->m_mastery_bonus[mastery]);
        }
        if (target->m_monInfo.defenseSkill < 0)
            target->m_monInfo.defenseSkill = 0;
        spellEffect(traits->m_effect, target, 100, false);
        target->setSpellInfluence(spellId, power, mastery,
                                  castingHero);
        if (!isQuickCombat()) {
            sprintf(gText, g_generalText->GetText(GENERAL_TEXT_COMBAT_DISRUPTING_RAY_FORMAT),
                    previousSkill - target->m_monInfo.defenseSkill);
            m_combatWindow->combatMessage(gText, true, false);
        }
        break;
    }

    // Dreamcast spells.cpp:1602..1627 retains the two window-manager
    // helper boundaries and the whole move sequence. Complete inlines only
    // army::Is; the remaining ten calls and their order are independently
    // visible in retail.
    case SPELL_TELEPORT:
        targetIndex = secondaryIndex;
        drawFrame(true, false, false, 0, true, false);
        gpWindowManager->saveFizzleSourceX(0, 0, 0x320, 0x22c);
        target->removeAura();
        target->removeBinding();
        target->cancelIndividualSpell(SPELL_BIND);
        removeArmyFromGrid(*target);
        if (target->is(creatureDoubleWide))
            target->canFit(targetIndex, 1, &targetIndex);
        placeArmyInGrid(*target, targetIndex);
        target->gridIndex = targetIndex;
        target->addAura();
        drawFrame(false, false, false, 0, true, false);
        gpWindowManager->fizzleForwardX(0, 0, 0x320, 0x22c, -1);
        break;

    // Dreamcast spells.cpp:1632..1660 preserves the obstacle lookup,
    // secondary-effect split, drawing-limit capture and the two fizzle
    // helper boundaries; 1649/1652 call the SLimitData overloads with
    // m_extent, whose expansion matches retail's load order (97.43 ->
    // 97.64). Retail fixes both the cell's obstacle index and the
    // obstacle's optional replacement effect (m_dispelEffect).
    case SPELL_REMOVE_OBSTACLE: {
        int obstacleIndex = cell[targetIndex].obstacleIndex;
        int replacementEffect = getObstacle(obstacleIndex).m_dispelEffect;
        spellEffect(traits->m_effect, targetIndex, 100, false);
        if (replacementEffect == -1) {
            SaveBiggestExtent = true;
            ComputeExtentOnly = 1;
            drawObstacle(cell[targetIndex]);
            ComputeExtentOnly = 0;
            SaveBiggestExtent = false;
            gpWindowManager->saveFizzleSourceX(Extent);
            removeObstacle(obstacleIndex);
            drawFrame(false, false, false, 0, true, false);
            gpWindowManager->fizzleForwardX(Extent, replacementEffect);
        } else {
            removeObstacle(obstacleIndex);
            spellEffect(replacementEffect, targetIndex, 100, false);
        }
        break;
    }

    // Dreamcast spells.cpp:1664 keeps the clone operation as this named
    // helper boundary; Complete likewise emits one out-of-line call.
    case SPELL_CLONE:
        mirrorImage(target->gridIndex, mastery);
        break;

    // Dreamcast spells.cpp:1668..1681 has one source arm per elemental,
    // all joining at the same four-argument helper call. Retail preserves
    // the four calls and fixes the Complete creature IDs independently.
    case SPELL_SUMMON_FIRE_ELEMENTAL:
        summonElemental(SPELL_SUMMON_FIRE_ELEMENTAL,
                        eCreatureFireElemental, power, mastery);
        break;
    case SPELL_SUMMON_EARTH_ELEMENTAL:
        summonElemental(SPELL_SUMMON_EARTH_ELEMENTAL,
                        eCreatureEarthElemental, power, mastery);
        break;
    case SPELL_SUMMON_WATER_ELEMENTAL:
        summonElemental(SPELL_SUMMON_WATER_ELEMENTAL,
                        eCreatureWaterElemental, power, mastery);
        break;
    case SPELL_SUMMON_AIR_ELEMENTAL:
        summonElemental(SPELL_SUMMON_AIR_ELEMENTAL,
                        eCreatureAirElemental, power, mastery);
        break;

    // Dreamcast spells.cpp:1685..1703 proves the vector lifetime, named
    // collector, SpellCastWorks boundary, per-stack influence update and
    // final mass animation. Complete expands SpellCastWorks here while
    // retaining its separate retail body at 0x5a8640.
    case SPELL_BERSERK: {
        std::vector<army*> targets;
        markBerserkAreaEffect(targetIndex, mastery, targets);
        for (std::vector<army*>::iterator it = targets.begin();
             it != targets.end(); ++it) {
            army* thisArmy = *it;
            if (!spellCastWorks(spellId, m_currentSide, thisArmy, false,
                                isMonsterSpell)) {
                ArmyEffected[thisArmy->group][thisArmy->index] = false;
            } else {
                thisArmy->setSpellInfluence(spellId, power,
                                             mastery, castingHero);
            }
        }
        showMassSpell(ArmyEffected, eSpellEffectBerserk, false);
        break;
    }

    // Complete-only Rust Dragon pseudo-spell. The Dreamcast spell table
    // stops one row earlier, so retail is the sole source oracle here:
    // CastSpell+0x2040 fixes the three-point reduction, zero clamp, dead
    // legacy sprintf and the temporary format_string message in this order.
    case SPELL_ACID_BREATH_DEFENSE: {
        int previousSkill = target->m_monInfo.defenseSkill;
        target->m_monInfo.defenseSkill -= 3;
        if (target->m_monInfo.defenseSkill < 0)
            target->m_monInfo.defenseSkill = 0;
        spellEffect(traits->m_effect, target, 100, false);
        if (!isQuickCombat()) {
            sprintf(gText, g_generalText->GetText(GENERAL_TEXT_COMBAT_DISRUPTING_RAY_FORMAT),
                    previousSkill - target->m_monInfo.defenseSkill);
            m_combatWindow->combatMessage(
                formatString(DATA_COMPGEN(
                                  0x00688450, acidBreathDefenseFormat,
                                  "Acid breath reduces the defense of the %s by %i"),
                              target->getName(),
                              previousSkill - target->m_monInfo.defenseSkill)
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
        showSpellCastFailure(target, spellId);
    }

    // Dreamcast spells.cpp:1718..1728 preserves this as the shared join
    // after both successful casts and ShowSpellCastFailure. Complete's
    // +0x2228 walk proves the four surviving reset stores and omits two
    // older Dreamcast-only animation flags.
    for (int side = 0; side < 2; ++side) {
        for (int index = 0; index < numArmies[side]; ++index) {
            army* currentArmy = &Armies[side][index];
            currentArmy->m_someUnitsDamaged = 0;
            currentArmy->m_drawPriority = 4;
            currentArmy->m_showAttackFrames = 0;
            currentArmy->numTroopsToShowOverride = -1;
        }
    }

    // The Dreamcast statement groups retain GetNumFrames and the hero-row
    // lookup as source boundaries. Retail folds GetNumFrames but preserves
    // the same completion loop, state reset, final DrawFrame, and selector
    // update in this order.
    if (!isMonsterSpell || isMonsterSpell == SPELL_CASTER_ARTIFACT) {
        int nframes = cmbtHero[m_currentSide]->GetNumFrames(4);
        for (int frame = g_combatHeroSprites[akHeroClassTraits[castingHero->hero_class].m_townType][
                akHeroTraits[castingHero->id].m_sex].m_castFrame;
             frame < nframes; ++frame) {
            cmbtHeroFrameIndex[m_currentSide] = frame;
            drawFrame(true, false, false, 100, true, true);
        }
        cmbtHeroFrameType[m_currentSide] = 0;
        cmbtHeroFrameIndex[m_currentSide] = 0;
        drawFrame(true, false, false, 0, true, false);
    }
    checkChangeSelector();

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
                    && currentArmy->getControllingSide() != m_currentSide) {
                    numFamiliars += currentArmy->numTroops;
                }
            }
        }

        if (numFamiliars > 0) {
            otherHero->mana += manaRecovered;
            if (!isQuickCombat()) {
                std::string msg;
                if (numFamiliars == 1) {
                    msg = formatString(g_generalText->GetText(GENERAL_TEXT_MANA_ABSORBED_ONE_FORMAT),
                                        getArmyName(eCreatureFamiliar, 1),
                                        manaRecovered);
                } else {
                    msg = formatString(g_generalText->GetText(GENERAL_TEXT_MANA_ABSORBED_MANY_FORMAT),
                                        getArmyName(eCreatureFamiliar, 2),
                                        manaRecovered);
                }
                m_combatWindow->combatMessage(msg.c_str(), true, false);
                SAMPLE2 drainSample = loadPlaySample(DATA_COMPGEN(
                    0x00688430, magicChannelDrainSampleName,
                    "MagChDrn.wav"));
                spellEffect(eSpellEffectMagicChannel_Spew,
                            m_currentSide ? 16 : 0, 100, false);
                SAMPLE2 fillSample = loadPlaySample(DATA_COMPGEN(
                    0x00688420, magicChannelFillSampleName,
                    "MagChFil.wav"));
                spellEffect(eSpellEffectMagicChannel_Suck,
                            m_currentSide ? 0 : 16, 100, false);
                waitEndSample(drainSample, -1);
                waitEndSample(fillSample, -1);
            }
        }
    }
}

// The four `return msg;` sites are each one basic_string(const char*)
// construction.
VA(0x005a2880, 0x3D5)
DC_ADDRESS(0x151b44, 0x310)
MAC_ADDRESS(0x192f34, 0x304)
// Original DC public at file 0x5d8827 proves the private SpellID enum formal;
// DisplayFailureReason's public at 0x5b8e63 carries the same enum domain.
std::string combatManager::getFailureReason(ESpellId spell, const char* msg,
                                              long hex)
{
    const TSpellTraits* spellTraits = &akSpellTraits[spell];
    if (spellTraits->m_flags
            & (SPELL_TARGET_ALWAYS_SINGLE | SPELL_TARGET_MASS_AT_ADVANCED
               | SPELL_TARGET_MASS_AT_EXPERT)) {
        if (!validHex(hex))
            return msg;
        army* target = cell[hex].getArmy();
        if (!target)
            return msg;
        if (target->getSpellTime(SPELL_ANTI_MAGIC)
            && spellTraits->m_level < target->antiMagicSpellLevel)
            return formatString((*g_generalText)[GENERAL_TEXT_SPELL_PROTECTS_TARGET_FORMAT],
                                 akSpellTraits[SPELL_ANTI_MAGIC].m_name,
                                 target->getName());
        if (spellTraits->m_karma < 0
            && target->getOwningSide() == m_currentSide)
            return formatString((*g_generalText)[GENERAL_TEXT_SPELL_HOSTILE_TARGET_ONLY_FORMAT],
                                 spellTraits->m_name);
        if (spellTraits->m_karma > 0
            && target->getOwningSide() != m_currentSide)
            return formatString((*g_generalText)[GENERAL_TEXT_SPELL_FRIENDLY_TARGET_ONLY_FORMAT],
                                 spellTraits->m_name);
        if (getSpellWorkChance(spell, target->armyType,
                                  Heroes[m_currentSide], NULL) <= 0.0) {
            if (spell == SPELL_RESURRECTION || spell == SPELL_ANIMATE_DEAD
                || spell == SPELL_SACRIFICE)
                return formatString((*g_generalText)[GENERAL_TEXT_SPELL_NO_EFFECT_ON_TARGET_FORMAT],
                                     spellTraits->m_name, target->getName(2));
            else
                return formatString((*g_generalText)[GENERAL_TEXT_SPELL_IMMUNITY_FORMAT],
                                     target->getName(2), spellTraits->m_name);
        }
        return msg;
    } else {
        if (spell == SPELL_FIRE_WALL || spell == SPELL_FORCE_FIELD)
            return formatString((*g_generalText)[GENERAL_TEXT_SUMMON_NO_ROOM_FORMAT],
                                 spellTraits->m_name);
        return msg;
    }
}

VA(0x005a2c60, 0x9B)
DC_ADDRESS(0x151e54, 0x40)
MAC_ADDRESS(0x193238, 0x70)
void combatManager::displayFailureReason(ESpellId spell, const char* msg,
                                           long hex)
{
    m_combatWindow->combatMessage(getFailureReason(spell, msg, hex).c_str(),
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
static int handleSacrificeBeneficiary(message& msg)
{
    hero* castingHero =
        gpCombatManager->Heroes[gpCombatManager->m_currentSide];
    switch (msg.id) {
    case MESSAGE_MOUSE_MOVE: {
        long hex = gpCombatManager->getGridIndex(msg.codeX, msg.codeY);
        if (hex == g_sacrificeBeneficiaryLastIndex)
            break;
        TSkillMastery mastery = castingHero->getSpellLevel(
            SPELL_SACRIFICE, gpCombatManager->m_magicTerrain);
        g_sacrificeBeneficiaryLastIndex = hex;
        if (gpCombatManager->validSpellTarget(SPELL_SACRIFICE, mastery, hex,
                                              gpCombatManager->m_currentSide,
                                              true, 0)) {
            g_sacrificeBeneficiaryValidTarget = 1;
            gpMouseManager->setPointer(SPELL_SACRIFICE + 1,
                                       mouseManager::SPELL_SET);
            gpCombatManager->spellTargetMessage(SPELL_SACRIFICE, hex, true);
            gpCombatManager->checkChangeHighlighter(hex);
        } else {
            g_sacrificeBeneficiaryValidTarget = 0;
            gpMouseManager->setPointer(SELECT_NULL, mouseManager::COMBAT_SET);
            gpCombatManager->displayFailureReason(
                SPELL_SACRIFICE, (*g_generalText)[GENERAL_TEXT_CHOOSE_RESURRECTION_TARGET], hex);
            gpCombatManager->turnOffHighlighter(true);
        }
        break;
    }
    case MESSAGE_LEFT_BUTTON_DOWN:
        if (!g_sacrificeBeneficiaryValidTarget)
            break;
        gpCombatManager->m_nextActionGridIndex = g_sacrificeBeneficiaryLastIndex;
        g_sacrificeBeneficiaryLastIndex = -1;
        g_sacrificeBeneficiaryValidTarget = 0;
        msg.id = MESSAGE_WIDGET;
        msg.codeX = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    case MESSAGE_KEY_DOWN:
        if (msg.codeX != KEYCODE_ESCAPE)
            break;
    case MESSAGE_RIGHT_BUTTON_DOWN:
        gpCombatManager->m_nextAction = 0;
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
static int handleCastSacrifice(message& msg)
{
    hero* castingHero =
        gpCombatManager->Heroes[gpCombatManager->m_currentSide];
    switch (msg.id) {
    case MESSAGE_MOUSE_MOVE: {
        long hex = gpCombatManager->getGridIndex(msg.codeX, msg.codeY);
        if (hex == g_sacrificeLastIndex)
            break;
        TSkillMastery mastery = castingHero->getSpellLevel(
            SPELL_SACRIFICE, gpCombatManager->m_magicTerrain);
        g_sacrificeLastIndex = hex;
        if (gpCombatManager->validSpellTarget(SPELL_SACRIFICE, mastery, hex,
                                              gpCombatManager->m_currentSide,
                                              false, 0)
            && gpCombatManager->cell[hex].getArmy()
                != gpCombatManager->cell[gpCombatManager->m_nextActionGridIndex]
                       .getArmy()) {
            g_sacrificeIndexIsValid = 1;
            gpMouseManager->setPointer(SELECT_SACRIFICE, mouseManager::COMBAT_SET);
            gpCombatManager->spellTargetMessage(SPELL_SACRIFICE, hex, false);
            gpCombatManager->checkChangeHighlighter(hex);
        } else {
            g_sacrificeIndexIsValid = 0;
            gpMouseManager->setPointer(SELECT_NULL, mouseManager::COMBAT_SET);
            gpCombatManager->displayFailureReason(
                SPELL_SACRIFICE, (*g_generalText)[GENERAL_TEXT_CHOOSE_SACRIFICE_TARGET], hex);
            gpCombatManager->turnOffHighlighter(true);
        }
        break;
    }
    case MESSAGE_LEFT_BUTTON_DOWN:
        if (!g_sacrificeIndexIsValid)
            break;
        gpCombatManager->m_nextActionGridIndex2 = g_sacrificeLastIndex;
        g_sacrificeLastIndex = -1;
        g_sacrificeIndexIsValid = 0;
        msg.id = MESSAGE_WIDGET;
        msg.codeX = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    case MESSAGE_KEY_DOWN:
        if (msg.codeX != KEYCODE_ESCAPE)
            break;
    case MESSAGE_RIGHT_BUTTON_DOWN:
        gpCombatManager->m_nextAction = 0;
        g_sacrificeLastIndex = -1;
        g_sacrificeIndexIsValid = 0;
        msg.id = MESSAGE_WIDGET;
        msg.codeX = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    }
    return MESSAGE_DISPATCH_CONSUME;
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
// as an S_LPROC32 file-static procedure.
DC_ADDRESS(0x152240, 0x242)
static void markAreaHighlights(SpellID spell, TSkillMastery mastery, long hex)
{
    std::vector<army*> targets;
    unsigned char changed = 0;
    gpCombatManager->markAreaEffect(spell, hex, mastery, targets);
    for (int side = 0; side < 2; side++) {
        army* thisArmy = gpCombatManager->Armies[side];
        for (int i = 0; i < gpCombatManager->numArmies[side];
             i++, thisArmy++) {
            if (thisArmy->is(creatureImmobilized))
                continue;
            if (!gpCombatManager->validSpellTargetArmy(
                    spell, gpCombatManager->m_currentSide, thisArmy, true, 0))
                continue;
            if (thisArmy->setInsideAreaEffect(
                    gpCombatManager->ArmyEffected[side][i]))
                changed = 1;
        }
    }
    if (gConfig.m_showCombatMouseHex) {
        std::vector<long> hexes;
        if (spell == SPELL_BERSERK) {
            gpCombatManager->markBerserkAreaEffect(hex, mastery, hexes);
        } else {
            long radius = spell == SPELL_INFERNO ? 2 : 1;
            unsigned char includeCenter = spell != SPELL_FROST_RING;
            gpCombatManager->markAreaEffect(hex, radius, includeCenter,
                                              hexes);
        }
        int i = hexes.size();
        while (i--) {
            if (!combatManager::validHex(hexes[i]))
                continue;
            army* target = gpCombatManager->cell[hexes[i]].getArmy();
            if (target && !target->isInAreaHighlight())
                hexes.erase(hexes.begin() + i);
        }
        gpCombatManager->updateMouseGrid(hex, hexes, 1);
        changed = 1;
    }
    gpCombatManager->clearEffects();
    if (changed)
        gpCombatManager->drawFrame(true, true, false, 0, true, false);
}

// E:\gamedcs\spells.cpp:2133
// Inlined at both of its Complete call sites (the two exit arms of
// HandleCastSpell).
DC_ADDRESS(0x152484, 0xd4)
MAC_ADDRESS(0x193750, 0x90)
static void clearAreaHighlights()
{
    for (int side = 0; side < 2; side++) {
        army* thisArmy = gpCombatManager->Armies[side];
        for (int i = 0; i < gpCombatManager->numArmies[side];
             i++, thisArmy++) {
            if (!thisArmy->is(creatureImmobilized))
                thisArmy->setInsideAreaEffect(0);
        }
    }
}

DATA(0x00688324)
static long g_castSpellIndexToCastOn = -1;

VA(0x005a3070, 0x1D8)
DC_ADDRESS(0x152558, 0x262)
MAC_ADDRESS(0x1937e0, 0x148)
static int handleCastSpell(message& msg)
{
    gpCombatManager->doAnimations();
    switch (msg.id) {
    case MESSAGE_MOUSE_MOVE: {
        if (gpInputManager->peekEvent().id == MESSAGE_MOUSE_MOVE)
            break;
        long hex = gpCombatManager->getGridIndex(msg.codeX, msg.codeY);
        if (hex != g_castSpellIndexToCastOn)
            g_castSpellIndexToCastOn = updateSpellTarget(hex);
        break;
    }
    case MESSAGE_LEFT_BUTTON_DOWN:
        if (g_castSpellIndexToCastOn == -1)
            break;
        gpCombatManager->m_nextActionGridIndex = g_castSpellIndexToCastOn;
        msg.id = MESSAGE_WIDGET;
        msg.codeX = widget::WIDGET_END_DIALOG;
        clearAreaHighlights();
        g_castSpellIndexToCastOn = -1;
        return MESSAGE_DISPATCH_FORWARD;
    case MESSAGE_KEY_DOWN:
        if (msg.codeX != KEYCODE_ESCAPE)
            break;
    case MESSAGE_RIGHT_BUTTON_DOWN:
        gpCombatManager->m_nextAction = 0;
        msg.id = MESSAGE_WIDGET;
        msg.codeX = widget::WIDGET_END_DIALOG;
        g_castSpellIndexToCastOn = -1;
        clearAreaHighlights();
        return MESSAGE_DISPATCH_FORWARD;
    }
    return MESSAGE_DISPATCH_CONSUME;
}

DATA(0x00688328)
static long g_castWallIndexToCastOn = -1;

// E:\gamedcs\spells.cpp:2266
// THE WALL CASTS (Force Field / Fire Wall). The spell comes from the pending
// order's m_nextActionExtra; a valid hex draws the wall's own hexes on the
// mouse grid behind the "Show Combat Mouse Hex" preference, and Force Field
// is exempt from that; the refusal arm shows the failure reason.
// The refusal arm passes a temporary vector, binding it to the mutable
// reference as VC6 and the CE compiler allow (CodeWarrior rejects the
// binding); DC line 2328 attributes its construction, UpdateMouseGrid and
// both destructors to one row.
VA(0x005a3250, 0x31C)
DC_ADDRESS(0x1527bc, 0x258)
MAC_ADDRESS(0x193928, 0x2a8)  // retail order+handler call
static int handleCastWallSpell(message& msg)
{
    hero* castingHero =
        gpCombatManager->Heroes[gpCombatManager->m_currentSide];
    SpellID spell = static_cast<SpellID>(gpCombatManager->m_nextActionExtra) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */;
    gpCombatManager->doAnimations();
    switch (msg.id) {
    case MESSAGE_MOUSE_MOVE: {
        if (gpInputManager->peekEvent().id == MESSAGE_MOUSE_MOVE)
            break;
        long hex = gpCombatManager->getGridIndex(msg.codeX, msg.codeY);
        if (hex == g_castWallIndexToCastOn)
            break;
        TSkillMastery mastery = castingHero->getSpellLevel(
            spell, gpCombatManager->m_magicTerrain);
        if (gpCombatManager->validSpellTarget(static_cast<ESpellId>(spell), mastery, hex,
                                              gpCombatManager->m_currentSide,
                                              true, 0)) {
            g_castWallIndexToCastOn = hex;
            gpMouseManager->setPointer(spell + 1, mouseManager::SPELL_SET);
            gpCombatManager->spellTargetMessage(spell, hex, true);
            if (gConfig.m_showCombatMouseHex
                && spell != SPELL_FORCE_FIELD) {
                std::vector<long> hexes;
                gpCombatManager->markWallAreaEffect(hex, mastery, hexes);
                gpCombatManager->updateMouseGrid(hex, hexes, 0);
            }
        } else {
            g_castWallIndexToCastOn = -1;
            gpMouseManager->setPointer(SELECT_NULL, mouseManager::COMBAT_SET);
            gpCombatManager->displayFailureReason(
                static_cast<ESpellId>(spell) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */,
                (*g_generalText)[GENERAL_TEXT_SELECT_SPELL_TARGET], hex);
            if (gConfig.m_showCombatMouseHex
                && spell != SPELL_FORCE_FIELD) {
#if defined(HOMM3_TARGET_MAC)
                std::vector<long> hexes;
                gpCombatManager->updateMouseGrid(hex, hexes, 0);
#else
                gpCombatManager->updateMouseGrid(hex, std::vector<long>(), 0);
#endif
            }
        }
        break;
    }
    case MESSAGE_LEFT_BUTTON_DOWN:
        if (g_castWallIndexToCastOn == -1)
            break;
        gpCombatManager->m_nextActionGridIndex = g_castWallIndexToCastOn;
        msg.id = MESSAGE_WIDGET;
        msg.codeX = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    case MESSAGE_KEY_DOWN:
        if (msg.codeX != KEYCODE_ESCAPE)
            break;
    case MESSAGE_RIGHT_BUTTON_DOWN:
        gpCombatManager->m_nextAction = 0;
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
static int handleCastTeleport(message& msg)
{
    switch (msg.id) {
    case MESSAGE_MOUSE_MOVE: {
        long hex = gpCombatManager->getGridIndex(msg.codeX, msg.codeY);
        if (hex == g_castTeleportPreviousHex)
            break;
        hero* currentHero =
            gpCombatManager->Heroes[gpCombatManager->m_currentSide];
        if (gpCombatManager->validSpellTarget(
                SPELL_TELEPORT,
                currentHero->getSpellLevel(SPELL_TELEPORT,
                                              gpCombatManager->m_magicTerrain),
                hex, gpCombatManager->m_currentSide, true, 0)) {
            g_castTeleportArmyHex = hex;
            gpMouseManager->setPointer(SPELL_TELEPORT + 1,
                                       mouseManager::SPELL_SET);
            gpCombatManager->spellTargetMessage(SPELL_TELEPORT, hex, true);
            gpCombatManager->checkChangeHighlighter(hex);
        } else {
            g_castTeleportArmyHex = -1;
            gpMouseManager->setPointer(SELECT_NULL, mouseManager::COMBAT_SET);
            gpCombatManager->displayFailureReason(
                SPELL_TELEPORT, (*g_generalText)[GENERAL_TEXT_SELECT_SPELL_TARGET], hex);
            gpCombatManager->turnOffHighlighter(true);
        }
        g_castTeleportPreviousHex = hex;
        break;
    }
    case MESSAGE_LEFT_BUTTON_DOWN:
        if (g_castTeleportArmyHex == -1)
            break;
        gpCombatManager->m_nextActionGridIndex = g_castTeleportArmyHex;
        g_castTeleportPreviousHex = -1;
        g_castTeleportArmyHex = -1;
        msg.id = MESSAGE_WIDGET;
        msg.codeX = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    case MESSAGE_KEY_DOWN:
        if (msg.codeX != KEYCODE_ESCAPE)
            break;
    case MESSAGE_RIGHT_BUTTON_DOWN:
        gpCombatManager->m_nextAction = 0;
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
bool combatManager::isValidTeleport(const army* thisArmy, long newHex)
{
    int oldHex = thisArmy->gridIndex;
    if (newHex == oldHex)
        return false;
    if (!thisArmy->canFit(newHex, 0, NULL))
        return false;

    int mastery;
    hero* castingHero = Heroes[m_currentSide];
    if (castingHero)
        mastery = castingHero->getSpellLevel(SPELL_TELEPORT, m_magicTerrain);
    else
        mastery = 0;

    unsigned char hasLineOfSight = inLineOfSight(oldHex, newHex);
    unsigned char crossesMoat = m_moatOn
        && leftOfMoat(oldHex) != leftOfMoat(newHex);
    if (mastery < eMasteryAdvanced && crossesMoat)
        return false;
    if (mastery < eMasteryExpert && !hasLineOfSight)
        return false;
    return true;
}

// m_nextActionGridIndex already holds the hex the first click picked,
// so the cell pointer here is the SOURCE stack; `hex` is the candidate
// landing under the cursor.
VA(0x005a37d0, 0x17C)
DC_ADDRESS(0x152c80, 0x16c)
MAC_ADDRESS(0x193f0c, 0x214)
static int handleGetTeleportDestination(message& msg)
{
    switch (msg.id) {
    case MESSAGE_MOUSE_MOVE: {
        long hex = gpCombatManager->getGridIndex(msg.codeX, msg.codeY);
        if (hex == g_teleportHoverHex)
            break;
        long sourceHex = gpCombatManager->m_nextActionGridIndex;
        const hexcell* sourceCell = &gpCombatManager->cell[sourceHex];
        if (!gpCombatManager->validHex(sourceHex))
            break;
        army* sourceArmy = sourceCell->getArmy();
        if (gpCombatManager->isValidTeleport(sourceArmy, hex)) {
            g_teleportDestinationHex = hex;
            gpMouseManager->setPointer(SELECT_TELEPORT, mouseManager::COMBAT_SET);
            gpCombatManager->spellTargetMessage(SPELL_TELEPORT, hex, true);
        } else {
            g_teleportDestinationHex = -1;
            gpMouseManager->setPointer(SELECT_NULL, mouseManager::COMBAT_SET);
            gpCombatManager->m_combatWindow->combatMessage(
                (*g_generalText)[GENERAL_TEXT_INVALID_TELEPORT_DESTINATION], false, false);
        }
        g_teleportHoverHex = hex;
        break;
    }
    case MESSAGE_LEFT_BUTTON_DOWN:
        if (g_teleportDestinationHex == -1)
            break;
        gpCombatManager->m_nextActionGridIndex2 = g_teleportDestinationHex;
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
        gpCombatManager->m_nextAction = 0;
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
army* combatManager::findSpellTarget(ESpellId spell, long side, long hex,
                                     bool firstTarget,
                                     long creatureSpell)
{
    if (!validHex(hex))
        return NULL;
    army* target = NULL;
    switch (spell) {
    case SPELL_SACRIFICE:
        if (firstTarget)
            target = findResurrectionTarget(side, hex, creatureSpell);
        else
            target = cell[hex].getArmy();
        break;
    case SPELL_RESURRECTION:
        target = findResurrectionTarget(side, hex, creatureSpell);
        break;
    case SPELL_ANIMATE_DEAD:
        target = findAnimateDeadTarget(side, hex);
        break;
    default:
        target = cell[hex].getArmy();
        break;
    }
    return target;
}

// E:\gamedcs\spells.cpp:2645
// "Could this spell be aimed at this cell": three independent rules over
// one shared pair of exits.
// - The stack-targeting family (flag bits 4/5/6 and 17, the spells that
//   need a live or a dead stack): the finder plus a non-zero work chance
//   through validSpellTargetArmy.
// - The obstacle family (flag bit 8): its mastery ladder is a real switch
//   (retail's four-entry jump table: none/basic share one arm, advanced
//   has its own, expert accepts unconditionally). The advanced arm loads
//   the cell's attributes once and tests two bits.
// - The two wall spells walk their cells through the same screen: in
//   range, in neither invisible column, no obstacle on the cell, nobody
//   standing there. Force Field takes its cells from the obstacle-shape
//   rows (basic/expert picked by address); Fire Wall's come from
//   getSpellWallHex.
// DC proves the ValidSpellTargetArmy, GetSpellWallHex, InInvisibleColumn,
// HasArmy, GridY and RowIsOdd calls and records only `attributes` and
// `base_row_is_odd` as locals, so both flag tests index
// akSpellTraits[spellId] in place. Each wall arm returns inside its own
// block (DC 2718/2751, scope depth 3); with those returns the Fire Wall
// count `mastery < eMasteryAdvanced ? 2 : 3` takes retail's setge and
// register allocation, and the force-field shape uses the same less-than
// test. The cell pointer is named above the guards because retail
// computes &cell[hex] before the range and column tests. Mac retains
// findSpellTarget, validSpellTargetArmy and getSpellWallHex in this order.
// The original ValidSpellTarget/HasValidSpellTarget DC publics encode
// W4SpellID@@ and int index/side (H), unlike findSpellTarget's long
// side/hex (JJ); the bool result and firstTarget are native.
// Rejected: `2 + (mastery > eMasteryBasic)` for the Fire Wall count
// (99.74%, setg for setge). Before the function was exact, Mac's
// zero-or-one normalization as a nested `return callee(...) != 0` or as a
// conditional expression also scored lower.
VA(0x005a39c0, 0x2B4)
DC_ADDRESS(0x152edc, 0x228)
MAC_ADDRESS(0x1941f8, 0x3a4)  // order-map+arity
bool combatManager::validSpellTarget(ESpellId spellId, TSkillMastery mastery,
                                     int targetIndex,
                                     int castingSide,
                                     bool firstTarget,
                                     long creatureSpell)
{
    if (!validHex(targetIndex))
        return false;
    if (akSpellTraits[spellId].m_flags & 0x20070) {
        army* target = findSpellTarget(spellId, castingSide, targetIndex,
                                         firstTarget, creatureSpell);
        return target && validSpellTargetArmy(spellId, castingSide, target,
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
    } else if (spellId == SPELL_FIRE_WALL) {
        long wallCells = mastery < eMasteryAdvanced ? 2 : 3;
        for (long i = 0; i < wallCells; i++) {
            long hex = getSpellWallHex(targetIndex, i, m_currentSide);
            const hexcell* tcell = &cell[hex];
            if (!validHex(hex) || inInvisibleColumn(hex)
                || (tcell->attributes & hexcell::IS_OBSTACLIZED) || tcell->hasArmy())
                return false;
        }
        return true;
    } else if (spellId == SPELL_FORCE_FIELD) {
        const TObstacleInfo* shape = mastery < eMasteryAdvanced
            ? &s_wallObstacleInfo[0] : &s_wallObstacleInfo[1];
        const unsigned char baseRowIsOdd = rowIsOdd(gridY(targetIndex));
        for (long i = 0; i < shape->m_extraHexCount; i++) {
            long hex = targetIndex + shape->m_extraHexOffsets[i];
            if (baseRowIsOdd && !rowIsOdd(gridY(hex)))
                hex--;
            const hexcell* tcell = &cell[hex];
            if (!validHex(hex) || inInvisibleColumn(hex)
                || (tcell->attributes & hexcell::IS_OBSTACLIZED) || tcell->hasArmy())
                return false;
        }
        return true;
    }
    return true;
}

VA(0x005a3c80, 0x3A)
DC_ADDRESS(0x153104, 0x54)
MAC_ADDRESS(0x19459c, 0x3c)
bool combatManager::validSpellTargetArmy(SpellID spellId,
                                         int castingSide,
                                         const army* targetArmy,
                                         bool firstTarget,
                                         long creatureSpell) const
{
    return spellCastWorkChance(spellId, castingSide, targetArmy, false,
                               firstTarget, creatureSpell) > 0.0;
}

// DC's sole local is const hexcell& tcell.
VA(0x005a3cc0, 0x175)
DC_ADDRESS(0x153158, 0x1a0)
MAC_ADDRESS(0x1945d8, 0x1b0)
army* combatManager::findResurrectionTarget(int side, int hex,
                                              long creatureSpell)
{
    if (!validHex(hex))
        return NULL;
    const hexcell& tcell = cell[hex];
    if (tcell.hasArmy()) {
        army* target = tcell.getArmy();
        if (target->getOwningSide() != side)
            return NULL;
        if (!target->is(creatureAlive))
            return NULL;
        if (target->numTroops >= target->origNumTroops)
            return NULL;
        if (validSpellTargetArmy(SPELL_RESURRECTION, side, target, true,
                                 creatureSpell))
            return target;
        return NULL;
    }
    if (tcell.attributes & hexcell::IS_BLOCKED)
        return NULL;
    for (int i = tcell.m_bodiesInHex - 1; i >= 0; --i) {
        army* corpse = &Armies[tcell.deadArmyGroup[i]]
                              [tcell.deadArmyIndex[i]];
        if (tcell.deadArmyGroup[i] != side)
            continue;
        if (!corpse->is(creatureAlive))
            continue;
        if (tcell.deadPartOfDouble[i] == 0) {
            if (cell[hex + 1].hasArmy())
                continue;
            if (cell[hex + 1].attributes & hexcell::IS_BLOCKED)
                continue;
        }
        if (tcell.deadPartOfDouble[i] == 1) {
            if (cell[hex - 1].hasArmy())
                continue;
            if (cell[hex - 1].attributes & hexcell::IS_BLOCKED)
                continue;
        }
        if (validSpellTargetArmy(SPELL_RESURRECTION, side, corpse, true,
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
army* combatManager::findDemonicResurrectionTarget(int side, int hex)
{
    if (!validHex(hex))
        return NULL;
    hexcell* tcell = &cell[hex];
    if (tcell->attributes & hexcell::IS_BLOCKED)
        return NULL;
    if (tcell->hasArmy())
        return NULL;
    for (int i = tcell->m_bodiesInHex - 1; i >= 0; i--) {
        int deadSide = tcell->deadArmyGroup[i];
        int deadSlot = tcell->deadArmyIndex[i];
        if (deadSide != side)
            continue;
        if (!(Armies[deadSide][deadSlot].is(creatureAlive)))
            continue;
        if (tcell->deadPartOfDouble[i] == 0) {
            if (cell[hex + 1].hasArmy())
                continue;
            if (cell[hex + 1].attributes & hexcell::IS_BLOCKED)
                continue;
        }
        if (tcell->deadPartOfDouble[i] == 1) {
            if (cell[hex - 1].hasArmy())
                continue;
            if (cell[hex - 1].attributes & hexcell::IS_BLOCKED)
                continue;
        }
        return &Armies[deadSide][deadSlot];
    }
    return NULL;
}

VA(0x005a3f50, 0x171)
DC_ADDRESS(0x153400, 0x180)
MAC_ADDRESS(0x194888, 0x1ac)
army* combatManager::findAnimateDeadTarget(int side, int hex)
{
    if (!validHex(hex))
        return NULL;
    hexcell* tcell = &cell[hex];
    if (tcell->hasArmy()) {
        army* target = tcell->getArmy();
        if (target->getOwningSide() != side)
            return NULL;
        if (!target->is(creatureUndead))
            return NULL;
        if (target->numTroops >= target->origNumTroops)
            return NULL;
        if (validSpellTargetArmy(SPELL_ANIMATE_DEAD, side, target, true, 0))
            return target;
        return NULL;
    }
    if (tcell->attributes & hexcell::IS_BLOCKED)
        return NULL;
    for (int i = tcell->m_bodiesInHex - 1; i >= 0; --i) {
        army* corpse = &Armies[tcell->deadArmyGroup[i]]
                              [tcell->deadArmyIndex[i]];
        if (tcell->deadArmyGroup[i] != side)
            continue;
        if (!corpse->is(creatureUndead))
            continue;
        if (tcell->deadPartOfDouble[i] == 0) {
            if (cell[hex + 1].hasArmy())
                continue;
            if (cell[hex + 1].attributes & hexcell::IS_BLOCKED)
                continue;
        }
        if (tcell->deadPartOfDouble[i] == 1) {
            if (cell[hex - 1].hasArmy())
                continue;
            if (cell[hex - 1].attributes & hexcell::IS_BLOCKED)
                continue;
        }
        if (validSpellTargetArmy(SPELL_ANIMATE_DEAD, side, corpse, true, 0))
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
bool combatManager::hasValidSpellTarget(ESpellId spellId, TSkillMastery mastery,
                                        int castingSide,
                                        bool firstTarget,
                                        long creatureSpell)
{
    for (int hex = 0; hex < COMBAT_GRID_CELLS; hex++) {
        if (inInvisibleColumn(hex))
            continue;
        if (spellId == SPELL_CHAIN_LIGHTNING && cell[hex].hasArmy()
            && cell[hex].getArmy()->getOwningSide() == castingSide)
            continue;
        if (validSpellTarget(spellId, mastery, hex, castingSide, firstTarget,
                             creatureSpell))
            return true;
    }
    return false;
}

// The full CodeView class field lists mark these methods static.
// E:\gamedcs\spells.cpp:3103
DC_ADDRESS(0x153638, 0x54)
MAC_ADDRESS(0x194b48, 0x64)
tagPOINT combatManager::hexToPoint(long hex)
{
    long col = gridX(hex);
    long row = gridY(hex);
    tagPOINT point;
    point.x = col - (row + 1) / 2;
    point.y = col + row / 2;
    return point;
}

// E:\gamedcs\spells.cpp:3121
DC_ADDRESS(0x15368c, 0x48)
MAC_ADDRESS(0x194bac, 0x5c)
long combatManager::pointToHex(tagPOINT point)
{
    long col = (point.x + point.y + 1) / 2;
    long row = point.y - point.x;
    if (col > 0 && col < COMBAT_GRID_LAST_COLUMN && row >= 0
            && row < COMBAT_GRID_CELLS / COMBAT_GRID_ROW_STRIDE)
        return getHexIndex(col, row);
    return -1;
}

// E:\gamedcs\spells.cpp:3138
DC_ADDRESS(0x1536d4, 0x60)
MAC_ADDRESS(0x194c08, 0xd0)
long combatManager::getDistance(tagPOINT start, tagPOINT stop)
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
void combatManager::markAreaEffect(long hex, long radius,
                                     unsigned char includeCenter,
                                     std::vector<long>& hexes)
{
    tagPOINT center = hexToPoint(hex);
    tagPOINT point;
    for (point.x = center.x - radius; point.x <= center.x + radius; point.x++) {
        for (point.y = center.y - radius; point.y <= center.y + radius;
             point.y++) {
            if (getDistance(point, center) > radius)
                continue;
            long marked = pointToHex(point);
            if (!validHex(marked))
                continue;
            if (!includeCenter && marked == hex)
                continue;
            hexes.push_back(marked);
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
void combatManager::markBerserkAreaEffect(long hex, long mastery,
                                             std::vector<long>& hexes)
{
    tagPOINT center = hexToPoint(hex);
    tagPOINT point;
    for (point.x = center.x - g_berserkRadius[mastery];
         point.x <= center.x + g_berserkRadius[mastery]; point.x++) {
        for (point.y = center.y - g_berserkRadius[mastery];
             point.y <= center.y + g_berserkRadius[mastery]; point.y++) {
            if (getDistance(point, center) > g_berserkRadius[mastery])
                continue;
            long marked = pointToHex(point);
            if (!validHex(marked))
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
void combatManager::markWallAreaEffect(long targetHex,
                                          TSkillMastery mastery,
                                          std::vector<long>& result)
{
    int rows = mastery < eMasteryAdvanced ? 2 : 3;
    for (int i = 0; i < rows; i++) {
        long hex = getSpellWallHex(targetHex, i, m_currentSide);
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
void combatManager::markAreaEffect(long hex, long radius,
                                         unsigned char includeCenter,
                                         std::vector<army*>& targets)
{
    std::vector<long> hexes;
    markAreaEffect(hex, radius, includeCenter, hexes);
    clearEffects();
    int i = hexes.size();
    while (i-- > 0) {
        if (!validHex(hexes[i]))
            continue;
        army* target = cell[hexes[i]].getArmy();
        if (target == NULL)
            continue;
        if (target->is(creatureImmobilized))
            continue;
        if (ArmyEffected[target->group][target->index])
            continue;
        ArmyEffected[target->group][target->index] = true;
        targets.push_back(target);
    }
}

VA(0x005a4810, 0x10F)
DC_ADDRESS(0x1539fc, 0xee)
MAC_ADDRESS(0x195238, 0x188)
void combatManager::markBerserkAreaEffect(long hex, long mastery,
                                             std::vector<army*>& targets)
{
    std::vector<long> hexes;
    markBerserkAreaEffect(hex, mastery, hexes);
    clearEffects();
    int i = hexes.size();
    while (i-- > 0) {
        if (!validHex(hexes[i]))
            continue;
        army* target = cell[hexes[i]].getArmy();
        if (target == NULL)
            continue;
        if (target->is(creatureImmobilized))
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
void combatManager::markAreaEffect(SpellID spell, long hex, long mastery,
                                     std::vector<army*>& targets)
{
    if (spell == SPELL_BERSERK) {
        markBerserkAreaEffect(hex, mastery, targets);
        return;
    }
    long radius = (spell == SPELL_INFERNO) + 1;
    unsigned char includeCenter = spell != SPELL_FROST_RING;
    markAreaEffect(hex, radius, includeCenter, targets);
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
void combatManager::areaEffect(long targetCell, SpellID spellType,
                               long mastery, long power)
{
    hero* castingHero;
    unsigned char multipleTargets;
    spellEffect(akSpellTraits[spellType].m_effect, targetCell, 100, false);
    std::vector<army*> targets;
    int damage;
    markAreaEffect(spellType, targetCell, mastery, targets);
    long deaths = 0;
    army* victim = NULL;
    castingHero = Heroes[m_currentSide];
    multipleTargets = 0;
    int i = targets.size();
    while (i--) {
        army* target = targets[i];
        if (!spellCastWorks(spellType, m_currentSide, target, false, 0)) {
            ArmyEffected[target->group][target->index] = false;
            continue;
        }
        damage = computeSpellDamage(spellType, power, mastery, castingHero,
                                    target->getController(), target, 0);
        deaths += target->damage(damage);
        if (!victim)
            victim = target;
        else
            multipleTargets = 1;
    }
    if (victim) {
        if (multipleTargets) {
            damage = computeSpellDamage(spellType, power, mastery,
                                        castingHero, NULL, NULL, 0);
            damageMessage(akSpellTraits[spellType].m_name, 1, damage, NULL,
                           deaths);
        } else {
            damageMessage(akSpellTraits[spellType].m_name, 1, damage, victim,
                           deaths);
        }
        powEffect(eSpellEffectNone, 1);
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
void combatManager::armageddon(int level, int power)
{
    const TSpellTraits& spellTraits = akSpellTraits[SPELL_ARMAGEDDON];
    unsigned char damageDone;
    int i;
    clearEffects();
    damageDone = 0;

    { for (int side = 0; side < 2; side++) {
        { for (i = 0; i < numArmies[side]; i++) {
            if (spellCastWorks(SPELL_ARMAGEDDON, m_currentSide,
                               &Armies[side][i], false, 0)) {
                Armies[side][i].damage(computeSpellDamage(
                    SPELL_ARMAGEDDON, power, level, Heroes[m_currentSide],
                    Armies[side][i].getController(), &Armies[side][i], 0));
                damageDone = 1;
                ArmyEffected[side][i] = true;
            }
        } }
    } }

    if (!isQuickCombat()) {
        loadSpellEffect(spellTraits.m_effect);
        int maxFrames;
        if (m_powSprite)
            maxFrames = m_powSprite->GetNumFrames(0);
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
                        currentArmy->playSample(army::DIE_SAMPLE);
                    } else {
                        if (currentArmy->stdIcon->GetNumFrames(cs_wince)
                            > maxFrames)
                            maxFrames =
                                currentArmy->stdIcon->GetNumFrames(cs_wince);
                        currentArmy->currFrameType = cs_wince;
                        currentArmy->playSample(army::WINCE_SAMPLE);
                    }
                    currentArmy->currFrameIndex = 0;
                }
            } }
        } }

        const int twidth = m_powSprite->GetWidth();
        const int theight = m_powSprite->GetHeight();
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
            drawFrame(false, false, false, 100, true, true);
            if (m_powSprite && frame < m_powSprite->GetNumFrames(0)) {
                { for (int ty = 0; ty < ytiles; ty++) {
                    const int dy = ty * theight;
                    const int sh = theight <= 556 - dy
                        ? theight : 556 - dy;
                    { for (int tx = 0; tx < xtiles; tx++) {
                        const int dx = tx * twidth;
                        const int sw = twidth > 800 - dx
                            ? 800 - dx : twidth;
                        m_powSprite->DrawSpellEffect(
                            0, frame, 0, 0, sw, sh,
                            gpWindowManager->screenBitmap, dx, dy, false, false);
                    } }
                } }
            }
            updateCombatArea();
        } }
    }

    { for (int side = 0; side < 2; side++) {
        { for (i = 0; i < numArmies[side]; i++)
            Armies[side][i].m_showPowEffect = 0; }
    } }

    memset(bCreatureVanish, 0, sizeof(bCreatureVanish));
    bSomeCreaturesVanish = 0;
    unsigned char deaths = 0;
    { for (int side = 0; side < 2; side++) {
        { for (i = 0; i < numArmies[side]; i++) {
            army* currentArmy = &Armies[side][i];
            if (ArmyEffected[side][i] && currentArmy->numTroops == 0) {
                currentArmy->processDeath(0);
                // A siege weapon (creatureSiegeWeapon) killed here also
                // destroys the artifact its owner carries it as.
                if (currentArmy->is(creatureSiegeWeapon))
                    Heroes[side]->destroySiegeWeaponArtifact(
                        currentArmy->armyType);
                deaths = 1;
            }
        } }
    } }
    if (deaths)
        drawFrame(true, false, false, 0, true, false);
    if (bSomeCreaturesVanish)
        makeCreaturesVanish();
    if (damageDone
        && !isQuickCombat()) {
        long totalDamage = computeSpellDamage(
            SPELL_ARMAGEDDON, power, level, NULL, NULL, NULL, 0);
        sprintf(gText, (*g_generalText)[GENERAL_TEXT_COMBAT_ARMAGEDDON_DAMAGE_FORMAT], totalDamage);
        m_combatWindow->combatMessage(gText, true, false);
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
void combatManager::resetBoltAngle(SBolt* bolt)
{
    float wobble = 0;
    float angle;

    if (bolt->m_done)
        return;

    long dx = abs(bolt->m_destX - bolt->m_pixelX);
    long dy = abs(bolt->m_destY - bolt->m_pixelY);
    long remaining = static_cast<long>(sqrt(static_cast<double>(dx * dx + dy * dy)));
    if (remaining > bolt->m_totalLength) {
        bolt->m_progress = 0;
    } else {
        float progress;
        bolt->m_progress = (progress = static_cast<float>(bolt->m_totalLength - remaining))
            / static_cast<float>(bolt->m_totalLength);
    }

    if (bolt->m_startThickness != bolt->m_endThickness) {
        // The +-1 nudge is retail's: it biases the interpolation away
        // from zero so a taper of one pixel still moves.
        long span = bolt->m_endThickness - bolt->m_startThickness;
        if (span > 0)
            span++;
        else
            span--;
        long thickness = static_cast<long>(static_cast<float>(span)
                                           * bolt->m_progress)
            + bolt->m_startThickness;
        if (thickness < 1)
            thickness = 1;
        bolt->m_thickness = thickness;
    }

    bolt->m_spanFirst = -(bolt->m_thickness >> 1);
    bolt->m_spanLast = bolt->m_spanFirst + bolt->m_thickness - 1;

    long toX = bolt->m_destX - bolt->m_pixelX;
    long toY = bolt->m_destY - bolt->m_pixelY;
    angle = static_cast<float>(atan2(static_cast<double>(toX),
                                     static_cast<double>(toY)));
    bolt->m_angle = angle;
    wobble = static_cast<float>((bolt->m_angleDistortMin
                                 + bolt->m_angleDistortMax) / 200);
    wobble = (2.5 - bolt->m_progress) / 2.0 * wobble;
    bolt->m_distortedAngle = angle + wobble;

    if (bolt->m_angleDistortMin == 0 && bolt->m_angleDistortMax == 0)
        return;

    // A bolt only wanders once it has further to go than one and a
    // half segments - unless it was asked to wander always.
    if (static_cast<double>(remaining)
            > static_cast<double>(bolt->m_segmentLength) * 1.5
        || bolt->m_distortAlways) {
        float scaled;
        if (bolt->m_angleDistortMin == bolt->m_angleDistortMax)
            scaled = static_cast<float>(bolt->m_angleDistortMin) / 100.0f;
        else
            scaled = static_cast<float>(
                random(bolt->m_angleDistortMin,
                       bolt->m_angleDistortMax)) / 100.0f;
        float step = (2.0f - bolt->m_progress) / 1.5 * scaled;
        bolt->m_angle = step + bolt->m_angle;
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
void combatManager::drawBolt(SBolt* bolt, int drawLength)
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

    lastX = static_cast<long>(bolt->m_x);
    lastY = static_cast<long>(bolt->m_y);
    spanFirst = bolt->m_spanFirst;
    spanLast = bolt->m_spanLast;
    useThicknessStopOffset = random(7, 12);

    { for (i = 0; i < drawLength; i++) {
        bolt->m_x = static_cast<float>(
            sin(static_cast<double>(bolt->m_angle)) + bolt->m_x);
        bolt->m_y = static_cast<float>(
            cos(static_cast<double>(bolt->m_angle)) + bolt->m_y);
        bolt->m_pixelX = static_cast<long>(bolt->m_x);
        bolt->m_pixelY = static_cast<long>(bolt->m_y);
        if (bolt->m_pixelX < 0) {
            bolt->m_pixelX = 0;
            bolt->m_x = 0;
        }
        if (bolt->m_pixelX > 799) {
            bolt->m_pixelX = 799;
            bolt->m_x = 799;
        }
        if (bolt->m_pixelY < 0) {
            bolt->m_pixelY = 0;
            bolt->m_y = 0;
        }
        if (bolt->m_pixelY > 555) {
            bolt->m_pixelY = 555;
            bolt->m_y = 555;
        }

        x = bolt->m_pixelX;
        y = bolt->m_pixelY;
        if (bolt->m_pixelX == lastX) {
            if (bolt->m_pixelY == lastY)
                continue;
        }
        lastX = bolt->m_pixelX;
        lastY = bolt->m_pixelY;
        for (k = spanFirst; k <= spanLast; k++) {
            if (bolt->m_shallow)
                y = bolt->m_pixelY + k;
            else
                x = bolt->m_pixelX + k;
            if (!inCombatArea(x, y))
                continue;
            if (k < 0)
                fromEdge = k - spanFirst;
            else
                fromEdge = spanLast - k;

            switch (bolt->m_color) {
            case BOLT_COLOR_WHITE: {
                unsigned char* rgb = g_boltWhiteSpanColors[fromEdge];
                (gpWindowManager->screenBitmap->GetMap(0, 0) + y * 800)[x] =
                    static_cast<unsigned short>(
                        rgBto16(rgb[0], rgb[1], rgb[2]));
                break;
            }
            case BOLT_COLOR_GREEN: {
                unsigned char* rgb = g_boltGreenSpanColors[fromEdge];
                (gpWindowManager->screenBitmap->GetMap(0, 0) + y * 800)[x] =
                    static_cast<unsigned short>(
                        rgBto16(rgb[0], rgb[1], rgb[2]));
                break;
            }
            case BOLT_COLOR_SPECTRUM: {
                unsigned char* rgb = g_boltSpectrumColors[k - spanFirst];
                (gpWindowManager->screenBitmap->GetMap(0, 0) + y * 800)[x] =
                    static_cast<unsigned short>(rgBto16(
                        rgb[0], rgb[1], rgb[2]));
                break;
            }
            case BOLT_COLOR_SPECTRUM_REVERSED: {
                unsigned char* rgb = g_boltSpectrumColors[14 - (k - spanFirst)];
                (gpWindowManager->screenBitmap->GetMap(0, 0) + y * 800)[x] =
                    static_cast<unsigned short>(rgBto16(
                        rgb[0], rgb[1], rgb[2]));
                break;
            }
            case BOLT_COLOR_CHAIN_LIGHTNING:
                if (fromEdge == BOLT_SPAN_DEPTH_0)
                    color = rgBto16(255, 255, 255);
                else if (fromEdge == BOLT_SPAN_DEPTH_1)
                    color = rgBto16(240, 240, 255);
                else if (fromEdge == BOLT_SPAN_DEPTH_2)
                    color = rgBto16(224, 224, 255);
                else if (fromEdge == BOLT_SPAN_DEPTH_3)
                    color = rgBto16(216, 216, 255);
                else if (fromEdge == BOLT_SPAN_DEPTH_4)
                    color = rgBto16(200, 200, 255);
                else
                    color = rgBto16(192, 192, 255);
                (gpWindowManager->screenBitmap->GetMap(0, 0) + y * 800)[x] = color;
                break;
            default:
                // Anything outside the six special values is a raw
                // 16-bit pixel, written straight through.
                (gpWindowManager->screenBitmap->GetMap(0, 0) + y * 800)[x] =
                    static_cast<unsigned short>(bolt->m_color);
                break;
            }
        }

        remaining = abs(bolt->m_destY - bolt->m_pixelY)
            + abs(bolt->m_destX - bolt->m_pixelX);
        if (bolt->m_done) {
            if (remaining > bolt->m_closestDistance + 1 || remaining <= 2) {
                bolt->m_atDestination = 1;
                return;
            } else if (remaining < bolt->m_closestDistance) {
                bolt->m_closestDistance = remaining;
            }
        } else if (remaining < 15) {
            bolt->m_done = 1;
            bolt->m_closestDistance = remaining;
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
void combatManager::addBolt(SBolt* bolt, int sourceX, int sourceY,
                            int destX, int destY, int splitFrequency,
                            int startThickness, int endThickness,
                            int color, int angleDistortMin,
                            int angleDistortMax, int segmentLength,
                            int distortAlways)
{
    if (sourceX < 0)
        sourceX = 0;
    else if (sourceX > 799)
        sourceX = 799;
    if (sourceY < 0)
        sourceY = 0;
    else if (sourceY > 555)
        sourceY = 555;
    if (destX < 0)
        destX = 0;
    else if (destX > 799)
        destX = 799;
    if (destY < 0)
        destY = 0;
    else if (destY > 555)
        destY = 555;

    bolt->m_sourceX = sourceX;
    bolt->m_sourceY = sourceY;
    bolt->m_destX = destX;
    bolt->m_destY = destY;
    bolt->m_splitFrequency = splitFrequency;
    bolt->m_thickness = startThickness;
    bolt->m_startThickness = startThickness;
    bolt->m_endThickness = endThickness;
    bolt->m_color = color;
    bolt->m_angleDistortMin = angleDistortMin;
    bolt->m_angleDistortMax = angleDistortMax;
    bolt->m_segmentLength = segmentLength;
    bolt->m_x = static_cast<float>(sourceX);
    bolt->m_y = static_cast<float>(sourceY);
    bolt->m_pixelX = sourceX;
    bolt->m_pixelY = sourceY;
    bolt->m_startX = sourceX;
    bolt->m_startY = sourceY;
    bolt->m_atDestination = 0;
    bolt->m_done = 0;
    bolt->m_progress = 0;
    bolt->m_distortAlways = distortAlways;

    if (color == BOLT_COLOR_SPECTRUM || color == BOLT_COLOR_SPECTRUM_REVERSED) {
        if (sourceX > 0 && sourceX < 799)
            bolt->m_shallow = 0;
        else
            bolt->m_shallow = 1;
    } else {
        bolt->m_shallow = abs(destX - sourceX) > abs(destY - sourceY);
    }

    long dx = abs(destX - sourceX);
    long dy = abs(destY - sourceY);
    bolt->m_totalLength = static_cast<long>(
        sqrt(static_cast<double>(dx * dx + dy * dy)));
    resetBoltAngle(bolt);
}

// The bolt ANIMATOR: seed one bolt from the thirteen shape parameters,
// then repeatedly draw every live bolt, push the union of what moved to
// the screen, fork the bolts that still have room, and re-aim them all,
// until every one of them has reached its destination.

// THE WORKING SET is `new SBolt[25]` (SBolt has no destructor, so no array
// cookie).

// Both retail builds use sin(angle) for the fork's X offset and
// cos(angle) for Y, matching drawBolt's coordinate convention.
VA(0x005a5c20, 0x5C2)
DC_ADDRESS(0x154c50, 0x82c)
MAC_ADDRESS(0x196794, 0x80c)
void combatManager::doBolt(int handleResets, int sourceX, int sourceY,
                           int destX, int destY, int splitFrequency,
                           int maxSplitLength, int startThickness,
                           int endThickness, int color,
                           int angleDistortMin, int angleDistortMax,
                           int segmentLength, int drawsPerSegment,
                           int distortAlways, int delay, int flashLighten)
{
    if (isQuickCombat())
        return;

    if (handleResets)
        gpMouseManager->hidePointer();

    int complete = 0;
    // Quirk: drawsPerSegment is never read; this is 1 for every positive
    // segment length.
    int drawsPerSeg = (segmentLength - 1) / segmentLength + 1;
    int splitChanceTimes100 = splitFrequency * 100 / segmentLength;

    // A bolt fired leftwards wanders the other way, and the band is
    // normalised so the Random() below always gets a low-high pair.
    if (sourceX > destX) {
        angleDistortMin = -angleDistortMin;
        angleDistortMax = -angleDistortMax;
    }
    if (angleDistortMin > angleDistortMax) {
        int swap = angleDistortMax;
        angleDistortMax = angleDistortMin;
        angleDistortMin = swap;
    }

    SBolt* bolts = new SBolt[25];
    // Dreamcast spells.cpp:3998 records the project max helper.
    int halfThickness = max(startThickness, endThickness) >> 1;

    addBolt(bolts, sourceX, sourceY, destX, destY, splitFrequency,
            startThickness, endThickness, color, angleDistortMin,
            angleDistortMax, segmentLength, distortAlways);

    delay = static_cast<long>(
        static_cast<float>(delay)
        * combatManager::s_combatSpeedMod[gConfig.m_combatSpeed]);
    unsigned long delayTil = GameTime::get() + delay;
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
                    drawBolt(&bolts[i], segmentLength);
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

            GameTime::delayTil(delayTil);
            delayTil = GameTime::nextFrameTime(delayTil, delay);
            // DC 0x154ed8/0x154eec retain these facades.
            if (!gpCombatManager->scrollTo(updTLX, updTLY,
                    updBRX - updTLX + 1, updBRY - updTLY + 1,
                    true, true, true))
                gpCombatManager->updateCombatArea(updTLX, updTLY,
                    updBRX - updTLX + 1, updBRY - updTLY + 1);

            for (i = 0; i < maxBolt; i++)
                if (!bolts[i].m_atDestination)
                    complete = 0;
            if (complete)
                goto done;

            if (splitFrequency) {
                int maxBoltForThisCycle = maxBolt;
                for (i = 0; i < maxBoltForThisCycle; i++) {
                    if (!bolts[i].m_atDestination) {
                        int absDist = abs(bolts[i].m_destX - bolts[i].m_pixelX)
                            + abs(bolts[i].m_destY - bolts[i].m_pixelY);
                        if (maxBolt < 25 && absDist > segmentLength * 2
                            && random(0, splitChanceTimes100) < 100) {
                            // m_startX is the last fork's position, so the
                            // second test throttles how often one bolt can
                            // fork; a bolt that has never forked from the
                            // screen's left edge skips it outright.
                            if (bolts[i].m_startX == 0
                                || abs(bolts[i].m_startY - bolts[i].m_pixelY)
                                        + abs(bolts[i].m_startX
                                              - bolts[i].m_pixelX)
                                    >= splitFrequency * 0.75) {
                                bolts[i].m_startX = bolts[i].m_pixelX;
                                bolts[i].m_startY = bolts[i].m_pixelY;
                                float offset =
                                    static_cast<float>(random(50, 80))
                                    / 100.0f;
                                if (random(0, 1))
                                    offset = -offset;
                                float angle = bolts[i].m_distortedAngle;
                                angle += offset;
                                int drawLength = random(maxSplitLength >> 1,
                                                        maxSplitLength);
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
                                addBolt(&bolts[maxBolt], bolts[i].m_pixelX,
                                        bolts[i].m_pixelY, splitX, splitY,
                                        splitFrequency, splitThickness, 1,
                                        color,
                                        static_cast<long>(
                                            angleDistortMin * 0.66 - 20),
                                        static_cast<long>(
                                            angleDistortMax * 0.66 + 20),
                                        segmentLength,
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
                resetBoltAngle(&bolts[i]);
    } while (!complete);

done:
    delete [] bolts;

    if (handleResets) {
        drawFrame(true, false, false, 0, true, false);
        // The caster's own attack animation is flushed to its last
        // frame before the pointer comes back, so the stack is not
        // left frozen mid-swing behind the bolt.
        army* currentArmy = getCurrentArmy();
        if (currentArmy->m_monFrameInfo.m_attackFrames) {
            long frames;
            CSprite* icon = currentArmy->stdIcon;
            frames = icon->GetNumFrames(currentArmy->currFrameType);
            long frameDelay = currentArmy->m_monFrameInfo.m_attackStartCycleTime / frames;
            while (currentArmy->currFrameIndex < frames) {
                if (currentArmy->currFrameIndex == frames - 1)
                    drawFrame(false, true, false, frameDelay, true, true);
                else
                    drawFrame(true, true, false, frameDelay, true, true);
                currentArmy->currFrameIndex++;
            }
            {
                CSprite* icon = currentArmy->stdIcon;
                currentArmy->currFrameIndex =
                    icon->GetNumFrames(currentArmy->currFrameType) - 1;
            }
        }
        gpMouseManager->showPointer(false);
    }
}

VA(0x005a61f0, 0x163)
DC_ADDRESS(0x15547c, 0x1e8)
MAC_ADDRESS(0x196fa0, 0x198)
int combatManager::getNextChainLightningTarget(army* lastTargetArmy,
                                                int useSRandom)
{
    int bestDist = 999999;
    int bestIndex = -1;
    int curX = lastTargetArmy->midX();
    int curY = lastTargetArmy->midY();
    for (int side = 0; side < 2; side++) {
        for (int i = 0; i < numArmies[side]; i++) {
            army* target = &Armies[side][i];
            if (ArmyEffected[side][i])
                continue;
            if (useSRandom) {
                if (!spellCastWorks(SPELL_CHAIN_LIGHTNING, 1 - side, target, false, 0))
                    continue;
            } else {
                if (spellCastWorkChance(SPELL_CHAIN_LIGHTNING, 1 - side,
                                       target, false, true, 0) <= 0.0f)
                    continue;
            }
            int dx = abs(target->midX() - curX);
            int dy = abs(target->midY() - curY);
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
void combatManager::chainLightning(int index, int level, int power)
{
    clearEffects();
    gpMouseManager->hidePointer();

    long baseDamage = computeSpellDamage(SPELL_CHAIN_LIGHTNING, power, level,
                                         NULL, NULL, NULL, 0);
    int currentDamage = baseDamage;
    int totalKilled = 0;
    // Not initialised: the pen is only ever read on an iteration after the
    // one that stamps it.
    int curX;
    int curY;

    { for (int i = 0; i < g_chainLightningTargets[level]; i++) {
        if (validHex(index)) {
            army* target = cell[index].getArmy();
            if (!isQuickCombat()) {
                if (i == 0) {
                    spellEffect(eSpellEffectChainLightning_Bolt, target, 0,
                                false);
                    curX = target->midX();
                    curY = target->midY();
                } else {
                    const int destX = target->midX();
                    long destY = target->midY();
                    const int dx = destX - curX;
                    const int dy = destY - curY;
                    long distance = static_cast<long>(
                        sqrt(static_cast<double>(
                            dx * dx + dy * dy)))
                        / 10;
                    const int segmentLength = limit(8, distance, 30);
                    doBolt(0, curX, curY, destX, destY, 0, 80, 9, 2,
                           BOLT_COLOR_CHAIN_LIGHTNING, 10, 80,
                           segmentLength, (segmentLength > 20) + 2, 0, 0,
                           0);
                    curX = destX;
                    curY = destY;
                    GameTime::delay(static_cast<long>(
                        combatManager::s_combatSpeedMod[gConfig.m_combatSpeed]
                        * 100.0f));
                    drawFrame(true, false, false, 0, true, false);
                }
                if (i <= 2 && target->getOwningSide() == m_currentSide)
                    PlayDoh[m_currentSide] = 1;
            }
            totalKilled += target->damage(modifySpellDamage(
                currentDamage, SPELL_CHAIN_LIGHTNING, Heroes[m_currentSide],
                target->getController(), target, 0));
            ArmyEffected[target->getOwningSide()][target->index] = true;
            index = getNextChainLightningTarget(target, 1);
            if (index == -1)
                break;
            currentDamage /= 2;
        }
    } }

    { for (int side = 0; side < 2; side++) {
        { for (int i = 0; i < numArmies[side]; i++)
            Armies[side][i].m_showPowEffect = ArmyEffected[side][i]; }
    } }

    long shownDamage = modifySpellDamage(
        baseDamage, SPELL_CHAIN_LIGHTNING, Heroes[m_currentSide],
        Heroes[1 - m_currentSide], NULL, 0);
    powEffect(akSpellTraits[SPELL_CHAIN_LIGHTNING].m_effect, 1);
    damageMessage(akSpellTraits[SPELL_CHAIN_LIGHTNING].m_name, 1,
                   shownDamage, NULL, totalKilled);
    drawFrame(true, false, false, 0, true, false);
    gpMouseManager->showPointer(false);
}

VA(0x005a66b0, 0x14)
DC_ADDRESS(0x155a08, 0x18)
MAC_ADDRESS(0x1975a4, 0x28)
void combatManager::clearEffects()
{
    memset(ArmyEffected, 0, sizeof(ArmyEffected));
}

// The mass-spell applier ClearEffects clears `effected` for, and the
// body is what slices that row: it rolls the cast separately per stack
// through SpellCastWorks and records the ones that took it.
VA(0x005a66d0, 0xE5)
DC_ADDRESS(0x155a20, 0x108)
MAC_ADDRESS(0x1975cc, 0xec)
// Original SetMassSpellInfluence public proves TSkillMastery for level.
// Complete retains its integer monster selector (including values 2/3).
void combatManager::setMassSpellInfluence(const hero* castingHero, SpellID spell,
                                          TSkillMastery level, long power,
                                          long castingSide,
                                          long creatureSpell)
{
    clearEffects();
    for (int side = 0; side < 2; side++) {
        for (int i = 0; i < numArmies[side]; i++) {
            if (Armies[side][i].getSpellTime(SPELL_HYPNOTIZE))
                continue;
            if (spellCastWorks(spell, castingSide, &Armies[side][i], false,
                               creatureSpell)) {
                Armies[side][i].setSpellInfluence(spell, power, level,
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
void combatManager::showMassSpell(bool (&effected)[2][20],
                                  int spellEffect, bool showWince)
{
    int frames;
    if (!isQuickCombat()) {
        loadSpellEffect(spellEffect);
        if (m_powSprite)
            frames = m_powSprite->GetNumFrames(0);
        else
            frames = 0;
        for (int side = 0; side < 2; side++) {
            for (int i = 0; i < numArmies[side]; i++) {
                army& stack = Armies[side][i];
                if (effected[side][i] && m_powSprite)
                    stack.m_showPowEffect = 1;
                if (showWince && effected[side][i]
                    && stack.currFrameType != cs_wince) {
                    if (stack.numTroops <= 0) {
                        if (stack.stdIcon->GetNumFrames(cs_death) > frames)
                            frames = stack.stdIcon->GetNumFrames(cs_death);
                        stack.playSample(army::DIE_SAMPLE);
                    } else {
                        if (stack.stdIcon->GetNumFrames(cs_wince) > frames)
                            frames = stack.stdIcon->GetNumFrames(cs_wince);
                        stack.playSample(army::WINCE_SAMPLE);
                    }
                }
            }
        }
        { for (int side = 0; side < 2; side++) {
            for (int i = 0; i < numArmies[side]; i++) {
                army& stack = Armies[side][i];
                if (showWince && effected[side][i]) {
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
        playImmEffect(g_spellEffectTraits[spellEffect].m_immName, 1);
        { for (int frame = 0; frame < frames; frame++) {
            { for (int side = 0; side < 2; side++) {
                for (int i = 0; i < numArmies[side]; i++) {
                    army& stack = Armies[side][i];
                    if (showWince && effected[side][i]) {
                        int sequence = stack.currFrameType;
                        if (stack.currFrameIndex
                            < stack.stdIcon->GetNumFrames(sequence) - 1) {
                            stack.currFrameIndex++;
                        } else if (sequence == cs_wince) {
                            stack.currFrameType = cs_wait;
                            stack.currFrameIndex = 0;
                        }
                    }
                    if (m_powSprite
                        && frame + 1 < m_powSprite->GetNumFrames(0))
                        m_powFrameIndex = frame;
                }
            } }
            drawFrame(true, false, false, 100, true, true);
        } }
        { for (int side = 0; side < 2; side++) {
            for (int i = 0; i < numArmies[side]; i++)
                Armies[side][i].m_showPowEffect = 0;
        } }
    }

    int anyDied = 0;
    memset(bCreatureVanish, 0, sizeof(bCreatureVanish));
    bSomeCreaturesVanish = 0;
    for (int side = 0; side < 2; side++) {
        for (int i = 0; i < numArmies[side]; i++) {
            army& stack = Armies[side][i];
            if (effected[side][i] && stack.numTroops == 0) {
                stack.processDeath(0);
                if (stack.is(creatureSiegeWeapon))
                    Heroes[side]->destroySiegeWeaponArtifact(
                        stack.armyType);
                anyDied = 1;
            }
        }
    }
    if (anyDied)
        drawFrame(true, false, false, 0, true, false);
    if (bSomeCreaturesVanish)
        makeCreaturesVanish();
    checkRebirth();
}

VA(0x005a6c70, 0x405)
DC_ADDRESS(0x155f0c, 0x370)
MAC_ADDRESS(0x197c40, 0x4c4)
void combatManager::mirrorImage(int targetIndex, int level)
{
    if (!validHex(targetIndex))
        return;
    army* source = cell[targetIndex].getArmy();
    long hex;
    {
        for (int distance = 1; distance < 11; distance++) {
            {
                for (int sourceHexCount = 0; sourceHexCount < 2; sourceHexCount++) {
                    int sourceHexIndex;
                    if (sourceHexCount == 0) {
                        sourceHexIndex = source->gridIndex;
                    } else {
                        if (!source->is(creatureDoubleWide))
                            continue;
                        sourceHexIndex =
                            source->gridIndex + source->offsetToFront(-1);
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
                                    hex = getAdjacentCellIndexNoArmy(hex, dir);
                                    if (validHex(hex) && !inInvisibleColumn(hex) &&
                                        source->canFit(hex, 0, NULL)) {
                                        addArmy(m_currentSide, source->armyType,
                                                source->numTroops, hex,
                                                creatureClone, 0);
                                        army* mirror = cell[hex].getArmy();
                                        mirror->m_monInfo.attributes |= creatureSummoned;
                                        mirror->m_roundsLeftBeforeVanish =
                                            Heroes[m_currentSide]->getSpellDurationBonus()
                                            + m_spellPower[m_currentSide];
                                        source->m_mirrorDestIndex = mirror->index;
                                        mirror->m_mirrorSourceIndex = source->index;
                                        long dx = cell[source->gridIndex].refX
                                            - cell[mirror->gridIndex].refX;
                                        long dy = cell[source->gridIndex].refY
                                            - cell[mirror->gridIndex].refY;
                                        resetLimitCreature();
                                        markCreatureEffect(cell[hex].armyGroup,
                                                           cell[hex].armyIndex);
                                        markCreatureEffect(cell[targetIndex].armyGroup,
                                                           cell[targetIndex].armyIndex);
                                        computeMaxExtent();
                                        {
                                            for (int frame = 0; frame < 16; frame++) {
                                                mirror->xSpecialMod = dx * (16 - frame) / 16;
                                                mirror->ySpecialMod = dy * (16 - frame) / 16;
                                                drawFrame(true, true, false, 50, true, true);
                                            }
                                        }
                                        mirror->xSpecialMod = 0;
                                        mirror->ySpecialMod = 0;
                                        updateGrid(0, 1);
                                        drawFrame(true, false, false, 0, true, false);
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
    normalDialog((*g_generalText)[GENERAL_TEXT_MIRROR_IMAGE_FAILED],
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

// The traits copy uses the canonical m_monInfo aggregate assignment. DC's
// col/row_picker/hex scopes and lines 4729..4739 support the nested search
// with a found test inside the picker's lifetime; both loops are ordinary
// while(1) loops.

// The message is built on the temporary, not through a named local.
VA(0x005a7080, 0x29A)
DC_ADDRESS(0x15627c, 0x248)
MAC_ADDRESS(0x198104, 0x2d8)  // order-map+arity
void combatManager::summonElemental(SpellID spell, TCreatureType monType,
                                    int spellPower, int level)
{
    army summoned;
    summoned.initClean();
    summoned.m_monInfo = akCreatureTypeTraits[monType];
    int leftColumn = 1;
    int rightColumn = 15;
    summoned.group = m_currentSide;
    summoned.index = -1;
    summoned.facing = 1 - m_currentSide;
    int hex = -1;
    while (1) {
        int column = leftColumn;
        if (m_currentSide)
            column = rightColumn;
        {
            TPickANumber picker(0, 10);
            while (1) {
                int pick = picker.pick();
                const int candidate = getHexIndex(column, pick);
                if (pick >= 0 && summoned.canFit(candidate, 0, NULL))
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
    SummonedElemental[m_currentSide] = monType;
    if (shouldLowerDoor(&summoned, hex)) {
        drawFrame(true, false, false, 0, true, false);
        lowerDoor();
    }
    int count = akSpellTraits[spell].m_mastery_bonus[level] * spellPower;
    if (!isQuickCombat()) {
        m_combatWindow->combatMessage(
            formatString((*g_generalText)[GENERAL_TEXT_SUMMON_CREATURES_FORMAT],
                          Heroes[m_currentSide]->name, count,
                          getArmyName(monType, count))
                .c_str(),
            true, false);
    }
    addArmy(m_currentSide, monType, count, hex, creatureSummoned, 1);
}

// DC spells.cpp:4815 proves hexcell& with long group/index (side/slot here).
VA(0x005a7320, 0x68)
DC_ADDRESS(0x1565e4, 0xa8)
MAC_ADDRESS(0x1983dc, 0x90)
void combatManager::removeCorpse(hexcell& hex, long side, long slot)
{
    int i;
    for (i = 0; i < hex.m_bodiesInHex; i++) {
        if (hex.deadArmyGroup[i] == side && hex.deadArmyIndex[i] == slot)
            break;
    }
    for (; i < hex.m_bodiesInHex; i++) {
        hex.deadArmyGroup[i] = hex.deadArmyGroup[i + 1];
        hex.deadArmyIndex[i] = hex.deadArmyIndex[i + 1];
        hex.deadPartOfDouble[i] = hex.deadPartOfDouble[i + 1];
    }
    hex.deadArmyGroup[i] = -1;
    hex.deadArmyIndex[i] = -1;
    hex.m_bodiesInHex--;
}

// Original: combatManager::remove_corpse; spells.cpp:4838
// Inlined in both resurrection paths.
DC_ADDRESS(0x15668c, 0x6a)
MAC_ADDRESS(0x19846c, 0x80)
void combatManager::removeCorpse(army* corpse)
{
    removeCorpse(cell[corpse->gridIndex], corpse->group,
                corpse->index);
    if (corpse->is(creatureDoubleWide))
        removeCorpse(cell[corpse->getSecondGridIndex()],
                    corpse->group, corpse->index);
}

// The Pit Lord's raise: the corpse leaves the grid and a fresh Demon
// stack takes its cell. DC records the SAMPLE2 local as sound; quick combat
// leaves it uninitialized. DC spells.cpp:4858..4859 calls
// get_resurrection_size before loading the corpse's original index.
VA(0x005a7390, 0x1CB)
DC_ADDRESS(0x1566f8, 0x148)
MAC_ADDRESS(0x1984ec, 0x200)
void combatManager::demonicResurrection(const army* caster, army* target)
{
    SAMPLE2 sound;
    if (!isQuickCombat())
        sound = loadPlaySample(
            DATA_COMPGEN(0x00660af4, resurrectSampleName, "Resurect.wav"));

    removeCorpse(target);

    long raised = caster->getResurrectionSize(target);
    long origPosition = target->m_originalIndex;
    army* demons = addArmy(caster->getControllingSide(),
                           eCreatureDemon, raised,
                           target->gridIndex, 0, 1);
    demons->m_originalIndex = origPosition;
    resetLimitCreature();
    if (!isQuickCombat()) {
        updateGrid(0, 1);
        drawFrame(true, false, false, 0, true, false);
        if (raised != 1)
            sprintf(gText, g_generalText->GetText(GENERAL_TEXT_UNDEAD_RISE_MANY_FORMAT), raised,
                    demons->getName(raised));
        else
            sprintf(gText, g_generalText->GetText(GENERAL_TEXT_UNDEAD_RISE_ONE_FORMAT), raised,
                    demons->getName(raised));
        m_combatWindow->combatMessage(gText, true, false);
        waitEndSample(sound, -1);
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
void combatManager::resurrect(army* targetArmy, long hitPointsResurrected,
                              bool temporary)
{
    long hex = targetArmy->gridIndex;
    long oldCount = targetArmy->numTroops;
    long total = hitPointsResurrected
                 + (oldCount == 0 ? 0 : targetArmy->getTotalHitPoints(false));
    targetArmy->numTroops =
        (targetArmy->m_monInfo.hitPoints + total - 1) / targetArmy->m_monInfo.hitPoints;
    targetArmy->m_topCreatureDamage =
        targetArmy->numTroops * targetArmy->m_monInfo.hitPoints - total;
    if (targetArmy->numTroops > targetArmy->origNumTroops) {
        targetArmy->numTroops = targetArmy->origNumTroops;
        targetArmy->m_topCreatureDamage = 0;
    }

    if (temporary) {
        targetArmy->numTroopsBattleResurrected +=
            targetArmy->numTroops - oldCount;
        targetArmy->numTroopsBattleResurrected =
            min(targetArmy->numTroopsBattleResurrected,
                     targetArmy->origNumTroops);
    }

    if (oldCount <= 0) {
        targetArmy->addAura();
        placeArmyInGrid(*targetArmy, hex);
        removeCorpse(targetArmy);
    }
    if (targetArmy->facing != 1 - targetArmy->group)
        targetArmy->turn(false);

    if (!isQuickCombat()) {
        // DC's only named local is hex: each use recomputes the raised count.
        if (targetArmy->numTroops - oldCount != 1)
            sprintf(gText, g_generalText->GetText(GENERAL_TEXT_UNDEAD_RISE_MANY_FORMAT),
                    targetArmy->numTroops - oldCount,
                    targetArmy->getName(targetArmy->numTroops - oldCount));
        else
            sprintf(gText, g_generalText->GetText(GENERAL_TEXT_UNDEAD_RISE_ONE_FORMAT),
                    targetArmy->numTroops - oldCount,
                    targetArmy->getName(targetArmy->numTroops - oldCount));
        m_combatWindow->combatMessage(gText, true, false);

        int effect = akSpellTraits[SPELL_RESURRECTION].m_effect;
        loadSpellEffect(effect);
        long powFrames = m_powSprite ? m_powSprite->GetNumFrames(0) : 0;
        long deathFrames =
            targetArmy->stdIcon->GetNumFrames(cs_death);
        long frames = max(powFrames, deathFrames);
        targetArmy->m_showPowEffect = 1;
        playImmEffect(g_spellEffectTraits[effect].m_immName, 1);
        for (long i = 0; i < frames; i++) {
            m_powFrameIndex = i;
            if (targetArmy->currFrameType == cs_death) {
                if (i < deathFrames) {
                    targetArmy->currFrameIndex = deathFrames - i - 1;
                } else {
                    targetArmy->currFrameType = cs_wait;
                    targetArmy->currFrameIndex = 0;
                }
            }
            drawFrame(true, false, false, 100, true, true);
        }
    }

    targetArmy->m_monInfo.attributes &= ~creatureImmobilized;
    targetArmy->m_showPowEffect = 0;
    drawFrame(true, false, false, 0, true, false);
}

// E:\gamedcs\spells.cpp:4984
// Dreamcast's helper boundary and nine-statement body are preserved here;
// inlined into CastSpell. The original DC public encodes W4SpellID and
// W4TSkillMastery.
DC_ADDRESS(0x156a68, 0x84)
MAC_ADDRESS(0x198aa0, 0xd8)
inline void combatManager::resurrect(ESpellId spell, int targetHex,
                                     int power, TSkillMastery mastery,
                                     const hero* castingHero)
{
    army* targetArmy =
        findResurrectionTarget(spell, m_currentSide, targetHex, false);
    if (targetArmy) {
        long hitPointsResurrected =
            akSpellTraits[spell].m_mastery_bonus[mastery]
            + akSpellTraits[spell].m_power_factor * power;
        hitPointsResurrected += castingHero->getHeroSpellBonus(
            spell, targetArmy->m_monInfo.level, hitPointsResurrected);
        bool temporary =
            spell == SPELL_RESURRECTION && mastery < eMasteryAdvanced;
        resurrect(targetArmy, hitPointsResurrected, temporary);
    }
}

// E:\gamedcs\spells.cpp:5041
// Dreamcast emits this inline helper separately and CastSpell calls it at
// line 1713; Complete inlines it. The unused spellId parameter is kept
// because CodeView and the decorated Dreamcast signature both prove it.
// Retail loads the singular/plural noun in two branch arms (castSpell
// +0x2178), so the ternary selects between two GetText calls.
DC_ADDRESS(0x156aec, 0xa8)
MAC_ADDRESS(0x198b78, 0x144)
inline void combatManager::showSpellCastFailure(army* targetArmy, int spellId)
{
    if (!isQuickCombat()) {
        SAMPLE2 sample = loadPlaySample(DATA_COMPGEN(
            0x00688440, magicResistanceSampleName, "MagicRes.wav"));
        sprintf(gText, g_generalText->GetText(GENERAL_TEXT_MAGIC_RESISTANCE_FORMAT),
                targetArmy->getName(),
                targetArmy->numTroops == 1 ? g_generalText->GetText(145)
                                             : g_generalText->GetText(144));
        m_combatWindow->combatMessage(gText, true, false);
        spellEffect(eSpellEffectMagicResistance, targetArmy, 100, false);
        waitEndSample(sample, -1);
    }
}

VA(0x005a7890, 0x4D)
DC_ADDRESS(0x156b94, 0x9c)
MAC_ADDRESS(0x198cbc, 0x5c)
long combatManager::computeSpellDamage(SpellID spell, long spellPower, long mastery,
                                       hero* castingHero, hero* targetHero,
                                       const army* target, unsigned char printResult) const
{
    long damage = akSpellTraits[spell].m_mastery_bonus[mastery]
        + akSpellTraits[spell].m_power_factor * spellPower;
    return modifySpellDamage(damage, spell, castingHero, targetHero, target,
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
long combatManager::modifySpellDamage(long baseDamage, SpellID spellType,
                                      const hero* castingHero,
                                      const hero* affectedHero,
                                      const army* targetArmy,
                                      unsigned char printResult) const
{
    long damage = baseDamage;
    if (castingHero)
        damage = const_cast<hero*>(castingHero)->modifySpellDamage(
            spellType, baseDamage, targetArmy);
    if (targetArmy) {
        // Native ModifySpellDamage keeps its int spell formal; the creature
        // modifier independently takes the SpellID enum.
        damage = ::modifySpellDamage(
            damage, static_cast<ESpellId>(spellType) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */,
                                     targetArmy->armyType);
        damage = modifySpellDamageForSpells(damage, spellType, targetArmy);
        if (printResult && damage != baseDamage
            && !isQuickCombat()) {
            std::string message;
            long delta = damage - baseDamage;
            if (delta < 0) {
                if (targetArmy->numTroops == 1)
                    message = formatString(
                        (*g_generalText)[GENERAL_TEXT_COMBAT_SPELL_DAMAGE_LOWERED_ONE_FORMAT],
                        targetArmy->getName(),
                        -delta);
                else
                    message = formatString(
                        (*g_generalText)[GENERAL_TEXT_COMBAT_SPELL_DAMAGE_LOWERED_MANY_FORMAT],
                        targetArmy->getName(),
                        -delta);
            } else {
                if (targetArmy->numTroops == 1)
                    message = formatString(
                        (*g_generalText)[GENERAL_TEXT_COMBAT_SPELL_DAMAGE_RAISED_ONE_FORMAT],
                        targetArmy->getName(),
                        delta);
                else
                    message = formatString(
                        (*g_generalText)[GENERAL_TEXT_COMBAT_SPELL_DAMAGE_RAISED_MANY_FORMAT],
                        targetArmy->getName(),
                        delta);
            }
            m_combatWindow->combatMessage(message.c_str(), true, false);
        }
    }
    return damage;
}

VA(0x005a7bb0, 0xC5)
DC_ADDRESS(0x156dc4, 0xfe)
MAC_ADDRESS(0x199074, 0x15c)
long combatManager::modifySpellDamageForSpells(long damage, SpellID spell,
                                               const army* target) const
{
    if (!target)
        return damage;
    if ((akSpellTraits[spell].m_schoolBits & eSchoolEarth)
        && target->getSpellTime(SPELL_PROTECTION_FROM_EARTH))
        return static_cast<long>(static_cast<float>(damage)
                                 * target->protectionFromEarthFactor);
    if ((akSpellTraits[spell].m_schoolBits & eSchoolAir)
        && target->getSpellTime(SPELL_PROTECTION_FROM_AIR))
        return static_cast<long>(static_cast<float>(damage)
                                 * target->protectionFromAirFactor);
    if ((akSpellTraits[spell].m_schoolBits & eSchoolFire)
        && target->getSpellTime(SPELL_PROTECTION_FROM_FIRE))
        return static_cast<long>(static_cast<float>(damage)
                                 * target->protectionFromFireFactor);
    if ((akSpellTraits[spell].m_schoolBits & eSchoolWater)
        && target->getSpellTime(SPELL_PROTECTION_FROM_WATER))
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
void combatManager::earthquake(int level)
{
    // DC records damage[8] at procedure scope; initialization follows the shake.
    int counts[kNumWallTargets];
    if (!isQuickCombat()) {
        gpMouseManager->hidePointer();
        SaveScreenPostGrid->Grab(gpWindowManager->screenBitmap, 0, 0);
        const int shakeDelay = static_cast<int>(
            combatManager::s_combatSpeedMod[gConfig.m_combatSpeed] * 15.0f);
        for (int pass = 0; pass < 3; ++pass) {
            for (int step = 0; step < 15; step++) {
                unsigned long shakeTil = GameTime::get() + shakeDelay;
                pollSound();
                SaveScreenPostGrid->Draw(0, 0, SaveScreenPostGrid->GetWidth(), SaveScreenPostGrid->GetHeight(),
                                 gpWindowManager->screenBitmap,
                                 g_earthquakeShakeOffsets[step][0],
                                 g_earthquakeShakeOffsets[step][1], false);
                updateCombatArea();
                GameTime::delayTil(shakeTil);
            }
        }
        m_backgroundDrawn = 0;
        drawFrame(true, false, false, 0, true, false);
    }

    int remaining = akSpellTraits[SPELL_EARTHQUAKE].m_mastery_bonus[level];
    int drawn = 0;
    memset(counts, 0, sizeof counts);
    while (remaining-- > 0) {
        int candidates = 0;
        for (int i = 0; i < kNumWallTargets; i++) {
            if (getWallStrength(static_cast<TWallTargetId>(i)) > counts[i])
                candidates++;
        }
        if (candidates == 0)
            break;
        // DC calls Random here.
        int roll = random(1, candidates);
        int chosen;
        for (chosen = 0; chosen < kNumWallTargets; chosen++) {
            if (getWallStrength(static_cast<TWallTargetId>(chosen)) != 0) {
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
        && !isQuickCombat()) {
        const int frameDelay = static_cast<int>(
            combatManager::s_combatSpeedMod[gConfig.m_combatSpeed] * 15.0f);
        CSprite* blast = ResourceManager::GetSprite("SGEXPL.DEF");
        launchSample("WallHit.82m", -1, 3);
        for (int frame = 0; frame < blast->GetNumFrames(0); frame++) {
            unsigned long frameTil = GameTime::get() + frameDelay;
            drawFrame(false, false, true, 0, false, false);
            for (int i = 0; i < kNumWallTargets; i++) {
                if (counts[i] == 0)
                    continue;
                long x = s_wallTargets[i].m_hitX;
                long y = s_wallTargets[i].m_hitY;
                Extent = SLimitData(
                    x - blast->GetWidth() / 2,
                    y - blast->GetHeight() / 2,
                    x - blast->GetWidth() / 2 + blast->GetWidth() - 1,
                    y - blast->GetHeight() / 2 + blast->GetHeight() - 1);
                Extent.clip(combatManager::s_combatAreaLimits);
                if (frame == g_earthquakeImpactFrame) {
                    damageWall(H3_ENUM_DECODE(TWallTargetId, i), counts[i]);
                }
                blast->Draw(0, frame, 0, 0,
                            Extent.width(), Extent.height(),
                            gpWindowManager->screenBitmap,
                            x - blast->GetWidth() / 2, y - blast->GetHeight() / 2,
                            false, true);
                // DC spells.cpp:5292/5293 passes the extent by value through
                // the global combat manager.
                if (!gpCombatManager->scrollTo(Extent, true, true, true))
                    gpCombatManager->updateCombatArea(Extent);
            }
            GameTime::delayTil(frameTil);
        }
        ResourceManager::Dispose(blast);
        drawFrame(true, false, false, 0, true, false);
    } else {
        for (int i = 0; i < kNumWallTargets; i++) {
            damageWall(H3_ENUM_DECODE(TWallTargetId, i), counts[i]);
        }
    }
    gpMouseManager->showPointer(false);
}

VA(0x005a8090, 0x5A4)
DC_ADDRESS(0x157354, 0x4d2)
MAC_ADDRESS(0x199858, 0x5a0)
float combatManager::spellCastWorkChance(SpellID spell, long side,
                                         const army* target,
                                         bool redirected,
                                         bool firstTarget,
                                         long creatureSpell) const
{
    const hero* const castingHero = Heroes[side];
    hero* targetHero = target->getController();
    TCreatureType creature = target->armyType;
    const TSpellTraits* traits = &akSpellTraits[spell];

    if (m_magicTerrain == MAGIC_TERRAIN_CURSED_GROUND && traits->m_level > 1)
        return 0.0f;
    if (traits->m_level > 2) {
        if ((Heroes[0]
             && Heroes[0]->isWieldingArtifact(eArtifactRecantersCloak))
            || (Heroes[1]
                && Heroes[1]->isWieldingArtifact(eArtifactRecantersCloak)))
            return 0.0f;
    }
    if (spell == SPELL_DISPEL) {
        if (targetHero
            && targetHero->isWieldingArtifact(eArtifactSphereOfPermanence))
            return 0.0f;
        int mastery = castingHero->getSpellLevel(SPELL_DISPEL, m_magicTerrain);
        if (mastery < eMasteryAdvanced && target->getOwningSide() != side)
            return 0.0f;
        if (mastery < eMasteryExpert) {
            for (int i = 10; i < kNumSpellsAndCreatureEffects; i++) {
                if (target->getSpellTime(i))
                    return 1.0f;
            }
            return 0.0f;
        }
        return 1.0f;
    }
    if (spell == SPELL_DISPEL_HELPFUL) {
        if (targetHero
            && targetHero->isWieldingArtifact(eArtifactSphereOfPermanence))
            return 0.0f;
        for (int i = 10; i < kNumSpellsAndCreatureEffects; i++) {
            if (target->getSpellTime(i) && akSpellTraits[i].m_karma > 0)
                return 1.0f;
        }
        return 0.0f;
    }
    if (target->getSpellTime(SPELL_ANTI_MAGIC)
        && traits->m_level < target->antiMagicSpellLevel
        && !(traits->m_flags & SPELL_FLAG_CREATURE_EFFECT))
        return 0.0f;
    if (target->is(creatureImmobilized) && spell != SPELL_RESURRECTION
        && spell != SPELL_ANIMATE_DEAD && spell != SPELL_SACRIFICE)
        return 0.0f;
    if (target->m_allUnitsKilled)
        return 0.0f;
    if (spell == SPELL_SACRIFICE && !firstTarget
        && target->getControllingSide() != side)
        return 0.0f;
    int benefit = traits->m_karma;
    if (!redirected) {
        if (benefit < 0 && target->getOwningSide() == side
            && spell != SPELL_BERSERK)
            return 0.0f;
        if (benefit > 0 && target->getOwningSide() != side)
            return 0.0f;
    }

    switch (spell) {
    case SPELL_HYPNOTIZE: {
        int mastery = castingHero->getSpellLevel(SPELL_HYPNOTIZE,
                                                    m_magicTerrain);
        int value = m_spellPower[side]
                * akSpellTraits[SPELL_HYPNOTIZE].m_power_factor
            + akSpellTraits[SPELL_HYPNOTIZE].m_mastery_bonus[mastery];
        value += castingHero->getHeroSpellBonus(SPELL_HYPNOTIZE,
                                                 target->m_monInfo.level, value);
        if (target->getSpellTime(SPELL_MAGIC_MIRROR)
            || target->m_monInfo.hitPoints * target->numTroops > value)
            return 0.0f;
        break;
    }
    case SPELL_ARMAGEDDON:
        if (targetHero
            && targetHero->isWieldingArtifact(eArtifactArmageddonsBlade))
            return 0.0f;
        break;
    case SPELL_ANTI_MAGIC:
        if (target->is(creatureClone))
            return 0.0f;
        break;
    case SPELL_CLONE:
        if (target->is(creatureClone) || target->m_mirrorDestIndex != -1)
            return 0.0f;
        if (target->m_monInfo.level + 1
            > akSpellTraits[SPELL_CLONE].m_mastery_bonus[
                  castingHero->getSpellLevel(SPELL_CLONE, m_magicTerrain)])
            return 0.0f;
        break;
    case SPELL_RESURRECTION:
    case SPELL_ANIMATE_DEAD: {
        int value;
        if (creatureSpell == 1) {
            const army* caster = getCurrentArmy();
            if (caster->armyType == eCreatureArchangel)
                value = caster->numTroops * 100;
            else
                value = caster->numTroops * 50;
        } else {
            int mastery = castingHero->getSpellLevel(spell, m_magicTerrain);
            value = m_spellPower[side] * akSpellTraits[spell].m_power_factor
                + akSpellTraits[spell].m_mastery_bonus[mastery];
            value += castingHero->getHeroSpellBonus(spell,
                                                     target->m_monInfo.level,
                                                     value);
        }
        if (target->numTroops >= target->origNumTroops
            || target->m_monInfo.hitPoints > value)
            return 0.0f;
        break;
    }
    case SPELL_SACRIFICE:
        if (!target->is(creatureAlive))
            return 0.0f;
        if (target->is(creatureSummoned))
            return 0.0f;
        if (firstTarget) {
            if (target->numTroops >= target->origNumTroops)
                return 0.0f;
        } else if (target->is(creatureUndead) || target->numTroops <= 0) {
            return 0.0f;
        }
        break;
    }

    // Native SpellCastWorkChance takes int; get_spell_work_chance takes
    // the SpellID enum, so this is an actual interface boundary.
    if (benefit <= 0 && target->isInAura())
        return getSpellWorkChance(
        static_cast<ESpellId>(spell) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */,
            creature, castingHero,
                                     targetHero)
            * 0.8f;
    return getSpellWorkChance(
        static_cast<ESpellId>(spell) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */,
        creature, castingHero, targetHero);
}

VA(0x005a8640, 0x49)
DC_ADDRESS(0x157828, 0x8c)
MAC_ADDRESS(0x199df8, 0x60)
bool combatManager::spellCastWorks(SpellID spell, long side,
                                   const army* target,
                                   bool redirected,
                                   long creatureSpell) const
{
    return sRandom(1, 100)
        <= static_cast<long>(spellCastWorkChance(
               spell, side, target, redirected, true, creatureSpell)
                             * 100.0f);
}

// The spell cursor's rollover line: what would this cast hit if it
// landed here. Eleven of the fifty-three ids in the 0xc..0x40 window get
// their own answer and everything else names the stack standing on the
// hex; the byte/jump table pair enumerates them, and its TOP entry proves
// SPELL_REMOVE_OBSTACLE 0x40.
VA(0x005a8690, 0x2BD)
DC_ADDRESS(0x1578b4, 0x22e)
MAC_ADDRESS(0x199e58, 0x384)
void combatManager::spellTargetMessage(SpellID spellId, int targetIndex,
                                       bool firstTarget)
{
    if (isQuickCombat())
        return;

    hexcell* tcell = &cell[targetIndex];
    army* target;
    switch (spellId) {
    case SPELL_SACRIFICE:
        if (firstTarget) {
            target = findResurrectionTarget(m_currentSide, targetIndex, 0);
            sprintf(gText, (*g_generalText)[GENERAL_TEXT_COMBAT_RESURRECT_TARGET_FORMAT],
                    target->getName());
        } else {
            target = tcell->getArmy();
            sprintf(gText, (*g_generalText)[GENERAL_TEXT_COMBAT_SACRIFICE_TARGET_FORMAT],
                    target->getName());
        }
        m_combatWindow->combatMessage(gText, false, false);
        return;
    case SPELL_TELEPORT:
        // The destination half of the two-click teleport: once a source
        // stack is latched the rollover stops naming stacks and prints
        // the fixed "pick a destination" row instead.
        if (g_teleportSourcePicked) {
            m_combatWindow->combatMessage((*g_generalText)[GENERAL_TEXT_TELEPORT_HERE], false, false);
            return;
        }
        target = tcell->getArmy();
        break;
    case SPELL_REMOVE_OBSTACLE:
        strcpy(gText, (*g_generalText)[GENERAL_TEXT_COMBAT_REMOVE_OBSTACLE_TARGET]);
        m_combatWindow->combatMessage(gText, false, false);
        return;
    case SPELL_RESURRECTION:
        target = findResurrectionTarget(m_currentSide, targetIndex, 0);
        break;
    case SPELL_ANIMATE_DEAD:
        target = findAnimateDeadTarget(m_currentSide, targetIndex);
        break;
    case SPELL_FORCE_FIELD:
    case SPELL_FIRE_WALL:
    case SPELL_FROST_RING:
    case SPELL_FIREBALL:
    case SPELL_INFERNO:
    case SPELL_METEOR_SHOWER:
        target = NULL;
        break;
    default:
        target = tcell->getArmy();
        break;
    }

    if (target)
        sprintf(gText, (*g_generalText)[GENERAL_TEXT_CAST_SPELL_ON_TARGET_FORMAT], akSpellTraits[spellId].m_name,
                target->getName());
    else
        sprintf(gText, (*g_generalText)[GENERAL_TEXT_CAST_SPELL_FORMAT], akSpellTraits[spellId].m_name);
    m_combatWindow->combatMessage(gText, false, false);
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
void combatManager::showSpellMessage(int isMonsterSpell, SpellID spellId,
                                     army* targetArmy)
{
    if (isQuickCombat())
        return;

    const char* targetName;
    if (targetArmy)
        targetName = targetArmy->getName();
    else
        targetName = NULL;
    const char* spellName = akSpellTraits[spellId].m_name;
    std::string message;
    switch (isMonsterSpell) {
    case SPELL_CASTER_CREATURE:
        switch (spellId) {
        case SPELL_AGE: {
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
                - targetArmy->m_monInfo.hitPoints;
            if (targetArmy->numTroops == 1)
                message = formatString(g_generalText->GetText(GENERAL_TEXT_AGE_ONE_FORMAT),
                                        targetName, lost);
            else
                message = formatString(g_generalText->GetText(GENERAL_TEXT_AGE_MANY_FORMAT),
                                        targetName, lost);
            break;
        }
        case SPELL_DISEASE:
            if (targetArmy->numTroops == 1)
                message = formatString(g_generalText->GetText(GENERAL_TEXT_DISEASE_ONE_FORMAT), targetName);
            else
                message = formatString(g_generalText->GetText(GENERAL_TEXT_DISEASE_MANY_FORMAT), targetName);
            break;
        case SPELL_DISPEL_HELPFUL:
            message = formatString(g_generalText->GetText(GENERAL_TEXT_DISPEL_BENEFICIAL_SPELLS_FORMAT), targetName);
            break;
        case SPELL_BLIND:
            message = formatString(g_generalText->GetText(GENERAL_TEXT_BLIND_FORMAT), targetName);
            break;
        case SPELL_CURSE:
            message = formatString(g_generalText->GetText(GENERAL_TEXT_MISFORTUNE_FORMAT), targetName);
            break;
        case SPELL_STONE:
            if (targetArmy->numTroops == 1)
                message = formatString(g_generalText->GetText(GENERAL_TEXT_PETRIFY_ONE_FORMAT), targetName);
            else
                message = formatString(g_generalText->GetText(GENERAL_TEXT_PETRIFY_MANY_FORMAT), targetName);
            break;
        case SPELL_BIND:
            message = formatString(g_generalText->GetText(GENERAL_TEXT_BIND_FORMAT), targetName);
            break;
        case SPELL_POISON:
            if (targetArmy->numTroops == 1)
                message = formatString(g_generalText->GetText(GENERAL_TEXT_POISON_ONE_FORMAT), targetName);
            else
                message = formatString(g_generalText->GetText(GENERAL_TEXT_POISON_MANY_FORMAT), targetName);
            break;
        case SPELL_PARALYZE:
            if (targetArmy->numTroops == 1)
                message = formatString(g_generalText->GetText(GENERAL_TEXT_PARALYZE_ONE_FORMAT), targetName);
            else
                message = formatString(g_generalText->GetText(GENERAL_TEXT_PARALYZE_MANY_FORMAT), targetName);
            break;
        default: {
            // Every OTHER creature ability names its own caster - the
            // stack whose turn it is - and then appends the target
            // clause only if there is a target to name.
            const army* caster = getCurrentArmy();
            const char* casterName = caster->getName();
            if (caster->numTroops == 1)
                message = formatString(g_generalText->GetText(GENERAL_TEXT_CREATURE_CASTS_SPELL_ONE_FORMAT),
                                        casterName, spellName);
            else
                message = formatString(g_generalText->GetText(GENERAL_TEXT_CREATURE_CASTS_SPELL_MANY_FORMAT),
                                        casterName, spellName);
            if (targetName)
                message += formatString(g_generalText->GetText(GENERAL_TEXT_SPELL_TARGET_SUFFIX_FORMAT),
                                         targetName);
            break;
        }
        }
        break;
    case SPELL_CASTER_ARTIFACT: {
        int artifact;
        switch (spellId) {
        case SPELL_PRAYER:
            artifact = eArtifactAngelicAlliance;
            break;
        case SPELL_CURSE:
        case SPELL_WEAKNESS:
        case SPELL_MISFORTUNE:
        case SPELL_SLOW:
            artifact = eArtifactArmorOfTheDamned;
            break;
        }
        message = formatString(g_generalText->GetText(GENERAL_TEXT_HERO_CASTS_SPELL_FORMAT),
                                akArtifactTraits[artifact].m_name, spellName);
        break;
    }
    default:
        if (targetName)
            message = formatString(g_generalText->GetText(GENERAL_TEXT_HERO_CASTS_SPELL_ON_TARGET_FORMAT),
                                    Heroes[m_currentSide]->name, spellName,
                                    targetName);
        else
            message = formatString(g_generalText->GetText(GENERAL_TEXT_HERO_CASTS_SPELL_FORMAT),
                                    Heroes[m_currentSide]->name, spellName);
        break;
    }
    m_combatWindow->combatMessage(message.c_str(), true, false);
}

// The spell-effect sprite cache: it keys on powSpellEffect, releases the held
// sprite through vtable slot 1
// (CSprite::Dispose) and reloads from akSpellEffectTraits' 12-byte rows.
// -1 is the sentinel Close() uses to drop the cache without reloading.
VA(0x005a92f0, 0x63)
DC_ADDRESS(0x15802c, 0x64)
MAC_ADDRESS(0x19a9cc, 0xa0)
CSprite* combatManager::loadSpellEffect(int effect)
{
    if (m_powSpellEffect != effect) {
        if (m_powSprite)
            ResourceManager::Dispose(m_powSprite);
        if (effect != -1)
            m_powSprite = ResourceManager::GetSprite(
                g_spellEffectTraits[effect].m_name);
        else
            m_powSprite = NULL;
        m_powSpellEffect = effect;
    }
    return m_powSprite;
}

VA(0x005a9360, 0x3C)
DC_ADDRESS(0x158090, 0x32)
MAC_ADDRESS(0x19aa6c, 0x50)
TCreatureType getElementalType(SpellID spell)
{
    switch (spell) {
    case SPELL_SUMMON_FIRE_ELEMENTAL:
        return eCreatureFireElemental;
    case SPELL_SUMMON_EARTH_ELEMENTAL:
        return eCreatureEarthElemental;
    case SPELL_SUMMON_WATER_ELEMENTAL:
        return eCreatureWaterElemental;
    case SPELL_SUMMON_AIR_ELEMENTAL:
        return eCreatureAirElemental;
    default:
        return eCreatureNone;
    }
}

VA(0x005A93A0, 0xA4)
DC_ADDRESS(0x1580c4, 0x42)
MAC_ADDRESS(0x19aabc, 0x74)
bool combatManager::ableToSummonElemental(SpellID spell, long side)
{
    if (numArmies[side] >= 20)
        return false;
    if (SummonedElemental[side] == -1)
        return true;
    return getElementalType(spell) == SummonedElemental[side];
}

// DC line 5934 calls the canonical GridY and RowIsOdd header helpers. One
// result variable, defaulted before the row test.
// E:\gamedcs\spells.cpp:5928
DC_ADDRESS(0x158108, 0x78)
MAC_ADDRESS(0x19ab30, 0x60)
int combatManager::getSpellWallHex(int baseIndex, int rowOffset, int side)
{
    int hex = baseIndex;
    if (rowOffset == 1) {
        hex = baseIndex - COMBAT_GRID_ROW_STRIDE;
        if (rowIsOdd(gridY(baseIndex))) {
            if (side == 1)
                --hex;
        } else if (side == 0) {
            ++hex;
        }
    } else if (rowOffset == SPELL_WALL_SECOND_ROW) {
        hex = baseIndex - 2 * COMBAT_GRID_ROW_STRIDE;
    }
    return hex;
}

// COMDAT pairing: _Tree<int, int, set>::insert.
VA_COMPGEN(0x005a9450, 0x115, TREE_INSERT, int_set)

VA_COMPGEN(0x005a9570, 0x2F9, TREE_NODE_INSERT, int_set)

VA_COMPGEN(0x005a9870, 0xB3, TREE_CONST_ITERATOR_DEC, int_set)
