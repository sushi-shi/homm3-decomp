#include "va.h"

#include <string.h>

#include "drawing.h"

#include "ai_tactical.h"
#include "bitmap16.h"
#include "bitmap816.h"
#include "combatcontrolsubwindow.h"
#include "combatwindow.h"
#include "command.h"
#include "creaturetype.h"
#include "csprite.h"
#include "findpath.h"
#include "forcefeedback.h"
#include "game.h"
#include "netmsg.h"  // FLAGGED FOR CLEANUP (accepted for 100%): unused; it numbers old_hexes' static guard
#include "global.h"
#include "kb.h"
#include "kbwin.h"
#include "misc.h"
#include "palette.h"
#include "prefs.h"
#include "remote.h"
#include "resourcemanager.h"
#include "soundmgr.h"
#include "spelleffect_flags.h"
#include "terrain.h"
#include "textresource.h"
#include "textwdgt.h"
#include "town.h"
#include "widget.h"
#include "winmgr.h"

// The grid lines stay on the cached battlefield until the background
// or a shaded area is redrawn.
DATA(0x006969d4) int bGridWasShowing = 0;

DC_ADDRESS(0x0831b4, 0x124)
MAC_ADDRESS(0x0a3678, 0x624)
DC_LOC(47, 37)
static void get_creature_spell_message(char* buffer,
                                       const army* current_army,
                                       long current_hex)
{
    if (!combatManager::ValidHex(current_hex)) {
        buffer[0] = 0;
        return;
    }

    army* targetArmy;
    int currentSide = current_army->get_controlling_side();
    switch (current_army->armyType) {
    case eCreatureArchangel:
        targetArmy = gpCombatManager->find_resurrection_target(
            currentSide, current_hex, combatManager::eCasterCreature);
        sprintf(buffer, (*GameText)[GENERAL_TEXT_COMBAT_RESURRECT_CURSOR_FORMAT], targetArmy->GetName());
        break;
    case eCreatureCaliph:
        targetArmy = gpCombatManager->cell[current_hex].get_army();
        sprintf(buffer, (*GameText)[GENERAL_TEXT_COMBAT_CAST_SPELL_CURSOR_FORMAT], targetArmy->GetName());
        break;
    case eCreaturePitFoe:
        targetArmy = gpCombatManager->find_demonic_resurrection_target(
            currentSide, current_hex);
        sprintf(buffer, (*GameText)[GENERAL_TEXT_COMBAT_SUMMON_DEMONS_CURSOR_FORMAT], targetArmy->GetName());
        break;
    // A Faerie Dragon can target an empty hex.
    case eCreatureFaerieDragon:
        targetArmy = gpCombatManager->cell[current_hex].get_army();
        if (!targetArmy) {
            sprintf(buffer, (*GameText)[GENERAL_TEXT_CAST_SPELL_FORMAT],
                    akSpellTraits[current_army->get_dragon_spell()].m_name);
        } else {
            sprintf(buffer, (*GameText)[GENERAL_TEXT_CAST_SPELL_ON_TARGET_FORMAT],
                    akSpellTraits[current_army->get_dragon_spell()].m_name,
                    targetArmy->GetName());
        }
        break;
    case eCreatureStormElemental:
        targetArmy = gpCombatManager->cell[current_hex].get_army();
        sprintf(buffer, (*GameText)[GENERAL_TEXT_CAST_SPELL_ON_TARGET_FORMAT],
                akSpellTraits[eSpellProtectionFromAir].m_name,
                targetArmy->GetName());
        break;
    case eCreatureIceElemental:
        targetArmy = gpCombatManager->cell[current_hex].get_army();
        sprintf(buffer, (*GameText)[GENERAL_TEXT_CAST_SPELL_ON_TARGET_FORMAT],
                akSpellTraits[eSpellProtectionFromWater].m_name,
                targetArmy->GetName());
        break;
    case eCreatureEnergyElemental:
        targetArmy = gpCombatManager->cell[current_hex].get_army();
        sprintf(buffer, (*GameText)[GENERAL_TEXT_CAST_SPELL_ON_TARGET_FORMAT],
                akSpellTraits[eSpellProtectionFromFire].m_name,
                targetArmy->GetName());
        break;
    case eCreatureMagmaElemental:
        targetArmy = gpCombatManager->cell[current_hex].get_army();
        sprintf(buffer, (*GameText)[GENERAL_TEXT_CAST_SPELL_ON_TARGET_FORMAT],
                akSpellTraits[eSpellProtectionFromEarth].m_name,
                targetArmy->GetName());
        break;
    case eCreatureOgreMage:
        targetArmy = gpCombatManager->cell[current_hex].get_army();
        sprintf(buffer, (*GameText)[GENERAL_TEXT_CAST_SPELL_ON_TARGET_FORMAT],
                akSpellTraits[eSpellBloodLust].m_name,
                targetArmy->GetName());
        break;
    }
}

// The high end selects the precision for both ends of a damage range.
VA(0x00493650, 0xBD)
DC_ADDRESS(0x0832d8, 0xda)
MAC_ADDRESS(0x0a3c9c, 0xe0)
OD_ADDRESS(0x504850, 0xf9)
DC_LOC(122, 12)
static std::string format_rounded(long amount, long high)
{
    if (high < 1000)
        return format_string(
            DATA_COMPGEN(0x00660a1c, roundedDamageIntegerFormat, "%d"),
            amount);

    if (high < 10000) {
        amount = (amount + 50) / 100;
        long whole = amount / 10;
        long fraction = amount % 10;
        if (fraction == 0) {
            return format_string(
                DATA_COMPGEN(0x00660cb0, roundedDamageThousandsFormat,
                             "%dk"),
                whole);
        }
        return format_string(
            DATA_COMPGEN(0x006772e4, roundedDamageDecimalThousandsFormat,
                         "%d.%dk"),
            whole, fraction);
    }

    return format_string(
        DATA_COMPGEN(0x00660cb0, roundedDamageLargeThousandsFormat, "%dk"),
        (amount + 500) / 1000);
}

VA(0x004933d0, 0x27A)
DC_ADDRESS(0x0833b4, 0x196)
MAC_ADDRESS(0x0a3d7c, 0x208)
OD_ADDRESS(0x504570, 0x244)
DC_LOC(145, 26)
static std::string get_estimated_damage(const army* currArmy,
                                        army* target,
                                        bool ranged,
                                        long distance)
{
    // Retail bug: With Basic Forgetfulness the shot uses half the
    // shooters (at least one). The preview still counts the whole stack.
    long low = currArmy->sMonInfo.damageLowBound * currArmy->numTroops;
    long high = currArmy->sMonInfo.damageHighBound * currArmy->numTroops;
    std::string result;

    if (currArmy->spellInfluence[eSpellBless]
        || currArmy->spellInfluence[eSpellCurse]) {
        low = high = currArmy->ComputeBaseDamage(true);
    } else if (currArmy->armyType == eCreatureBallista) {
        hero* controller = currArmy->get_controller();
        low *= controller->GetPrimarySkill(ePriSkillAttack) + 1;
        high *= controller->GetPrimarySkill(ePriSkillAttack) + 1;
    }

    low = currArmy->adjust_damage(target, low, ranged, true,
                                  distance, NULL);
    high = currArmy->adjust_damage(target, high, ranged, true,
                                   distance, NULL);
    if (low == high) {
        result = format_rounded(high, high);
    } else {
        result = format_string(
            DATA_COMPGEN(0x006772dc, estimatedDamageRangeFormat,
                         "%s-%s"),
            format_rounded(low, high).c_str(),
            format_rounded(high, high).c_str());
    }
    return result;
}

VA(0x004922f0, 0x54C)
DC_ADDRESS(0x08354c, 0x3a2)
MAC_ADDRESS(0x0a3f84, 0x724)
OD_ADDRESS(0x503280, 0x4d6)
DC_LOC(178, 142)
bool combatManager::show_creature_spell_error(
    char* buffer, const army* current_army)
{
    if (!ValidHex(lastCellIndex))
        return false;
    if (current_army->armyType != eCreatureArchangel
            && current_army->armyType != eCreaturePitFoe
            && current_army->armyType != eCreatureOgreMage)
        return false;

    hexcell* tcell;
    army* targetArmy;
    int i;

    tcell = &cell[lastCellIndex];
    targetArmy = tcell->get_army();
    if (!targetArmy) {
        if (tcell->attributes & hexcell::IS_BLOCKED) {
            return false;
        }
        for (i = tcell->iBodiesInHex - 1; i >= 0; i--) {
            int deadSide = tcell->deadArmyGroup[i];
            int deadSlot = tcell->deadArmyIndex[i];
            if (deadSide != currControl)
                continue;
            targetArmy = &Armies[deadSide][deadSlot];
            break;
        }
    }
    if (!targetArmy) {
        return false;
    }
    if (targetArmy->get_owning_side() != currControl) {
        return false;
    }
    if ((targetArmy->Is(creatureDead))
            && current_army->armyType == eCreatureOgreMage) {
        return false;
    }
    if (!(targetArmy->Is(creatureDead))
            && current_army->armyType == eCreaturePitFoe) {
        return false;
    }

    if (!current_army->sMonInfo.m_numSpells) {
        if (current_army->numTroops == 1) {
            sprintf(buffer, (*GameText)[GENERAL_TEXT_CASTER_OUT_OF_SPELL_POINTS_ONE_FORMAT],
                    current_army->GetName());
        } else {
            sprintf(buffer, (*GameText)[GENERAL_TEXT_CASTER_OUT_OF_SPELL_POINTS_MANY_FORMAT],
                    current_army->GetName());
        }
        return true;
    }

    if (m_magicTerrain == MAGIC_TERRAIN_CURSED_GROUND) {
        strcpy(buffer, (*GameText)[GENERAL_TEXT_CURSED_GROUND_SPELL_LIMIT]);
        return true;
    }
    if (OnAntiMagicGarrison) {
        strcpy(buffer, (*GameText)[GENERAL_TEXT_GARRISON_ANTI_MAGIC]);
        return true;
    }
    for (i = 0; i < NUM_SIDES; i++) {
        if (Heroes[i]
                && Heroes[i]->IsWieldingArtifact(
                    eArtifactOrbOfInhibition)) {
            sprintf(buffer, (*GameText)[GENERAL_TEXT_CREATURE_PREVENTS_SPELLCASTING_FORMAT],
                    akArtifactTraits[eArtifactOrbOfInhibition].m_name);
            return true;
        }
    }

    switch (current_army->armyType) {
    case eCreatureOgreMage:
        if (get_spell_work_chance(eSpellBloodLust,
                                  targetArmy->armyType, NULL, NULL) <= 0.0f) {
            sprintf(buffer, (*GameText)[GENERAL_TEXT_SPELL_IMMUNITY_FORMAT],
                    targetArmy->GetName(CREATURE_NAME_PLURAL),
                    akSpellTraits[eSpellBloodLust].m_name);
            return true;
        }
        break;

    case eCreaturePitFoe:
        if (!(targetArmy->Is(creatureAlive))) {
            sprintf(buffer, (*GameText)[GENERAL_TEXT_SUMMON_DEMONS_LIVING_CORPSES_ONLY_FORMAT],
                    GetArmyName(eCreatureSingleHornedDemon));
            return true;
        }
        if (current_army->get_resurrection_size(targetArmy) <= 0) {
            if (targetArmy->numTroops == 1) {
                sprintf(buffer, (*GameText)[GENERAL_TEXT_SUMMON_DEMONS_INSUFFICIENT_CORPSE_ONE_FORMAT], targetArmy->GetName(),
                        GetArmyName(eCreatureSingleHornedDemon));
            } else {
                sprintf(buffer, (*GameText)[GENERAL_TEXT_SUMMON_DEMONS_INSUFFICIENT_CORPSES_MANY_FORMAT], targetArmy->GetName(),
                        GetArmyName(eCreatureSingleHornedDemon));
            }
            return true;
        }
        break;

    case eCreatureArchangel:
        if (targetArmy->origNumTroops <= targetArmy->numTroops)
            return false;
        if (!(targetArmy->Is(creatureAlive))) {
            strcpy(buffer, (*GameText)[GENERAL_TEXT_RESURRECTION_LIVING_ONLY]);
            return true;
        }
        if (current_army->get_resurrection_size(targetArmy) <= 0) {
            if (current_army->numTroops == 1) {
                sprintf(buffer, (*GameText)[GENERAL_TEXT_RESURRECTION_INSUFFICIENT_POWER_ONE_FORMAT], current_army->GetName(),
                        targetArmy->GetName());
            } else {
                sprintf(buffer, (*GameText)[GENERAL_TEXT_RESURRECTION_INSUFFICIENT_POWER_MANY_FORMAT], current_army->GetName(),
                        targetArmy->GetName());
            }
            return true;
        }
        break;
    }
    return false;
}

