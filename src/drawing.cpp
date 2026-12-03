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
#include "game.h"
#include "kb.h"
#include "kbwin.h"
#include "misc.h"
#include "palette.h"
#include "prefs.h"
#include "remote.h"
#include "resourcemanager.h"
#include "soundmgr.h"
#include "terrain.h"
#include "textresource.h"
#include "textwdgt.h"
#include "town.h"
#include "widget.h"
#include "winmgr.h"

// UpdateGrid's private "the grid bitmap has been posted" latch. It is
// cleared when the caller says the clean battlefield was reposted and set
// after the complete visible-grid pass. No other retail body references it.
DATA(0x006969d4) int g_combatGridPosted;

// Complete's DrawArcher adds a trailing byte that selects the colour row
// (table index 0 or 0x60); its only caller is the siege-wall/archer pass in
// DrawWallAt.

// E:\gamedcs\drawing.cpp:47. Dreamcast retains this file-static helper;
// inlined in CombatMessage, whose ValidHex guard, controlling-side accessor
// and four shared cases are the helper's.
DC_ADDRESS(0x0831b4, 0x124)
MAC_ADDRESS(0x0a3678, 0x624)
static void getCreatureSpellMessage(char* buffer,
                                       const army* current_army,
                                       long current_hex)
{
    if (!combatManager::validHex(current_hex)) {
        buffer[0] = 0;
        return;
    }

    int currentSide = current_army->getControllingSide();
    army* targetArmy;
    switch (current_army->armyType) {
    case eCreatureArchangel:
        targetArmy = gpCombatManager->findResurrectionTarget(
            currentSide, current_hex, 1);
        sprintf(buffer, g_generalText->GetText(GENERAL_TEXT_COMBAT_RESURRECT_CURSOR_FORMAT), targetArmy->getName());
        break;
    case eCreatureMasterGenie:
        targetArmy = gpCombatManager->cell[current_hex].getArmy();
        sprintf(buffer, g_generalText->GetText(GENERAL_TEXT_COMBAT_CAST_SPELL_CURSOR_FORMAT), targetArmy->getName());
        break;
    case eCreaturePitLord:
        targetArmy = gpCombatManager->findDemonicResurrectionTarget(
            currentSide, current_hex);
        sprintf(buffer, g_generalText->GetText(GENERAL_TEXT_COMBAT_SUMMON_DEMONS_CURSOR_FORMAT), targetArmy->getName());
        break;
    // Complete adds the null-target message absent from DC line 79. Its
    // retail expansion places format 27 before the named format 28; both
    // a negative if/else and an early switch break reproduce that ordering.
    case eCreatureFaerieDragon:
        targetArmy = gpCombatManager->cell[current_hex].getArmy();
        if (!targetArmy) {
            sprintf(buffer, g_generalText->GetText(GENERAL_TEXT_CAST_SPELL_FORMAT),
                    akSpellTraits[current_army->m_faerieDragonSpell].m_name);
        } else {
            sprintf(buffer, g_generalText->GetText(GENERAL_TEXT_CAST_SPELL_ON_TARGET_FORMAT),
                    akSpellTraits[current_army->m_faerieDragonSpell].m_name,
                    targetArmy->getName());
        }
        break;
    case eCreatureStormElemental:
        targetArmy = gpCombatManager->cell[current_hex].getArmy();
        sprintf(buffer, g_generalText->GetText(GENERAL_TEXT_CAST_SPELL_ON_TARGET_FORMAT),
                akSpellTraits[eSpellProtectionFromAir].m_name,
                targetArmy->getName());
        break;
    case eCreatureIceElemental:
        targetArmy = gpCombatManager->cell[current_hex].getArmy();
        sprintf(buffer, g_generalText->GetText(GENERAL_TEXT_CAST_SPELL_ON_TARGET_FORMAT),
                akSpellTraits[eSpellProtectionFromWater].m_name,
                targetArmy->getName());
        break;
    case eCreatureEnergyElemental:
        targetArmy = gpCombatManager->cell[current_hex].getArmy();
        sprintf(buffer, g_generalText->GetText(GENERAL_TEXT_CAST_SPELL_ON_TARGET_FORMAT),
                akSpellTraits[eSpellProtectionFromFire].m_name,
                targetArmy->getName());
        break;
    case eCreatureMagmaElemental:
        targetArmy = gpCombatManager->cell[current_hex].getArmy();
        sprintf(buffer, g_generalText->GetText(GENERAL_TEXT_CAST_SPELL_ON_TARGET_FORMAT),
                akSpellTraits[eSpellProtectionFromEarth].m_name,
                targetArmy->getName());
        break;
    case eCreatureOgreMage:
        targetArmy = gpCombatManager->cell[current_hex].getArmy();
        sprintf(buffer, g_generalText->GetText(GENERAL_TEXT_CAST_SPELL_ON_TARGET_FORMAT),
                akSpellTraits[eSpellBloodLust].m_name,
                targetArmy->getName());
        break;
    }
}

DC_ADDRESS(0x0832d8, 0xda)
static std::string formatRounded(long amount, long high)
{
    if (high < 1000)
        return formatString(
            DATA_COMPGEN(0x00660a1c, roundedDamageIntegerFormat, "%d"),
            amount);

    if (high < 10000) {
        long rounded = (amount + 50) / 100;
        long whole = rounded / 10;
        long fraction = rounded % 10;
        if (fraction == 0) {
            return formatString(
                DATA_COMPGEN(0x00660cb0, roundedDamageThousandsFormat,
                             "%dk"),
                whole);
        }
        return formatString(
            DATA_COMPGEN(0x006772e4, roundedDamageDecimalThousandsFormat,
                         "%d.%dk"),
            whole, fraction);
    }

    return formatString(
        DATA_COMPGEN(0x00660cb0, roundedDamageLargeThousandsFormat, "%dk"),
        (amount + 500) / 1000);
}

DC_ADDRESS(0x0833b4, 0x196)
static std::string getEstimatedDamage(const army* currentArmy,
                                        army* targetArmy,
                                        bool ranged,
                                        long distance)
{
    long low = currentArmy->sMonInfo.damageLowBound * currentArmy->numTroops;
    long high = currentArmy->sMonInfo.damageHighBound * currentArmy->numTroops;
    std::string result;

    if (currentArmy->getSpellTime(eSpellBless)
        || currentArmy->getSpellTime(eSpellCurse)) {
        low = high = currentArmy->computeBaseDamage(1);
    } else if (currentArmy->armyType == eCreatureBallista) {
        hero* controller = currentArmy->getController();
        low *= controller->getPrimarySkill(ePriSkillAttack) + 1;
        high *= controller->getPrimarySkill(ePriSkillAttack) + 1;
    }

    low = currentArmy->adjustDamage(targetArmy, low, ranged, true,
                                     distance, NULL);
    high = currentArmy->adjustDamage(targetArmy, high, ranged, true,
                                      distance, NULL);
    if (low == high) {
        result = formatRounded(high, high);
    } else {
        result = formatString(
            DATA_COMPGEN(0x006772dc, estimatedDamageRangeFormat,
                         "%s-%s"),
            formatRounded(low, high).c_str(),
            formatRounded(high, high).c_str());
    }
    return result;
}

VA(0x004922f0, 0x54C)
DC_ADDRESS(0x08354c, 0x3a2)
MAC_ADDRESS(0x0a3f84, 0x724)
bool combatManager::showCreatureSpellError(
    char* buffer, const army* current_army)
{
    if (validHex(lastCellIndex) && (current_army->armyType == eCreatureArchangel
            || current_army->armyType == eCreaturePitLord
            || current_army->armyType == eCreatureOgreMage)) {
        hexcell* tcell;
        army* targetArmy;
        int i;

        tcell = &cell[lastCellIndex];
        targetArmy = tcell->getArmy();
        if (!targetArmy) {
            if (tcell->attributes & hexcell::IS_BLOCKED) {
                return false;
            }
            for (i = tcell->iBodiesInHex - 1; i >= 0; i--) {
                int deadSide = tcell->deadArmyGroup[i];
                int deadSlot = tcell->deadArmyIndex[i];
                if (deadSide == currControl) {
                    targetArmy = &Armies[deadSide][deadSlot];
                    break;
                }
            }
        }
        if (!targetArmy) {
            return false;
        }
        if (targetArmy->getOwningSide() != currControl) {
            return false;
        }
        if ((targetArmy->is(creatureImmobilized))
                && current_army->armyType == eCreatureOgreMage) {
            return false;
        }
        if (!(targetArmy->is(creatureImmobilized))
                && current_army->armyType == eCreaturePitLord) {
            return false;
        }

        if (!current_army->sMonInfo.m_hasSpell) {
            if (current_army->numTroops == 1) {
                sprintf(buffer, g_generalText->GetText(GENERAL_TEXT_CASTER_OUT_OF_SPELL_POINTS_ONE_FORMAT),
                        current_army->getName());
            } else {
                sprintf(buffer, g_generalText->GetText(GENERAL_TEXT_CASTER_OUT_OF_SPELL_POINTS_MANY_FORMAT),
                        current_army->getName());
            }
            return true;
        }

        if (m_magicTerrain == COMBAT_SPELL_RESTRICTION_NO_CREATURE_SPELLS) {
            strcpy(buffer, g_generalText->GetText(GENERAL_TEXT_CURSED_GROUND_SPELL_LIMIT));
            return true;
        }
        if (OnAntiMagicGarrison) {
            strcpy(buffer, g_generalText->GetText(GENERAL_TEXT_GARRISON_ANTI_MAGIC));
            return true;
        }
        for (i = 0; i < 2; i++) {
            if (Heroes[i]
                    && Heroes[i]->isWieldingArtifact(
                        eArtifactOrbOfInhibition)) {
                sprintf(buffer, g_generalText->GetText(GENERAL_TEXT_CREATURE_PREVENTS_SPELLCASTING_FORMAT),
                        akArtifactTraits[eArtifactOrbOfInhibition].m_name);
                return true;
            }
        }

        switch (current_army->armyType) {
        case eCreatureOgreMage: {
            if (getSpellWorkChance(eSpellBloodLust,
                                      targetArmy->armyType, NULL, NULL) > 0.0f) {
                break;
            }
            sprintf(buffer, g_generalText->GetText(GENERAL_TEXT_SPELL_IMMUNITY_FORMAT), targetArmy->getName(2),
                    akSpellTraits[eSpellBloodLust].m_name);
            return true;
        }

        case eCreaturePitLord: {
            if (!(targetArmy->is(creatureAlive))) {
                sprintf(buffer, g_generalText->GetText(GENERAL_TEXT_SUMMON_DEMONS_LIVING_CORPSES_ONLY_FORMAT),
                        getArmyName(eCreatureDemon, 2));
                return true;
            }
            if (current_army->getResurrectionSize(targetArmy) > 0) {
                break;
            }
            if (targetArmy->numTroops == 1) {
                sprintf(buffer, g_generalText->GetText(GENERAL_TEXT_SUMMON_DEMONS_INSUFFICIENT_CORPSE_ONE_FORMAT), targetArmy->getName(),
                        getArmyName(eCreatureDemon, 2));
            } else {
                sprintf(buffer, g_generalText->GetText(GENERAL_TEXT_SUMMON_DEMONS_INSUFFICIENT_CORPSES_MANY_FORMAT), targetArmy->getName(),
                        getArmyName(eCreatureDemon, 2));
            }
            return true;
        }

        case eCreatureArchangel: {
            if (targetArmy->origNumTroops <= targetArmy->numTroops) {
                break;
            }
            if (!(targetArmy->is(creatureAlive))) {
                strcpy(buffer, g_generalText->GetText(GENERAL_TEXT_RESURRECTION_LIVING_ONLY));
                return true;
            }
            if (current_army->getResurrectionSize(targetArmy) > 0) {
                break;
            }
            if (current_army->numTroops == 1) {
                sprintf(buffer, g_generalText->GetText(GENERAL_TEXT_RESURRECTION_INSUFFICIENT_POWER_ONE_FORMAT), current_army->getName(),
                        targetArmy->getName());
            } else {
                sprintf(buffer, g_generalText->GetText(GENERAL_TEXT_RESURRECTION_INSUFFICIENT_POWER_MANY_FORMAT), current_army->getName(),
                        targetArmy->getName());
            }
            return true;
        }
        }

    }
    return false;
}

