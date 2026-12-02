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
                                       const army* currentArmy,
                                       long currentHex)
{
    if (!combatManager::validHex(currentHex)) {
        buffer[0] = 0;
        return;
    }

    int currentSide = currentArmy->getControllingSide();
    army* targetArmy;
    switch (currentArmy->m_creatureType) {
    case CREATURE_ARCHANGEL:
        targetArmy = gpCombatManager->findResurrectionTarget(
            currentSide, currentHex, 1);
        sprintf(buffer, g_generalText->GetText(GENERAL_TEXT_COMBAT_RESURRECT_CURSOR_FORMAT), targetArmy->getName());
        break;
    case CREATURE_MASTER_GENIE:
        targetArmy = gpCombatManager->cell[currentHex].getArmy();
        sprintf(buffer, g_generalText->GetText(GENERAL_TEXT_COMBAT_CAST_SPELL_CURSOR_FORMAT), targetArmy->getName());
        break;
    case CREATURE_PIT_LORD:
        targetArmy = gpCombatManager->findDemonicResurrectionTarget(
            currentSide, currentHex);
        sprintf(buffer, g_generalText->GetText(GENERAL_TEXT_COMBAT_SUMMON_DEMONS_CURSOR_FORMAT), targetArmy->getName());
        break;
    // Complete adds the null-target message absent from DC line 79. Its
    // retail expansion places format 27 before the named format 28; both
    // a negative if/else and an early switch break reproduce that ordering.
    case CREATURE_FAERIE_DRAGON:
        targetArmy = gpCombatManager->cell[currentHex].getArmy();
        if (!targetArmy) {
            sprintf(buffer, g_generalText->GetText(GENERAL_TEXT_CAST_SPELL_FORMAT),
                    akSpellTraits[currentArmy->m_faerieDragonSpell].m_name);
        } else {
            sprintf(buffer, g_generalText->GetText(GENERAL_TEXT_CAST_SPELL_ON_TARGET_FORMAT),
                    akSpellTraits[currentArmy->m_faerieDragonSpell].m_name,
                    targetArmy->getName());
        }
        break;
    case CREATURE_STORM_ELEMENTAL:
        targetArmy = gpCombatManager->cell[currentHex].getArmy();
        sprintf(buffer, g_generalText->GetText(GENERAL_TEXT_CAST_SPELL_ON_TARGET_FORMAT),
                akSpellTraits[SPELL_PROTECTION_FROM_AIR].m_name,
                targetArmy->getName());
        break;
    case CREATURE_ICE_ELEMENTAL:
        targetArmy = gpCombatManager->cell[currentHex].getArmy();
        sprintf(buffer, g_generalText->GetText(GENERAL_TEXT_CAST_SPELL_ON_TARGET_FORMAT),
                akSpellTraits[SPELL_PROTECTION_FROM_WATER].m_name,
                targetArmy->getName());
        break;
    case CREATURE_ENERGY_ELEMENTAL:
        targetArmy = gpCombatManager->cell[currentHex].getArmy();
        sprintf(buffer, g_generalText->GetText(GENERAL_TEXT_CAST_SPELL_ON_TARGET_FORMAT),
                akSpellTraits[SPELL_PROTECTION_FROM_FIRE].m_name,
                targetArmy->getName());
        break;
    case CREATURE_MAGMA_ELEMENTAL:
        targetArmy = gpCombatManager->cell[currentHex].getArmy();
        sprintf(buffer, g_generalText->GetText(GENERAL_TEXT_CAST_SPELL_ON_TARGET_FORMAT),
                akSpellTraits[SPELL_PROTECTION_FROM_EARTH].m_name,
                targetArmy->getName());
        break;
    case CREATURE_OGRE_MAGE:
        targetArmy = gpCombatManager->cell[currentHex].getArmy();
        sprintf(buffer, g_generalText->GetText(GENERAL_TEXT_CAST_SPELL_ON_TARGET_FORMAT),
                akSpellTraits[SPELL_BLOODLUST].m_name,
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
    long low = currentArmy->m_monInfo.damageLowBound * currentArmy->m_numTroops;
    long high = currentArmy->m_monInfo.damageHighBound * currentArmy->m_numTroops;
    std::string result;

    if (currentArmy->getSpellTime(SPELL_BLESS)
        || currentArmy->getSpellTime(SPELL_CURSE)) {
        low = high = currentArmy->computeBaseDamage(1);
    } else if (currentArmy->m_creatureType == CREATURE_BALLISTA) {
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
    char* buffer, const army* currentArmy)
{
    if (validHex(lastCellIndex) && (currentArmy->m_creatureType == CREATURE_ARCHANGEL
            || currentArmy->m_creatureType == CREATURE_PIT_LORD
            || currentArmy->m_creatureType == CREATURE_OGRE_MAGE)) {
        hexcell* tcell;
        army* targetArmy;
        int i;

        tcell = &cell[lastCellIndex];
        targetArmy = tcell->getArmy();
        if (!targetArmy) {
            if (tcell->m_attributes & hexcell::IS_BLOCKED) {
                return false;
            }
            for (i = tcell->m_bodiesInHex - 1; i >= 0; i--) {
                int deadSide = tcell->m_deadArmySide[i];
                int deadSlot = tcell->m_deadArmySlot[i];
                if (deadSide == m_currentSide) {
                    targetArmy = &Armies[deadSide][deadSlot];
                    break;
                }
            }
        }
        if (!targetArmy) {
            return false;
        }
        if (targetArmy->getOwningSide() != m_currentSide) {
            return false;
        }
        if ((targetArmy->is(creatureImmobilized))
                && currentArmy->m_creatureType == CREATURE_OGRE_MAGE) {
            return false;
        }
        if (!(targetArmy->is(creatureImmobilized))
                && currentArmy->m_creatureType == CREATURE_PIT_LORD) {
            return false;
        }

        if (!currentArmy->m_monInfo.m_hasSpell) {
            if (currentArmy->m_numTroops == 1) {
                sprintf(buffer, g_generalText->GetText(GENERAL_TEXT_CASTER_OUT_OF_SPELL_POINTS_ONE_FORMAT),
                        currentArmy->getName());
            } else {
                sprintf(buffer, g_generalText->GetText(GENERAL_TEXT_CASTER_OUT_OF_SPELL_POINTS_MANY_FORMAT),
                        currentArmy->getName());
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

        switch (currentArmy->m_creatureType) {
        case CREATURE_OGRE_MAGE: {
            if (getSpellWorkChance(SPELL_BLOODLUST,
                                      targetArmy->m_creatureType, NULL, NULL) > 0.0f) {
                break;
            }
            sprintf(buffer, g_generalText->GetText(GENERAL_TEXT_SPELL_IMMUNITY_FORMAT), targetArmy->getName(2),
                    akSpellTraits[SPELL_BLOODLUST].m_name);
            return true;
        }

        case CREATURE_PIT_LORD: {
            if (!(targetArmy->is(creatureAlive))) {
                sprintf(buffer, g_generalText->GetText(GENERAL_TEXT_SUMMON_DEMONS_LIVING_CORPSES_ONLY_FORMAT),
                        getArmyName(CREATURE_DEMON, 2));
                return true;
            }
            if (currentArmy->getResurrectionSize(targetArmy) > 0) {
                break;
            }
            if (targetArmy->m_numTroops == 1) {
                sprintf(buffer, g_generalText->GetText(GENERAL_TEXT_SUMMON_DEMONS_INSUFFICIENT_CORPSE_ONE_FORMAT), targetArmy->getName(),
                        getArmyName(CREATURE_DEMON, 2));
            } else {
                sprintf(buffer, g_generalText->GetText(GENERAL_TEXT_SUMMON_DEMONS_INSUFFICIENT_CORPSES_MANY_FORMAT), targetArmy->getName(),
                        getArmyName(CREATURE_DEMON, 2));
            }
            return true;
        }

        case CREATURE_ARCHANGEL: {
            if (targetArmy->m_origNumTroops <= targetArmy->m_numTroops) {
                break;
            }
            if (!(targetArmy->is(creatureAlive))) {
                strcpy(buffer, g_generalText->GetText(GENERAL_TEXT_RESURRECTION_LIVING_ONLY));
                return true;
            }
            if (currentArmy->getResurrectionSize(targetArmy) > 0) {
                break;
            }
            if (currentArmy->m_numTroops == 1) {
                sprintf(buffer, g_generalText->GetText(GENERAL_TEXT_RESURRECTION_INSUFFICIENT_POWER_ONE_FORMAT), currentArmy->getName(),
                        targetArmy->getName());
            } else {
                sprintf(buffer, g_generalText->GetText(GENERAL_TEXT_RESURRECTION_INSUFFICIENT_POWER_MANY_FORMAT), currentArmy->getName(),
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
    if (!m_combatShowIt
            || isQuickCombat())
        return;

    army* currentArmy = getCurrentArmy();
    army* targetArmy = NULL;
    // TCombatWindow's native bool parameter receives this flag directly.
    bool priority = false;
    if (currentArmy->groupToAttack >= 0 && currentArmy->indexToAttack >= 0)
        targetArmy = &Armies[currentArmy->groupToAttack][currentArmy->indexToAttack];

    long distance;
    switch (command) {
    case SELECT_NULL:
        if (currentArmy->is(creatureShootingArmy) && currentArmy->m_monInfo.numShots == 0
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
        distance = getDistance(currentArmy->m_gridIndex, lastMoveToIndex);
        if (gConfig.m_combatArmyInfoLevel) {
            sprintf(gText, g_generalText->GetText(GENERAL_TEXT_COMBAT_ATTACK_DAMAGE_FORMAT), targetArmy->getName(),
                    getEstimatedDamage(currentArmy, targetArmy, false,
                                         distance).c_str());
        } else {
            sprintf(gText, g_generalText->GetText(GENERAL_TEXT_COMBAT_ATTACK_FORMAT), targetArmy->getName());
        }
        priority = true;
        break;

    case SELECT_SPECIAL_ATTACK:
    case SELECT_SPECIAL_ATTACK_BROKEN: {
        distance = getDistance(currentArmy->m_gridIndex,
                                targetArmy->m_gridIndex);
        long targetHits = targetArmy->getTotalHitPoints(false);
        long currentHits = currentArmy->getTotalHitPoints(false);
        long expectedDamage = aiGetAttackDamage(*(currentArmy), currentHits, *(targetArmy), true, distance);
        if (!gConfig.m_combatArmyInfoLevel) {
            sprintf(gText, g_generalText->GetText(GENERAL_TEXT_COMBAT_ATTACK_FORMAT), targetArmy->getName());
        } else if (currentArmy->m_monInfo.numShots == 1) {
            sprintf(gText, g_generalText->GetText(GENERAL_TEXT_COMBAT_SHOOT_LAST_SHOT_FORMAT), targetArmy->getName(),
                    getEstimatedDamage(currentArmy, targetArmy, true,
                                         distance).c_str());
        } else {
            sprintf(gText, g_generalText->GetText(GENERAL_TEXT_COMBAT_SHOOT_CURSOR_FORMAT), targetArmy->getName(),
                    currentArmy->m_monInfo.numShots,
                    getEstimatedDamage(currentArmy, targetArmy, true,
                                         distance).c_str());
        }
        priority = true;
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
            if (currentArmy->indexToAttack == s_wallTargets[wall].m_targetHex) {
                sprintf(gText, g_generalText->GetText(GENERAL_TEXT_COMBAT_ATTACK_FORMAT),
                        s_wallTraits[m_defendingTown->m_type]
                                    [s_wallTargets[wall].m_wall].m_name);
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
                    [cell[lastCellIndex].m_armySlot].getName());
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
            priority = true;
    }
    m_combatWindow->combatMessage(gText, false, priority);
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
    memset(m_creatureEffect, 0, sizeof m_creatureEffect);
    m_heroEffect[0] = 0;
    m_heroEffect[1] = 0;
    m_flagEffect[0] = 0;
    m_flagEffect[1] = 0;
    memset(m_archerEffect, 0, sizeof m_archerEffect);
    Extent = heroWindowManager::s_nullLimits;
}

VA(0x00493780, 0x44)
DC_ADDRESS(0x083e58, 0x34)
MAC_ADDRESS(0x0a4ef0, 0x7c)  // MAC_ABSTRACTION_FROM(tokens1:a5bce575ad68,100.0000): restore DC 0x83e80's coordinate update overload; Mac expands the same bounds, but the wrapper changes width/height instruction scheduling.
void combatManager::updateCombatArea()
{
    if (!isQuickCombat()
            && m_combatShowIt) {
        gpWindowManager->updateScreen(
            combatManager::s_combatAreaLimits.m_minX,
            combatManager::s_combatAreaLimits.m_minY,
            combatManager::s_combatAreaLimits.width(),
            combatManager::s_combatAreaLimits.height());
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
    if (thisArmy->m_creatureType == CREATURE_ARROW_TOWER)
        return;
    // DC 0x842c8 tests gConfig+0x6c, the shade preference.
    if (!gConfig.m_combatShadeLevel && !m_creaturePlacement)
        return;

    thisArmy->getAttackMask(thisArmy->m_gridIndex, 2, -1);
    memset(m_curDrawGridShade, 0, sizeof(m_curDrawGridShade));

    int side = thisArmy->getControllingSide();
    gpSearchArray->seedCombatPosition(thisArmy, side, thisArmy->getSpeed(),
                                      m_creaturePlacement, -1);

    for (int i = 0; i < COMBAT_GRID_CELLS; i++) {
        if (i == thisArmy->m_gridIndex) {
            m_curDrawGridShade[i] = 1;
        } else if (thisArmy->is(creatureDoubleWide)
                   && i == thisArmy->m_gridIndex
                       + thisArmy->offsetToFront(-1)) {
            m_curDrawGridShade[i] = 1;
        } else if (cell[i].m_validMove || cell[i].m_frontMove) {
            if (cell[i].hasArmy()) {
                if (cell[i].getArmy()->getOwningSide()
                        != thisArmy->getControllingSide())
                    m_curDrawGridShade[i] = 1;
            } else
                m_curDrawGridShade[i] = 3;
        }
    }
}

VA(0x00493930, 0x3c0)
DC_ADDRESS(0x084420, 0x3bc)
MAC_ADDRESS(0x0a5134, 0x4b8)
int combatManager::updateGrid(int postGridIsClean, int setupGrid)
{
    if (isQuickCombat())
        return 0;

    army* currentArmy = getCurrentArmy();
    if (setupGrid) {
        if (isComputerAction()
                || !IsLocalHuman[currentArmy->getControllingSide()])
            memset(m_curDrawGridShade, 0, sizeof(m_curDrawGridShade));
        else
            setupGridForArmy(currentArmy);
    }

    if (postGridIsClean)
        g_combatGridPosted = 0;

    if (!gConfig.m_combatShadeLevel && !m_creaturePlacement
            && !gConfig.m_showCombatGrid && !DebugShowBlockedHexes)
        return 0;

    unsigned char update = 0;

    if (DebugShowBlockedHexes) {
        for (int i = 0; i < COMBAT_GRID_CELLS; i++) {
            if (cell[i].m_attributes & hexcell::IS_BLOCKED) {
                CombatCellShaded->Draw(
                    0, 0, 45, 52, SaveScreenPostGrid,
                    cell[i].m_hexUlx, cell[i].m_hexUly, true);
                update = 1;
            }
        }
    }

    if (gConfig.m_combatShadeLevel || m_creaturePlacement) {
        unsigned char newGrid = 0;
        unsigned char oldGrid = 0;
        unsigned char changed = 0;
        int i;
        for (i = 0; i < COMBAT_GRID_CELLS; i++) {
            if (m_lastDrawGridShade[i] != m_curDrawGridShade[i]) {
                changed = 1;
                break;
            }
        }

        for (i = 0; i < COMBAT_GRID_CELLS; i++) {
            if (m_curDrawGridShade[i]) {
                newGrid = 1;
                break;
            }
        }

        for (i = 0; i < COMBAT_GRID_CELLS; i++) {
            if (m_lastDrawGridShade[i]) {
                oldGrid = 1;
                break;
            }
        }

        if (!postGridIsClean) {
            if (!changed)
                return 0;

            if (oldGrid) {
                SLimitData updateLimits =
                    heroWindowManager::s_nullLimits;
                for (i = 0; i < COMBAT_GRID_CELLS; i++) {
                    if (m_lastDrawGridShade[i] != m_curDrawGridShade[i]
                            || m_curDrawGridShade[i]) {
                        updateLimits.include(cell[i].limits());
                    }
                }

                updateLimits.clip(combatManager::s_gridAreaLimits);

                SaveScreenPreGrid->Draw(
                    updateLimits.m_minX - 58,
                    updateLimits.m_minY - 86,
                    updateLimits.width(), updateLimits.height(),
                    SaveScreenPostGrid, updateLimits.m_minX, updateLimits.m_minY,
                    false);
                update = 1;
            }
        }

        if (newGrid) {
            for (i = 0; i < COMBAT_GRID_CELLS; i++) {
                if (m_curDrawGridShade[i]) {
                    SaveScreenPostGrid->Darken(
                        cell[i].m_hexUlx, cell[i].m_hexUly, 45, 52,
                        CombatCellShaded, 0, 0);
                    update = 1;
                }
            }
        }
    }

    if (gConfig.m_showCombatGrid
            && (!g_combatGridPosted || update)) {
        for (int i = 0; i < COMBAT_GRID_CELLS; i++) {
            if (!inInvisibleColumn(i)) {
                CombatCellGrid->Draw(
                    0, 0, CombatCellGrid->GetWidth(),
                    CombatCellGrid->GetHeight(), SaveScreenPostGrid,
                    cell[i].m_hexUlx, cell[i].m_hexUly, true);
            }
        }
        update = 1;
        g_combatGridPosted = 1;
    }

    memcpy(m_lastDrawGridShade, m_curDrawGridShade, sizeof(m_lastDrawGridShade));
    return update;
}

VA(0x00493cf0, 0x1ab)
DC_ADDRESS(0x0847dc, 0x1e8)
MAC_ADDRESS(0x0a55ec, 0x230)
void combatManager::drawBackground()
{
    if (isQuickCombat())
        return;
    if (m_backgroundDrawn)
        return;

    ResourceManager::GetBackdrop(m_backgroundName, SaveScreenPostGrid);

    int index = m_largeObstacleId;
    if (index >= 0) {
        const SElevationOverlay* overlay = &sElevationOverlay[index];
        Bitmap816* bitmap = ResourceManager::GetBitmap816(
            overlay->m_fileName);
        bitmap->Draw(0, 0, bitmap->GetWidth(), bitmap->GetHeight(), SaveScreenPostGrid,
                     overlay->m_x, overlay->m_y, true);
        ResourceManager::Dispose(bitmap);
    }

    if (fortificationLevel > eFortificationNone && m_moatOn) {
        TWallTraits* traits =
            &s_wallTraits[m_defendingTown->m_type][WALL_TRAITS_ROW_MOAT];
        Bitmap816* bitmap = wallImages[WALL_TRAITS_ROW_MOAT][0];
        if (bitmap) {
            bitmap->Draw(
                0, 0, bitmap->GetWidth(), bitmap->GetHeight(), SaveScreenPostGrid,
                traits->m_x, traits->m_y, true);
        }

        traits = &s_wallTraits[m_defendingTown->m_type]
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
                     gpWindowManager->m_screenBitmap, 0, 0, false);
    m_backgroundDrawn = 1;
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

    if (m_battleOver)
        return;
    if (isQuickCombat())
        return;
    if (!gConfig.m_showCombatMouseHex)
        return;
    if (newMouseGridIndex == lastMouseGridIndex && !forceUpdate)
        return;

    int i;
    int copyHeight;
    for (i = 0; i < oldHexes.size(); ++i) {
        hexcell& tcell = cell[oldHexes[i]];
        copyHeight = 52;
        if (tcell.m_hexUly > 504)
            copyHeight = 556 - tcell.m_hexUly;

        combatMouseBackground->Draw(
            tcell.m_backgroundOffset * 45, 0, 45, copyHeight,
            SaveScreenPostGrid, tcell.m_hexUlx, tcell.m_hexUly, false);
        tcell.m_backgroundOffset = -1;
    }

    unsigned char offsetUsed[19];
    memset(offsetUsed, 0, sizeof(offsetUsed));
    int offset = 0;
    for (i = 0; i < hexes.size(); ++i) {
        hexcell& tcell = cell[hexes[i]];
        // Original bug: offsetUsed[offset] is read before the bound test.
        while (offsetUsed[offset] && offset < 19)
            ++offset;

        tcell.m_backgroundOffset = offset;
        offsetUsed[offset] = 1;
        copyHeight = 52;
        if (tcell.m_hexUly > 504)
            copyHeight = 556 - tcell.m_hexUly;

        SaveScreenPostGrid->Draw(
            tcell.m_hexUlx, tcell.m_hexUly, 45, copyHeight,
            combatMouseBackground, offset * 45, 0, false);
    }

    for (i = 0; i < hexes.size(); ++i) {
        hexcell& tcell = cell[hexes[i]];
        SaveScreenPostGrid->Darken(tcell.m_hexUlx, tcell.m_hexUly, 45, 52,
                           CombatCellShaded, 0, 0);
    }

    SLimitData saveExtent = Extent;
    int saveLimitToExtent = LimitToExtent;
    Extent = heroWindowManager::s_nullLimits;
    LimitToExtent = 1;

    for (i = 0; i < oldHexes.size(); ++i) {
        const hexcell& tcell = cell[oldHexes[i]];
        Extent.include(SLimitData(tcell.m_hexUlx, tcell.m_hexUly,
                                  tcell.m_hexUlx + 44,
                                  tcell.m_hexUly + 51));
    }
    for (i = 0; i < hexes.size(); ++i) {
        const hexcell& tcell = cell[hexes[i]];
        Extent.include(SLimitData(tcell.m_hexUlx, tcell.m_hexUly,
                                  tcell.m_hexUlx + 44,
                                  tcell.m_hexUly + 51));
    }

    Extent.clip(combatManager::s_combatAreaLimits);
    SaveScreenPostGrid->Draw(
        Extent.m_minX, Extent.m_minY,
        Extent.width(), Extent.height(),
        gpWindowManager->m_screenBitmap,
        Extent.m_minX, Extent.m_minY, false);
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
void combatManager::updateMouseGrid(int newMouseGridIndex,
                                    int allowDuringAction)
{
    if (gbProcessingCombatAction && !allowDuringAction)
        return;

    std::vector<long> hexes;
    if (validHex(newMouseGridIndex)
            && !inInvisibleColumn(newMouseGridIndex)) {
        hexes.push_back(newMouseGridIndex);
    } else {
        newMouseGridIndex = -1;
    }

    updateMouseGrid(newMouseGridIndex, hexes, 0);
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
                              bool limitCreatureEffect,
                              bool limitDraw, int delay,
                              bool refreshBackground,
                              bool doDelayTil)
{
    if (m_battleOver)
        return;
    if (isQuickCombat())
        return;
    if (!m_combatShowIt)
        return;

    SLimitData tempLimits;

    if (limitCreatureEffect) {
        computeMaxExtent();
        LimitToExtent = 1;
    }

    if (g_chatMan.chatChanged()) {
        limitCreatureEffect = limitDraw = LimitToExtent = 0;
        if (m_backgroundDrawn) {
            SaveScreenPostGrid->Draw(
                m_combatWindow->m_chatWidget->x,
                m_combatWindow->m_chatWidget->y,
                m_combatWindow->m_chatWidget->width,
                m_combatWindow->m_chatWidget->height,
                gpWindowManager->m_screenBitmap,
                m_combatWindow->m_chatWidget->x,
                m_combatWindow->m_chatWidget->y, false);
        } else {
            drawBackground();
        }
    } else if (refreshBackground) {
        if (m_backgroundDrawn) {
            if (limitCreatureEffect || limitDraw || LimitToExtent) {
                SaveScreenPostGrid->Draw(
                    Extent.m_minX, Extent.m_minY,
                    Extent.width(), Extent.height(),
                    gpWindowManager->m_screenBitmap,
                    Extent.m_minX, Extent.m_minY, false);
            } else {
                SaveScreenPostGrid->Draw(0, 0, 800, 556,
                                 gpWindowManager->m_screenBitmap,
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
            if (tcell.m_attributes & hexcell::IS_OBSTACLE_ORIGIN) {
                TObstacle& obstacle = getObstacle(tcell.m_obstacleIndex);
                if (obstacle.m_shape->m_underlay) {
                    if (obstacle.m_isVisible
                            || (obstacle.m_owner == m_currentSide
                                && IsLocalHuman[m_currentSide])
                            || (obstacle.m_owner != m_currentSide
                                && !IsLocalHuman[m_currentSide])
                            || DebugShowHiddenObjects) {
                        drawObstacle(tcell);
                    }
                }
            }
        }
    }

    if (fortificationLevel > eFortificationNone) {
        const TWallTraits& traits =
            s_wallTraits[m_defendingTown->m_type][eWallSectionBackWall];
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
                && row == COMBAT_GATE_ROW
                && m_drawbridgeState != DRAWBRIDGE_UP) {
            const TWallTraits& traits =
                s_wallTraits[m_defendingTown->m_type][eWallSectionDoor];
            drawObject(wallImages[eWallSectionDoor][m_drawbridgeState],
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

        for (int priority = 0; priority <= COMBAT_DRAW_PRIORITY_SINGLE_PASS;
                priority++) {
            for (column = xStart; column != xStop;
                    column += xChange) {
                const int hexIndex = getHexIndex(column, row);

                if (fortificationLevel > eFortificationNone
                        && priority == COMBAT_DRAW_PRIORITY_WALL) {
                    drawWallAt(hexIndex, xChange);
                } else if (priority == COMBAT_DRAW_PRIORITY_CORPSE) {
                    drawDeadOccupants(hexIndex);
                } else if (priority == COMBAT_DRAW_PRIORITY_OBSTACLE) {
                    drawObstacleAt(hexIndex);
                }

                if (cell[hexIndex].hasArmy())
                    drawOccupant(hexIndex, priority, 0);
            }
        }

        if (fortificationLevel > eFortificationNone
                && row == COMBAT_GATE_ROW
                && m_drawbridgeState == DRAWBRIDGE_DOWN
                && wallImages[eWallSectionDoorRope][1]) {
            const TWallTraits& traits =
                s_wallTraits[m_defendingTown->m_type][eWallSectionDoorRope];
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

    m_combatWindow->drawChatText(0);
    if (gConfig.m_combatArmyInfoLevel)
        drawCreatureAndHeroSubwindows();

    if (doDelayTil) {
        GameTime::delayTil(glTimers[0]);
        glTimers[0] = GameTime::nextFrameTime(
            glTimers[0],
            static_cast<long>(
                delay
                * combatManager::s_combatSpeedMod[gConfig.m_combatSpeed]));
    }

    if (update) {
        if (!limitCreatureEffect && !limitDraw) {
            updateCombatArea();
            return;
        }

        Extent.clip(combatManager::s_combatAreaLimits);
        updateCombatArea(Extent);
    }

    if (limitCreatureEffect || limitDraw)
        LimitToExtent = 0;
}

// Dreamcast drawing.cpp:1399; inlined in DrawFrame.
DC_ADDRESS(0x0853f4, 0x84)
MAC_ADDRESS(0x0a66c4, 0xb4)
void combatManager::drawObstacleAt(int hexIndex)
{
    hexcell& tcell = cell[hexIndex];
    if (tcell.m_attributes & hexcell::IS_OBSTACLE_ORIGIN) {
        TObstacle& obstacle = getObstacle(tcell.m_obstacleIndex);
        if (!obstacle.m_shape->m_underlay) {
            if (obstacle.m_isVisible
                    || (obstacle.m_owner == m_currentSide
                        && IsLocalHuman[m_currentSide])
                    || (obstacle.m_owner != m_currentSide
                        && !IsLocalHuman[m_currentSide])
                    || DebugShowHiddenObjects)
                drawObstacle(tcell);
        }
    }
}

VA(0x00494c20, 0x31c)
DC_ADDRESS(0x085478, 0x35a)
MAC_ADDRESS(0x0a6778, 0x36c)
void combatManager::drawWallAt(int hexIndex, int dx)
{
    const TWallTraits* const wtTable = s_wallTraits[m_defendingTown->m_type];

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
            if (hexIndex
                    == wallHex + dx * COMBAT_GRID_ROW_STRIDE
                        - rowIsOdd(gridY(wallHex))
                    || (hexIndex == wallHex && !gridY(wallHex))) {
                const int sw = cell[wallHex].m_hexUlx - traits.m_x;
                if (sw > 0)
                    drawWall(image, 0, 0, sw, image->GetHeight(),
                             traits.m_x, traits.m_y);
            } else if (hexIndex
                    == wallHex - dx * COMBAT_GRID_ROW_STRIDE
                        - rowIsOdd(gridY(wallHex)) + 1) {
                const hexcell& c = cell[wallHex];
                const int sw = image->GetWidth() - c.m_hexUlx + traits.m_x
                               - COMBAT_WALL_HEX_WIDTH;
                if (sw > 0) {
                    const int sx = c.m_hexUlx - traits.m_x
                                   + COMBAT_WALL_HEX_WIDTH;
                    drawWall(image, sx, 0, sw, image->GetHeight(),
                             c.m_hexUlx + COMBAT_WALL_HEX_WIDTH, traits.m_y);
                }
            }

            if (hexIndex == wallHex) {
                int width = COMBAT_WALL_HEX_WIDTH;
                const hexcell& c = cell[wallHex];
                int sourceX = c.m_hexUlx - traits.m_x;
                int destX = c.m_hexUlx;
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
            if (hexIndex != wallHex)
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
                        if (archer->m_type == CREATURE_MEDUSA)
                            drawX -= 5;
                    } else {
                        drawX = archer->m_x - COMBAT_ARCHER_X_BIAS;
                        if (akCreatureTypeTraits[archer->m_type].attributes
                                & COMBAT_ARCHER_DOUBLE_WIDE_ATTRIBUTE)
                            drawX -= COMBAT_WALL_HEX_WIDTH;
                        if (archer->m_type == CREATURE_MEDUSA)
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
    for (int body = 0; body < tcell.m_bodiesInHex; body++) {
        army* dead = tcell.getDeadArmy(body);
        if (tcell.m_deadPartOfDouble[body] != dead->m_facing)
            dead->drawToBuffer(tcell.m_refX, tcell.m_refY, 0);
    }
}

VA(0x00494f40, 0x147)
DC_ADDRESS(0x085844, 0x134)
MAC_ADDRESS(0x0a6b68, 0x194)
void combatManager::drawOccupant(int index, int drawPriority,
                                 int numBoxOnly)
{
    if (!validHex(index))
        return;

    const hexcell& hex = cell[index];
    int row = gridY(index);
    army* occupant = hex.getArmy();
    if (drawPriority != COMBAT_DRAW_PRIORITY_ANY
            && drawPriority != occupant->m_drawPriority)
        return;
    if (occupant->m_letsPretendImNotHere)
        return;
    if (hex.m_partOfDouble == occupant->m_facing)
        return;

    occupant->drawToBuffer(hex.m_refX, hex.m_refY, numBoxOnly);
    if (!m_moatOn)
        return;
    if (row == COMBAT_GATE_ROW && m_drawbridgeState != DRAWBRIDGE_UP)
        return;
    if (drawPriority == COMBAT_DRAW_PRIORITY_SINGLE_PASS)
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

    occupant->drawToBuffer(hex.m_refX, hex.m_refY, 1);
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
    Bitmap16Bit* screen = gpWindowManager->m_screenBitmap;
    sprite->DrawCreature(
        sequence, frame, 0, 0, sprite->GetWidth(), 232, screen,
        x, y, isFlipped, g_systemPalette->Palette[paletteIndex]);
    return 1;
}

VA(0x004951b0, 0xfd)
DC_ADDRESS(0x085a48, 0x108)
MAC_ADDRESS(0x0a6eb8, 0x19c)
int combatManager::drawCreature(const CSprite* sprite, int sequence, int frame,
                                int x, int y, SLimitData* limits, int id,
                                bool isFlipped, int color)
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

    Bitmap16Bit* screen = gpWindowManager->m_screenBitmap;
    sprite->DrawCreature(
        sequence, frame, 0, 0, sprite->GetWidth(), sprite->GetHeight(), screen,
        x, y, isFlipped, color);
    return 1;
}

// Original: combatManager::DrawCreatureAlpha; drawing.cpp:1738
DC_ADDRESS(0x085b50, 0xda)
int combatManager::drawCreatureAlpha(const CSprite* sprite, int sequence,
    int frame, int x, int y, SLimitData* limits, bool isFlipped, int color)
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
    sprite->DrawCreatureAlpha(sequence, frame, 0, 0,
        sprite->GetWidth(), sprite->GetHeight(), gpWindowManager->m_screenBitmap,
        x, y, isFlipped, static_cast<unsigned short>(color));
    return 1;
}

VA(0x004952b0, 0xfb)
DC_ADDRESS(0x085c2c, 0xd2)
MAC_ADDRESS(0x0a7054, 0x198)
int combatManager::drawCombatHero(const CSprite* sprite, int sequence,
                                  int frame, int x, int y,
                                  SLimitData* limits,
                                  bool isFlipped)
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

    Bitmap16Bit* screen = gpWindowManager->m_screenBitmap;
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
    limits.clip(combatManager::s_combatAreaLimits);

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

    Bitmap16Bit* screen = gpWindowManager->m_screenBitmap;
    sprite->DrawSpellEffect(
        0, frame, 0, 0, sprite->GetWidth(), limits.m_maxY - y + 1,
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

    limits.clip(combatManager::s_combatAreaLimits);

    if (SaveBiggestExtent) {
        Extent.include(limits);
    }

    if (ComputeExtentOnly)
        return 0;

    if (LimitToExtent) {
        if (!limits.intersects(Extent))
            return 0;
    }

    Bitmap16Bit* screen = gpWindowManager->m_screenBitmap;
    sprite->Draw(
        0, frame, 0, 0, sprite->GetWidth(), limits.m_maxY - y + 1,
        screen, x, y, isFlipped, true);
    return 1;
}

VA(0x00495650, 0xD9)
DC_ADDRESS(0x085f1c, 0x54)
MAC_ADDRESS(0x0a75d8, 0x14c)
int combatManager::drawCreatureAndHeroSubwindows()
{
    if (m_combatWindow->m_heroSubWindows[0]->isShown())
        m_combatWindow->m_heroSubWindows[0]->draw(
            0, WINDOW_ALL_WIDGETS_LOW, WINDOW_ALL_WIDGETS_HIGH);
    if (m_combatWindow->m_heroSubWindows[1]->isShown())
        m_combatWindow->m_heroSubWindows[1]->draw(
            0, WINDOW_ALL_WIDGETS_LOW, WINDOW_ALL_WIDGETS_HIGH);
    // Complete adds four creature-panel tests (Mac checks the shown byte
    // for all six panels); the creature accessor is our name.
    if (m_combatWindow->m_creatureSubWindows[0]->isShown())
        m_combatWindow->m_creatureSubWindows[0]->draw(
            0, WINDOW_ALL_WIDGETS_LOW, WINDOW_ALL_WIDGETS_HIGH);
    if (m_combatWindow->m_creatureSubWindows[1]->isShown())
        m_combatWindow->m_creatureSubWindows[1]->draw(
            0, WINDOW_ALL_WIDGETS_LOW, WINDOW_ALL_WIDGETS_HIGH);
    if (m_combatWindow->m_creatureSubWindows[2]->isShown())
        m_combatWindow->m_creatureSubWindows[2]->draw(
            0, WINDOW_ALL_WIDGETS_LOW, WINDOW_ALL_WIDGETS_HIGH);
    if (m_combatWindow->m_creatureSubWindows[3]->isShown())
        m_combatWindow->m_creatureSubWindows[3]->draw(
            0, WINDOW_ALL_WIDGETS_LOW, WINDOW_ALL_WIDGETS_HIGH);
    return 1;
}

VA(0x00495730, 0x73)
DC_ADDRESS(0x085f70, 0x64)
MAC_ADDRESS(0x0a7724, 0x9c)
int combatManager::drawObstacle(const hexcell& c)
{
    TObstacle& obstacle = getObstacle(c.m_obstacleIndex);
    int yOffset = 42 * (obstacle.m_shape->m_minRow - 1);
    return drawSpriteObject(
        obstacle.m_sprite,
        ObstacleAnimationFrame % obstacle.m_sprite->GetNumFrames(0),
        c.m_hexUlx, c.m_hexUly - yOffset, false);
}

VA(0x004957b0, 0x125)
DC_ADDRESS(0x085fd4, 0xc2)
MAC_ADDRESS(0x0a77c0, 0x1bc)
int combatManager::drawWall(const Bitmap816* image, int x, int y,
                            int width, int height, int dx, int dy)
{
    SLimitData limits(dx, dy, dx + width - 1, dy + height - 1);

    limits.clip(combatManager::s_combatAreaLimits);

    if (SaveBiggestExtent) {
        Extent.include(limits);
    }

    if (ComputeExtentOnly)
        return 0;

    if (LimitToExtent) {
        if (!limits.intersects(Extent))
            return 0;
    }

    image->Draw(x, y, width, limits.m_maxY - dy + 1,
                gpWindowManager->m_screenBitmap, dx, dy, true);
    return 1;
}

VA(0x004958e0, 0x129)
DC_ADDRESS(0x086098, 0x134)
MAC_ADDRESS(0x0a797c, 0x1b0)
int combatManager::drawObject(const Bitmap816* image, int x, int y)
{
    SLimitData limits(x, y,
                      x + image->GetWidth() - 1,
                      y + image->GetHeight() - 1);

    limits.clip(combatManager::s_combatAreaLimits);

    if (SaveBiggestExtent) {
        Extent.include(limits);
    }

    if (ComputeExtentOnly)
        return 0;

    if (LimitToExtent) {
        if (!limits.intersects(Extent))
            return 0;
    }

    image->Draw(0, 0, image->GetWidth(), limits.m_maxY - y + 1,
                gpWindowManager->m_screenBitmap, x, y, true);
    return 1;
}

VA(0x00495a10, 0x1d7)
DC_ADDRESS(0x0861cc, 0x1b2)
MAC_ADDRESS(0x0a7b2c, 0x28c)
int combatManager::drawMoatOverlay(int index)
{
    const hexcell& tcell = cell[index];
    const TWallTraits& traits =
        s_wallTraits[m_defendingTown->m_type][WALL_TRAITS_ROW_MOAT];
    SLimitData moatExtent(tcell.m_hexUlx, tcell.m_hexUly + 36,
                           tcell.m_hexUlx + 43, tcell.m_hexUly + 41);
    moatExtent.clip(combatManager::s_combatAreaLimits);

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
    if (traits.m_x < moatExtent.m_minX)
        sourceX = moatExtent.m_minX - traits.m_x;
    else {
        sourceX = 0;
        moatExtent.m_minX = traits.m_x;
    }
    int sourceY;
    if (traits.m_y < moatExtent.m_minY)
        sourceY = moatExtent.m_minY - traits.m_y;
    else {
        sourceY = 0;
        moatExtent.m_minY = traits.m_y;
    }

    image->Draw(sourceX, sourceY,
                moatExtent.width(), moatExtent.height(),
                gpWindowManager->m_screenBitmap,
                moatExtent.m_minX, moatExtent.m_minY, true);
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
            if (m_creatureEffect[side][slot]) {
                SaveBiggestExtent = true;
                ComputeExtentOnly = 1;
                Armies[side][slot].drawToBuffer(
                    cell[Armies[side][slot].m_gridIndex].m_refX,
                    cell[Armies[side][slot].m_gridIndex].m_refY, 0);
                ComputeExtentOnly = 0;
                SaveBiggestExtent = false;
            }
        }
    }

    for (side = 0; side < 2; side++) {
        if (m_heroEffect[side] || m_flagEffect[side]) {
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
                    cell[obstacle->m_hex].m_hexUlx,
                    cell[obstacle->m_hex].m_hexUly - yOffset,
                    NULL, 0, true);
            }
        }
    }

    for (int archerIndex = 0; archerIndex < kNumArchers; archerIndex++) {
        if (m_archerEffect[archerIndex] && Archers[archerIndex].m_sprite) {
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
                if (archer.m_type == CREATURE_MEDUSA)
                    drawX -= 5;
            } else {
                drawX = archer.m_x - COMBAT_ARCHER_X_BIAS;
                if (akCreatureTypeTraits[archer.m_type].attributes
                        & COMBAT_ARCHER_DOUBLE_WIDE_ATTRIBUTE)
                    drawX -= COMBAT_WALL_HEX_WIDTH;
                if (archer.m_type == CREATURE_MEDUSA)
                    drawX += 5;
            }
            drawArcher(archer.m_sprite, archer.m_sequence, archer.m_frame,
                       drawX, archer.m_y - COMBAT_ARCHER_Y_BIAS, NULL,
                       !archer.m_facing, 0);
            ComputeExtentOnly = 0;
            SaveBiggestExtent = false;
        }
    }

    Extent.clip(combatManager::s_combatAreaLimits);
}

VA(0x00495f50, 0x17c)
DC_ADDRESS(0x0866ac, 0x10e)
MAC_ADDRESS(0x0a81c0, 0x1e8)
void combatManager::computeExtent(const CSprite* sprite, int sequence,
                                  int frame, int x, int y,
                                  SLimitData* limits, int isFlipped,
                                  bool saveBiggestExtent)
{
    SLimitData dummy;
    if (!limits)
        limits = &dummy;

    if (isFlipped) {
        limits->m_minX = x + sprite->GetWidth()
            - sprite->GetCroppedX(sequence, frame)
            - sprite->GetCroppedWidth(sequence, frame);
        limits->m_maxX = x + sprite->GetWidth()
            - sprite->GetCroppedX(sequence, frame) - 1;
    } else {
        limits->m_minX = x + sprite->GetCroppedX(sequence, frame);
        limits->m_maxX = x + sprite->GetCroppedX(sequence, frame)
            + sprite->GetCroppedWidth(sequence, frame) - 1;
    }
    limits->m_minY = y + sprite->GetCroppedY(sequence, frame);
    limits->m_maxY = y + sprite->GetCroppedY(sequence, frame)
        + sprite->GetCroppedHeight(sequence, frame) - 1;

    limits->clip(combatManager::s_combatAreaLimits);
    if (saveBiggestExtent)
        Extent.include(*limits);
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
            m_flagEffect[side] = 1;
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
        highlighterGroup = cell[highlighterIndex].m_armySide;
        highlighterSlot = cell[highlighterIndex].m_armySlot;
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
                    && stack->m_creatureType != CREATURE_ARROW_TOWER
                    && (stack->m_currFrameType == cs_fidget
                        || (stack->m_currFrameType == cs_wait
                            && stack->m_stdIcon->GetNumFrames(cs_fidget) > 0
                            && GameTime::elapsedSince(stack->m_lastFidgetTime)
                                > stack->m_monFrameInfo.m_fidgetFrequency))) {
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
            m_heroEffect[side] = 1;
        } else if (cmbtHeroFrameType[side] == COMBAT_HERO_FRAME_IDLE
                   && !DohPlayedThisRound[side] && PlayDoh[side]) {
            int player = m_playerIds[m_currentSide];
            if (player != -1 && gpGame->isLocalHuman(player)) {
                PlayYeah[side] = 0;
                PlayDoh[side] = 0;
                DohPlayedThisRound[side] = 1;
                if (cmbtHero[side]->GetNumFrames(
                        COMBAT_HERO_FRAME_EVENT_2) > 0) {
                    nextCmbtHeroFrameType[side] =
                        COMBAT_HERO_FRAME_EVENT_2;
                    m_heroEffect[side] = 1;
                }
            } else {
                PlayYeah[side] = 0;
                PlayDoh[side] = 0;
            }
        } else if (cmbtHeroFrameType[side] == COMBAT_HERO_FRAME_IDLE
                   && !YeahPlayedThisRound[side] && PlayYeah[side]) {
            int player = m_playerIds[m_currentSide];
            if (player != -1 && gpGame->isLocalHuman(player)) {
                PlayYeah[side] = 0;
                PlayDoh[side] = 0;
                YeahPlayedThisRound[side] = 1;
                if (cmbtHero[side]->GetNumFrames(
                        COMBAT_HERO_FRAME_EVENT_3) > 0) {
                    m_heroEffect[side] = 1;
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
            m_heroEffect[side] = 1;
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
                if (stack->m_currFrameType == cs_wait) {
                    stack->m_currFrameType = cs_fidget;
                    stack->m_currFrameIndex = 0;
                    continue;
                }

                if (stack->m_monFrameInfo.m_fidgetFrequency
                        && safeRandom(0, 100) >= 8)
                    stack->m_currFrameIndex++;
                if (stack->m_currFrameIndex
                        >= stack->m_stdIcon->GetNumFrames(cs_fidget)) {
                    stack->m_currFrameType = cs_wait;
                    stack->m_currFrameIndex = 0;
                    stack->m_lastFidgetTime = GameTime::get();
                    if (stack->m_monFrameInfo.m_fidgetFrequency > 0) {
                        stack->m_lastFidgetTime = static_cast<unsigned long>(
                            stack->m_lastFidgetTime
                            + (safeRandom(
                                   0, stack->m_monFrameInfo.m_fidgetFrequency) * 0.5
                               - stack->m_monFrameInfo.m_fidgetFrequency * 0.25));
                    }
                }
            }
        }
    }

    for (side = 0; side < 2; side++) {
        if (!m_heroEffect[side])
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
void combatManager::spellEffect(int effect, army* targetArmy, int delay,
                                bool doWince)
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

    if (targetArmy->m_currFrameType == cs_wince)
        doWince = false;

    if (loadSpellEffect(effect))
        targetArmy->m_showPowEffect = 1;

    int frame = 0;
    if (doWince) {
        targetArmy->m_currFrameType = cs_wince;
        while (frame < targetArmy->m_stdIcon->GetNumFrames(cs_wince)) {
            targetArmy->m_currFrameIndex = frame;
            if (frame < m_powSprite->GetNumFrames(cs_walk))
                m_powFrameIndex = frame;
            else
                m_powFrameIndex = m_powSprite->GetNumFrames(cs_walk);
            drawFrame(true, false, false, 100, true, true);
            frame++;
        }
        targetArmy->m_currFrameType = cs_wait;
        targetArmy->m_currFrameIndex = 0;
        if (frame >= m_powSprite->GetNumFrames(cs_walk))
            drawFrame(true, false, false, 0, true, false);
    }

    playImmEffect(g_spellEffectTraits[effect].m_immName, 1);
    while (frame < m_powSprite->GetNumFrames(cs_walk)) {
        m_powFrameIndex = frame;
        drawFrame(true, false, false, delay, true, true);
        frame++;
    }
    targetArmy->m_showPowEffect = 0;
    drawFrame(true, false, false, delay, true, true);
}

VA(0x00496a10, 0x23d)
DC_ADDRESS(0x08703c, 0x23a)
MAC_ADDRESS(0x0a8f30, 0x278)
void combatManager::spellEffect(int effect, int hex, int delay,
                                bool leaveLastFrame)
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
        x = cell[hex].m_refX - m_powSprite->GetWidth() / 2;
        y = cell[hex].m_hexUly - m_powSprite->GetHeight() + 52;
        break;
    case SPELL_EFFECT_PLACE_CENTERED:
        x = cell[hex].m_refX - m_powSprite->GetWidth() / 2;
        y = cell[hex].m_refY - m_powSprite->GetHeight() / 2 - 37;
        break;
    case SPELL_EFFECT_PLACE_HEX:
        x = cell[hex].m_hexUlx;
        y = cell[hex].m_hexUly - m_powSprite->GetHeight() + 52;
        break;
    }

    playImmEffect(g_spellEffectTraits[effect].m_immName, 1);
    for (int frame = 0; frame < m_powSprite->GetNumFrames(cs_walk); frame++) {
        drawFrame(false, false, false, delay, true, true);

        Bitmap16Bit* screen = gpWindowManager->m_screenBitmap;
        m_powSprite->DrawSpellEffect(
            0, frame, 0, 0, m_powSprite->GetWidth(), m_powSprite->GetHeight(),
            screen, x, y, false, (traits.m_flags >> 8) & 1);
        // DC drawing.cpp:2650 uses the CSprite bitmap overload; 2653/2654
        // update only when ScrollTo did not redraw the viewport.
        if (!scrollTo(x, y, m_powSprite->GetWidth(), m_powSprite->GetHeight(),
                      true, true, true))
            updateCombatArea();
    }

    if (!leaveLastFrame)
        drawFrame(true, false, false, delay, true, true);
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