// Evidence: Chinese SoD 3.1 at 0x503890 also saves the target's creature
// type without using it. English SoD 3.1 and Complete share the optimized
// body. Adding that local changes which calls VC6 expands in Complete.
VA(0x00492840, 0xB8E)
DC_ADDRESS(0x0838f0, 0x4c0)
MAC_ADDRESS(0x0a46a8, 0x7c4)  // retail CFG/calls + DC source shape
DC_LOC(326, 133)
void combatManager::CombatMessage(int command)
{
    if (!bCombatShowIt)
        return;
    if (IsQuickCombat())
        return;

    army* currentArmy = get_current_army();
    army* targetArmy = NULL;
    // Dead in retail (never read; SoD 3.1 /Od 0x503890, unconfirmed in Complete):
    // The target type is saved alongside the pointer.
    int targetType = 0;
    bool highPriority = false;
    if (currentArmy->groupToAttack >= 0 && currentArmy->indexToAttack >= 0) {
        targetArmy = &Armies[currentArmy->groupToAttack][currentArmy->indexToAttack];
        targetType = targetArmy->armyType;
    }

    long distance;
    switch (command) {
    case SELECT_NULL:
        if (currentArmy->Is(creatureShootingArmy) && currentArmy->sMonInfo.numShots == 0
                && targetArmy)
            strcpy(gText, (*GameText)[GENERAL_TEXT_COMBAT_NO_SHOTS_LEFT]);
        else
            strcpy(gText, "");
        break;

    case SELECT_MOVE:
        sprintf(gText, (*GameText)[GENERAL_TEXT_COMBAT_MOVE_CURSOR_FORMAT], currentArmy->GetName());
        break;

    case SELECT_FLY:
        sprintf(gText, (*GameText)[GENERAL_TEXT_COMBAT_FLY_CURSOR_FORMAT], currentArmy->GetName());
        break;

    case SELECT_ATTACK:
        distance = get_distance(currentArmy->gridIndex, lastMoveToIndex);
        if (gConfig.iCombatViewArmy) {
            sprintf(gText, (*GameText)[GENERAL_TEXT_COMBAT_ATTACK_DAMAGE_FORMAT], targetArmy->GetName(),
                    get_estimated_damage(currentArmy, targetArmy, false,
                                         distance).c_str());
        } else {
            sprintf(gText, (*GameText)[GENERAL_TEXT_COMBAT_ATTACK_FORMAT], targetArmy->GetName());
        }
        highPriority = true;
        break;

    case SELECT_SPECIAL_ATTACK:
    case SELECT_SPECIAL_ATTACK_BROKEN: {
        long distance = get_distance(currentArmy->gridIndex,
                                     targetArmy->gridIndex);
        // Dead in retail (never read; SoD 3.1 /Od 0x503890, confirmed in Complete):
        // The target's hit points and the AI damage estimate are computed
        // but the tooltip uses get_estimated_damage instead.
        long targetHits = targetArmy->get_total_hit_points(false);
        long currentHits = currentArmy->get_total_hit_points(false);
        long expectedDamage = AI_get_attack_damage(*(currentArmy), currentHits, *(targetArmy), true, distance);
        if (!gConfig.iCombatViewArmy) {
            sprintf(gText, (*GameText)[GENERAL_TEXT_COMBAT_ATTACK_FORMAT], targetArmy->GetName());
        } else if (currentArmy->sMonInfo.numShots == 1) {
            sprintf(gText, (*GameText)[GENERAL_TEXT_COMBAT_SHOOT_LAST_SHOT_FORMAT], targetArmy->GetName(),
                    get_estimated_damage(currentArmy, targetArmy, true,
                                         distance).c_str());
        } else {
            sprintf(gText, (*GameText)[GENERAL_TEXT_COMBAT_SHOOT_CURSOR_FORMAT], targetArmy->GetName(),
                    currentArmy->sMonInfo.numShots,
                    get_estimated_damage(currentArmy, targetArmy, true,
                                         distance).c_str());
        }
        highPriority = true;
        break;
    }

    case SELECT_TENT:
        strcpy(gText, (*GameText)[GENERAL_TEXT_VIEW_HERO_STATS]);
        break;

    case SELECT_ENEMY_TENT:
        strcpy(gText, (*GameText)[GENERAL_TEXT_VIEW_ENEMY_HERO_STATS]);
        break;

    case const_select_tower_info:
        strcpy(gText, (*GameText)[GENERAL_TEXT_VIEW_ARROW_TOWER_INFO]);
        break;

    case SELECT_ARMY_INFO: {
        if (!ValidHex(lastCellIndex))
            break;
        army* viewedArmy = cell[lastCellIndex].get_army();
        if (viewedArmy)
            sprintf(gText, (*GameText)[GENERAL_TEXT_COMBAT_VIEW_INFO_FORMAT],
                    viewedArmy->GetName(CREATURE_NAME_SINGULAR));
        else
            gText[0] = 0;
        break;
    }

    case SELECT_ATTACK_WALL: {
        int wall;
        for (wall = 0; wall < kNumWallTargets; wall++) {
            if (currentArmy->indexToAttack == wallTargets[wall].target_hex) {
                sprintf(gText, (*GameText)[GENERAL_TEXT_COMBAT_ATTACK_FORMAT],
                        akWallTraits[combatTown->townType]
                                    [wallTargets[wall].wall].name);
                break;
            }
        }
        break;
    }

    case SELECT_CREATURE_SPELL:
        get_creature_spell_message(gText, currentArmy, lastCellIndex);
        break;

    case SELECT_FIRST_AID:
        sprintf(gText, (*GameText)[GENERAL_TEXT_APPLY_FIRST_AID_TO_FORMAT],
                Armies[currArmyGroup]
                    [cell[lastCellIndex].armyIndex].GetName());
        break;

    default:
        gText[0] = 0;
        break;
    }

    if (command == SELECT_NULL
            || command == SELECT_MOVE
            || command == SELECT_FLY
            || command == SELECT_ARMY_INFO) {
        if (show_creature_spell_error(gText, currentArmy))
            highPriority = true;
    }
    mainWindow->combat_message(gText, false, highPriority);
}

VA(0x00493710, 0x63)
DC_ADDRESS(0x083db0, 0xa8)
MAC_ADDRESS(0x0a4e6c, 0x84)
OD_ADDRESS(0x504990, 0x91)
DC_LOC(467, 17)
void combatManager::ResetLimitCreature()
{
    memset(bCreatureEffect, 0, sizeof bCreatureEffect);
    bHeroEffect[COMBAT_ATTACKER] = 0;
    bHeroEffect[COMBAT_DEFENDER] = 0;
    bFlagEffect[COMBAT_ATTACKER] = 0;
    bFlagEffect[COMBAT_DEFENDER] = 0;
    memset(bArcherEffect, 0, sizeof bArcherEffect);
    Extent = heroWindowManager::NullLimits;
}

VA(0x00493780, 0x44)
DC_ADDRESS(0x083e58, 0x34)
MAC_ADDRESS(0x0a4ef0, 0x7c)
OD_ADDRESS(0x504a50, 0x44)
DC_LOC(492, 11)
void combatManager::UpdateCombatArea()
{
    if (IsQuickCombat())
        return;
    if (!bCombatShowIt)
        return;
    gpWindowManager->UpdateScreen(combatManager::CombatAreaLimits);
}