// E:\gamedcs\drawing.cpp:326
VA(0x00492840, 0xB8E)
DC_ADDRESS(0x0838f0, 0x4c0)
MAC_ADDRESS(0x0a46a8, 0x7c4)  // retail CFG/calls + DC source shape
void combatManager::combatMessage(int command)
{
    if (!bCombatShowIt
            || isQuickCombat())
        return;

    army* currentArmy = getCurrentArmy();
    army* targetArmy = NULL;
    // TCombatWindow's native bool parameter receives this flag directly.
    bool highPriority = false;
    if (currentArmy->groupToAttack >= 0 && currentArmy->indexToAttack >= 0)
        targetArmy = &Armies[currentArmy->groupToAttack][currentArmy->indexToAttack];

    long distance;
    switch (command) {
    case SELECT_NULL:
        if (currentArmy->is(creatureShootingArmy) && currentArmy->sMonInfo.numShots == 0
                && targetArmy)
            strcpy(gText, g_generalText->GetText(GENERAL_TEXT_COMBAT_NO_SHOTS_LEFT));
        else
            strcpy(gText, "");
        break;

    case SELECT_MOVE:
        sprintf(gText, g_generalText->GetText(GENERAL_TEXT_COMBAT_MOVE_CURSOR_FORMAT), currentArmy->getName());
        break;

    case SELECT_FLY:
        sprintf(gText, g_generalText->GetText(GENERAL_TEXT_COMBAT_FLY_CURSOR_FORMAT), currentArmy->getName());
        break;

    case SELECT_ATTACK:
        distance = getDistance(currentArmy->gridIndex, lastMoveToIndex);
        if (gConfig.iCombatViewArmy) {
            sprintf(gText, g_generalText->GetText(GENERAL_TEXT_COMBAT_ATTACK_DAMAGE_FORMAT), targetArmy->getName(),
                    getEstimatedDamage(currentArmy, targetArmy, false,
                                         distance).c_str());
        } else {
            sprintf(gText, g_generalText->GetText(GENERAL_TEXT_COMBAT_ATTACK_FORMAT), targetArmy->getName());
        }
        highPriority = true;
        break;

    case SELECT_SPECIAL_ATTACK:
    case SELECT_SPECIAL_ATTACK_BROKEN: {
        distance = getDistance(currentArmy->gridIndex,
                                targetArmy->gridIndex);
        long targetHits = targetArmy->getTotalHitPoints(false);
        long currentHits = currentArmy->getTotalHitPoints(false);
        long expectedDamage = aiGetAttackDamage(*(currentArmy), currentHits, *(targetArmy), true, distance);
        if (!gConfig.iCombatViewArmy) {
            sprintf(gText, g_generalText->GetText(GENERAL_TEXT_COMBAT_ATTACK_FORMAT), targetArmy->getName());
        } else if (currentArmy->sMonInfo.numShots == 1) {
            sprintf(gText, g_generalText->GetText(GENERAL_TEXT_COMBAT_SHOOT_LAST_SHOT_FORMAT), targetArmy->getName(),
                    getEstimatedDamage(currentArmy, targetArmy, true,
                                         distance).c_str());
        } else {
            sprintf(gText, g_generalText->GetText(GENERAL_TEXT_COMBAT_SHOOT_CURSOR_FORMAT), targetArmy->getName(),
                    currentArmy->sMonInfo.numShots,
                    getEstimatedDamage(currentArmy, targetArmy, true,
                                         distance).c_str());
        }
        highPriority = true;
        break;
    }

    case SELECT_TENT:
        strcpy(gText, g_generalText->GetText(GENERAL_TEXT_VIEW_HERO_STATS));
        break;

    case SELECT_ENEMY_TENT:
        strcpy(gText, g_generalText->GetText(GENERAL_TEXT_VIEW_ENEMY_HERO_STATS));
        break;

    case const_select_tower_info:
        strcpy(gText, g_generalText->GetText(GENERAL_TEXT_VIEW_ARROW_TOWER_INFO));
        break;

    case SELECT_ARMY_INFO:
        if (validHex(lastCellIndex)) {
            army* viewedArmy = cell[lastCellIndex].getArmy();
            if (viewedArmy)
                sprintf(gText, g_generalText->GetText(GENERAL_TEXT_COMBAT_VIEW_INFO_FORMAT),
                        viewedArmy->getName(1));
            else
                gText[0] = 0;
        }
        break;

    case SELECT_ATTACK_WALL: {
        int wall;
        for (wall = 0; wall < kNumWallTargets; wall++) {
            if (currentArmy->indexToAttack == wallTargets[wall].m_targetHex) {
                sprintf(gText, g_generalText->GetText(GENERAL_TEXT_COMBAT_ATTACK_FORMAT),
                        s_wallTraits[combatTown->townType]
                                    [wallTargets[wall].m_wall].m_name);
                break;
            }
        }
        break;
    }

    case SELECT_CREATURE_SPELL:
        getCreatureSpellMessage(gText, currentArmy, lastCellIndex);
        break;

    case SELECT_FIRST_AID:
        // DC drawing.cpp:445 reads manager +0x12984, the same side used
        // by get_current_army.
        sprintf(gText, g_generalText->GetText(GENERAL_TEXT_APPLY_FIRST_AID_TO_FORMAT),
                Armies[currArmyGroup]
                    [cell[lastCellIndex].armyIndex].getName());
        break;

    default:
        gText[0] = 0;
        break;
    }

    if (command == SELECT_NULL
            || command == SELECT_MOVE
            || command == SELECT_FLY
            || command == SELECT_ARMY_INFO) {
        if (showCreatureSpellError(gText, currentArmy))
            highPriority = true;
    }
    mainWindow->combatMessage(gText, false, highPriority);
}

VA(0x004933d0, 0x27A)
MAC_ADDRESS(0x0a3d7c, 0x208)
// The tooltip's callers pass false/true shooting modes, forwarded unchanged
// to adjustDamage, whose original DC public proves bool.
static std::string getEstimatedDamage(const army* currentArmy,
                                        army* targetArmy,
                                        bool ranged,
                                        long distance);

VA(0x00493650, 0xBD)
MAC_ADDRESS(0x0a3c9c, 0xe0)
static std::string formatRounded(long amount, long high);

VA(0x00493710, 0x63)
DC_ADDRESS(0x083db0, 0xa8)
MAC_ADDRESS(0x0a4e6c, 0x84)
void combatManager::resetLimitCreature()
{
    memset(bCreatureEffect, 0, sizeof bCreatureEffect);
    bHeroEffect[0] = 0;
    bHeroEffect[1] = 0;
    bFlagEffect[0] = 0;
    bFlagEffect[1] = 0;
    memset(bArcherEffect, 0, sizeof bArcherEffect);
    Extent = heroWindowManager::NullLimits;
}

VA(0x00493780, 0x44)
DC_ADDRESS(0x083e58, 0x34)
MAC_ADDRESS(0x0a4ef0, 0x7c)  // MAC_ABSTRACTION_FROM(tokens1:a5bce575ad68,100.0000): restore DC 0x83e80's coordinate update overload; Mac expands the same bounds, but the wrapper changes width/height instruction scheduling.
void combatManager::updateCombatArea()
{
    if (!isQuickCombat()
            && bCombatShowIt) {
        gpWindowManager->updateScreen(
            combatManager::CombatAreaLimits.iMinX,
            combatManager::CombatAreaLimits.iMinY,
            combatManager::CombatAreaLimits.width(),
            combatManager::CombatAreaLimits.height());
    }
}

// Windows fixed-viewport extent helpers are defined once in cmbtmgr.h;
// see their platform evidence comment.
// The fixed-viewport coordinate facade is also visible there to army.cpp.

