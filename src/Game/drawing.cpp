#include <algorithm>
#include <string.h>

#include "era_gifts.h"
#include "era.h"
#include "era_language.h"
#include "era_input.h"
#include "era_repairs.h"
#include "era_spell_hints.h"
#include "era_creatures.h"
#include "drawing.h"

#include "bitmap16.h"
#include "bitmap816.h"
#include "combatcontrolsubwindow.h"
#include "combatwindow.h"
#include "command.h"
#include "creaturetype.h"
#include "csprite.h"
#include "findpath.h"
#include "game.h"
#include "hdoptions.h"
#include "netmsg.h"
#include "global.h"
#include "kb.h"
#include "kbwin.h"
#include "misc.h"
#include "palette.h"
#include "prefs.h"
#include "drawprobe.h"
#include "redrawcheck.h"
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
#include "canvas.h"
#include "screengeometry.h"

// The grid lines stay on the cached battlefield until the background
// or a shaded area is redrawn.
i32 bGridWasShowing = 0;

// ComposeScene draws a picture in memory between frames. It must not
// give the sound helpers a turn that the original does not give them.
static bool s_composingScene = false;

static void get_creature_spell_message(char* buffer,
                                       const army* current_army,
                                       i32 current_hex)
{
    if (!combatManager::ValidHex(current_hex)) {
        buffer[0] = 0;
        return;
    }

    army* targetArmy;
    i32 currentSide = current_army->get_controlling_side();
    // "game bug fixes extended.dll" (0x492A56): the Santa Gremlin and the figures
    // speak of their spell as the Faerie Dragon does.
    const bool names = current_army->armyType == eCreatureSantaGremlin
        || Era::givenSpell(*current_army) >= 0;
    switch (names ? eCreatureFaerieDragon : current_army->armyType) {
    case eCreatureArchangel:
    case eCreatureSupremeArchangel:
        if (!Era::revivalHint(*current_army, current_hex, buffer)) {
            targetArmy = gpCombatManager->find_resurrection_target(
                currentSide, current_hex, combatManager::eCasterCreature);
            sprintf(buffer, (*GameText)[GENERAL_TEXT_COMBAT_RESURRECT_CURSOR_FORMAT], targetArmy->GetName());
        }
        break;
    case eCreatureCaliph:
        targetArmy = gpCombatManager->cell[current_hex].get_army();
        sprintf(buffer, (*GameText)[GENERAL_TEXT_COMBAT_CAST_SPELL_CURSOR_FORMAT], targetArmy->GetName());
        break;
    case eCreaturePitFoe:
        if (!Era::revivalHint(*current_army, current_hex, buffer)) {
            targetArmy = gpCombatManager->find_demonic_resurrection_target(
                currentSide, current_hex);
            sprintf(buffer, (*GameText)[GENERAL_TEXT_COMBAT_SUMMON_DEMONS_CURSOR_FORMAT], targetArmy->GetName());
        }
        break;
    // A Faerie Dragon can target an empty hex.
    case eCreatureFaerieDragon:
        targetArmy = gpCombatManager->cell[current_hex].get_army();
        if (!targetArmy) {
            sprintf(buffer, (*GameText)[GENERAL_TEXT_CAST_SPELL_FORMAT],
                    akSpellTraits[current_army->get_dragon_spell()].m_name);
        } else if (!Era::creatureSpellHint(*gpCombatManager, *targetArmy, buffer)) {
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
    default:
        // Leave the cursor message alone for other creatures.
        break;
    }
}

// The high end selects the precision for both ends of a damage range.
static std::string format_rounded(i32 amount, i32 high)
{
    if (high < 1000)
        return format_string(
            "%d",
            amount);

    if (high < 10000) {
        amount = (amount + 50) / 100;
        i32 whole = amount / 10;
        i32 fraction = amount % 10;
        if (fraction == 0) {
            return format_string(
                "%dk",
                whole);
        }
        return format_string(
            "%d.%dk",
            whole, fraction);
    }

    return format_string(
        "%dk",
        (amount + 500) / 1000);
}

// How many creatures of the stack this damage kills.
static i32 estimated_kills(const army* target, i32 damage)
{
    const i32 health = target->get_total_hit_points(false);
    if (health <= damage)
        return target->numTroops;
    const i32 size = target->sMonInfo.hitPoints;
    i32 left = health - damage;
    if (size > 1)
        left = left / size + (left % size > 0);
    return target->numTroops - left;
}

// "wog native dialogs.era" (0x1001FF60 at 0x492F50) adds the losses.
static std::string kills_text(const army* target, i32 low, i32 high)
{
    const i32 most = estimated_kills(target, high);
    const i32 least = low == high ? most : estimated_kills(target, low);
    std::string range;
    if (least == most)
        range = most > 9999 ? format_string("%dk", most / 1000) : format_string("%d", most);
    else if (least > 9999)
        range = format_string("%dk-%dk", least / 1000, most / 1000);
    else
        range = format_string("%d-%d", least, most);
    // 0x100200D3 formats the count first, then joins the two hints with one space.
    return std::string(" ") + Era::fillText(Era::modText("wnd.combat.show_killed"), range);
}

static std::string get_estimated_damage(const army* currArmy,
                                        army* target,
                                        bool ranged,
                                        i32 distance)
{
    // Retail bug: With Basic Forgetfulness the shot uses half the
    // shooters (at least one). The preview still counts the whole stack,
    // unless the stack is blessed or cursed.
    i32 troops = currArmy->numTroops;
    if (Era::engineRepairs() && ranged && currArmy->spellInfluence[eSpellForgetfulness] > 0
        && troops > 1)
        troops /= 2;
    i32 low = currArmy->sMonInfo.damageLowBound * troops;
    i32 high = currArmy->sMonInfo.damageHighBound * troops;
    std::string result;

    if (currArmy->spellInfluence[eSpellBless]
        || currArmy->spellInfluence[eSpellCurse]) {
        low = high = currArmy->ComputeBaseDamage(true);
    } else if (currArmy->armyType == eCreatureBallista) {
        hero* controller = currArmy->get_controller();
        low *= controller->GetPrimarySkill(ePriSkillAttack) + 1;
        high *= controller->GetPrimarySkill(ePriSkillAttack) + 1;
    }

    low = currArmy->adjust_damage(target, low, ranged, true, distance, NULL);
    high = currArmy->adjust_damage(target, high, ranged, true, distance, NULL);
    if (low == high) {
        result = format_rounded(high, high);
    } else {
        result = format_string(
            "%s-%s",
            format_rounded(low, high).c_str(),
            format_rounded(high, high).c_str());
    }
    if (Era::plugins())
        result += kills_text(target, low, high);
    return result;
}

bool combatManager::show_creature_spell_error(
    char* buffer, const army* current_army)
{
    if (!ValidHex(lastCellIndex))
        return false;
    if (current_army->armyType != eCreatureArchangel
            && current_army->armyType != eCreatureSupremeArchangel
            && current_army->armyType != eCreaturePitFoe
            && current_army->armyType != eCreatureOgreMage)
        return false;

    hexcell* tcell;
    army* targetArmy;
    i32 i;

    tcell = &cell[lastCellIndex];
    targetArmy = tcell->get_army();
    if (!targetArmy) {
        if (tcell->attributes & hexcell::IS_BLOCKED) {
            return false;
        }
        for (i = tcell->iBodiesInHex - 1; i >= 0; i--) {
            i32 deadSide = tcell->deadArmyGroup[i];
            i32 deadSlot = tcell->deadArmyIndex[i];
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
    if (!targetArmy->Is(creatureDead)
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
        if (!targetArmy->Is(creatureAlive)) {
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
    case eCreatureSupremeArchangel:
        // Retail bug: the Archangels themselves are not left out. If the
        // pointer is on them and only a few are left, the game says that
        // they lack the power to raise themselves. They never can.
        if (targetArmy->origNumTroops <= targetArmy->numTroops)
            return false;
        if (!targetArmy->Is(creatureAlive)) {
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
    default:
        // Other casters have no creature-specific error message.
        break;
    }
    return false;
}

void combatManager::CombatMessage(i32 command)
{
    if (!bCombatShowIt)
        return;
    if (IsQuickCombat())
        return;

    army* currentArmy = get_current_army();
    army* targetArmy = NULL;
    bool highPriority = false;
    if (currentArmy->groupToAttack >= 0 && currentArmy->indexToAttack >= 0)
        targetArmy = &Armies[currentArmy->groupToAttack][currentArmy->indexToAttack];

    i32 distance;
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
        i32 distance = get_distance(currentArmy->gridIndex,
                                    targetArmy->gridIndex);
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
        i32 wall;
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
    Era::itemHint(Era::BattleScreen, TCombatWindow::COMBAT_FIELD_ID, u32(currControl) < NUM_SIDES ? Heroes[currControl] : NULL,
                  gText, sizeof(gText));
    mainWindow->combat_message(gText, false, highPriority);
}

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

void combatManager::UpdateCombatArea()
{
    if (IsQuickCombat())
        return;
    if (!bCombatShowIt)
        return;
    UpdateBattle(combatManager::CombatAreaLimits);
}

// Shade the active stack, enemy targets and reachable empty hexes.
void combatManager::SetupGridForArmy(const army* thisArmy)
{
    if (IsQuickCombat() || thisArmy->armyType == eCreatureArrowTower)
        return;
    if (!gConfig.iCombatGridLevel && !InPlacementPhase)
        return;

    memset(iCurDrawGridShade, 0, sizeof(iCurDrawGridShade));

    gpSearchArray->SeedCombatPosition(thisArmy, thisArmy->get_controlling_side(),
                                      thisArmy->GetSpeed(), InPlacementPhase);

    for (i32 i = 0; i < COMBAT_GRID_CELLS; i++) {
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

// Shade the hexes again below the mouse's marks.
i32 combatManager::UpdateGrid(i32 bPostGridIsClean, i32 bSetupGrid)
{
    if (IsQuickCombat())
        return 0;

    // Retail bug: the original wipes the mouse's marks here and later
    // restores the hexes below them as they were before this update.
    if (!bPostGridIsClean)
        UnshadeMouseGrid();
    const i32 updated = UpdateGridMarks(bPostGridIsClean, bSetupGrid);
    // A shaded hex can have the colour of a creature's shadow.
    if (updated)
        draw_probe::forget();
    if (!bPostGridIsClean)
        ShadeMouseGrid();
    return updated;
}

// Two pictures keep the battlefield, without and with its grid.
//
//   SaveScreenPreGrid            SaveScreenPostGrid
//   +------------------+         +------------------+
//   |                  | restore |    +----------+  |
//   |     unshaded     | ------> | () |  shades  |  |
//   |                  |         |    |  + lines |  |
//   +------------------+         +----+----------+--+
//
// Restore the bounds of both the old and new marks before shading again.
// Retail bug: the original keeps and restores only the grid's visible
// columns. The war machines' hexes, () above, lie outside them: their
// shades stay, and grow darker each time.
i32 combatManager::UpdateGridMarks(i32 bPostGridIsClean, i32 bSetupGrid)
{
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

    i32 i;
    u8 update = 0;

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

                UpdateLimits.Clip(combatManager::CombatAreaLimits);

                SaveScreenPreGrid->Draw(
                    UpdateLimits.iMinX, UpdateLimits.iMinY,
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

// Compose the battlefield without anything that moves.
void combatManager::ComposeBackground()
{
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

    SaveScreenPostGrid->Draw(0, 0, LAYOUT_WIDTH, COMBAT_AREA_HEIGHT,
                             SaveScreenPreGrid, 0, 0, false);
    UpdateGrid(1, 0);
    DrawHoverRange();
}

void combatManager::DrawBackground()
{
    TBattleView field;
    if (IsQuickCombat())
        return;
    if (bBackgroundDrawn)
        return;

    ComposeBackground();
    // The mouse's hexes are still marked, though the new background shows
    // no mark.
    ShadeMouseGrid();
    SaveScreenPostGrid->Draw(0, 0, LAYOUT_WIDTH, COMBAT_AREA_HEIGHT,
                     &field, 0, 0, false);
    bBackgroundDrawn = 1;
}

// Copy a hex between the background and its slot in the strip below.
// The last row's hexes reach under the command bar.
void combatManager::CopyMouseHex(const hexcell& hex, bool save)
{
    const i32 slot = hex.background_offset * (COMBAT_HEX_WIDTH + 1);
    i32 height = COMBAT_HEX_HEIGHT;
    if (hex.hexULY > COMBAT_AREA_HEIGHT - COMBAT_HEX_HEIGHT)
        height = COMBAT_AREA_HEIGHT - hex.hexULY;
    if (save)
        SaveScreenPostGrid->Draw(hex.hexULX, hex.hexULY, COMBAT_HEX_WIDTH + 1, height,
                                 combatMouseBackground, slot, 0, false);
    else
        combatMouseBackground->Draw(slot, 0, COMBAT_HEX_WIDTH + 1, height,
                                    SaveScreenPostGrid, hex.hexULX, hex.hexULY, false);
}

// Take the marks of the mouse's hexes off the background, and put them
// on again over a background that has changed.
void combatManager::UnshadeMouseGrid()
{
    for (i32 i = 0; i < COMBAT_GRID_CELLS; i++)
        if (cell[i].background_offset != -1)
            CopyMouseHex(cell[i], false);
}

void combatManager::ShadeMouseGrid()
{
    i32 i;
    for (i = 0; i < COMBAT_GRID_CELLS; i++)
        if (cell[i].background_offset != -1)
            CopyMouseHex(cell[i], true);
    for (i = 0; i < COMBAT_GRID_CELLS; i++)
        if (cell[i].background_offset != -1)
            SaveScreenPostGrid->Darken(cell[i].hexULX, cell[i].hexULY,
                                       COMBAT_HEX_WIDTH + 1, COMBAT_HEX_HEIGHT,
                                       CombatCellShaded, 0, 0);
}

// The mouse overlay keeps up to 19 backgrounds in one horizontal strip.
// Save all new backgrounds before darkening any hex. Adjacent copies
// overlap by a pixel and the tips also overlap vertically.
//
//   +----45----+----45----+----45----+
//   |   hex 0  |   hex 1  |   hex 2  | ...
//   +----------+----------+----------+
void combatManager::UpdateMouseGrid(i32 iNewMouseGridIndex,
                                    const std::vector<i32>& hexes,
                                    bool forceUpdate)
{
    TBattleView field;
    static i32 iLastMouseGridIndex = INVALID_HEX_INDEX;

    static std::vector<i32> old_hexes;

    if (bBattleOver)
        return;
    if (IsQuickCombat())
        return;
    if (!gConfig.bCombatShowMouseHex)
        return;
    if (iNewMouseGridIndex == iLastMouseGridIndex && !forceUpdate)
        return;

    // The mark can have the colour of a creature's shadow.
    draw_probe::forget();

    i32 i;
    hexcell* tcell;
    i32 iCopyHeight;
    // Retail bug: old_hexes outlives the battle. If the other player drops
    // out while a hex is shaded, the next battle restores that hex with
    // background_offset at -1 and reads in front of the saved picture.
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

    u8 offset_used[COMBAT_MOUSE_HEX_COUNT];
    i32 offset = 0;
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
    i32 iSaveLimitToExtent = LimitToExtent;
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
        &field,
        Extent.iMinX, Extent.iMinY, false);
    DrawFrame(false);
    UpdateBattle(Extent);
    redraw_check::combatScreen("UpdateMouseGrid");

    Extent = SaveExtent;
    LimitToExtent = iSaveLimitToExtent;
    iLastMouseGridIndex = iNewMouseGridIndex;

    old_hexes.clear();
    for (i = 0; i < hexes.size(); ++i)
        old_hexes.push_back(hexes[i]);
}

void combatManager::UpdateMouseGrid(i32 iNewMouseGridIndex,
                                    i32 bAllowDuringAction)
{
    if (gbProcessingCombatAction && !bAllowDuringAction)
        return;

    std::vector<i32> hexes;
    if (!ValidHex(iNewMouseGridIndex)
            || InInvisibleColumn(iNewMouseGridIndex))
        iNewMouseGridIndex = INVALID_HEX_INDEX;
    else if (!HDHoverExtensions())
        hexes.push_back(iNewMouseGridIndex);
    else if (!PointerShadowHexes(iNewMouseGridIndex, hexes)) {
        // On another stack the attack places the shadow
        // (CheckSetMouseDirection); coming from elsewhere the old one goes.
        if (last_attack_cursor < const_attack_northeast
            || last_attack_cursor > const_attack_down)
            UpdateMouseGrid(iNewMouseGridIndex, hexes, true);
        return;
    }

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
// over it afterward.
void combatManager::DrawScene()
{
    i32 column;
    i32 row;

    for (row = 0; row < COMBAT_GRID_ROW_COUNT; row++) {
        for (column = 1; column < COMBAT_GRID_LAST_COLUMN; column++) {
            hexcell& tcell = cell[GetHexIndex(column, row)];
            if (!(tcell.attributes & hexcell::IS_OBSTACLE_ORIGIN))
                continue;
            TObstacle& obstacle = Obstacles[tcell.obstacleIndex];
            if (!obstacle.info->underlay)
                continue;
            if (IsObstacleShown(obstacle))
                DrawObstacle(tcell);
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

        i32 xStart;
        i32 xStop;
        i32 xChange;
        if (fortificationLevel > eFortificationNone && row >= 6) {
            xStart = COMBAT_GRID_LAST_COLUMN;
            xStop = -1;
            xChange = -1;
        } else {
            xStart = 0;
            xStop = COMBAT_GRID_ROW_STRIDE;
            xChange = 1;
        }

        for (i32 drawPriority = 0; drawPriority <= DP_MAX;
                drawPriority++) {
            for (column = xStart; column != xStop;
                    column += xChange) {
                const i32 hex_index = GetHexIndex(column, row);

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
        if (!s_composingScene)
            PollSound();
    }

    if (fortificationLevel > eFortificationNone)
        DrawWallAt(LOWER_WALL_RIGHT_GRIDINDEX, -1);
    if (fortificationLevel > eFortificationNone)
        DrawWallAt(LOWER_TOWER_DRAW_GRIDINDEX, -1);
}

// What the screen shows of one stack, hero, flag, archer, obstacle or
// piece of wall: enough of its state to tell a different picture, and
// the pixels it takes. The first number is 0 where there is nothing.
struct TShownPicture {
    enum { STATE_SIZE = 20 };
    i32 state[STATE_SIZE];
    SLimitData extent;

    void clear()
    {
        memset(state, 0, sizeof(state));
        extent = heroWindowManager::NullLimits;
    }
};

struct TShownPictures {
    TShownPicture stacks[combatManager::NUM_SIDES][combatManager::MAX_COMBAT_ARMIES];
    TShownPicture heroes[combatManager::NUM_SIDES];
    TShownPicture flags[combatManager::NUM_SIDES];
    TShownPicture archers[combatManager::kNumArchers];
    TShownPicture obstacles[COMBAT_GRID_CELLS];
    TShownPicture walls[combatManager::kNumWallSections];
};

const i32 kNumShownPictures = sizeof(TShownPictures) / sizeof(TShownPicture);
static TShownPictures s_shown;
static TShownPictures s_current;

// Look at everything that can change its picture. The bounds are measured
// by the drawing functions themselves.
void combatManager::DescribePictures()
{
    TShownPictures& now = s_current;
    TShownPicture* all = reinterpret_cast<TShownPicture*>(&now);
    i32 i;
    for (i = 0; i < kNumShownPictures; i++)
        all[i].clear();

    const SLimitData save_extent = Extent;
    const i32 save_limit = LimitToExtent;
    LimitToExtent = 0;

    i32 side;
    for (side = 0; side < NUM_SIDES; side++) {
        for (i32 slot = 0; slot < numArmies[side]; slot++) {
            army& stack = Armies[side][slot];
            if (!stack.stdIcon || !ValidHex(stack.gridIndex)
                    || stack.armyType == eCreatureArrowTower)
                continue;
            const hexcell& hex = cell[stack.gridIndex];
            const bool stands = hex.HasArmy() && hex.armyGroup == side
                                && hex.armyIndex == slot;
            if (!stands && !stack.Is(creatureDead))
                continue;
            if (stack.currFrameIndex < 0
                    || stack.currFrameIndex
                        >= stack.stdIcon->GetNumFrames(stack.currFrameType))
                continue;
            TShownPicture& picture = now.stacks[side][slot];
            Extent = heroWindowManager::NullLimits;
            stack.IncludeExtent();
            if (bMoatOn) {
                Extent.Include(hex.limits());
                Extent.Include(cell[stack.get_second_grid_index()].limits());
            }
            stack.DescribePicture(picture.state, TShownPicture::STATE_SIZE);
            if (!stands)
                picture.state[0] = 2;
            picture.extent = Extent;
        }

        if (Heroes[side]) {
            TShownPicture& figure = now.heroes[side];
            figure.state[0] = 1;
            figure.state[1] = cmbtHeroFrameType[side];
            figure.state[2] = cmbtHeroFrameIndex[side];
            ComputeExtent(cmbtHero[side], cmbtHeroFrameType[side],
                          cmbtHeroFrameIndex[side],
                          side ? COMBAT_DEFENDER_HERO_X : COMBAT_ATTACKER_HERO_X,
                          COMBAT_HERO_Y, &figure.extent, side != COMBAT_ATTACKER, false);
            TShownPicture& flag = now.flags[side];
            flag.state[0] = 1;
            flag.state[1] = cmbtHeroFlagFrame[side];
            ComputeExtent(cmbtHeroFlag[side], 0, cmbtHeroFlagFrame[side],
                          side ? COMBAT_DEFENDER_FLAG_X : COMBAT_ATTACKER_FLAG_X,
                          COMBAT_FLAG_Y, &flag.extent, 0, false);
        }
    }

    for (i = 0; i < kNumArchers; i++) {
        const TArcher& archer = Archers[i];
        if (fortificationLevel == eFortificationNone || !archer.Sprite)
            continue;
        TShownPicture& picture = now.archers[i];
        picture.state[0] = 1;
        picture.state[1] = archer.Sequence;
        picture.state[2] = archer.Frame;
        picture.state[3] = archer.Facing;
        if (archer.Sequence == cs_wait && currArmyGroup == COMBAT_DEFENDER
                && currArmyIndex == archer.m_armySlot)
            picture.state[4] = gGamePalette->Palette[96];
        // Wide enough for either facing and for the shift of wide archers.
        picture.extent = SLimitData(
            archer.X - archer.Sprite->GetWidth(), archer.Y - army::OFFSET_Y,
            archer.X + archer.Sprite->GetWidth(),
            archer.Y - army::OFFSET_Y + archer.Sprite->GetHeight() - 1);
    }

    for (i = 0; i < COMBAT_GRID_CELLS; i++) {
        if (!(cell[i].attributes & hexcell::IS_OBSTACLE_ORIGIN))
            continue;
        const TObstacle& obstacle = Obstacles[cell[i].obstacleIndex];
        if (!IsObstacleShown(obstacle) || !obstacle.sprite)
            continue;
        TShownPicture& picture = now.obstacles[i];
        picture.state[0] = 1;
        picture.state[1] = ObstacleAnimationFrame % obstacle.sprite->GetNumFrames();
        memcpy(&picture.state[2], &obstacle.sprite, sizeof(obstacle.sprite));
        const i32 top = cell[i].hexULY - COMBAT_HEX_ROW_STEP * (obstacle.info->height - 1);
        picture.extent = SLimitData(
            cell[i].hexULX, top,
            cell[i].hexULX + obstacle.sprite->GetWidth() - 1,
            top + obstacle.sprite->GetHeight() - 1);
    }

    if (fortificationLevel > eFortificationNone) {
        for (i = 0; i < kNumWallSections; i++) {
            const bool door = i == eWallSectionDoor || i == eWallSectionDoorRope;
            const i32 frame = door ? iDoorStatus : wall_frame[i];
            const TWallTraits& traits = akWallTraits[combatTown->townType][i];
            const Bitmap816* image = 0;
            if (frame >= 0 && frame < MAX_WALL_LEVELS)
                image = wallImages[i][frame];
            if (!image)
                continue;
            TShownPicture& picture = now.walls[i];
            picture.state[0] = 1;
            picture.state[1] = frame;
            picture.extent = SLimitData(traits.x, traits.y,
                                        traits.x + image->GetWidth() - 1,
                                        traits.y + image->GetHeight() - 1);
        }
    }

    Extent = save_extent;
    LimitToExtent = save_limit;
}

// The callers bound the pictures they know to change. Others change with
// them: the number beside a neighbor moves when the hex in front of it
// empties, quicksand appears, a selection ends. Take in both pictures of
// whatever the screen does not show as it is now.
// Retail bug: the original draws the part of those inside its bounds and
// leaves the old part outside.
void combatManager::IncludeChangedPictures()
{
    DescribePictures();
    const TShownPicture* now = reinterpret_cast<const TShownPicture*>(&s_current);
    const TShownPicture* shown = reinterpret_cast<const TShownPicture*>(&s_shown);
    for (i32 i = 0; i < kNumShownPictures; i++) {
        if (!memcmp(now[i].state, shown[i].state, sizeof(now[i].state)))
            continue;
        if (now[i].state[0])
            Extent.Include(now[i].extent);
        if (shown[i].state[0])
            Extent.Include(shown[i].extent);
    }
}

void combatManager::KeepShownPictures()
{
    DescribePictures();
    s_shown = s_current;
}

// The whole battlefield as it is now, at its place in another bitmap of the
// screen's size.
void combatManager::ComposeScene(Bitmap16Bit* target)
{
    Bitmap16Bit* save_screen = gpWindowManager->screenBitmap;
    const SLimitData save_extent = Extent;
    const bool save_biggest = SaveBiggestExtent;
    const i32 save_limit = LimitToExtent;
    const i32 save_compute = ComputeExtentOnly;
    gpWindowManager->screenBitmap = target;
    SaveBiggestExtent = false;
    LimitToExtent = 0;
    ComputeExtentOnly = 0;
    s_composingScene = true;

    TBattleView field;
    SaveScreenPostGrid->Draw(0, 0, LAYOUT_WIDTH, COMBAT_AREA_HEIGHT, &field, 0, 0, false);
    DrawScene();
    if (mainWindow->m_chatWidget)
        mainWindow->m_chatWidget->Draw();
    if (gConfig.iCombatViewArmy)
        DrawCreatureAndHeroSubwindows();

    s_composingScene = false;
    gpWindowManager->screenBitmap = save_screen;
    Extent = save_extent;
    SaveBiggestExtent = save_biggest;
    LimitToExtent = save_limit;
    ComputeExtentOnly = save_compute;
}

// Restore the background, draw the scene and, last, the chat and status
// panels. A limited frame redraws only the bounds of what changes.
void combatManager::DrawFrame(bool update,
                              bool bLimitCreatureEffect,
                              bool bLimitDraw, i32 iDelay,
                              bool bRefreshBackground,
                              bool bDoDelayTil)
{
    if (bBattleOver)
        return;
    if (IsQuickCombat())
        return;
    if (!bCombatShowIt)
        return;

    if (bLimitCreatureEffect) {
        ComputeMaxExtent();
        LimitToExtent = 1;
    }

    if (bLimitDraw)
        LimitToExtent = 1;
    // New chat, or a new background below a limited frame, reaches beyond
    // its bounds: widen them, for the caller's update as well.
    // Retail bug: the original restores the chat's box alone and draws all
    // creatures over the battlefield it left as it was. Their shadows get
    // darker with each line of chat.
    if (LimitToExtent) {
        if (chatMan.ChatChanged() || !bBackgroundDrawn)
            Extent = combatManager::CombatAreaLimits;
        IncludeChangedPictures();
        Extent.Clip(combatManager::CombatAreaLimits);
    }
    if (bRefreshBackground) {
        const SLimitData area = LimitToExtent ? Extent : combatManager::CombatAreaLimits;
        DrawBackground();
        TBattleView field;
        SaveScreenPostGrid->Draw(area.iMinX, area.iMinY, area.Width(), area.Height(),
                                 &field,
                                 area.iMinX, area.iMinY, false);
    }

    DrawScene();

    mainWindow->DrawChatText(false);
    if (gConfig.iCombatViewArmy)
        DrawCreatureAndHeroSubwindows();

    if (bDoDelayTil) {
        GameTime::DelayTil(glTimers[GLOBAL_ANIMATION_TIMER_SLOT]);
        glTimers[GLOBAL_ANIMATION_TIMER_SLOT] = GameTime::NextFrameTime(
            glTimers[GLOBAL_ANIMATION_TIMER_SLOT],
            static_cast<i32>(
                iDelay
                * combatManager::CombatSpeedMod[gConfig.iCombatSpeed]));
    }

    if (update) {
        if (bLimitCreatureEffect || bLimitDraw) {
            Extent.Clip(combatManager::CombatAreaLimits);
            UpdateBattle(Extent);
        } else {
            UpdateCombatArea();
        }
        redraw_check::combatScreen("DrawFrame");
    }

    // A whole frame that the caller shows in part, or later, does not
    // count as shown.
    if (update || LimitToExtent)
        KeepShownPictures();
    if (bLimitCreatureEffect || bLimitDraw)
        LimitToExtent = 0;
}

// Hidden traps show to the side that laid them.
bool combatManager::IsObstacleShown(const TObstacle& obstacle) const
{
    return obstacle.is_visible
        || (obstacle.owner == currControl && IsLocalHuman[currControl])
        || (obstacle.owner != currControl && !IsLocalHuman[currControl])
        || DebugShowHiddenObjects;
}

void combatManager::DrawObstacleAt(i32 hex_index)
{
    hexcell& tcell = cell[hex_index];
    if (!(tcell.attributes & hexcell::IS_OBSTACLE_ORIGIN))
        return;
    TObstacle& obstacle = Obstacles[tcell.obstacleIndex];
    if (obstacle.info->underlay)
        return;

    if (IsObstacleShown(obstacle))
        DrawObstacle(tcell);
}

// Towers cover their archers. Other wall images can span three passes.
// Draw the strip inside the wall hex when visiting that hex. Draw the
// pieces projecting past its sides when visiting the neighboring rows.
//
//   wall image  +-------+----------+-------+
//               | left  | wall hex | right |
//               +-------+----------+-------+
//                       x         x + 44
void combatManager::DrawWallAt(i32 hex_index, i32 dx)
{
    const TWallTraits* const wt_table = akWallTraits[combatTown->townType];

    for (i32 wall = eWallSectionDoor; wall < kNumWallSections; wall++) {
        const TWallTraits& traits = wt_table[wall];
        i32 frame = wall_frame[wall];
        Bitmap816* image = wallImages[wall][frame];
        i32 wallHex = traits.hex;
        if (wallHex == INVALID_HEX_INDEX || !image)
            continue;
        if (wall == eWallSectionMainBuilding
                || wall == eWallSectionMainBuildingCover
                || wall == eWallSectionLowerTower
                || wall == eWallSectionLowerTowerCover
                || wall == eWallSectionUpperTower
                || wall == eWallSectionUpperTowerCover
                || wall == eWallSectionGate) {
            if (hex_index != wallHex)
                continue;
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
                    i32 drawX;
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
                    i32 drawY = archer->Y - army::OFFSET_Y;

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
        } else {
            if (hex_index
                    == wallHex + dx * COMBAT_GRID_ROW_STRIDE
                        - RowIsOdd(GridY(wallHex))
                    || (hex_index == wallHex && !GridY(wallHex))) {
                const hexcell& c = cell[wallHex];
                const i32 sw = c.hexULX - traits.x;
                if (sw > 0)
                    DrawWall(image, 0, 0, sw, image->GetHeight(),
                             traits.x, traits.y);
            } else if (hex_index
                    == wallHex - dx * COMBAT_GRID_ROW_STRIDE + 1
                        - RowIsOdd(GridY(wallHex))) {
                const hexcell& c = cell[wallHex];
                const i32 sx = c.hexULX - traits.x + COMBAT_HEX_WIDTH;
                const i32 sw = image->GetWidth()
                               - (c.hexULX - traits.x + COMBAT_HEX_WIDTH);
                if (sw > 0)
                    DrawWall(image, sx, 0, sw, image->GetHeight(),
                             c.hexULX + COMBAT_HEX_WIDTH, traits.y);
            }

            if (hex_index == wallHex) {
                const hexcell& c = cell[wallHex];
                i32 sourceX = c.hexULX - traits.x;
                i32 width = COMBAT_HEX_WIDTH;
                i32 dx = c.hexULX;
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

// A double-wide corpse is recorded in both hexes. Draw it only once.
void combatManager::DrawDeadOccupants(i32 index)
{
    hexcell& tcell = cell[index];
    // Two stacks of one creature may lie on one hex.
    const draw_probe::Pause pause(true);
    for (i32 body = 0; body < tcell.iBodiesInHex; body++) {
        army* dead = tcell.get_dead_army(body);
        if (tcell.deadPartOfDouble[body] != dead->facing)
            dead->DrawToBuffer(tcell.refX, tcell.refY, 0);
    }
}

void combatManager::DrawOccupant(i32 index, i32 iDrawPriority,
                                 i32 bNumBoxOnly)
{
    if (!ValidHex(index))
        return;

    const hexcell& hex = cell[index];
    i32 row = GridY(index);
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
            i32 front = index + occupant->OffsetToFront();
            if (front == moatCell[row]
                    || (moatIsWide && front == moat2Cell[row]))
                DrawMoatOverlay(front);
        }

        occupant->DrawToBuffer(hex.refX, hex.refY, 1);
    }
}

// The bitmap that a frame's pictures are drawn into: a window on the
// battlefield, which clips every picture.
// Retail bug: the original draws each picture whole. A limited frame then
// blends shadows once more over pixels outside the bounds it restored.
//
//      field +------------------------+
//            |      Extent            |    x, y become relative to
//            |    (0,0)+-------+      |    the canvas
//            |         |     ##|##    |
//            |         +-------+      |    ## drawn inside only
//            +------------------------+
Bitmap16Bit* combatManager::GetCanvas(i32& x, i32& y) const
{
    static Bitmap16Bit canvas(0, 0);
    TBattleView field;
    SLimitData area = combatManager::CombatAreaLimits;
    if (LimitToExtent)
        area.Clip(Extent);
    if (area.IsEmpty()) {
        canvas.reference(0, 0, field.GetPitch(), field.GetMap());
    } else {
        canvas.reference(area.Width(), area.Height(), field.GetPitch(),
                         field.GetMap(area.iMinX, area.iMinY));
        x -= area.iMinX;
        y -= area.iMinY;
    }
    return &canvas;
}

// A waiting archer uses the highlight color only during its own turn.
i32 combatManager::DrawArcher(const CSprite* sprite, i32 sequence, i32 frame,
                              i32 x, i32 y, SLimitData* psLimitData,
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

    u32 paletteIndex = 0;
    if (colorRow)
        paletteIndex = 96;
    Bitmap16Bit* canvas = GetCanvas(x, y);
    sprite->DrawCreature(
        sequence, frame, 0, 0, sprite->GetWidth(), 232,
        canvas, x, y, isFlipped, gGamePalette->Palette[paletteIndex]);
    return 1;
}

i32 combatManager::DrawCreature(const CSprite* sprite, i32 sequence, i32 frame,
                                i32 x, i32 y, SLimitData* psLimitData, i32 id,
                                bool isFlipped, i32 iColor)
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

    Bitmap16Bit* canvas = GetCanvas(x, y);
    sprite->DrawCreature(
        sequence, frame, 0, 0, sprite->GetWidth(), sprite->GetHeight(),
        canvas, x, y, isFlipped, iColor);
    return 1;
}

i32 combatManager::DrawCreatureAlpha(const CSprite* sprite, i32 sequence,
    i32 frame, i32 x, i32 y, SLimitData* psLimitData, bool isFlipped, i32 iColor)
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
    Bitmap16Bit* canvas = GetCanvas(x, y);
    sprite->DrawCreatureAlpha(sequence, frame, 0, 0,
        sprite->GetWidth(), sprite->GetHeight(), canvas,
        x, y, isFlipped, static_cast<u16>(iColor));
    return 1;
}

i32 combatManager::DrawCombatHero(const CSprite* sprite, i32 sequence,
                                  i32 frame, i32 x, i32 y,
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

    Bitmap16Bit* canvas = GetCanvas(x, y);
    sprite->DrawCombatHero(
        sequence, frame, 0, 0, sprite->GetWidth(), sprite->GetHeight(),
        canvas, x, y, isFlipped);
    return 1;
}

i32 combatManager::DrawSpellEffect(const CSprite* sprite, i32 frame,
                                   i32 x, i32 y,
                                   bool isFlipped,
                                   bool isAlpha)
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

    const i32 height = psLimitData.iMaxY - y + 1;
    Bitmap16Bit* canvas = GetCanvas(x, y);
    sprite->DrawSpellEffect(
        0, frame, 0, 0, sprite->GetWidth(), height,
        canvas, x, y, isFlipped, isAlpha);
    return 1;
}

i32 combatManager::DrawSpriteObject(const CSprite* sprite, i32 frame,
                                    i32 x, i32 y,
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

    const i32 height = psLimitData.iMaxY - y + 1;
    Bitmap16Bit* canvas = GetCanvas(x, y);
    sprite->Draw(
        0, frame, 0, 0, sprite->GetWidth(), height,
        canvas, x, y, isFlipped, true);
    return 1;
}

i32 combatManager::DrawCreatureAndHeroSubwindows()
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
i32 combatManager::DrawObstacle(const hexcell& c)
{
    TObstacle& obstacle = Obstacles[c.obstacleIndex];
    i32 yOffset = COMBAT_HEX_ROW_STEP * (obstacle.info->height - 1);
    return DrawSpriteObject(
        obstacle.sprite,
        ObstacleAnimationFrame % obstacle.sprite->GetNumFrames(),
        c.hexULX, c.hexULY - yOffset, false);
}

i32 combatManager::DrawWall(const Bitmap816* image, i32 x, i32 y,
                            i32 w, i32 h, i32 dx, i32 dy)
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

    const i32 height = psLimitData.iMaxY - dy + 1;
    Bitmap16Bit* canvas = GetCanvas(dx, dy);
    image->Draw(x, y, w, height,
                canvas, dx, dy, true);
    return 1;
}

i32 combatManager::DrawObject(const Bitmap816* image, i32 x, i32 y)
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

    const i32 height = psLimitData.iMaxY - y + 1;
    Bitmap16Bit* canvas = GetCanvas(x, y);
    image->Draw(0, 0, image->GetWidth(), height,
                canvas, x, y, true);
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
i32 combatManager::DrawMoatOverlay(i32 index)
{
    const hexcell& tcell = cell[index];
    const TWallTraits& traits =
        akWallTraits[combatTown->townType][eWallSectionMoat];
    const i32 moatHeight = 6;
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

    i32 sourceX;
    if (traits.x < moat_extent.iMinX)
        sourceX = moat_extent.iMinX - traits.x;
    else {
        sourceX = 0;
        moat_extent.iMinX = traits.x;
    }
    i32 sourceY;
    if (traits.y < moat_extent.iMinY)
        sourceY = moat_extent.iMinY - traits.y;
    else {
        sourceY = 0;
        moat_extent.iMinY = traits.y;
    }

    i32 x = moat_extent.iMinX;
    i32 y = moat_extent.iMinY;
    Bitmap16Bit* canvas = GetCanvas(x, y);
    image->Draw(sourceX, sourceY,
                moat_extent.Width(), moat_extent.Height(),
                canvas, x, y, true);
    return 1;
}

// Use the drawing paths in measurement mode to include every affected
// creature and archer without changing the screen.
void combatManager::ComputeMaxExtent()
{
    i32 i;
    for (i = 0; i < NUM_SIDES; i++) {
        for (i32 slot = 0; slot < MAX_COMBAT_ARMIES; slot++) {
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
        for (std::vector<TObstacle>::iterator obstacle = Obstacles.begin();
             obstacle != Obstacles.end(); obstacle++) {
            CSprite* sprite = obstacle->sprite;
            if (sprite && sprite->GetNumFrames() > 1) {
                i32 yOffset = COMBAT_HEX_ROW_STEP * (obstacle->info->height - 1);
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
            i32 drawX;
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
            i32 drawY = archer.Y - army::OFFSET_Y;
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
void combatManager::ComputeExtent(const CSprite* sprite, i32 sequence,
                                  i32 frame, i32 x, i32 y,
                                  SLimitData* psLimitData, i32 isFlipped,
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
void combatManager::CycleCombatScreen()
{
    ResetLimitCreature();

    i32 side;
    for (side = 0; side < NUM_SIDES; side++) {
        if (cmbtHeroFlag[side] && Heroes[side]) {
            cmbtHeroFlagFrame[side] =
                (cmbtHeroFlagFrame[side] + 1)
                    % cmbtHeroFlag[side]->GetNumFrames();
            bFlagEffect[side] = 1;
        }
    }

    i32 selector_group;
    i32 selector_index;
    if (m_selectorArmy) {
        selector_group = m_selectorArmy->group;
        selector_index = m_selectorArmy->index;
    } else {
        selector_group = NO_COMBAT_STACK;
        selector_index = NO_COMBAT_STACK;
    }

    i32 highlighter_group;
    i32 highlighterSlot;
    if (highlighterOn) {
        highlighter_group = cell[highlighterIndex].armyGroup;
        highlighterSlot = cell[highlighterIndex].armyIndex;
    } else {
        highlighter_group = NO_COMBAT_STACK;
        highlighterSlot = NO_COMBAT_STACK;
    }

    bool CyclingCreatures = false;
    u8 bCycleMonster[NUM_SIDES][MAX_COMBAT_ARMIES];
    memset(bCycleMonster, 0, sizeof(bCycleMonster));
    for (side = 0; side < NUM_SIDES; side++) {
        for (i32 slot = 0; slot < numArmies[side]; slot++) {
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

    i32 nextCmbtHeroFrameType[NUM_SIDES];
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
            for (i32 slot = 0; slot < numArmies[side]; slot++) {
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
                            stack->iLastFidgetTime = static_cast<u32>(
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

    for (i32 heroSide = 0; heroSide < NUM_SIDES; heroSide++) {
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
    glTimers[GLOBAL_COMBAT_CYCLE_TIMER_SLOT] =
        GameTime::NextFrameTime(glTimers[GLOBAL_COMBAT_CYCLE_TIMER_SLOT], 100);
}

// Play the wince and the spell together, then finish the longer sequence.
void combatManager::SpellEffect(i32 effect, army* target_army, i32 iDelay,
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

    i32 frame = 0;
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

    while (frame < gCurLoadedSpellIcon->GetNumFrames()) {
        gCurSpellEffectFrame = frame;
        DrawFrame(true, false, false, iDelay, true, true);
        frame++;
    }
    target_army->bShowPowEffect = false;
    DrawFrame(true, false, false, iDelay, true, true);
}

void combatManager::SpellEffect(i32 effect, i32 hex, i32 iDelay,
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

    if (!LoadSpellEffect(effect))
        return;

    i32 x;
    i32 y;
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
    default:
        return;
    }

    for (i32 frame = 0; frame < gCurLoadedSpellIcon->GetNumFrames(); frame++) {
        DrawFrame(false, false, false, iDelay, true, true);
        TBattleView field;
        // Retail bug: the original draws on into the control panel below.
        gCurLoadedSpellIcon->DrawSpellEffect(
            0, frame, 0, 0, gCurLoadedSpellIcon->GetWidth(),
            min(gCurLoadedSpellIcon->GetHeight(), COMBAT_AREA_HEIGHT - y),
            &field, x, y, false,
            (traits.m_flags & SPELL_EFFECT_ALPHA_BLEND) != 0);
        UpdateCombatArea();
        redraw_check::buffer("SpellEffect", false);
    }

    if (!leave_last_frame)
        DrawFrame(true, false, false, iDelay, true, true);
}

// Draw the state of the battle from scratch, leaving the game's own
// pictures and bounds as they were (redrawcheck.h).
void combatManager::DrawReference(Bitmap16Bit* target, army* flier, i32 x, i32 y)
{
    static Bitmap16Bit pre_grid(LAYOUT_WIDTH, COMBAT_AREA_HEIGHT);
    static Bitmap16Bit post_grid(LAYOUT_WIDTH, LAYOUT_HEIGHT);

    Bitmap16Bit* save_pre = SaveScreenPreGrid;
    Bitmap16Bit* save_post = SaveScreenPostGrid;
    const i32 save_grid_showing = bGridWasShowing;
    u8 save_shade[COMBAT_GRID_CELLS];
    memcpy(save_shade, iLastDrawGridShade, sizeof(save_shade));

    SaveScreenPreGrid = &pre_grid;
    SaveScreenPostGrid = &post_grid;
    ComposeBackground();
    for (i32 hex = 0; hex < COMBAT_GRID_CELLS; hex++)
        if (cell[hex].background_offset != -1)
            post_grid.Darken(cell[hex].hexULX, cell[hex].hexULY,
                             COMBAT_HEX_WIDTH + 1, COMBAT_HEX_HEIGHT,
                             CombatCellShaded, 0, 0);
    ComposeScene(target);
    if (flier) {
        Bitmap16Bit* save_screen = gpWindowManager->screenBitmap;
        const i32 save_limit = LimitToExtent;
        gpWindowManager->screenBitmap = target;
        LimitToExtent = 0;
        flier->DrawToBuffer(x, y, 0);
        gpWindowManager->screenBitmap = save_screen;
        LimitToExtent = save_limit;
    }

    SaveScreenPreGrid = save_pre;
    SaveScreenPostGrid = save_post;
    bGridWasShowing = save_grid_showing;
    memcpy(iLastDrawGridShade, save_shade, sizeof(save_shade));
}

bool combatManager::HDHoverExtensions()
{
    return gHDOptions.active
        && (HDCombatScreenExtensions(gScreen.height) & HD_COMBAT_HOVER);
}

// The HD edition shows another stack's range over the current stack's
// while the pointer is on it (on the battlefield or in the queue): always
// with UI.Battle.HighlightOnHover, else while Shift or Ctrl is held. It
// needs the movement shadow, and a human player's turn. The battlefield is
// drawn again with it.
void combatManager::ShowHoverRange(army* stack)
{
    m_pointerStack = stack;
    if (!HDHoverExtensions() || !gConfig.iCombatGridLevel || IsQuickCombat()
        || bBattleOver || is_computer_action()
        || !(gHDOptions.battleHighlightOnHover || m_rangeKeyHeld)
        || stack == get_current_army())
        stack = NULL;
    if (stack && (stack->Is(creatureDead) || stack->armyType == eCreatureArrowTower))
        stack = NULL;
    if (stack == m_hoverRangeStack)
        return;
    m_hoverRangeStack = stack;
    if (stack)
        FindHoverRange();
    bBackgroundDrawn = false;
    ResetLimitCreature();
    DrawFrame();
}

// The other stack's search runs as on its own turn, outside the tactics
// phase: once with the stacks where they stand, once with the field
// cleared of them. Then the current stack's search runs again, which
// leaves the hexes and the search as the current stack needs them.
void combatManager::FindHoverRange()
{
    const ECombatSide savedControl = currControl;
    const bool savedPlacement = InPlacementPhase;
    std::vector<hexcell> savedCells(cell, cell + COMBAT_GRID_CELLS);
    currControl = m_hoverRangeStack->get_controlling_side();
    InPlacementPhase = false;

    SetupGridForArmy(m_hoverRangeStack);
    i32 i;
    for (i = 0; i < COMBAT_GRID_CELLS; i++)
        m_hoverRange[i] = iCurDrawGridShade[i] ? HOVER_RANGE_REACH : HOVER_RANGE_NONE;
    for (i = 0; i < COMBAT_GRID_CELLS; i++)
        cell[i].armyGroup = NO_COMBAT_STACK;
    SetupGridForArmy(m_hoverRangeStack);
    for (i = 0; i < COMBAT_GRID_CELLS; i++) {
        if (iCurDrawGridShade[i])
            m_hoverRange[i] |= HOVER_RANGE_FREE_REACH;
    }

    std::copy(savedCells.begin(), savedCells.end(), cell);
    currControl = savedControl;
    InPlacementPhase = savedPlacement;
    SetupGridForArmy(get_current_army());
}

// A lava field (a lava battlefield or an Inferno siege), on which the
// HD edition can light the other stack's range up instead of darkening it.
// The backgrounds' names are made of parts of four letters: CmBkLava.pcx.
static bool LavaField(const char* background)
{
    const size_t partLength = 4;
    return background
        && (strncmp(background + partLength, "Lava", partLength) == 0
            || strncmp(background + partLength, "LvSt", partLength) == 0
            || strncmp(background, "SgIn", partLength) == 0);
}

// Over the current stack's shading the other stack's range darkens its
// hexes to a quarter, in its own shade for those it reaches only past the
// other stacks; on lava fields with UI.Battle.Highlight.Lava.White it
// lightens them instead.
void combatManager::DrawHoverRange()
{
    if (!m_hoverRangeStack || !m_rangeShade || !m_hoverRangeShade)
        return;
    const bool lighten = gHDOptions.battleLavaShadingWhite && LavaField(cBkgName);
    for (i32 i = 0; i < COMBAT_GRID_CELLS; i++) {
        if (!m_hoverRange[i])
            continue;
        Bitmap816* shade = (m_hoverRange[i] & HOVER_RANGE_REACH)
            ? m_rangeShade : m_hoverRangeShade;
        if (lighten)
            SaveScreenPostGrid->Lighten(cell[i].hexULX, cell[i].hexULY,
                                        COMBAT_HEX_WIDTH + 1, COMBAT_HEX_HEIGHT,
                                        shade, 0, 0);
        else
            SaveScreenPostGrid->DarkenToQuarter(cell[i].hexULX, cell[i].hexULY,
                                                COMBAT_HEX_WIDTH + 1, COMBAT_HEX_HEIGHT,
                                                shade, 0, 0);
    }
}

// The HD edition's pointer shadow covers the hexes the current stack would
// stand on: the hex under the pointer, and for a two-hex stack the hex
// behind it (left for the attacker, right for the defender), or the one on
// the other side when that is off the field, taken or out of reach. Only
// hexes within its reach count.
//
//   attacker:  [tail][hex]  or  [hex][tail]
//   defender:  [hex][tail]  or  [tail][hex]
//
// False when another stack stands on the hex: its shadow is the attack's.
bool combatManager::PointerShadowHexes(i32 hex, std::vector<i32>& hexes)
{
    const army* current = get_current_army();
    if (cell[hex].HasArmy() && cell[hex].get_army() != current)
        return false;
    if (!iCurDrawGridShade[hex])
        return true;
    if (!current->Is(creatureDoubleWide)) {
        if (!(cell[hex].attributes & hexcell::IS_BLOCKED))
            hexes.push_back(hex);
        return true;
    }
    const i32 behind = currArmyGroup == COMBAT_ATTACKER ? -1 : 1;
    // The hex behind the pointer's first, then the one on the other side.
    for (i32 side = 0; side < 2; side++) {
        const i32 tail = side == 0 ? hex + behind : hex - behind;
        const i32 column = GridX(tail);
        if (column < COMBAT_GRID_FIRST_PLAYABLE_COLUMN
            || column > COMBAT_GRID_LAST_PLAYABLE_COLUMN)
            continue;
        if (cell[tail].HasArmy() && cell[tail].get_army() != current)
            continue;
        if (!iCurDrawGridShade[tail])
            continue;
        hexes.push_back(tail < hex ? tail : hex);
        hexes.push_back(tail < hex ? hex : tail);
        break;
    }
    return true;
}