// Shade the active stack, enemy targets and reachable empty hexes.
//
// Dead in retail (never read; SoD 3.1 /Od 0x504ab0, unconfirmed in Complete):
// The return value of GetAttackMask is ignored.
VA(0x004937d0, 0x155)
DC_ADDRESS(0x0842a8, 0x176)
MAC_ADDRESS(0x0a4f6c, 0x1c8)
OD_ADDRESS(0x504ab0, 0x19f)
DC_LOC(689, 55)
void combatManager::SetupGridForArmy(const army* thisArmy)
{
    if (IsQuickCombat() || thisArmy->armyType == eCreatureArrowTower)
        return;
    if (!gConfig.iCombatGridLevel && !InPlacementPhase)
        return;

    unsigned int attackMask = thisArmy->GetAttackMask(
        thisArmy->gridIndex, ATTACK_CRITERIA_OCCUPIED, INVALID_HEX_INDEX);
    memset(iCurDrawGridShade, 0, sizeof(iCurDrawGridShade));

    gpSearchArray->SeedCombatPosition(thisArmy, thisArmy->get_controlling_side(),
                                      thisArmy->GetSpeed(), InPlacementPhase);

    for (int i = 0; i < COMBAT_GRID_CELLS; i++) {
        hexcell& current = cell[i];
        if (i == thisArmy->gridIndex) {
            iCurDrawGridShade[i] = 1;
        } else if (thisArmy->Is(creatureDoubleWide)
                   && i == thisArmy->gridIndex
                       + thisArmy->OffsetToFront()) {
            iCurDrawGridShade[i] = 1;
        } else if (current.bValidMove || current.front_move) {
            if (current.HasArmy()) {
                if (current.get_army()->get_owning_side()
                        != thisArmy->get_controlling_side())
                    iCurDrawGridShade[i] = 1;
            } else
                iCurDrawGridShade[i] = 3;
        }
    }
}

// The clean grid area and the full battlefield use different origins.
//
//   SaveScreenPreGrid        SaveScreenPostGrid
//   (0,0) +----------+       (0,0) +----------------+
//         | unshaded |   restore   | (58,86)        |
//         |   grid   | ----------> |    +----------+|
//         +----------+             |    |  shades  ||
//                                  |    |  + lines ||
//                                  |    +----------+|
//                                  +----------------+
//
// Restore the bounds of both the old and new marks before shading again.
VA(0x00493930, 0x3c0)
DC_ADDRESS(0x084420, 0x3bc)
MAC_ADDRESS(0x0a5134, 0x4b8)
OD_ADDRESS(0x504cc0, 0x4b8)
DC_LOC(755, 155)
int combatManager::UpdateGrid(int bPostGridIsClean, int bSetupGrid)
{
    if (IsQuickCombat())
        return 0;

    army* currentArmy = get_current_army();
    if (bSetupGrid) {
        if (is_computer_action()
                || !IsLocalHuman[currentArmy->get_controlling_side()])
            memset(iCurDrawGridShade, 0, sizeof(iCurDrawGridShade));
        else
            SetupGridForArmy(currentArmy);
    }

    if (bPostGridIsClean)
        bGridWasShowing = 0;

    if (!gConfig.iCombatGridLevel && !InPlacementPhase
            && !gConfig.bCombatShowEntireGrid && !DebugShowBlockedHexes)
        return 0;

    int i;
    unsigned char update = 0;

    if (DebugShowBlockedHexes) {
        for (i = 0; i < COMBAT_GRID_CELLS; i++) {
            if (cell[i].attributes & hexcell::IS_BLOCKED) {
                CombatCellShaded->Draw(
                    0, 0, COMBAT_HEX_WIDTH + 1, COMBAT_HEX_HEIGHT, SaveScreenPostGrid,
                    cell[i].hexULX, cell[i].hexULY, true);
                update = 1;
            }
        }
    }

    if (gConfig.iCombatGridLevel || InPlacementPhase) {
        bool newGrid = false;
        bool oldGrid = false;
        bool changed = false;
        for (i = 0; i < COMBAT_GRID_CELLS; i++) {
            if (iLastDrawGridShade[i] != iCurDrawGridShade[i]) {
                changed = true;
                break;
            }
        }

        for (i = 0; i < COMBAT_GRID_CELLS; i++) {
            if (iCurDrawGridShade[i]) {
                newGrid = true;
                break;
            }
        }

        for (i = 0; i < COMBAT_GRID_CELLS; i++) {
            if (iLastDrawGridShade[i]) {
                oldGrid = true;
                break;
            }
        }

        if (!bPostGridIsClean) {
            if (!changed)
                return 0;

            if (oldGrid) {
                SLimitData UpdateLimits =
                    heroWindowManager::NullLimits;
                for (i = 0; i < COMBAT_GRID_CELLS; i++) {
                    if (iLastDrawGridShade[i] != iCurDrawGridShade[i]
                            || iCurDrawGridShade[i]) {
                        UpdateLimits.Include(cell[i].limits());
                    }
                }

                UpdateLimits.Clip(combatManager::GridAreaLimits);

                SaveScreenPreGrid->Draw(
                    UpdateLimits.iMinX - COMBAT_GRID_LEFT,
                    UpdateLimits.iMinY - COMBAT_GRID_TOP,
                    UpdateLimits.Width(), UpdateLimits.Height(),
                    SaveScreenPostGrid, UpdateLimits.iMinX, UpdateLimits.iMinY,
                    false);
                update = 1;
            }
        }

        if (newGrid) {
            for (i = 0; i < COMBAT_GRID_CELLS; i++) {
                if (iCurDrawGridShade[i]) {
                    SaveScreenPostGrid->Darken(
                        cell[i].hexULX, cell[i].hexULY, COMBAT_HEX_WIDTH + 1, COMBAT_HEX_HEIGHT,
                        CombatCellShaded, 0, 0);
                    update = 1;
                }
            }
        }
    }

    if (gConfig.bCombatShowEntireGrid
            && (!bGridWasShowing || update)) {
        for (i = 0; i < COMBAT_GRID_CELLS; i++) {
            if (!InInvisibleColumn(i)) {
                CombatCellGrid->Draw(
                    0, 0, CombatCellGrid->GetWidth(),
                    CombatCellGrid->GetHeight(), SaveScreenPostGrid,
                    cell[i].hexULX, cell[i].hexULY, true);
            }
        }
        update = 1;
        bGridWasShowing = 1;
    }

    memcpy(iLastDrawGridShade, iCurDrawGridShade, sizeof(iLastDrawGridShade));
    return update;
}

VA(0x00493cf0, 0x1ab)
DC_ADDRESS(0x0847dc, 0x1e8)
MAC_ADDRESS(0x0a55ec, 0x230)
OD_ADDRESS(0x505320, 0x22d)
DC_LOC(919, 54)
void combatManager::DrawBackground()
{
    if (IsQuickCombat())
        return;
    if (bBackgroundDrawn)
        return;

    ResourceManager::GetBackdrop(cBkgName, SaveScreenPostGrid);

    if (iElevationOverlay >= 0) {
        const SElevationOverlay* overlay = &sElevationOverlay[iElevationOverlay];
        Bitmap816* bitmap = ResourceManager::GetBitmap816(
            overlay->FileName);
        bitmap->Draw(0, 0, bitmap->GetWidth(), bitmap->GetHeight(), SaveScreenPostGrid,
                     overlay->x, overlay->y, true);
        ResourceManager::Dispose(bitmap);
    }

    if (fortificationLevel > eFortificationNone && bMoatOn) {
        Bitmap816* bitmap;
        const TWallTraits& moat =
            akWallTraits[combatTown->townType][eWallSectionMoat];
        bitmap = wallImages[eWallSectionMoat][0];
        if (bitmap) {
            bitmap->Draw(
                0, 0, bitmap->GetWidth(), bitmap->GetHeight(), SaveScreenPostGrid,
                moat.x, moat.y, true);
        }

        const TWallTraits& moatLip =
            akWallTraits[combatTown->townType][eWallSectionMoatLip];
        bitmap = wallImages[eWallSectionMoatLip][0];
        if (bitmap) {
            bitmap->Draw(
                0, 0, bitmap->GetWidth(), bitmap->GetHeight(), SaveScreenPostGrid,
                moatLip.x, moatLip.y, true);
        }
    }

    SaveScreenPostGrid->Draw(COMBAT_GRID_LEFT, COMBAT_GRID_TOP,
                             COMBAT_GRID_VISIBLE_WIDTH, COMBAT_GRID_HEIGHT,
                             SaveScreenPreGrid, 0, 0, false);
    UpdateGrid(1, 0);
    SaveScreenPostGrid->Draw(0, 0, SCREEN_WIDTH, COMBAT_AREA_HEIGHT,
                     gpWindowManager->screenBitmap, 0, 0, false);
    bBackgroundDrawn = 1;
}