// DC drawing.cpp:679/680 (dc 0x84248) owns the older seven-coordinate
// ScrollTo facade. Its single body is now visible in cmbtmgr.h: Complete's
// combat missile callers also fold its fixed-viewport delegation across TUs.
// Mac 0xa4ef0+0x7c ends exactly at setupGridForArmy 0xa4f6c, leaving no
// separate facade at this older source-order slot. No explicit inline
// qualifier is recovered from that placement inference.

#if 0  // @carcass

// DC FullUpdate/UpdateCombatArea(x,y,w,h), ScrollCombatArea, ScrollToPixel
// and Rescale operate on the removed ca_scroll_x/y origin and translated
// destination (8,32). Complete's retained UpdateCombatArea0x493780 and
// DrawFrame0x494440 submit the fixed client rectangle via UpdateScreen0x602bd0;
// the two scroll-origin members are absent before the retained archer records.
// Preserve the ordinary ScrollTo facades used by source calls, while these
// exact translated-viewport interfaces are reviewed in dc_only.tsv.

// E:\gamedcs\drawing.cpp:689
// RETAIL_LOCATED(0x004937d0, 0x155): not reconstructed; dc-callgraph unique, dc 0x842a8
void combatManager::setupGridForArmy(const army* thisArmy)
{
    // @stub
}

// E:\gamedcs\drawing.cpp:755
// RETAIL_LIVE(0x00493930, 0x3c0): reconstructed below; anchor-global, dc 0x84420
int combatManager::updateGrid(int bPostGridIsClean, int bSetupGrid)
{
    // @stub
}

// E:\gamedcs\drawing.cpp:919
// RETAIL_LOCATED(0x00493cf0, 0x1ab): not reconstructed; dc-callgraph unique, dc 0x847dc
void combatManager::drawBackground()
{
    // @stub
}

// E:\gamedcs\drawing.cpp:982
// RETAIL_LIVE(0x00493ea0, 0x4ca): reconstructed below; dc order/callgraph,
// dc 0x849c4; Complete adds a trailing force-refresh flag
void combatManager::updateMouseGrid(int iNewMouseGridIndex,
                                    std::vector<long>& hexes,
                                    unsigned char forceUpdate)
{
    // @stub
}

// E:\gamedcs\drawing.cpp:1141
// RETAIL_LOCATED(0x00494440, 0x7d5): not reconstructed; anchor-global, dc 0x84e2c
void combatManager::drawFrame(unsigned char update, unsigned char bLimitCreatureEffect, unsigned char bLimitDraw, int iDelay, unsigned char bRefreshBackground, unsigned char bDoDelayTil)
{
    // @stub
}

// E:\gamedcs\drawing.cpp:1426
// RETAIL_LIVE(0x00494c20, 0x31c): reconstructed below; callee-set, dc 0x85478
void combatManager::drawWallAt(int hex_index, int dx)
{
    // @stub
}

// E:\gamedcs\drawing.cpp:1602
// RETAIL_LIVE(0x00494f40, 0x147): reconstructed below; callee-set, dc 0x85844
void combatManager::drawOccupant(int index, int iDrawPriority, int bNumBoxOnly)
{
    // @stub
}

// E:\gamedcs\drawing.cpp:1661
// RETAIL_LIVE(0x00495090, 0x114): reconstructed below; dc caller edge, dc 0x85978
int combatManager::drawArcher(const CSprite* sprite, int sequence, int frame, int x, int y, SLimitData* psLimitData, unsigned char isFlipped)
{
    // @stub
}

// E:\gamedcs\drawing.cpp:1699
// RETAIL_LIVE(0x004951b0, 0xfd): reconstructed below; caller-edge, dc 0x85a48
int combatManager::drawCreature(const CSprite* sprite, int sequence, int frame, int x, int y, SLimitData* psLimitData, int id, unsigned char isFlipped, int iColor)
{
    // @stub
}

// E:\gamedcs\drawing.cpp:1772
// RETAIL_LIVE(0x004952b0, 0xfb): reconstructed below; caller-edge, dc 0x85c2c
int combatManager::drawCombatHero(const CSprite* sprite, int sequence, int frame, int x, int y, SLimitData* psLimitData, unsigned char isFlipped)
{
    // @stub
}

// E:\gamedcs\drawing.cpp:1804
// RETAIL_LIVE(0x004953b0, 0x144): reconstructed below; caller-edge, dc 0x85d00
int combatManager::drawSpellEffect(const CSprite* sprite, int frame, int x, int y, unsigned char isFlipped, unsigned char isAlpha)
{
    // @stub
}

// E:\gamedcs\drawing.cpp:1836
// RETAIL_LIVE(0x00495500, 0x142): reconstructed below; caller-edge, dc 0x85e3c
int combatManager::drawSpriteObject(const CSprite* sprite, int frame, int x, int y, unsigned char isFlipped)
{
    // @stub
}

#endif  // @carcass

// E:\gamedcs\drawing.cpp:689
VA(0x004937d0, 0x155)
DC_ADDRESS(0x0842a8, 0x176)
MAC_ADDRESS(0x0a4f6c, 0x1c8)
void combatManager::setupGridForArmy(const army* thisArmy)
{
    if (isQuickCombat())
        return;
    if (thisArmy->armyType == eCreatureArrowTower)
        return;
    // DC 0x842c8 tests gConfig+0x6c, the shade preference.
    if (!gConfig.iCombatGridLevel && !InPlacementPhase)
        return;

    thisArmy->getAttackMask(thisArmy->gridIndex, 2, -1);
    memset(iCurDrawGridShade, 0, sizeof(iCurDrawGridShade));

    int side = thisArmy->getControllingSide();
    gpSearchArray->seedCombatPosition(thisArmy, side, thisArmy->getSpeed(),
                                      InPlacementPhase, -1);

    for (int i = 0; i < COMBAT_GRID_CELLS; i++) {
        if (i == thisArmy->gridIndex) {
            iCurDrawGridShade[i] = 1;
        } else if (thisArmy->is(creatureDoubleWide)
                   && i == thisArmy->gridIndex
                       + thisArmy->offsetToFront(-1)) {
            iCurDrawGridShade[i] = 1;
        } else if (cell[i].bValidMove || cell[i].front_move) {
            if (cell[i].hasArmy()) {
                if (cell[i].getArmy()->getOwningSide()
                        != thisArmy->getControllingSide())
                    iCurDrawGridShade[i] = 1;
            } else
                iCurDrawGridShade[i] = 3;
        }
    }
}

VA(0x00493930, 0x3c0)
DC_ADDRESS(0x084420, 0x3bc)
MAC_ADDRESS(0x0a5134, 0x4b8)
int combatManager::updateGrid(int bPostGridIsClean, int bSetupGrid)
{
    if (isQuickCombat())
        return 0;

    army* currentArmy = getCurrentArmy();
    if (bSetupGrid) {
        if (isComputerAction()
                || !IsLocalHuman[currentArmy->getControllingSide()])
            memset(iCurDrawGridShade, 0, sizeof(iCurDrawGridShade));
        else
            setupGridForArmy(currentArmy);
    }

    if (bPostGridIsClean)
        g_combatGridPosted = 0;

    if (!gConfig.iCombatGridLevel && !InPlacementPhase
            && !gConfig.bCombatShowEntireGrid && !DebugShowBlockedHexes)
        return 0;

    unsigned char update = 0;

    if (DebugShowBlockedHexes) {
        for (int i = 0; i < COMBAT_GRID_CELLS; i++) {
            if (cell[i].attributes & hexcell::IS_BLOCKED) {
                CombatCellShaded->Draw(
                    0, 0, 45, 52, SaveScreenPostGrid,
                    cell[i].hexULX, cell[i].hexULY, true);
                update = 1;
            }
        }
    }

    if (gConfig.iCombatGridLevel || InPlacementPhase) {
        unsigned char newGrid = 0;
        unsigned char oldGrid = 0;
        unsigned char changed = 0;
        int i;
        for (i = 0; i < COMBAT_GRID_CELLS; i++) {
            if (iLastDrawGridShade[i] != iCurDrawGridShade[i]) {
                changed = 1;
                break;
            }
        }

        for (i = 0; i < COMBAT_GRID_CELLS; i++) {
            if (iCurDrawGridShade[i]) {
                newGrid = 1;
                break;
            }
        }

        for (i = 0; i < COMBAT_GRID_CELLS; i++) {
            if (iLastDrawGridShade[i]) {
                oldGrid = 1;
                break;
            }
        }

        if (!bPostGridIsClean) {
            if (!changed)
                return 0;

            if (oldGrid) {
                SLimitData updateLimits =
                    heroWindowManager::NullLimits;
                for (i = 0; i < COMBAT_GRID_CELLS; i++) {
                    if (iLastDrawGridShade[i] != iCurDrawGridShade[i]
                            || iCurDrawGridShade[i]) {
                        updateLimits.include(cell[i].limits());
                    }
                }

                updateLimits.clip(combatManager::GridAreaLimits);

                SaveScreenPreGrid->Draw(
                    updateLimits.iMinX - 58,
                    updateLimits.iMinY - 86,
                    updateLimits.width(), updateLimits.height(),
                    SaveScreenPostGrid, updateLimits.iMinX, updateLimits.iMinY,
                    false);
                update = 1;
            }
        }

        if (newGrid) {
            for (i = 0; i < COMBAT_GRID_CELLS; i++) {
                if (iCurDrawGridShade[i]) {
                    SaveScreenPostGrid->Darken(
                        cell[i].hexULX, cell[i].hexULY, 45, 52,
                        CombatCellShaded, 0, 0);
                    update = 1;
                }
            }
        }
    }

    if (gConfig.bCombatShowEntireGrid
            && (!g_combatGridPosted || update)) {
        for (int i = 0; i < COMBAT_GRID_CELLS; i++) {
            if (!inInvisibleColumn(i)) {
                CombatCellGrid->Draw(
                    0, 0, CombatCellGrid->GetWidth(),
                    CombatCellGrid->GetHeight(), SaveScreenPostGrid,
                    cell[i].hexULX, cell[i].hexULY, true);
            }
        }
        update = 1;
        g_combatGridPosted = 1;
    }

    memcpy(iLastDrawGridShade, iCurDrawGridShade, sizeof(iLastDrawGridShade));
    return update;
}