// The mouse overlay keeps up to 19 backgrounds in one horizontal strip.
// Save all new backgrounds before darkening any hex. Adjacent copies
// overlap by a pixel and the tips also overlap vertically.
//
//   +----45----+----45----+----45----+
//   |   hex 0  |   hex 1  |   hex 2  | ...
//   +----------+----------+----------+
VA(0x00493ea0, 0x4ca)
DC_ADDRESS(0x0849c4, 0x3d4)
MAC_ADDRESS(0x0a581c, 0x5d8)
OD_ADDRESS(0x5055e0, 0x521)
DC_LOC(982, 122)
void combatManager::UpdateMouseGrid(int iNewMouseGridIndex,
                                    std::vector<long>& hexes,
                                    bool forceUpdate)
{
    DATA(0x006772d8)
    static int iLastMouseGridIndex = INVALID_HEX_INDEX;
    DATA_COMPGEN_GUARD(0x006969b0, oldMouseGridHexesGuard, old_hexes)

    VA_COMPGEN(0x00494370, 0x20, STATIC_DTOR, old_hexes)
    DATA(0x006969b8)
    static std::vector<long> old_hexes;

    if (bBattleOver)
        return;
    if (IsQuickCombat())
        return;
    if (!gConfig.bCombatShowMouseHex)
        return;
    if (iNewMouseGridIndex == iLastMouseGridIndex && !forceUpdate)
        return;

    int i;
    hexcell* tcell;
    int iCopyHeight;
    for (i = 0; i < old_hexes.size(); ++i) {
        tcell = &cell[old_hexes[i]];
        iCopyHeight = COMBAT_HEX_HEIGHT;
        if (tcell->hexULY > COMBAT_AREA_HEIGHT - COMBAT_HEX_HEIGHT)
            iCopyHeight = COMBAT_AREA_HEIGHT - tcell->hexULY;

        combatMouseBackground->Draw(
            tcell->background_offset * (COMBAT_HEX_WIDTH + 1), 0,
            COMBAT_HEX_WIDTH + 1, iCopyHeight,
            SaveScreenPostGrid, tcell->hexULX, tcell->hexULY, false);
        tcell->background_offset = -1;
    }

    unsigned char offset_used[COMBAT_MOUSE_HEX_COUNT];
    int offset = 0;
    memset(offset_used, 0, sizeof(offset_used));
    for (i = 0; i < hexes.size(); ++i) {
        tcell = &cell[hexes[i]];
        // Retail bug: offset_used[offset] is read before the bound test.
        while (offset_used[offset] && offset < COMBAT_MOUSE_HEX_COUNT)
            ++offset;

        tcell->background_offset = offset;
        offset_used[offset] = 1;
        iCopyHeight = COMBAT_HEX_HEIGHT;
        if (tcell->hexULY > COMBAT_AREA_HEIGHT - COMBAT_HEX_HEIGHT)
            iCopyHeight = COMBAT_AREA_HEIGHT - tcell->hexULY;

        SaveScreenPostGrid->Draw(
            tcell->hexULX, tcell->hexULY, COMBAT_HEX_WIDTH + 1, iCopyHeight,
            combatMouseBackground, offset * (COMBAT_HEX_WIDTH + 1), 0, false);
    }

    for (i = 0; i < hexes.size(); ++i) {
        tcell = &cell[hexes[i]];
        SaveScreenPostGrid->Darken(tcell->hexULX, tcell->hexULY, COMBAT_HEX_WIDTH + 1, COMBAT_HEX_HEIGHT,
                           CombatCellShaded, 0, 0);
    }

    SLimitData SaveExtent = Extent;
    int iSaveLimitToExtent = LimitToExtent;
    Extent = heroWindowManager::NullLimits;
    LimitToExtent = 1;

    for (i = 0; i < old_hexes.size(); ++i) {
        tcell = &cell[old_hexes[i]];
        Extent.Include(SLimitData(tcell->hexULX, tcell->hexULY,
                                  tcell->hexULX + COMBAT_HEX_WIDTH,
                                  tcell->hexULY + COMBAT_HEX_HEIGHT - 1));
    }
    for (i = 0; i < hexes.size(); ++i) {
        tcell = &cell[hexes[i]];
        Extent.Include(SLimitData(tcell->hexULX, tcell->hexULY,
                                  tcell->hexULX + COMBAT_HEX_WIDTH,
                                  tcell->hexULY + COMBAT_HEX_HEIGHT - 1));
    }

    Extent.Clip(combatManager::CombatAreaLimits);
    SaveScreenPostGrid->Draw(
        Extent.iMinX, Extent.iMinY,
        Extent.Width(), Extent.Height(),
        gpWindowManager->screenBitmap,
        Extent.iMinX, Extent.iMinY, false);
    DrawFrame(false);
    gpWindowManager->UpdateScreen(Extent);

    Extent = SaveExtent;
    LimitToExtent = iSaveLimitToExtent;
    iLastMouseGridIndex = iNewMouseGridIndex;

    old_hexes.clear();
    for (i = 0; i < hexes.size(); ++i)
        old_hexes.push_back(hexes[i]);
}

VA(0x00494390, 0xA7)
DC_ADDRESS(0x084dac, 0x80)
MAC_ADDRESS(0x0a5df4, 0x178)
OD_ADDRESS(0x505c70, 0xbe)
DC_LOC(1113, 13)
void combatManager::UpdateMouseGrid(int iNewMouseGridIndex,
                                    int bAllowDuringAction)
{
    if (gbProcessingCombatAction && !bAllowDuringAction)
        return;

    std::vector<long> hexes;
    if (!ValidHex(iNewMouseGridIndex)
            || InInvisibleColumn(iNewMouseGridIndex))
        iNewMouseGridIndex = INVALID_HEX_INDEX;
    else
        hexes.push_back(iNewMouseGridIndex);

    UpdateMouseGrid(iNewMouseGridIndex, hexes, false);
}

// Underlays go behind the back wall and heroes. Within each row, draw
// walls, bodies, obstacles and living stacks by priority. In sieges the
// scan reverses below the drawbridge to keep the near wall in front.
//
//   rows 0..5      ---->      drawbridge at row 5
//   rows 6..10     <----      in open battles all rows run left to right
//
// A moving bridge goes down before its row and the lowered rope goes
// over it afterward. Chat and status panels are drawn last.
VA(0x00494440, 0x7d5)
DC_ADDRESS(0x084e2c, 0x5c8)
MAC_ADDRESS(0x0a5f6c, 0x758)  // anchor-global + retail arity
OD_ADDRESS(0x505d60, 0x7ae)
DC_LOC(1141, 250)
void combatManager::DrawFrame(bool update,
                              bool bLimitCreatureEffect,
                              bool bLimitDraw, int iDelay,
                              bool bRefreshBackground,
                              bool bDoDelayTil)
{
    if (bBattleOver)
        return;
    if (IsQuickCombat())
        return;
    if (!bCombatShowIt)
        return;

    int column;
    int row;
    SLimitData temp_limits;

    if (bLimitCreatureEffect) {
        ComputeMaxExtent();
        LimitToExtent = 1;
    }

    if (chatMan.ChatChanged()) {
        LimitToExtent = 0;
        bLimitCreatureEffect = bLimitDraw = false;
        if (bBackgroundDrawn) {
            SaveScreenPostGrid->Draw(
                mainWindow->m_chatWidget->x,
                mainWindow->m_chatWidget->y,
                mainWindow->m_chatWidget->width,
                mainWindow->m_chatWidget->height,
                gpWindowManager->screenBitmap,
                mainWindow->m_chatWidget->x,
                mainWindow->m_chatWidget->y, false);
        } else {
            DrawBackground();
        }
    } else if (bRefreshBackground) {
        if (bBackgroundDrawn) {
            if (bLimitCreatureEffect || bLimitDraw || LimitToExtent) {
                SaveScreenPostGrid->Draw(
                    Extent.iMinX, Extent.iMinY,
                    Extent.Width(), Extent.Height(),
                    gpWindowManager->screenBitmap,
                    Extent.iMinX, Extent.iMinY, false);
            } else {
                SaveScreenPostGrid->Draw(0, 0, SCREEN_WIDTH, COMBAT_AREA_HEIGHT,
                                 gpWindowManager->screenBitmap,
                                 0, 0, false);
            }
        } else {
            DrawBackground();
        }
    }

    for (row = 0; row < COMBAT_GRID_ROW_COUNT; row++) {
        for (column = 1; column < COMBAT_GRID_LAST_COLUMN; column++) {
            hexcell& tcell = cell[GetHexIndex(column, row)];
            if (tcell.attributes & hexcell::IS_OBSTACLE_ORIGIN) {
                TObstacle& obstacle = Obstacles[tcell.obstacleIndex];
                if (obstacle.info->underlay) {
                    if (obstacle.is_visible
                            || (obstacle.owner == currControl
                                && IsLocalHuman[currControl])
                            || (obstacle.owner != currControl
                                && !IsLocalHuman[currControl])
                            || DebugShowHiddenObjects) {
                        DrawObstacle(tcell);
                    }
                }
            }
        }
    }

    if (fortificationLevel > eFortificationNone) {
        const TWallTraits& traits =
            akWallTraits[combatTown->townType][eWallSectionBackWall];
        DrawObject(wallImages[eWallSectionBackWall][0],
                   traits.x, traits.y);
    }

    if (Heroes[COMBAT_ATTACKER]) {
        DrawCombatHero(cmbtHeroFlag[COMBAT_ATTACKER], 0,
                       cmbtHeroFlagFrame[COMBAT_ATTACKER],
                       COMBAT_ATTACKER_FLAG_X, COMBAT_FLAG_Y,
                       &sCmbtHeroFlagLimitData[COMBAT_ATTACKER], false);
        DrawCombatHero(cmbtHero[COMBAT_ATTACKER], cmbtHeroFrameType[COMBAT_ATTACKER],
                       cmbtHeroFrameIndex[COMBAT_ATTACKER],
                       COMBAT_ATTACKER_HERO_X, COMBAT_HERO_Y,
                       &sCmbtHeroLimitData[COMBAT_ATTACKER], false);
    }
    if (Heroes[COMBAT_DEFENDER]) {
        DrawCombatHero(cmbtHeroFlag[COMBAT_DEFENDER], 0,
                       cmbtHeroFlagFrame[COMBAT_DEFENDER],
                       COMBAT_DEFENDER_FLAG_X, COMBAT_FLAG_Y,
                       &sCmbtHeroFlagLimitData[COMBAT_DEFENDER], false);
        DrawCombatHero(cmbtHero[COMBAT_DEFENDER], cmbtHeroFrameType[COMBAT_DEFENDER],
                       cmbtHeroFrameIndex[COMBAT_DEFENDER],
                       COMBAT_DEFENDER_HERO_X, COMBAT_HERO_Y,
                       &sCmbtHeroLimitData[COMBAT_DEFENDER], true);
    }

    if (fortificationLevel > eFortificationNone)
        DrawWallAt(UPPER_TOWER_GRIDINDEX, 1);

    for (row = 0; row < COMBAT_GRID_ROW_COUNT; row++) {
        if (fortificationLevel > eFortificationNone
                && row == DRAWBRIDGE_HEX_Y
                && iDoorStatus != DOOR_UP) {
            const TWallTraits& traits =
                akWallTraits[combatTown->townType][eWallSectionDoor];
            DrawObject(wallImages[eWallSectionDoor][iDoorStatus],
                       traits.x, traits.y);
        }

        int xStart;
        int xStop;
        int xChange;
        if (fortificationLevel > eFortificationNone && row >= 6) {
            xStart = COMBAT_GRID_LAST_COLUMN;
            xStop = -1;
            xChange = -1;
        } else {
            xStart = 0;
            xStop = COMBAT_GRID_ROW_STRIDE;
            xChange = 1;
        }

        for (int drawPriority = 0; drawPriority <= DP_MAX;
                drawPriority++) {
            for (column = xStart; column != xStop;
                    column += xChange) {
                const int hex_index = GetHexIndex(column, row);

                if (fortificationLevel > eFortificationNone
                        && drawPriority == DP_WALLS)
                    DrawWallAt(hex_index, xChange);
                if (drawPriority == DP_DEAD_ARMIES)
                    DrawDeadOccupants(hex_index);
                if (drawPriority == DP_OBSTACLES)
                    DrawObstacleAt(hex_index);

                if (cell[hex_index].HasArmy())
                    DrawOccupant(hex_index, drawPriority, 0);
            }
        }

        if (fortificationLevel > eFortificationNone
                && row == DRAWBRIDGE_HEX_Y
                && iDoorStatus == DOOR_DOWN
                && wallImages[eWallSectionDoorRope][iDoorStatus]) {
            const TWallTraits& traits =
                akWallTraits[combatTown->townType][eWallSectionDoorRope];
            DrawObject(wallImages[eWallSectionDoorRope][iDoorStatus],
                       traits.x, traits.y);
        }
        PollSound();
    }

    if (fortificationLevel > eFortificationNone)
        DrawWallAt(LOWER_WALL_RIGHT_GRIDINDEX, -1);
    if (fortificationLevel > eFortificationNone)
        DrawWallAt(LOWER_TOWER_DRAW_GRIDINDEX, -1);

    mainWindow->DrawChatText(false);
    if (gConfig.iCombatViewArmy)
        DrawCreatureAndHeroSubwindows();

    if (bDoDelayTil) {
        GameTime::DelayTil(glTimers[GLOBAL_ANIMATION_TIMER_SLOT]);
        glTimers[GLOBAL_ANIMATION_TIMER_SLOT] = GameTime::NextFrameTime(
            glTimers[GLOBAL_ANIMATION_TIMER_SLOT],
            static_cast<long>(
                iDelay
                * combatManager::CombatSpeedMod[gConfig.iCombatSpeed]));
    }

    if (update) {
        if (bLimitCreatureEffect || bLimitDraw) {
            Extent.Clip(combatManager::CombatAreaLimits);
            gpWindowManager->UpdateScreen(Extent);
        } else {
            UpdateCombatArea();
        }
    }

    if (bLimitCreatureEffect || bLimitDraw)
        LimitToExtent = 0;
}

DC_ADDRESS(0x0853f4, 0x84)
MAC_ADDRESS(0x0a66c4, 0xb4)
DC_LOC(1399, 19)
void combatManager::DrawObstacleAt(int hex_index)
{
    hexcell& tcell = cell[hex_index];
    if (tcell.attributes & hexcell::IS_OBSTACLE_ORIGIN) {
        TObstacle& obstacle = Obstacles[tcell.obstacleIndex];
        if (!obstacle.info->underlay) {
            if (obstacle.is_visible
                    || (obstacle.owner == currControl
                        && IsLocalHuman[currControl])
                    || (obstacle.owner != currControl
                        && !IsLocalHuman[currControl])
                    || DebugShowHiddenObjects)
                DrawObstacle(tcell);
        }
    }
}

// Towers cover their archers. Other wall images can span three passes.
// Draw the strip inside the wall hex when visiting that hex. Draw the
// pieces projecting past its sides when visiting the neighboring rows.
//
//   wall image  +-------+----------+-------+
//               | left  | wall hex | right |
//               +-------+----------+-------+
//                       x         x + 44
VA(0x00494c20, 0x31c)
DC_ADDRESS(0x085478, 0x35a)
MAC_ADDRESS(0x0a6778, 0x36c)
OD_ADDRESS(0x506870, 0x4a5)
DC_LOC(1426, 145)
void combatManager::DrawWallAt(int hex_index, int dx)
{
    const TWallTraits* const wt_table = akWallTraits[combatTown->townType];

    for (int wall = eWallSectionDoor; wall < kNumWallSections; wall++) {
        const TWallTraits& traits = wt_table[wall];
        int frame = wall_frame[wall];
        Bitmap816* image = wallImages[wall][frame];
        int wallHex = traits.hex;
        if (wallHex != INVALID_HEX_INDEX && image) {
            if (wall == eWallSectionMainBuilding
                    || wall == eWallSectionMainBuildingCover
                    || wall == eWallSectionLowerTower
                    || wall == eWallSectionLowerTowerCover
                    || wall == eWallSectionUpperTower
                    || wall == eWallSectionUpperTowerCover
                    || wall == eWallSectionGate) {
                if (hex_index == wallHex) {
                    // Dead in retail (never read; SoD 3.1 /Od 0x506870,
                    // unconfirmed in Complete): the wall hex's cell.
                    const hexcell& c = cell[wallHex];
                    if (wall == eWallSectionMainBuildingCover
                            || wall == eWallSectionLowerTowerCover
                            || wall == eWallSectionUpperTowerCover) {
                        const TArcher* archer;
                        if (wall == eWallSectionMainBuildingCover)
                            archer = &Archers[eArcherMainBuilding];
                        else if (wall == eWallSectionLowerTowerCover)
                            archer = &Archers[eArcherLowerTower];
                        else
                            archer = &Archers[eArcherUpperTower];

                        if (archer->Sprite) {
                            int drawX;
                            if (archer->Facing == FACING_LEFT) {
                                drawX = archer->X
                                        - (archer->Sprite->GetWidth()
                                           - army::OFFSET_X);
                                if (akCreatureTypeTraits[archer->type].attributes
                                        & creatureDoubleWide)
                                    drawX += COMBAT_HEX_WIDTH;
                                if (archer->type == eCreatureMedusa)
                                    drawX -= 5;
                            } else {
                                drawX = archer->X - army::OFFSET_X;
                                if (akCreatureTypeTraits[archer->type].attributes
                                        & creatureDoubleWide)
                                    drawX -= COMBAT_HEX_WIDTH;
                                if (archer->type == eCreatureMedusa)
                                    drawX += 5;
                            }
                            int drawY = archer->Y - army::OFFSET_Y;

                            DrawArcher(
                                archer->Sprite, archer->Sequence, archer->Frame,
                                drawX, drawY, NULL,
                                archer->Facing == FACING_LEFT,
                                archer->Sequence == cs_wait
                                    && currArmyGroup == COMBAT_DEFENDER
                                    && currArmyIndex == archer->m_armySlot);
                        }
                    }

                    DrawWall(image, 0, 0, image->GetWidth(), image->GetHeight(),
                             traits.x, traits.y);
                }
            } else {
                if (hex_index
                        == wallHex + dx * COMBAT_GRID_ROW_STRIDE
                            - RowIsOdd(GridY(wallHex))
                        || (hex_index == wallHex && !GridY(wallHex))) {
                    const hexcell& c = cell[wallHex];
                    const int sw = c.hexULX - traits.x;
                    if (sw > 0)
                        DrawWall(image, 0, 0, sw, image->GetHeight(),
                                 traits.x, traits.y);
                } else if (hex_index
                        == wallHex - dx * COMBAT_GRID_ROW_STRIDE + 1
                            - RowIsOdd(GridY(wallHex))) {
                    const hexcell& c = cell[wallHex];
                    const int sx = c.hexULX - traits.x + COMBAT_HEX_WIDTH;
                    const int sw = image->GetWidth()
                                   - (c.hexULX - traits.x + COMBAT_HEX_WIDTH);
                    if (sw > 0)
                        DrawWall(image, sx, 0, sw, image->GetHeight(),
                                 c.hexULX + COMBAT_HEX_WIDTH, traits.y);
                }

                if (hex_index == wallHex) {
                    const hexcell& c = cell[wallHex];
                    int sourceX = c.hexULX - traits.x;
                    int width = COMBAT_HEX_WIDTH;
                    int dx = c.hexULX;
                    if (sourceX < 0) {
                        dx = traits.x;
                        width += sourceX;
                        sourceX = 0;
                    }
                    if (width > image->GetWidth() - sourceX)
                        width = image->GetWidth() - sourceX;
                    DrawWall(image, sourceX, 0, width, image->GetHeight(),
                             dx, traits.y);
                }
            }
        }
    }
}

// A double-wide corpse is recorded in both hexes. Draw it only once.
DC_ADDRESS(0x0857d4, 0x70)
MAC_ADDRESS(0x0a6ae4, 0x84)
DC_LOC(1581, 12)
void combatManager::DrawDeadOccupants(int index)
{
    hexcell& tcell = cell[index];
    for (int body = 0; body < tcell.iBodiesInHex; body++) {
        army* dead = tcell.get_dead_army(body);
        if (tcell.deadPartOfDouble[body] != dead->facing)
            dead->DrawToBuffer(tcell.refX, tcell.refY, 0);
    }
}

VA(0x00494f40, 0x147)
DC_ADDRESS(0x085844, 0x134)
MAC_ADDRESS(0x0a6b68, 0x194)
OD_ADDRESS(0x506ef0, 0x199)
DC_LOC(1602, 50)
void combatManager::DrawOccupant(int index, int iDrawPriority,
                                 int bNumBoxOnly)
{
    if (!ValidHex(index))
        return;

    const hexcell& hex = cell[index];
    int row = GridY(index);
    army* occupant = hex.get_army();
    if (iDrawPriority != DP_ALL
            && iDrawPriority != occupant->iDrawPriority)
        return;
    if (occupant->LetsPretendImNotHere)
        return;
    if (hex.partOfDouble == occupant->facing)
        return;

    occupant->DrawToBuffer(hex.refX, hex.refY, bNumBoxOnly);
    if (bMoatOn
            && (row != DRAWBRIDGE_HEX_Y || iDoorStatus == DOOR_UP)
            && iDrawPriority != DP_WALKING_DOWN) {
        if (index == moatCell[row]
                || (moatIsWide && index == moat2Cell[row]))
            DrawMoatOverlay(index);

        if (occupant->Is(creatureDoubleWide)) {
            int front = index + occupant->OffsetToFront();
            if (front == moatCell[row]
                    || (moatIsWide && front == moat2Cell[row]))
                DrawMoatOverlay(front);
        }

        occupant->DrawToBuffer(hex.refX, hex.refY, 1);
    }
}