VA(0x00493cf0, 0x1ab)
DC_ADDRESS(0x0847dc, 0x1e8)
MAC_ADDRESS(0x0a55ec, 0x230)
void combatManager::drawBackground()
{
    if (isQuickCombat())
        return;
    if (bBackgroundDrawn)
        return;

    ResourceManager::GetBackdrop(cBkgName, SaveScreenPostGrid);

    int index = m_largeObstacleId;
    if (index >= 0) {
        const SElevationOverlay* overlay = &sElevationOverlay[index];
        Bitmap816* bitmap = ResourceManager::GetBitmap816(
            overlay->m_fileName);
        bitmap->Draw(0, 0, bitmap->GetWidth(), bitmap->GetHeight(), SaveScreenPostGrid,
                     overlay->m_x, overlay->m_y, true);
        ResourceManager::Dispose(bitmap);
    }

    if (fortificationLevel > eFortificationNone && bMoatOn) {
        TWallTraits* traits =
            &s_wallTraits[combatTown->townType][WALL_TRAITS_ROW_MOAT];
        Bitmap816* bitmap = wallImages[WALL_TRAITS_ROW_MOAT][0];
        if (bitmap) {
            bitmap->Draw(
                0, 0, bitmap->GetWidth(), bitmap->GetHeight(), SaveScreenPostGrid,
                traits->m_x, traits->m_y, true);
        }

        traits = &s_wallTraits[combatTown->townType]
                              [WALL_TRAITS_ROW_MOAT + 1];
        bitmap = wallImages[WALL_TRAITS_ROW_MOAT + 1][0];
        if (bitmap) {
            bitmap->Draw(
                0, 0, bitmap->GetWidth(), bitmap->GetHeight(), SaveScreenPostGrid,
                traits->m_x, traits->m_y, true);
        }
    }

    SaveScreenPostGrid->Draw(0x3a, 0x56, 0x2ab, 0x1d8,
                     SaveScreenPreGrid, 0, 0, false);
    updateGrid(1, 0);
    SaveScreenPostGrid->Draw(0, 0, 800, 556,
                     gpWindowManager->screenBitmap, 0, 0, false);
    bBackgroundDrawn = 1;
}

// E:\gamedcs\drawing.cpp:982
VA(0x00493ea0, 0x4ca)
DC_ADDRESS(0x0849c4, 0x3d4)
MAC_ADDRESS(0x0a581c, 0x5d8)
// DC's offset_used[19] has procedure scope (record 12712), alongside
// SaveExtent and both recorded int locals. UpdateCombatArea goes through
// the const-reference Windows extent overload. Keep the DC-proven
// vector<long> and canonical clear().
void combatManager::updateMouseGrid(int newMouseGridIndex,
                                    std::vector<long>& hexes,
                                    unsigned char forceUpdate)
{
    DATA(0x006772d8)
    static int lastMouseGridIndex = -1;
    DATA_COMPGEN_GUARD(0x006969b0, oldMouseGridHexesGuard, oldHexes)

    VA_COMPGEN(0x00494370, 0x20, STATIC_DTOR, oldHexes)
    DATA(0x006969b8)
    static std::vector<long> oldHexes;

    if (bBattleOver)
        return;
    if (isQuickCombat())
        return;
    if (!gConfig.bCombatShowMouseHex)
        return;
    if (newMouseGridIndex == lastMouseGridIndex && !forceUpdate)
        return;

    int i;
    int copyHeight;
    for (i = 0; i < oldHexes.size(); ++i) {
        hexcell& tcell = cell[oldHexes[i]];
        copyHeight = 52;
        if (tcell.hexULY > 504)
            copyHeight = 556 - tcell.hexULY;

        combatMouseBackground->Draw(
            tcell.background_offset * 45, 0, 45, copyHeight,
            SaveScreenPostGrid, tcell.hexULX, tcell.hexULY, false);
        tcell.background_offset = -1;
    }

    unsigned char offsetUsed[19];
    memset(offsetUsed, 0, sizeof(offsetUsed));
    int offset = 0;
    for (i = 0; i < hexes.size(); ++i) {
        hexcell& tcell = cell[hexes[i]];
        // Original bug: offsetUsed[offset] is read before the bound test.
        while (offsetUsed[offset] && offset < 19)
            ++offset;

        tcell.background_offset = offset;
        offsetUsed[offset] = 1;
        copyHeight = 52;
        if (tcell.hexULY > 504)
            copyHeight = 556 - tcell.hexULY;

        SaveScreenPostGrid->Draw(
            tcell.hexULX, tcell.hexULY, 45, copyHeight,
            combatMouseBackground, offset * 45, 0, false);
    }

    for (i = 0; i < hexes.size(); ++i) {
        hexcell& tcell = cell[hexes[i]];
        SaveScreenPostGrid->Darken(tcell.hexULX, tcell.hexULY, 45, 52,
                           CombatCellShaded, 0, 0);
    }

    SLimitData saveExtent = Extent;
    int saveLimitToExtent = LimitToExtent;
    Extent = heroWindowManager::NullLimits;
    LimitToExtent = 1;

    for (i = 0; i < oldHexes.size(); ++i) {
        const hexcell& tcell = cell[oldHexes[i]];
        Extent.include(SLimitData(tcell.hexULX, tcell.hexULY,
                                  tcell.hexULX + 44,
                                  tcell.hexULY + 51));
    }
    for (i = 0; i < hexes.size(); ++i) {
        const hexcell& tcell = cell[hexes[i]];
        Extent.include(SLimitData(tcell.hexULX, tcell.hexULY,
                                  tcell.hexULX + 44,
                                  tcell.hexULY + 51));
    }

    Extent.clip(combatManager::CombatAreaLimits);
    SaveScreenPostGrid->Draw(
        Extent.iMinX, Extent.iMinY,
        Extent.width(), Extent.height(),
        gpWindowManager->screenBitmap,
        Extent.iMinX, Extent.iMinY, false);
    drawFrame(false, false, false, 0, true, false);
    updateCombatArea(Extent);

    Extent = saveExtent;
    LimitToExtent = saveLimitToExtent;
    lastMouseGridIndex = newMouseGridIndex;

    oldHexes.clear();
    for (i = 0; i < hexes.size(); ++i)
        oldHexes.push_back(hexes[i]);
}

VA(0x00494390, 0xA7)
DC_ADDRESS(0x084dac, 0x80)
// DC retains ValidHex and InInvisibleColumn; both inlined.
MAC_ADDRESS(0x0a5df4, 0x178)
void combatManager::updateMouseGrid(int iNewMouseGridIndex,
                                    int bAllowDuringAction)
{
    if (gbProcessingCombatAction && !bAllowDuringAction)
        return;

    std::vector<long> hexes;
    if (validHex(iNewMouseGridIndex)
            && !inInvisibleColumn(iNewMouseGridIndex)) {
        hexes.push_back(iNewMouseGridIndex);
    } else {
        iNewMouseGridIndex = -1;
    }

    updateMouseGrid(iNewMouseGridIndex, hexes, 0);
}