// A waiting archer uses the highlight color only during its own turn.
VA(0x00495090, 0x114)
DC_ADDRESS(0x085978, 0xce)
MAC_ADDRESS(0x0a6cfc, 0x1bc)
OD_ADDRESS(0x5070f0, 0x11a)
DC_LOC(1661, 28)
int combatManager::DrawArcher(const CSprite* sprite, int sequence, int frame,
                              int x, int y, SLimitData* psLimitData,
                              bool isFlipped,
                              bool colorRow)
{
    SLimitData temp_limit_data;
    if (!psLimitData)
        psLimitData = &temp_limit_data;

    if (SaveBiggestExtent || LimitToExtent) {
        ComputeExtent(sprite, sequence, frame, x, y, psLimitData, isFlipped,
                      SaveBiggestExtent);
        if (ComputeExtentOnly)
            return 0;
    }

    if (LimitToExtent) {
        if (!psLimitData->Intersects(Extent))
            return 0;
    }

    unsigned int paletteIndex = 0;
    if (colorRow)
        paletteIndex = 96;
    sprite->DrawCreature(
        sequence, frame, 0, 0, sprite->GetWidth(), 232,
        gpWindowManager->screenBitmap, x, y, isFlipped, gGamePalette->Palette[paletteIndex]);
    return 1;
}

VA(0x004951b0, 0xfd)
DC_ADDRESS(0x085a48, 0x108)
MAC_ADDRESS(0x0a6eb8, 0x19c)
OD_ADDRESS(0x507360, 0xf7)
DC_LOC(1699, 29)
int combatManager::DrawCreature(const CSprite* sprite, int sequence, int frame,
                                int x, int y, SLimitData* psLimitData, int id,
                                bool isFlipped, int iColor)
{
    SLimitData temp_limit_data;
    if (!psLimitData)
        psLimitData = &temp_limit_data;

    if (SaveBiggestExtent || LimitToExtent) {
        ComputeExtent(sprite, sequence, frame, x, y, psLimitData, isFlipped,
                      SaveBiggestExtent);
        if (ComputeExtentOnly)
            return 0;
    }

    if (LimitToExtent) {
        if (!psLimitData->Intersects(Extent))
            return 0;
    }

    sprite->DrawCreature(
        sequence, frame, 0, 0, sprite->GetWidth(), sprite->GetHeight(),
        gpWindowManager->screenBitmap, x, y, isFlipped, iColor);
    return 1;
}

DC_ADDRESS(0x085b50, 0xda)
DC_LOC(1738, 24)
int combatManager::DrawCreatureAlpha(const CSprite* sprite, int sequence,
    int frame, int x, int y, SLimitData* psLimitData, bool isFlipped, int iColor)
{
    SLimitData temp_limit_data;
    if (!psLimitData)
        psLimitData = &temp_limit_data;
    if (SaveBiggestExtent || LimitToExtent) {
        ComputeExtent(sprite, sequence, frame, x, y, psLimitData, isFlipped,
                      SaveBiggestExtent);
        if (ComputeExtentOnly)
            return 0;
    }
    if (LimitToExtent) {
        if (!psLimitData->Intersects(Extent))
            return 0;
    }
    sprite->DrawCreatureAlpha(sequence, frame, 0, 0,
        sprite->GetWidth(), sprite->GetHeight(), gpWindowManager->screenBitmap,
        x, y, isFlipped, static_cast<unsigned short>(iColor));
    return 1;
}

VA(0x004952b0, 0xfb)
DC_ADDRESS(0x085c2c, 0xd2)
MAC_ADDRESS(0x0a7054, 0x198)
OD_ADDRESS(0x507670, 0xf2)
DC_LOC(1772, 23)
int combatManager::DrawCombatHero(const CSprite* sprite, int sequence,
                                  int frame, int x, int y,
                                  SLimitData* psLimitData,
                                  bool isFlipped)
{
    SLimitData temp_limit_data;
    if (!psLimitData)
        psLimitData = &temp_limit_data;

    if (SaveBiggestExtent || LimitToExtent) {
        ComputeExtent(sprite, sequence, frame, x, y, psLimitData, isFlipped,
                      SaveBiggestExtent);
        if (ComputeExtentOnly)
            return 0;
    }

    if (LimitToExtent) {
        if (!psLimitData->Intersects(Extent))
            return 0;
    }

    sprite->DrawCombatHero(
        sequence, frame, 0, 0, sprite->GetWidth(), sprite->GetHeight(),
        gpWindowManager->screenBitmap, x, y, isFlipped);
    return 1;
}

VA(0x004953b0, 0x144)
DC_ADDRESS(0x085d00, 0x13c)
MAC_ADDRESS(0x0a71ec, 0x1f8)
OD_ADDRESS(0x507830, 0xf1)
DC_LOC(1804, 22)
int combatManager::DrawSpellEffect(const CSprite* sprite, int frame,
                                   int x, int y,
                                   bool isFlipped,
                                   bool isAlpha)
{
    SLimitData psLimitData(x, y, x + sprite->GetWidth() - 1,
                      y + sprite->GetHeight() - 1);
    psLimitData.Clip(combatManager::CombatAreaLimits);

    // DC drawing.cpp:1809 calls ScrollTo here, before the extent is
    // accumulated; SoD 3.1 /Od 0x507830 has no such call.

    if (SaveBiggestExtent) {
        Extent.Include(psLimitData);
    }

    if (ComputeExtentOnly)
        return 0;

    if (LimitToExtent) {
        if (!psLimitData.Intersects(Extent))
            return 0;
    }

    sprite->DrawSpellEffect(
        0, frame, 0, 0, sprite->GetWidth(), psLimitData.iMaxY - y + 1,
        gpWindowManager->screenBitmap, x, y, isFlipped, isAlpha);
    return 1;
}

VA(0x00495500, 0x142)
DC_ADDRESS(0x085e3c, 0xde)
MAC_ADDRESS(0x0a73e4, 0x1f4)
OD_ADDRESS(0x5079f0, 0xf0)
DC_LOC(1836, 18)
int combatManager::DrawSpriteObject(const CSprite* sprite, int frame,
                                    int x, int y,
                                    bool isFlipped)
{
    SLimitData psLimitData(x, y, x + sprite->GetWidth() - 1,
                      y + sprite->GetHeight() - 1);

    psLimitData.Clip(combatManager::CombatAreaLimits);

    if (SaveBiggestExtent) {
        Extent.Include(psLimitData);
    }

    if (ComputeExtentOnly)
        return 0;

    if (LimitToExtent) {
        if (!psLimitData.Intersects(Extent))
            return 0;
    }

    sprite->Draw(
        0, frame, 0, 0, sprite->GetWidth(), psLimitData.iMaxY - y + 1,
        gpWindowManager->screenBitmap, x, y, isFlipped, true);
    return 1;
}