// Complete keeps the DC six-stage battlefield compositor. The first pass
// draws underlay obstacles, the eight-priority pass interleaves walls, corpses,
// ordinary obstacles and living stacks, and the tail posts either the full
// combat area or the accumulated creature-effect extent. Dreamcast's line
// table preserves the three small helper boundaries, inlined into these
// walks. DC1165 groups the three chat reset assignments as one chain
// limitCreatureEffect = limitDraw = limitToExtent = 0. DrawObstacle,
// DrawObstacleAt, DrawDeadOccupants and both GetHexIndex source calls (DC
// drawing.cpp:1207/1307) remain canonical; GetHexIndex is a static header
// member. The reused row (and side in the two later animation helpers) has
// an explicit enclosing declaration (VC6's old for-scope lifetime). The
// underlay and priority walks share one column counter, reinitialized at
// each loop: DC1205/1207 and 1303/1305/1307 prove both walks but do not name
// their counters. DrawFrame's DC public symbol ends _N00H00: five native
// Boolean flags. DC1153 constructs temp_limits with the empty default
// constructor, but DC1378/1380 clips and passes the member rectangle
// directly; the update goes through the const-reference Windows overload.
// E:\gamedcs\drawing.cpp:1141
VA(0x00494440, 0x7d5)
DC_ADDRESS(0x084e2c, 0x5c8)
MAC_ADDRESS(0x0a5f6c, 0x758)  // anchor-global + retail arity
void combatManager::drawFrame(bool update,
                              bool bLimitCreatureEffect,
                              bool bLimitDraw, int iDelay,
                              bool bRefreshBackground,
                              bool bDoDelayTil)
{
    if (bBattleOver)
        return;
    if (isQuickCombat())
        return;
    if (!bCombatShowIt)
        return;

    SLimitData tempLimits;

    if (bLimitCreatureEffect) {
        computeMaxExtent();
        LimitToExtent = 1;
    }

    if (chatMan.chatChanged()) {
        bLimitCreatureEffect = bLimitDraw = LimitToExtent = 0;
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
            drawBackground();
        }
    } else if (bRefreshBackground) {
        if (bBackgroundDrawn) {
            if (bLimitCreatureEffect || bLimitDraw || LimitToExtent) {
                SaveScreenPostGrid->Draw(
                    Extent.iMinX, Extent.iMinY,
                    Extent.width(), Extent.height(),
                    gpWindowManager->screenBitmap,
                    Extent.iMinX, Extent.iMinY, false);
            } else {
                SaveScreenPostGrid->Draw(0, 0, 800, 556,
                                 gpWindowManager->screenBitmap,
                                 0, 0, false);
            }
        } else {
            drawBackground();
        }
    }

    int row;
    int column;
    for (row = 0; row < 11; row++) {
        for (column = 1; column < COMBAT_GRID_LAST_COLUMN; column++) {
            hexcell& tcell = cell[getHexIndex(column, row)];
            if (tcell.attributes & hexcell::IS_OBSTACLE_ORIGIN) {
                TObstacle& obstacle = getObstacle(tcell.obstacleIndex);
                if (obstacle.m_shape->m_underlay) {
                    if (obstacle.m_isVisible
                            || (obstacle.m_owner == currControl
                                && IsLocalHuman[currControl])
                            || (obstacle.m_owner != currControl
                                && !IsLocalHuman[currControl])
                            || DebugShowHiddenObjects) {
                        drawObstacle(tcell);
                    }
                }
            }
        }
    }

    if (fortificationLevel > eFortificationNone) {
        const TWallTraits& traits =
            s_wallTraits[combatTown->townType][eWallSectionBackWall];
        drawObject(wallImages[eWallSectionBackWall][0],
                   traits.m_x, traits.m_y);
    }

    if (Heroes[0]) {
        drawCombatHero(cmbtHeroFlag[0], 0, cmbtHeroFlagFrame[0],
                       29, 20,
                       &sCmbtHeroFlagLimitData[0], false);
        drawCombatHero(cmbtHero[0], cmbtHeroFrameType[0], cmbtHeroFrameIndex[0],
                       -43, -19,
                       &sCmbtHeroLimitData[0], false);
    }
    if (Heroes[1]) {
        drawCombatHero(cmbtHeroFlag[1], 0, cmbtHeroFlagFrame[1],
                       755, 20,
                       &sCmbtHeroFlagLimitData[1], false);
        drawCombatHero(cmbtHero[1], cmbtHeroFrameType[1], cmbtHeroFrameIndex[1],
                       693, -19,
                       &sCmbtHeroLimitData[1], true);
    }

    if (fortificationLevel > eFortificationNone)
        drawWallAt(255, 1);

    for (row = 0; row < 11; row++) {
        if (fortificationLevel > eFortificationNone
                && row == DRAWBRIDGE_HEX_Y
                && iDoorStatus != DOOR_UP) {
            const TWallTraits& traits =
                s_wallTraits[combatTown->townType][eWallSectionDoor];
            drawObject(wallImages[eWallSectionDoor][iDoorStatus],
                       traits.m_x, traits.m_y);
        }

        int xStart;
        int xChange;
        int xStop;
        if (fortificationLevel > eFortificationNone && row >= 6) {
            xStart = COMBAT_GRID_LAST_COLUMN;
            xStop = -1;
            xChange = -1;
        } else {
            xStart = 0;
            xStop = COMBAT_GRID_ROW_STRIDE;
            xChange = 1;
        }

        for (int drawPriority = 0; drawPriority <= COMBAT_DRAW_PRIORITY_SINGLE_PASS;
                drawPriority++) {
            for (column = xStart; column != xStop;
                    column += xChange) {
                const int hexIndex = getHexIndex(column, row);

                if (fortificationLevel > eFortificationNone
                        && drawPriority == COMBAT_DRAW_PRIORITY_WALL) {
                    drawWallAt(hexIndex, xChange);
                } else if (drawPriority == COMBAT_DRAW_PRIORITY_CORPSE) {
                    drawDeadOccupants(hexIndex);
                } else if (drawPriority == COMBAT_DRAW_PRIORITY_OBSTACLE) {
                    drawObstacleAt(hexIndex);
                }

                if (cell[hexIndex].hasArmy())
                    drawOccupant(hexIndex, drawPriority, 0);
            }
        }

        if (fortificationLevel > eFortificationNone
                && row == DRAWBRIDGE_HEX_Y
                && iDoorStatus == DOOR_DOWN
                && wallImages[eWallSectionDoorRope][1]) {
            const TWallTraits& traits =
                s_wallTraits[combatTown->townType][eWallSectionDoorRope];
            drawObject(wallImages[eWallSectionDoorRope][1],
                       traits.m_x, traits.m_y);
        }
        pollSound();
    }

    if (fortificationLevel > eFortificationNone) {
        drawWallAt(200, -1);
        if (fortificationLevel > eFortificationNone)
            drawWallAt(251, -1);
    }

    mainWindow->drawChatText(0);
    if (gConfig.iCombatViewArmy)
        drawCreatureAndHeroSubwindows();

    if (bDoDelayTil) {
        GameTime::delayTil(glTimers[0]);
        glTimers[0] = GameTime::nextFrameTime(
            glTimers[0],
            static_cast<long>(
                iDelay
                * combatManager::CombatSpeedMod[gConfig.iCombatSpeed]));
    }

    if (update) {
        if (!bLimitCreatureEffect && !bLimitDraw) {
            updateCombatArea();
            return;
        }

        Extent.clip(combatManager::CombatAreaLimits);
        updateCombatArea(Extent);
    }

    if (bLimitCreatureEffect || bLimitDraw)
        LimitToExtent = 0;
}

// Dreamcast drawing.cpp:1399; inlined in DrawFrame.
DC_ADDRESS(0x0853f4, 0x84)
MAC_ADDRESS(0x0a66c4, 0xb4)
void combatManager::drawObstacleAt(int hex_index)
{
    hexcell& tcell = cell[hex_index];
    if (tcell.attributes & hexcell::IS_OBSTACLE_ORIGIN) {
        TObstacle& obstacle = getObstacle(tcell.obstacleIndex);
        if (!obstacle.m_shape->m_underlay) {
            if (obstacle.m_isVisible
                    || (obstacle.m_owner == currControl
                        && IsLocalHuman[currControl])
                    || (obstacle.m_owner != currControl
                        && !IsLocalHuman[currControl])
                    || DebugShowHiddenObjects)
                drawObstacle(tcell);
        }
    }
}

VA(0x00494c20, 0x31c)
DC_ADDRESS(0x085478, 0x35a)
MAC_ADDRESS(0x0a6778, 0x36c)
void combatManager::drawWallAt(int hex_index, int dx)
{
    const TWallTraits* const wtTable = s_wallTraits[combatTown->townType];

    for (int wall = eWallSectionDoor; wall < kNumWallSections; wall++) {
        const TWallTraits& traits = wtTable[wall];
        int wallHex = traits.m_hex;
        Bitmap816* image = wallImages[wall][wall_frame[wall]];
        if (wallHex == -1 || !image)
            continue;

        if (!(wall == eWallSectionMainBuilding
                || wall == eWallSectionMainBuildingCover
                || wall == eWallSectionLowerTower
                || wall == eWallSectionLowerTowerCover
                || wall == eWallSectionUpperTower
                || wall == eWallSectionUpperTowerCover
                || wall == eWallSectionGate)) {
            if (hex_index
                    == wallHex + dx * COMBAT_GRID_ROW_STRIDE
                        - rowIsOdd(gridY(wallHex))
                    || (hex_index == wallHex && !gridY(wallHex))) {
                const int sw = cell[wallHex].hexULX - traits.m_x;
                if (sw > 0)
                    drawWall(image, 0, 0, sw, image->GetHeight(),
                             traits.m_x, traits.m_y);
            } else if (hex_index
                    == wallHex - dx * COMBAT_GRID_ROW_STRIDE
                        - rowIsOdd(gridY(wallHex)) + 1) {
                const hexcell& c = cell[wallHex];
                const int sw = image->GetWidth() - c.hexULX + traits.m_x
                               - COMBAT_WALL_HEX_WIDTH;
                if (sw > 0) {
                    const int sx = c.hexULX - traits.m_x
                                   + COMBAT_WALL_HEX_WIDTH;
                    drawWall(image, sx, 0, sw, image->GetHeight(),
                             c.hexULX + COMBAT_WALL_HEX_WIDTH, traits.m_y);
                }
            }

            if (hex_index == wallHex) {
                int width = COMBAT_WALL_HEX_WIDTH;
                const hexcell& c = cell[wallHex];
                int sourceX = c.hexULX - traits.m_x;
                int destX = c.hexULX;
                if (sourceX < 0) {
                    width += sourceX;
                    destX = traits.m_x;
                    sourceX = 0;
                }
                int remainingWidth = image->GetWidth() - sourceX;
                if (width > remainingWidth)
                    width = remainingWidth;
                drawWall(image, sourceX, 0, width, image->GetHeight(),
                         destX, traits.m_y);
            }
        }
        else {
            if (hex_index != wallHex)
                continue;

            if (wall == eWallSectionMainBuildingCover
                    || wall == eWallSectionLowerTowerCover
                    || wall == eWallSectionUpperTowerCover) {
                TArcher* archer;
                if (wall == eWallSectionMainBuildingCover)
                    archer = &Archers[eArcherMainBuilding];
                else if (wall == eWallSectionLowerTowerCover)
                    archer = &Archers[eArcherLowerTower];
                else
                    archer = &Archers[eArcherUpperTower];

                if (archer->m_sprite) {
                    int drawX;
                    if (!archer->m_facing) {
                        drawX = archer->m_x - archer->m_sprite->GetWidth();
                        drawX += COMBAT_ARCHER_X_BIAS;
                        if (akCreatureTypeTraits[archer->m_type].attributes
                                & COMBAT_ARCHER_DOUBLE_WIDE_ATTRIBUTE)
                            drawX += COMBAT_WALL_HEX_WIDTH;
                        if (archer->m_type == eCreatureMedusa)
                            drawX -= 5;
                    } else {
                        drawX = archer->m_x - COMBAT_ARCHER_X_BIAS;
                        if (akCreatureTypeTraits[archer->m_type].attributes
                                & COMBAT_ARCHER_DOUBLE_WIDE_ATTRIBUTE)
                            drawX -= COMBAT_WALL_HEX_WIDTH;
                        if (archer->m_type == eCreatureMedusa)
                            drawX += 5;
                    }
                    int drawY = archer->m_y - COMBAT_ARCHER_Y_BIAS;

                    drawArcher(
                        archer->m_sprite, archer->m_sequence, archer->m_frame,
                        drawX, drawY, NULL,
                        !archer->m_facing,
                        archer->m_sequence == COMBAT_ARCHER_ACTIVE_SEQUENCE
                            && currArmyGroup == COMBAT_ARCHER_DEFENDING_SIDE
                            && currArmyIndex == archer->m_armySlot);
                }
            }

            drawWall(image, 0, 0, image->GetWidth(), image->GetHeight(),
                     traits.m_x, traits.m_y);
        }
    }
}