VA(0x00495650, 0xD9)
DC_ADDRESS(0x085f1c, 0x54)
MAC_ADDRESS(0x0a75d8, 0x14c)
OD_ADDRESS(0x507b20, 0x174)
DC_LOC(1865, 74)
int combatManager::DrawCreatureAndHeroSubwindows()
{
    if (mainWindow->m_heroSubWindows[COMBAT_ATTACKER]->IsShown())
        mainWindow->m_heroSubWindows[COMBAT_ATTACKER]->Draw(
            false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
    if (mainWindow->m_heroSubWindows[COMBAT_DEFENDER]->IsShown())
        mainWindow->m_heroSubWindows[COMBAT_DEFENDER]->Draw(
            false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
    if (mainWindow->m_creatureSubWindows[TCombatWindow::VERBOSE_LEFT]->IsShown())
        mainWindow->m_creatureSubWindows[TCombatWindow::VERBOSE_LEFT]->Draw(
            false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
    if (mainWindow->m_creatureSubWindows[TCombatWindow::VERBOSE_RIGHT]->IsShown())
        mainWindow->m_creatureSubWindows[TCombatWindow::VERBOSE_RIGHT]->Draw(
            false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
    if (mainWindow->m_creatureSubWindows[TCombatWindow::COMPACT_LEFT]->IsShown())
        mainWindow->m_creatureSubWindows[TCombatWindow::COMPACT_LEFT]->Draw(
            false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
    if (mainWindow->m_creatureSubWindows[TCombatWindow::COMPACT_RIGHT]->IsShown())
        mainWindow->m_creatureSubWindows[TCombatWindow::COMPACT_RIGHT]->Draw(
            false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
    return 1;
}

// Obstacles are anchored to their bottom row.
VA(0x00495730, 0x73)
DC_ADDRESS(0x085f70, 0x64)
MAC_ADDRESS(0x0a7724, 0x9c)
OD_ADDRESS(0x507d40, 0x7f)
DC_LOC(1948, 5)
int combatManager::DrawObstacle(const hexcell& c)
{
    TObstacle& obstacle = Obstacles[c.obstacleIndex];
    int yOffset = COMBAT_HEX_ROW_STEP * (obstacle.info->height - 1);
    return DrawSpriteObject(
        obstacle.sprite,
        ObstacleAnimationFrame % obstacle.sprite->GetNumFrames(),
        c.hexULX, c.hexULY - yOffset, false);
}

VA(0x004957b0, 0x125)
DC_ADDRESS(0x085fd4, 0xc2)
MAC_ADDRESS(0x0a77c0, 0x1bc)
OD_ADDRESS(0x507de0, 0xdb)
DC_LOC(1963, 18)
int combatManager::DrawWall(const Bitmap816* image, int x, int y,
                            int w, int h, int dx, int dy)
{
    SLimitData psLimitData(dx, dy, dx + w - 1, dy + h - 1);

    psLimitData.Clip(combatManager::CombatAreaLimits);

    if (SaveBiggestExtent) {
        Extent.Include(psLimitData);
    }

    if (ComputeExtentOnly)
        return 0;

    if (LimitToExtent) {
        if (!psLimitData.Intersects(Extent))
            return 0;
    }

    image->Draw(x, y, w, psLimitData.iMaxY - dy + 1,
                gpWindowManager->screenBitmap, dx, dy, true);
    return 1;
}

VA(0x004958e0, 0x129)
DC_ADDRESS(0x086098, 0x134)
MAC_ADDRESS(0x0a797c, 0x1b0)
OD_ADDRESS(0x507f00, 0xe6)
DC_LOC(1991, 18)
int combatManager::DrawObject(const Bitmap816* image, int x, int y)
{
    SLimitData psLimitData(x, y,
                      x + image->GetWidth() - 1,
                      y + image->GetHeight() - 1);

    psLimitData.Clip(combatManager::CombatAreaLimits);

    if (SaveBiggestExtent) {
        Extent.Include(psLimitData);
    }

    if (ComputeExtentOnly)
        return 0;

    if (LimitToExtent) {
        if (!psLimitData.Intersects(Extent))
            return 0;
    }

    image->Draw(0, 0, image->GetWidth(), psLimitData.iMaxY - y + 1,
                gpWindowManager->screenBitmap, x, y, true);
    return 1;
}

// Redraw the moat over the creature's feet. The visible strip ends at
// the next row's origin, above the bottom tip of the full hex.
//
//   y +  0  +----------+
//           |          |
//   y + 36  |==========|  six pixels of moat
//   y + 42  +----------+  next row begins
//           | overlap  |
//   y + 52  +----------+
VA(0x00495a10, 0x1d7)
DC_ADDRESS(0x0861cc, 0x1b2)
MAC_ADDRESS(0x0a7b2c, 0x28c)
OD_ADDRESS(0x508020, 0x1f9)
DC_LOC(2019, 65)
int combatManager::DrawMoatOverlay(int index)
{
    const hexcell& tcell = cell[index];
    const TWallTraits& traits =
        akWallTraits[combatTown->townType][eWallSectionMoat];
    const int moatHeight = 6;
    SLimitData moat_extent(tcell.hexULX, tcell.hexULY + COMBAT_HEX_ROW_STEP - moatHeight,
                           tcell.hexULX + COMBAT_HEX_WIDTH - 1,
                           tcell.hexULY + COMBAT_HEX_ROW_STEP - 1);
    moat_extent.Clip(combatManager::CombatAreaLimits);

    Bitmap816* image = wallImages[eWallSectionMoat][0];
    if (!image)
        return 0;

    SLimitData image_extent(
        traits.x, traits.y,
        traits.x + image->GetWidth() - 1,
        traits.y + image->GetHeight() - 1);
    moat_extent.Clip(image_extent);
    if (moat_extent.IsEmpty())
        return 0;

    if (SaveBiggestExtent)
        Extent.Include(moat_extent);
    if (ComputeExtentOnly)
        return 0;
    if (LimitToExtent && !moat_extent.Intersects(Extent))
        return 0;

    int sourceX;
    if (traits.x < moat_extent.iMinX)
        sourceX = moat_extent.iMinX - traits.x;
    else {
        sourceX = 0;
        moat_extent.iMinX = traits.x;
    }
    int sourceY;
    if (traits.y < moat_extent.iMinY)
        sourceY = moat_extent.iMinY - traits.y;
    else {
        sourceY = 0;
        moat_extent.iMinY = traits.y;
    }

    image->Draw(sourceX, sourceY,
                moat_extent.Width(), moat_extent.Height(),
                gpWindowManager->screenBitmap,
                moat_extent.iMinX, moat_extent.iMinY, true);
    return 1;
}

// Use the drawing paths in measurement mode to include every affected
// creature and archer without changing the screen.
VA(0x00495bf0, 0x35e)
DC_ADDRESS(0x086380, 0x32c)
MAC_ADDRESS(0x0a7db8, 0x408)
OD_ADDRESS(0x508300, 0x4a0)
DC_LOC(2093, 113)
void combatManager::ComputeMaxExtent()
{
    int i;
    for (i = 0; i < NUM_SIDES; i++) {
        for (int slot = 0; slot < MAX_COMBAT_ARMIES; slot++) {
            if (bCreatureEffect[i][slot]) {
                SaveBiggestExtent = true;
                ComputeExtentOnly = 1;
                Armies[i][slot].DrawToBuffer(
                    cell[Armies[i][slot].gridIndex].refX,
                    cell[Armies[i][slot].gridIndex].refY, 0);
                ComputeExtentOnly = 0;
                SaveBiggestExtent = false;
            }
        }
    }

    for (i = 0; i < NUM_SIDES; i++) {
        if (bHeroEffect[i] || bFlagEffect[i]) {
            // Evidence: SoD 3.1 at 0x508486 and 0x5084ec selects by side
            // even for the matching vertical coordinates.
            ComputeExtent(cmbtHero[i], cmbtHeroFrameType[i],
                          cmbtHeroFrameIndex[i],
                          i ? COMBAT_DEFENDER_HERO_X : COMBAT_ATTACKER_HERO_X,
                          i ? COMBAT_HERO_Y : COMBAT_HERO_Y,
                          &sCmbtHeroLimitData[i], i != COMBAT_ATTACKER, true);
            ComputeExtent(cmbtHeroFlag[i], 0,
                          cmbtHeroFlagFrame[i],
                          i ? COMBAT_DEFENDER_FLAG_X : COMBAT_ATTACKER_FLAG_X,
                          i ? COMBAT_FLAG_Y : COMBAT_FLAG_Y,
                          &sCmbtHeroFlagLimitData[i], 0, true);
        }
    }

    if (Obstacles.size() > 0) {
        for (TObstacle* obstacle = Obstacles.begin();
             obstacle != Obstacles.end(); obstacle++) {
            CSprite* sprite = obstacle->sprite;
            if (sprite && sprite->GetNumFrames() > 1) {
                int yOffset = COMBAT_HEX_ROW_STEP * (obstacle->info->height - 1);
                ComputeExtent(
                    sprite, 0, ObstacleAnimationFrame % sprite->GetNumFrames(),
                    cell[obstacle->grid_index].hexULX,
                    cell[obstacle->grid_index].hexULY - yOffset,
                    NULL, 0, true);
            }
        }
    }

    for (i = 0; i < kNumArchers; i++) {
        const TArcher& archer = Archers[i];
        if (bArcherEffect[i] && archer.Sprite) {
            SaveBiggestExtent = true;
            ComputeExtentOnly = 1;
            int drawX;
            if (archer.Facing == FACING_LEFT) {
                drawX = archer.X
                        - (archer.Sprite->GetWidth() - army::OFFSET_X);
                if (akCreatureTypeTraits[archer.type].attributes
                        & creatureDoubleWide)
                    drawX += COMBAT_HEX_WIDTH;
                if (archer.type == eCreatureMedusa)
                    drawX -= 5;
            } else {
                drawX = archer.X - army::OFFSET_X;
                if (akCreatureTypeTraits[archer.type].attributes
                        & creatureDoubleWide)
                    drawX -= COMBAT_HEX_WIDTH;
                if (archer.type == eCreatureMedusa)
                    drawX += 5;
            }
            int drawY = archer.Y - army::OFFSET_Y;
            DrawArcher(archer.Sprite, archer.Sequence, archer.Frame,
                       drawX, drawY, NULL,
                       archer.Facing == FACING_LEFT, false);
            ComputeExtentOnly = 0;
            SaveBiggestExtent = false;
        }
    }

    Extent.Clip(combatManager::CombatAreaLimits);
}

// Mirror the cropped frame within the original sprite, exchanging the
// left and right margins before computing the inclusive bounds.
//
//   normal    |..####......|
//   flipped   |......####..|
VA(0x00495f50, 0x17c)
DC_ADDRESS(0x0866ac, 0x10e)
MAC_ADDRESS(0x0a81c0, 0x1e8)
OD_ADDRESS(0x5088d0, 0x14f)
DC_LOC(2214, 35)
void combatManager::ComputeExtent(const CSprite* sprite, int sequence,
                                  int frame, int x, int y,
                                  SLimitData* psLimitData, int isFlipped,
                                  bool SaveBiggestExtent)
{
    SLimitData dummy;
    if (!psLimitData)
        psLimitData = &dummy;

    if (isFlipped) {
        psLimitData->iMinX = x + sprite->GetWidth()
            - (sprite->GetCroppedX(sequence, frame)
               + sprite->GetCroppedWidth(sequence, frame));
        psLimitData->iMaxX = x + sprite->GetWidth()
            - sprite->GetCroppedX(sequence, frame) - 1;
    } else {
        psLimitData->iMinX = x + sprite->GetCroppedX(sequence, frame);
        psLimitData->iMaxX = x + sprite->GetCroppedX(sequence, frame)
            + sprite->GetCroppedWidth(sequence, frame) - 1;
    }
    psLimitData->iMinY = y + sprite->GetCroppedY(sequence, frame);
    psLimitData->iMaxY = y + sprite->GetCroppedY(sequence, frame)
        + sprite->GetCroppedHeight(sequence, frame) - 1;

    psLimitData->Clip(combatManager::CombatAreaLimits);
    if (SaveBiggestExtent)
        Extent.Include(*psLimitData);
}

// Measure before advancing the frames. DrawFrame measures again, so the
// repaint covers the old image as well as the new one.
VA(0x004960d0, 0x76a)
DC_ADDRESS(0x0867bc, 0x6e2)
MAC_ADDRESS(0x0a83a8, 0x8ec)
OD_ADDRESS(0x508ae0, 0x857)
DC_LOC(2257, 260)
void combatManager::CycleCombatScreen()
{
    ResetLimitCreature();

    int side;
    for (side = 0; side < NUM_SIDES; side++) {
        if (cmbtHeroFlag[side] && Heroes[side]) {
            cmbtHeroFlagFrame[side] =
                (cmbtHeroFlagFrame[side] + 1)
                    % cmbtHeroFlag[side]->GetNumFrames();
            bFlagEffect[side] = 1;
        }
    }

    int selector_group;
    int selector_index;
    if (m_selectorArmy) {
        selector_group = m_selectorArmy->group;
        selector_index = m_selectorArmy->index;
    } else {
        selector_group = NO_COMBAT_STACK;
        selector_index = NO_COMBAT_STACK;
    }

    int highlighter_group;
    int highlighterSlot;
    if (highlighterOn) {
        highlighter_group = cell[highlighterIndex].armyGroup;
        highlighterSlot = cell[highlighterIndex].armyIndex;
    } else {
        highlighter_group = NO_COMBAT_STACK;
        highlighterSlot = NO_COMBAT_STACK;
    }

    bool CyclingCreatures = false;
    unsigned char bCycleMonster[NUM_SIDES][MAX_COMBAT_ARMIES];
    memset(bCycleMonster, 0, sizeof(bCycleMonster));
    for (side = 0; side < NUM_SIDES; side++) {
        for (int slot = 0; slot < numArmies[side]; slot++) {
            const army* stack = &Armies[side][slot];
            if (!stack->Is(creatureDead)
                    && !stack->IsIncapacitated()
                    && stack->armyType != eCreatureArrowTower) {
                if (stack->currFrameType == cs_fidget
                        || (stack->currFrameType == cs_wait
                            && stack->stdIcon->GetNumFrames(cs_fidget) > 0
                            && GameTime::ElapsedSince(stack->iLastFidgetTime)
                                > stack->sMonFrameInfo.iFidgetFrequency)) {
                    MarkCreatureEffect(side, slot);
                    CyclingCreatures = true;
                    bCycleMonster[side][slot] = 1;
                }
            }
            if (stack->is_in_area_highlight())
                MarkCreatureEffect(side, slot);
        }
    }

    if (selector_group != NO_COMBAT_STACK &&
        selector_index != NO_COMBAT_STACK)
        MarkCreatureEffect(selector_group, selector_index);
    if (highlighter_group != NO_COMBAT_STACK && highlighterSlot != NO_COMBAT_STACK)
        MarkCreatureEffect(highlighter_group, highlighterSlot);

    int nextCmbtHeroFrameType[NUM_SIDES];
    for (side = 0; side < NUM_SIDES; side++) {
        nextCmbtHeroFrameType[side] = -1;
        if (!cmbtHero[side])
            continue;

        if (cmbtHeroFrameType[side] == chs_defeat
                || cmbtHeroFrameType[side] == chs_victory
                || cmbtHeroFrameType[side] == chs_fidget) {
            bHeroEffect[side] = 1;
        } else if (cmbtHeroFrameType[side] == chs_stand
                   && !DohPlayedThisRound[side] && PlayDoh[side]) {
            if (iPlayer[currControl] == NO_PLAYER
                    || !gpGame->IsLocalHuman(iPlayer[currControl])) {
                PlayYeah[side] = 0;
                PlayDoh[side] = 0;
            } else {
                PlayYeah[side] = 0;
                PlayDoh[side] = 0;
                DohPlayedThisRound[side] = 1;
                if (cmbtHero[side]->GetNumFrames(
                        chs_defeat) > 0) {
                    nextCmbtHeroFrameType[side] =
                        chs_defeat;
                    bHeroEffect[side] = 1;
                }
            }
        } else if (cmbtHeroFrameType[side] == chs_stand
                   && !YeahPlayedThisRound[side] && PlayYeah[side]) {
            if (iPlayer[currControl] == NO_PLAYER
                    || !gpGame->IsLocalHuman(iPlayer[currControl])) {
                PlayYeah[side] = 0;
                PlayDoh[side] = 0;
            } else {
                PlayYeah[side] = 0;
                PlayDoh[side] = 0;
                YeahPlayedThisRound[side] = 1;
                if (cmbtHero[side]->GetNumFrames(
                        chs_victory) > 0) {
                    nextCmbtHeroFrameType[side] =
                        chs_victory;
                    bHeroEffect[side] = 1;
                }
            }
        } else if (cmbtHeroFrameType[side] == chs_stand
                   && GameTime::ElapsedSince(
                          cmbtHeroLastFidgetTime[side]) > COMBAT_HERO_FIDGET_TIME) {
            nextCmbtHeroFrameType[side] = chs_fidget;
            bHeroEffect[side] = 1;
        }
    }

    ComputeMaxExtent();

    if (CyclingCreatures) {
        for (side = 0; side < NUM_SIDES; side++) {
            for (int slot = 0; slot < numArmies[side]; slot++) {
                if (!bCycleMonster[side][slot])
                    continue;

                army* stack = &Armies[side][slot];
                if (stack->currFrameType == cs_wait) {
                    stack->currFrameType = cs_fidget;
                    stack->currFrameIndex = 0;
                } else {
                    if (stack->sMonFrameInfo.iFidgetFrequency
                            && SafeRandom(0, 100) >= 8)
                        stack->currFrameIndex++;
                    if (stack->currFrameIndex
                            >= stack->stdIcon->GetNumFrames(cs_fidget)) {
                        stack->currFrameType = cs_wait;
                        stack->currFrameIndex = 0;
                        stack->iLastFidgetTime = GameTime::Get();
                        if (stack->sMonFrameInfo.iFidgetFrequency > 0) {
                            stack->iLastFidgetTime = static_cast<unsigned long>(
                                stack->iLastFidgetTime
                                + (SafeRandom(
                                       0, stack->sMonFrameInfo.iFidgetFrequency) * 0.5
                                   - stack->sMonFrameInfo.iFidgetFrequency * 0.25));
                        }
                    }
                }
            }
        }
    }

    for (int heroSide = 0; heroSide < NUM_SIDES; heroSide++) {
        if (bHeroEffect[heroSide]) {
            if (nextCmbtHeroFrameType[heroSide] != -1) {
                cmbtHeroFrameType[heroSide] = nextCmbtHeroFrameType[heroSide];
                cmbtHeroFrameIndex[heroSide] = 0;
            } else {
                cmbtHeroFrameIndex[heroSide]++;
                if (cmbtHeroFrameIndex[heroSide]
                        >= cmbtHero[heroSide]->GetNumFrames(
                               cmbtHeroFrameType[heroSide])) {
                    cmbtHeroFrameType[heroSide] = chs_stand;
                    cmbtHeroFrameIndex[heroSide] = 0;
                    cmbtHeroLastFidgetTime[heroSide] = GameTime::Get();
                }
            }
        }
    }

    ObstacleAnimationFrame++;
    gGamePalette->Cycle(96, 103, -1);
    gGamePalette->Cycle(112, 119, -1);
    DrawFrame(true, true);
    // Dead in retail (never read; SoD 3.1 /Od 0x508ae0, confirmed in Complete):
    // the time since the last cycle; only its clock read remains.
    int elapsed = GameTime::ElapsedSince(glTimers[GLOBAL_COMBAT_CYCLE_TIMER_SLOT]);
    glTimers[GLOBAL_COMBAT_CYCLE_TIMER_SLOT] =
        GameTime::NextFrameTime(glTimers[GLOBAL_COMBAT_CYCLE_TIMER_SLOT], 100);
}

// Play the wince and the spell together, then finish the longer sequence.
VA(0x00496840, 0x1c5)
DC_ADDRESS(0x086ea0, 0x19c)
MAC_ADDRESS(0x0a8c94, 0x29c)
OD_ADDRESS(0x509580, 0x1d4)
DC_LOC(2524, 62)
void combatManager::SpellEffect(int effect, army* target_army, int iDelay,
                                bool bDoWince)
{
    if (IsQuickCombat())
        return;
    if (effect == eSpellEffectNone)
        return;
    if (effect < 0 || effect >= kNumSpellEffects)
        return;
    if (!akSpellEffectTraits[effect].m_name)
        return;

    if (target_army->currFrameType == cs_wince)
        bDoWince = false;

    if (LoadSpellEffect(effect))
        target_army->bShowPowEffect = true;

    int frame = 0;
    if (bDoWince) {
        target_army->currFrameType = cs_wince;
        while (frame < target_army->stdIcon->GetNumFrames(cs_wince)) {
            target_army->currFrameIndex = frame;
            if (frame < gCurLoadedSpellIcon->GetNumFrames())
                gCurSpellEffectFrame = frame;
            else
                gCurSpellEffectFrame = gCurLoadedSpellIcon->GetNumFrames();
            DrawFrame(true, false, false, DEFAULT_FRAME_DELAY, true, true);
            frame++;
        }
        target_army->currFrameType = cs_wait;
        target_army->currFrameIndex = 0;
        if (frame >= gCurLoadedSpellIcon->GetNumFrames())
            DrawFrame();
    }

    force_feedback::start_effect(akSpellEffectTraits[effect].m_immName, 1);
    while (frame < gCurLoadedSpellIcon->GetNumFrames()) {
        gCurSpellEffectFrame = frame;
        DrawFrame(true, false, false, iDelay, true, true);
        frame++;
    }
    target_army->bShowPowEffect = false;
    DrawFrame(true, false, false, iDelay, true, true);
}

VA(0x00496a10, 0x23d)
DC_ADDRESS(0x08703c, 0x23a)
MAC_ADDRESS(0x0a8f30, 0x278)
OD_ADDRESS(0x5097d0, 0x266)
DC_LOC(2593, 67)
void combatManager::SpellEffect(int effect, int hex, int iDelay,
                                bool leave_last_frame)
{
    if (IsQuickCombat())
        return;
    if (effect == eSpellEffectNone)
        return;
    if (effect < 0 || effect >= kNumSpellEffects)
        return;

    TSpellEffectTraits traits = akSpellEffectTraits[effect];
    if (!traits.m_name)
        return;

    LoadSpellEffect(effect);

    int x;
    int y;
    switch (traits.m_flags & SPELL_EFFECT_PLACEMENT_MASK) {
    case SPELL_EFFECT_PLACE_BOTTOM:
        x = cell[hex].refX - gCurLoadedSpellIcon->GetWidth() / 2;
        y = cell[hex].hexULY + COMBAT_HEX_HEIGHT - gCurLoadedSpellIcon->GetHeight();
        break;
    case SPELL_EFFECT_PLACE_CENTERED:
        x = cell[hex].refX - gCurLoadedSpellIcon->GetWidth() / 2;
        y = cell[hex].refY - 16 - gCurLoadedSpellIcon->GetHeight() / 2 - 21;
        break;
    case SPELL_EFFECT_PLACE_HEX:
        x = cell[hex].hexULX;
        y = cell[hex].hexULY + COMBAT_HEX_HEIGHT - gCurLoadedSpellIcon->GetHeight();
        break;
    }

    force_feedback::start_effect(akSpellEffectTraits[effect].m_immName, 1);
    for (int frame = 0; frame < gCurLoadedSpellIcon->GetNumFrames(); frame++) {
        DrawFrame(false, false, false, iDelay, true, true);
        gCurLoadedSpellIcon->DrawSpellEffect(
            0, frame, 0, 0, gCurLoadedSpellIcon->GetWidth(), gCurLoadedSpellIcon->GetHeight(),
            gpWindowManager->screenBitmap, x, y, false,
            (traits.m_flags & SPELL_EFFECT_ALPHA_BLEND) != 0);
        // DC drawing.cpp:2650 scrolls the viewport first and updates only
        // when ScrollTo did not redraw; SoD 3.1 /Od 0x5097d0 updates the
        // fixed combat area every frame.
        UpdateCombatArea();
    }

    if (!leave_last_frame)
        DrawFrame(true, false, false, iDelay, true, true);
}