// Dreamcast drawing.cpp:1581; the corpse walk is inlined in DrawFrame.
DC_ADDRESS(0x0857d4, 0x70)
MAC_ADDRESS(0x0a6ae4, 0x84)
void combatManager::drawDeadOccupants(int index)
{
    hexcell& tcell = cell[index];
    for (int body = 0; body < tcell.iBodiesInHex; body++) {
        army* dead = tcell.getDeadArmy(body);
        if (tcell.deadPartOfDouble[body] != dead->facing)
            dead->drawToBuffer(tcell.refX, tcell.refY, 0);
    }
}

VA(0x00494f40, 0x147)
DC_ADDRESS(0x085844, 0x134)
MAC_ADDRESS(0x0a6b68, 0x194)
void combatManager::drawOccupant(int index, int iDrawPriority,
                                 int bNumBoxOnly)
{
    if (!validHex(index))
        return;

    const hexcell& hex = cell[index];
    int row = gridY(index);
    army* occupant = hex.getArmy();
    if (iDrawPriority != COMBAT_DRAW_PRIORITY_ANY
            && iDrawPriority != occupant->iDrawPriority)
        return;
    if (occupant->LetsPretendImNotHere)
        return;
    if (hex.partOfDouble == occupant->facing)
        return;

    occupant->drawToBuffer(hex.refX, hex.refY, bNumBoxOnly);
    if (!bMoatOn)
        return;
    if (row == DRAWBRIDGE_HEX_Y && iDoorStatus != DOOR_UP)
        return;
    if (iDrawPriority == COMBAT_DRAW_PRIORITY_SINGLE_PASS)
        return;

    if (index == g_moatHexes[row]
            || (moatIsWide && index == g_innerMoatHexes[row]))
        drawMoatOverlay(index);

    if (occupant->is(creatureDoubleWide)) {
        int front = index + occupant->offsetToFront(-1);
        if (front == g_moatHexes[row]
                || (moatIsWide && front == g_innerMoatHexes[row]))
            drawMoatOverlay(front);
    }

    occupant->drawToBuffer(hex.refX, hex.refY, 1);
}

VA(0x00495090, 0x114)
DC_ADDRESS(0x085978, 0xce)
MAC_ADDRESS(0x0a6cfc, 0x1bc)
int combatManager::drawArcher(const CSprite* sprite, int sequence, int frame,
                              int x, int y, SLimitData* limits,
                              bool isFlipped,
                              unsigned char colorRow)
{
    SLimitData computedLimits;
    if (!limits)
        limits = &computedLimits;

    if (SaveBiggestExtent || LimitToExtent) {
        computeExtent(sprite, sequence, frame, x, y, limits, isFlipped,
                      SaveBiggestExtent);
        if (ComputeExtentOnly)
            return 0;
    }

    if (LimitToExtent) {
        if (!limits->intersects(Extent))
            return 0;
    }

    unsigned int paletteIndex = 0;
    if (colorRow)
        paletteIndex = 96;
    Bitmap16Bit* screen = gpWindowManager->screenBitmap;
    sprite->DrawCreature(
        sequence, frame, 0, 0, sprite->GetWidth(), 232, screen,
        x, y, isFlipped, g_systemPalette->Palette[paletteIndex]);
    return 1;
}

VA(0x004951b0, 0xfd)
DC_ADDRESS(0x085a48, 0x108)
MAC_ADDRESS(0x0a6eb8, 0x19c)
int combatManager::drawCreature(const CSprite* sprite, int sequence, int frame,
                                int x, int y, SLimitData* psLimitData, int id,
                                bool isFlipped, int iColor)
{
    SLimitData computedLimits;
    if (!psLimitData)
        psLimitData = &computedLimits;

    if (SaveBiggestExtent || LimitToExtent) {
        computeExtent(sprite, sequence, frame, x, y, psLimitData, isFlipped,
                      SaveBiggestExtent);
        if (ComputeExtentOnly)
            return 0;
    }

    if (LimitToExtent) {
        if (!psLimitData->intersects(Extent))
            return 0;
    }

    Bitmap16Bit* screen = gpWindowManager->screenBitmap;
    sprite->DrawCreature(
        sequence, frame, 0, 0, sprite->GetWidth(), sprite->GetHeight(), screen,
        x, y, isFlipped, iColor);
    return 1;
}

// Original: combatManager::DrawCreatureAlpha; drawing.cpp:1738
DC_ADDRESS(0x085b50, 0xda)
int combatManager::drawCreatureAlpha(const CSprite* sprite, int sequence,
    int frame, int x, int y, SLimitData* psLimitData, bool isFlipped, int iColor)
{
    SLimitData temp_limit_data;
    if (!psLimitData)
        psLimitData = &temp_limit_data;
    if (SaveBiggestExtent || LimitToExtent) {
        computeExtent(sprite, sequence, frame, x, y, psLimitData, isFlipped,
                      SaveBiggestExtent);
        if (ComputeExtentOnly)
            return 0;
    }
    if (LimitToExtent) {
        if (!psLimitData->intersects(Extent))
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
int combatManager::drawCombatHero(const CSprite* sprite, int sequence,
                                  int frame, int x, int y,
                                  SLimitData* psLimitData,
                                  bool isFlipped)
{
    SLimitData computedLimits;
    if (!psLimitData)
        psLimitData = &computedLimits;

    if (SaveBiggestExtent || LimitToExtent) {
        computeExtent(sprite, sequence, frame, x, y, psLimitData, isFlipped,
                      SaveBiggestExtent);
        if (ComputeExtentOnly)
            return 0;
    }

    if (LimitToExtent) {
        if (!psLimitData->intersects(Extent))
            return 0;
    }

    Bitmap16Bit* screen = gpWindowManager->screenBitmap;
    sprite->DrawCombatHero(
        sequence, frame, 0, 0, sprite->GetWidth(), sprite->GetHeight(), screen,
        x, y, isFlipped);
    return 1;
}

VA(0x004953b0, 0x144)
DC_ADDRESS(0x085d00, 0x13c)
MAC_ADDRESS(0x0a71ec, 0x1f8)
int combatManager::drawSpellEffect(const CSprite* sprite, int frame,
                                   int x, int y,
                                   bool isFlipped,
                                   bool isAlpha)
{
    SLimitData limits(x, y, x + sprite->GetWidth() - 1,
                      y + sprite->GetHeight() - 1);
    limits.clip(combatManager::CombatAreaLimits);

    // DC drawing.cpp:1809 calls ScrollTo before extent accumulation; the
    // fixed-viewport helper emits no code.
    scrollTo(limits, true, true, true);

    if (SaveBiggestExtent) {
        Extent.include(limits);
    }

    if (ComputeExtentOnly)
        return 0;

    if (LimitToExtent) {
        if (!limits.intersects(Extent))
            return 0;
    }

    Bitmap16Bit* screen = gpWindowManager->screenBitmap;
    sprite->DrawSpellEffect(
        0, frame, 0, 0, sprite->GetWidth(), limits.iMaxY - y + 1,
        screen, x, y, isFlipped, isAlpha);
    return 1;
}

VA(0x00495500, 0x142)
DC_ADDRESS(0x085e3c, 0xde)
MAC_ADDRESS(0x0a73e4, 0x1f4)
int combatManager::drawSpriteObject(const CSprite* sprite, int frame,
                                    int x, int y,
                                    bool isFlipped)
{
    SLimitData limits(x, y, x + sprite->GetWidth() - 1,
                      y + sprite->GetHeight() - 1);

    limits.clip(combatManager::CombatAreaLimits);

    if (SaveBiggestExtent) {
        Extent.include(limits);
    }

    if (ComputeExtentOnly)
        return 0;

    if (LimitToExtent) {
        if (!limits.intersects(Extent))
            return 0;
    }

    Bitmap16Bit* screen = gpWindowManager->screenBitmap;
    sprite->Draw(
        0, frame, 0, 0, sprite->GetWidth(), limits.iMaxY - y + 1,
        screen, x, y, isFlipped, true);
    return 1;
}

VA(0x00495650, 0xD9)
DC_ADDRESS(0x085f1c, 0x54)
MAC_ADDRESS(0x0a75d8, 0x14c)
int combatManager::drawCreatureAndHeroSubwindows()
{
    if (mainWindow->m_heroSubWindows[0]->isShown())
        mainWindow->m_heroSubWindows[0]->draw(
            0, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
    if (mainWindow->m_heroSubWindows[1]->isShown())
        mainWindow->m_heroSubWindows[1]->draw(
            0, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
    // Complete adds four creature-panel tests (Mac checks the shown byte
    // for all six panels); the creature accessor is our name.
    if (mainWindow->m_creatureSubWindows[0]->isShown())
        mainWindow->m_creatureSubWindows[0]->draw(
            0, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
    if (mainWindow->m_creatureSubWindows[1]->isShown())
        mainWindow->m_creatureSubWindows[1]->draw(
            0, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
    if (mainWindow->m_creatureSubWindows[2]->isShown())
        mainWindow->m_creatureSubWindows[2]->draw(
            0, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
    if (mainWindow->m_creatureSubWindows[3]->isShown())
        mainWindow->m_creatureSubWindows[3]->draw(
            0, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
    return 1;
}

VA(0x00495730, 0x73)
DC_ADDRESS(0x085f70, 0x64)
MAC_ADDRESS(0x0a7724, 0x9c)
int combatManager::drawObstacle(const hexcell& c)
{
    TObstacle& obstacle = getObstacle(c.obstacleIndex);
    int yOffset = 42 * (obstacle.m_shape->m_minRow - 1);
    return drawSpriteObject(
        obstacle.m_sprite,
        ObstacleAnimationFrame % obstacle.m_sprite->GetNumFrames(0),
        c.hexULX, c.hexULY - yOffset, false);
}

VA(0x004957b0, 0x125)
DC_ADDRESS(0x085fd4, 0xc2)
MAC_ADDRESS(0x0a77c0, 0x1bc)
int combatManager::drawWall(const Bitmap816* image, int x, int y,
                            int w, int h, int dx, int dy)
{
    SLimitData psLimitData(dx, dy, dx + w - 1, dy + h - 1);

    psLimitData.clip(combatManager::CombatAreaLimits);

    if (SaveBiggestExtent) {
        Extent.include(psLimitData);
    }

    if (ComputeExtentOnly)
        return 0;

    if (LimitToExtent) {
        if (!psLimitData.intersects(Extent))
            return 0;
    }

    image->Draw(x, y, w, psLimitData.iMaxY - dy + 1,
                gpWindowManager->screenBitmap, dx, dy, true);
    return 1;
}

VA(0x004958e0, 0x129)
DC_ADDRESS(0x086098, 0x134)
MAC_ADDRESS(0x0a797c, 0x1b0)
int combatManager::drawObject(const Bitmap816* image, int x, int y)
{
    SLimitData psLimitData(x, y,
                      x + image->GetWidth() - 1,
                      y + image->GetHeight() - 1);

    psLimitData.clip(combatManager::CombatAreaLimits);

    if (SaveBiggestExtent) {
        Extent.include(psLimitData);
    }

    if (ComputeExtentOnly)
        return 0;

    if (LimitToExtent) {
        if (!psLimitData.intersects(Extent))
            return 0;
    }

    image->Draw(0, 0, image->GetWidth(), psLimitData.iMaxY - y + 1,
                gpWindowManager->screenBitmap, x, y, true);
    return 1;
}

VA(0x00495a10, 0x1d7)
DC_ADDRESS(0x0861cc, 0x1b2)
MAC_ADDRESS(0x0a7b2c, 0x28c)
int combatManager::drawMoatOverlay(int index)
{
    const hexcell& tcell = cell[index];
    const TWallTraits& traits =
        s_wallTraits[combatTown->townType][WALL_TRAITS_ROW_MOAT];
    SLimitData moatExtent(tcell.hexULX, tcell.hexULY + 36,
                           tcell.hexULX + 43, tcell.hexULY + 41);
    moatExtent.clip(combatManager::CombatAreaLimits);

    Bitmap816* image = wallImages[WALL_TRAITS_ROW_MOAT][0];
    if (!image)
        return 0;

    SLimitData imageExtent(
        traits.m_x, traits.m_y,
        traits.m_x + image->GetWidth() - 1,
        traits.m_y + image->GetHeight() - 1);
    moatExtent.clip(imageExtent);
    if (moatExtent.isEmpty())
        return 0;

    if (SaveBiggestExtent)
        Extent.include(moatExtent);
    if (ComputeExtentOnly)
        return 0;
    if (LimitToExtent && !moatExtent.intersects(Extent))
        return 0;

    int sourceX;
    if (traits.m_x < moatExtent.iMinX)
        sourceX = moatExtent.iMinX - traits.m_x;
    else {
        sourceX = 0;
        moatExtent.iMinX = traits.m_x;
    }
    int sourceY;
    if (traits.m_y < moatExtent.iMinY)
        sourceY = moatExtent.iMinY - traits.m_y;
    else {
        sourceY = 0;
        moatExtent.iMinY = traits.m_y;
    }

    image->Draw(sourceX, sourceY,
                moatExtent.width(), moatExtent.height(),
                gpWindowManager->screenBitmap,
                moatExtent.iMinX, moatExtent.iMinY, true);
    return 1;
}

VA(0x00495bf0, 0x35e)
DC_ADDRESS(0x086380, 0x32c)
MAC_ADDRESS(0x0a7db8, 0x408)
void combatManager::computeMaxExtent()
{
    int side;
    for (side = 0; side < 2; side++) {
        for (int slot = 0; slot < 20; slot++) {
            if (bCreatureEffect[side][slot]) {
                SaveBiggestExtent = true;
                ComputeExtentOnly = 1;
                Armies[side][slot].drawToBuffer(
                    cell[Armies[side][slot].gridIndex].refX,
                    cell[Armies[side][slot].gridIndex].refY, 0);
                ComputeExtentOnly = 0;
                SaveBiggestExtent = false;
            }
        }
    }

    for (side = 0; side < 2; side++) {
        if (bHeroEffect[side] || bFlagEffect[side]) {
            computeExtent(cmbtHero[side], cmbtHeroFrameType[side],
                          cmbtHeroFrameIndex[side], side ? 693 : -43, -19,
                          &sCmbtHeroLimitData[side], side != 0, true);
            computeExtent(cmbtHeroFlag[side], 0,
                          cmbtHeroFlagFrame[side],
                          side ? 755 : 29, 20,
                          &sCmbtHeroFlagLimitData[side], 0, true);
        }
    }

    if (Obstacles.size()) {
        for (TObstacle* obstacle = Obstacles.begin();
             obstacle != Obstacles.end(); obstacle++) {
            CSprite* sprite = obstacle->m_sprite;
            if (sprite && sprite->GetNumFrames(0) > 1) {
                int yOffset = 42 * (obstacle->m_shape->m_minRow - 1);
                computeExtent(
                    sprite, 0, ObstacleAnimationFrame % sprite->GetNumFrames(0),
                    cell[obstacle->m_hex].hexULX,
                    cell[obstacle->m_hex].hexULY - yOffset,
                    NULL, 0, true);
            }
        }
    }

    for (int archerIndex = 0; archerIndex < kNumArchers; archerIndex++) {
        if (bArcherEffect[archerIndex] && Archers[archerIndex].m_sprite) {
            SaveBiggestExtent = true;
            ComputeExtentOnly = 1;
            TArcher& archer = Archers[archerIndex];
            int drawX;
            if (!archer.m_facing) {
                drawX = archer.m_x - archer.m_sprite->GetWidth()
                         + COMBAT_ARCHER_X_BIAS;
                if (akCreatureTypeTraits[archer.m_type].attributes
                        & COMBAT_ARCHER_DOUBLE_WIDE_ATTRIBUTE)
                    drawX += COMBAT_WALL_HEX_WIDTH;
                if (archer.m_type == eCreatureMedusa)
                    drawX -= 5;
            } else {
                drawX = archer.m_x - COMBAT_ARCHER_X_BIAS;
                if (akCreatureTypeTraits[archer.m_type].attributes
                        & COMBAT_ARCHER_DOUBLE_WIDE_ATTRIBUTE)
                    drawX -= COMBAT_WALL_HEX_WIDTH;
                if (archer.m_type == eCreatureMedusa)
                    drawX += 5;
            }
            drawArcher(archer.m_sprite, archer.m_sequence, archer.m_frame,
                       drawX, archer.m_y - COMBAT_ARCHER_Y_BIAS, NULL,
                       !archer.m_facing, 0);
            ComputeExtentOnly = 0;
            SaveBiggestExtent = false;
        }
    }

    Extent.clip(combatManager::CombatAreaLimits);
}

VA(0x00495f50, 0x17c)
DC_ADDRESS(0x0866ac, 0x10e)
MAC_ADDRESS(0x0a81c0, 0x1e8)
void combatManager::computeExtent(const CSprite* sprite, int sequence,
                                  int frame, int x, int y,
                                  SLimitData* psLimitData, int isFlipped,
                                  bool SaveBiggestExtent)
{
    SLimitData dummy;
    if (!psLimitData)
        psLimitData = &dummy;

    if (isFlipped) {
        psLimitData->iMinX = x + sprite->GetWidth()
            - sprite->GetCroppedX(sequence, frame)
            - sprite->GetCroppedWidth(sequence, frame);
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

    psLimitData->clip(combatManager::CombatAreaLimits);
    if (SaveBiggestExtent)
        Extent.include(*psLimitData);
}

VA(0x004960d0, 0x76a)
DC_ADDRESS(0x0867bc, 0x6e2)
MAC_ADDRESS(0x0a83a8, 0x8ec)
void combatManager::cycleCombatScreen()
{
    resetLimitCreature();

    int side;
    for (side = 0; side < 2; side++) {
        if (cmbtHeroFlag[side] && Heroes[side]) {
            cmbtHeroFlagFrame[side] =
                (cmbtHeroFlagFrame[side] + 1)
                    % cmbtHeroFlag[side]->GetNumFrames(0);
            bFlagEffect[side] = 1;
        }
    }

    int selectorGroup;
    int selectorIndex;
    if (m_lastMovedArmy) {
        selectorGroup = m_lastMovedArmy->getOwningSide();
        selectorIndex = m_lastMovedArmy->index;
    } else {
        selectorGroup = -1;
        selectorIndex = -1;
    }

    int highlighterGroup;
    int highlighterSlot;
    if (highlighterOn) {
        highlighterGroup = cell[highlighterIndex].armyGroup;
        highlighterSlot = cell[highlighterIndex].armyIndex;
    } else {
        highlighterGroup = -1;
        highlighterSlot = -1;
    }

    unsigned char cyclingCreatures = 0;
    unsigned char cycleMonster[2][20];
    memset(cycleMonster, 0, sizeof(cycleMonster));
    for (side = 0; side < 2; side++) {
        for (int slot = 0; slot < numArmies[side]; slot++) {
            army* stack = &Armies[side][slot];
            if (!(stack->is(creatureImmobilized))
                    && !stack->isIncapacitated()
                    && stack->armyType != eCreatureArrowTower
                    && (stack->currFrameType == cs_fidget
                        || (stack->currFrameType == cs_wait
                            && stack->stdIcon->GetNumFrames(cs_fidget) > 0
                            && GameTime::elapsedSince(stack->iLastFidgetTime)
                                > stack->sMonFrameInfo.iFidgetFrequency))) {
                markCreatureEffect(side, slot);
                cyclingCreatures = 1;
                cycleMonster[side][slot] = 1;
            }
            if (stack->isInAreaHighlight())
                markCreatureEffect(side, slot);
        }
    }

    if (selectorGroup != -1 && selectorIndex != -1)
        markCreatureEffect(selectorGroup, selectorIndex);
    if (highlighterGroup != -1 && highlighterSlot != -1)
        markCreatureEffect(highlighterGroup, highlighterSlot);

    int nextCmbtHeroFrameType[2];
    for (side = 0; side < 2; side++) {
        nextCmbtHeroFrameType[side] = -1;
        if (!cmbtHero[side])
            continue;

        if (cmbtHeroFrameType[side] == COMBAT_HERO_FRAME_EVENT_2
                || cmbtHeroFrameType[side] == COMBAT_HERO_FRAME_EVENT_3
                || cmbtHeroFrameType[side] == COMBAT_HERO_FRAME_FIDGET) {
            bHeroEffect[side] = 1;
        } else if (cmbtHeroFrameType[side] == COMBAT_HERO_FRAME_IDLE
                   && !DohPlayedThisRound[side] && PlayDoh[side]) {
            int player = iPlayer[currControl];
            if (player != -1 && gpGame->isLocalHuman(player)) {
                PlayYeah[side] = 0;
                PlayDoh[side] = 0;
                DohPlayedThisRound[side] = 1;
                if (cmbtHero[side]->GetNumFrames(
                        COMBAT_HERO_FRAME_EVENT_2) > 0) {
                    nextCmbtHeroFrameType[side] =
                        COMBAT_HERO_FRAME_EVENT_2;
                    bHeroEffect[side] = 1;
                }
            } else {
                PlayYeah[side] = 0;
                PlayDoh[side] = 0;
            }
        } else if (cmbtHeroFrameType[side] == COMBAT_HERO_FRAME_IDLE
                   && !YeahPlayedThisRound[side] && PlayYeah[side]) {
            int player = iPlayer[currControl];
            if (player != -1 && gpGame->isLocalHuman(player)) {
                PlayYeah[side] = 0;
                PlayDoh[side] = 0;
                YeahPlayedThisRound[side] = 1;
                if (cmbtHero[side]->GetNumFrames(
                        COMBAT_HERO_FRAME_EVENT_3) > 0) {
                    bHeroEffect[side] = 1;
                    nextCmbtHeroFrameType[side] =
                        COMBAT_HERO_FRAME_EVENT_3;
                }
            } else {
                PlayYeah[side] = 0;
                PlayDoh[side] = 0;
            }
        } else if (cmbtHeroFrameType[side] == COMBAT_HERO_FRAME_IDLE
                   && GameTime::elapsedSince(
                          cmbtHeroLastFidgetTime[side]) > 4500) {
            bHeroEffect[side] = 1;
            nextCmbtHeroFrameType[side] = COMBAT_HERO_FRAME_FIDGET;
        }
    }

    computeMaxExtent();

    if (cyclingCreatures) {
        for (side = 0; side < 2; side++) {
            for (int slot = 0; slot < numArmies[side]; slot++) {
                if (!cycleMonster[side][slot])
                    continue;

                army* stack = &Armies[side][slot];
                if (stack->currFrameType == cs_wait) {
                    stack->currFrameType = cs_fidget;
                    stack->currFrameIndex = 0;
                    continue;
                }

                if (stack->sMonFrameInfo.iFidgetFrequency
                        && safeRandom(0, 100) >= 8)
                    stack->currFrameIndex++;
                if (stack->currFrameIndex
                        >= stack->stdIcon->GetNumFrames(cs_fidget)) {
                    stack->currFrameType = cs_wait;
                    stack->currFrameIndex = 0;
                    stack->iLastFidgetTime = GameTime::get();
                    if (stack->sMonFrameInfo.iFidgetFrequency > 0) {
                        stack->iLastFidgetTime = static_cast<unsigned long>(
                            stack->iLastFidgetTime
                            + (safeRandom(
                                   0, stack->sMonFrameInfo.iFidgetFrequency) * 0.5
                               - stack->sMonFrameInfo.iFidgetFrequency * 0.25));
                    }
                }
            }
        }
    }

    for (side = 0; side < 2; side++) {
        if (!bHeroEffect[side])
            continue;
        if (nextCmbtHeroFrameType[side] != -1) {
            cmbtHeroFrameType[side] = nextCmbtHeroFrameType[side];
            cmbtHeroFrameIndex[side] = 0;
        } else {
            cmbtHeroFrameIndex[side]++;
            if (cmbtHeroFrameIndex[side]
                    >= cmbtHero[side]->GetNumFrames(
                           cmbtHeroFrameType[side])) {
                cmbtHeroFrameType[side] = COMBAT_HERO_FRAME_IDLE;
                cmbtHeroFrameIndex[side] = 0;
                cmbtHeroLastFidgetTime[side] = GameTime::get();
            }
        }
    }

    ObstacleAnimationFrame++;
    g_systemPalette->Cycle(96, 103, -1);
    g_systemPalette->Cycle(112, 119, -1);
    drawFrame(true, true, false, 0, true, false);
    GameTime::get();
    glTimers[8] =
        GameTime::nextFrameTime(glTimers[8], 100);
}

VA(0x00496840, 0x1c5)
DC_ADDRESS(0x086ea0, 0x19c)
MAC_ADDRESS(0x0a8c94, 0x29c)
void combatManager::spellEffect(int effect, army* target_army, int iDelay,
                                bool bDoWince)
{
    if (isQuickCombat())
        return;
    if (effect == -1)
        return;
    if (effect < 0)
        return;
    if (effect >= kNumSpellEffects)
        return;
    if (!g_spellEffectTraits[effect].m_name)
        return;

    if (target_army->currFrameType == cs_wince)
        bDoWince = false;

    if (loadSpellEffect(effect))
        target_army->bShowPowEffect = 1;

    int frame = 0;
    if (bDoWince) {
        target_army->currFrameType = cs_wince;
        while (frame < target_army->stdIcon->GetNumFrames(cs_wince)) {
            target_army->currFrameIndex = frame;
            if (frame < gCurLoadedSpellIcon->GetNumFrames(cs_walk))
                gCurSpellEffectFrame = frame;
            else
                gCurSpellEffectFrame = gCurLoadedSpellIcon->GetNumFrames(cs_walk);
            drawFrame(true, false, false, 100, true, true);
            frame++;
        }
        target_army->currFrameType = cs_wait;
        target_army->currFrameIndex = 0;
        if (frame >= gCurLoadedSpellIcon->GetNumFrames(cs_walk))
            drawFrame(true, false, false, 0, true, false);
    }

    playImmEffect(g_spellEffectTraits[effect].m_immName, 1);
    while (frame < gCurLoadedSpellIcon->GetNumFrames(cs_walk)) {
        gCurSpellEffectFrame = frame;
        drawFrame(true, false, false, iDelay, true, true);
        frame++;
    }
    target_army->bShowPowEffect = 0;
    drawFrame(true, false, false, iDelay, true, true);
}

VA(0x00496a10, 0x23d)
DC_ADDRESS(0x08703c, 0x23a)
MAC_ADDRESS(0x0a8f30, 0x278)
void combatManager::spellEffect(int effect, int hex, int iDelay,
                                bool leave_last_frame)
{
    if (isQuickCombat())
        return;
    if (effect == -1)
        return;
    if (effect < 0)
        return;
    if (effect >= kNumSpellEffects)
        return;

    TSpellEffectTraits traits = g_spellEffectTraits[effect];
    if (!traits.m_name)
        return;

    loadSpellEffect(effect);

    int x;
    int y;
    switch (traits.m_flags & 0xf) {
    case SPELL_EFFECT_PLACE_OVERHEAD:
        x = cell[hex].refX - gCurLoadedSpellIcon->GetWidth() / 2;
        y = cell[hex].hexULY - gCurLoadedSpellIcon->GetHeight() + 52;
        break;
    case SPELL_EFFECT_PLACE_CENTERED:
        x = cell[hex].refX - gCurLoadedSpellIcon->GetWidth() / 2;
        y = cell[hex].refY - gCurLoadedSpellIcon->GetHeight() / 2 - 37;
        break;
    case SPELL_EFFECT_PLACE_HEX:
        x = cell[hex].hexULX;
        y = cell[hex].hexULY - gCurLoadedSpellIcon->GetHeight() + 52;
        break;
    }

    playImmEffect(g_spellEffectTraits[effect].m_immName, 1);
    for (int frame = 0; frame < gCurLoadedSpellIcon->GetNumFrames(cs_walk); frame++) {
        drawFrame(false, false, false, iDelay, true, true);

        Bitmap16Bit* screen = gpWindowManager->screenBitmap;
        gCurLoadedSpellIcon->DrawSpellEffect(
            0, frame, 0, 0, gCurLoadedSpellIcon->GetWidth(), gCurLoadedSpellIcon->GetHeight(),
            screen, x, y, false, (traits.m_flags >> 8) & 1);
        // DC drawing.cpp:2650 uses the CSprite bitmap overload; 2653/2654
        // update only when ScrollTo did not redraw the viewport.
        if (!scrollTo(x, y, gCurLoadedSpellIcon->GetWidth(), gCurLoadedSpellIcon->GetHeight(),
                      true, true, true))
            updateCombatArea();
    }

    if (!leave_last_frame)
        drawFrame(true, false, false, iDelay, true, true);
}

#if 0  // @carcass

// E:\gamedcs\drawing.cpp:2093
// RETAIL_LOCATED(0x00495bf0, 0x35e): not reconstructed; anchor-global, dc 0x86380
void combatManager::computeMaxExtent()
{
    // @stub
}

// E:\gamedcs\drawing.cpp:2214
// RETAIL_LOCATED(0x00495f50, 0x17c): not reconstructed; dc-bracket forced, dc 0x866ac
void combatManager::computeExtent(const CSprite* sprite, int sequence, int frame, int x, int y, SLimitData* psLimitData, int isFlipped, unsigned char SaveBiggestExtent)
{
    // @stub
}

// E:\gamedcs\drawing.cpp:2257
// RETAIL_LOCATED(0x004960d0, 0x76a): not reconstructed; anchor-global, dc 0x867bc
void combatManager::cycleCombatScreen()
{
    // @stub
}

#endif  // @carcass
