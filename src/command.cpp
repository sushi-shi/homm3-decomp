// Both DC command routines below retain army::GetName as the source boundary,
// while the original CreatureType.h body supplies its nested GetArmyName
// expansion.  Omitting that header-inline body loses 16 retail CFG blocks.
#include "va.h"

#include <stdio.h>

#include "command.h"

#include "cmbtmgr.h"
#include "combatcontrolsubwindow.h"
#include "combatoptionswindow.h"
#include "combatresultswindow.h"
#include "combatwindow.h"
#include "creaturetype.h"
#include "drawing.h"
#include "findpath.h"
#include "game.h"
#include "hero.h"
#include "herospec.h"
#include "homm3_minmax.h"
#include "inputmgr.h"
#include "kb.h"
#include "kbwin.h"
#include "misc.h"
#include "mousemgr.h"
#include "prefs.h"
#include "remote.h"
#include "soundmgr.h"
#include "terrain.h"
#include "textresource.h"
#include "widget.h"
#include "winmgr.h"

// Retail table initializers, in the layouts used by their named consumers.
DATA(0x0069773c) int g_combatControlNetPos[2];

// The remaining pending-action rungs, byte-proven by ProcessNextAction's
// twelve-entry switch. Kept as command-local integral constants instead of
// enlarging EAIOrder: this TU has a measured VC6 enum-population wall.
static const int g_combatActionCastHeroSpell = 1;
static const int g_combatActionMove = 2;
static const int g_combatActionDefend = 3;
static const int g_combatActionRetreat = 4;
static const int g_combatActionSurrender = 5;
static const int g_combatActionWait = 8;
static const int g_combatActionAttackWall = 9;
static const int g_combatActionCastCreatureSpell = 10;
static const int g_combatActionFirstAid = 11;

// E:\gamedcs\command.cpp:63
// Dreamcast CodeView names this private nullary member and its two static
// TWallTargetId arrays; Complete adds the fourth tower target. Original
// automate_catapult@@AAA_NXZ proves bool. The first scan rejects a siege
// with no live target. Trained Ballistics then aims at the keep when the
// action is automatic; otherwise a basic catapult chooses a random weakest
// wall, while the remaining cases prefer surviving towers. Every successful
// arm writes the catapult order and its target combat hex. Manual
// positive-skill control is rejected first, then the keep is tested
// independently through validWallTarget(WALL_TARGET_3); one index is reused
// across the wall-array scans. DC 179..181 stores the order directly
// (action, grid index, then extra).
VA(0x00473c00, 0x29F)
DC_ADDRESS(0x06af98, 0x194)
MAC_ADDRESS(0x081d04, 0x3f8)  // anchor-callee: Main's only automate callee w/ Random discriminator + order-map
bool combatManager::automateCatapult()
{
    DATA(0x0063d54c) static const TWallTargetId walls[4] = {
        WALL_TARGET_1, WALL_TARGET_2, WALL_TARGET_4, WALL_TARGET_5
    };

    army* currentArmy = getCurrentArmy();
    if (currentArmy->m_creatureType != CREATURE_CATAPULT)
        return false;

    if (m_fortificationLevel == eFortificationNone) {
        m_nextAction = AI_ORDER_NONE;
        return true;
    }

    TWallTargetId target;
    for (target = WALL_TARGET_0; target < WALL_TARGET_COUNT;
            target = TWallTargetId(target + 1)) {
        if (validWallTarget(target))
            break;
    }
    if (target == WALL_TARGET_COUNT) {
        m_nextAction = AI_ORDER_NONE;
        return true;
    }

    long count;
    hero* controller = currentArmy->getController();
    TSkillMastery skill = controller->getSecondarySkill(
        eSecSkillSiegeBallistics);
    if (!isComputerAction()) {
        if (skill > 0)
            return false;
    }
    if (skill > 0 && validWallTarget(WALL_TARGET_3)) {
        target = WALL_TARGET_3;
        goto issueCatapultOrder;
    }

    long index;
    count = 0;
    for (index = 0; index < 4; index++) {
        if (getWallStrength(walls[index]) > 0)
            count++;
    }

    if (count > 0 && (skill == 0 || count == static_cast<long>(sizeof(walls) / sizeof(walls[0])))) {
        long weakest = 100;
        count = 0;
        for (index = 0; index < 4; index++) {
            long strength = getWallStrength(walls[index]);
            if (strength <= 0 || strength > weakest)
                continue;
            if (strength < weakest)
                count = 0;
            count++;
            weakest = strength;
        }

        // Dreamcast and Mac call sRandom here.
        long choice = sRandom(1, count);
        index = 0;
        for (; index < 4; index++) {
            long strength = getWallStrength(walls[index]);
            if (strength == weakest) {
                --choice;
                if (choice == 0)
                    break;
            }
        }
        target = walls[index];
    } else {
        DATA(0x00670198) static TWallTargetId towers[4] = {
            WALL_TARGET_3, WALL_TARGET_7, WALL_TARGET_0, WALL_TARGET_6
        };

        for (index = 0; index < 4; index++) {
            if (validWallTarget(towers[index]))
                break;
        }
        if (index < 4) {
            target = towers[index];
        } else {
            for (target = WALL_TARGET_0; target < WALL_TARGET_COUNT;
                    target = TWallTargetId(target + 1)) {
                if (validWallTarget(target))
                    break;
            }
        }
    }

issueCatapultOrder:
    m_nextAction = g_combatActionAttackWall;
    m_nextActionGridIndex = s_wallTargets[target].m_targetHex;
    m_nextActionExtra = -1;
    return true;
}

// Original automate_first_aid_tent@@AAA_NXZ proves bool.
// E:\gamedcs\command.cpp:193. The DC signature and sole local identify the
// current-stack scan. The final two stores follow DC's separate statement
// groups: store the target grid first, then clear m_nextActionExtra. The
// Complete-only pointer overload of is_computer_action is used here.
VA(0x00473ea0, 0x196)
DC_ADDRESS(0x06b12c, 0x13c)
MAC_ADDRESS(0x0820fc, 0x1b8)  // anchor-callee: Main's other automate callee (no-Random sibling) + order-map
bool combatManager::automateFirstAidTent()
{
    const army* currentArmy = getCurrentArmy();
    int side = currentArmy->getControllingSide();

    if (currentArmy->m_creatureType != CREATURE_FIRST_AID_TENT)
        return false;

    int bestIndex = -1;
    int bestDamage = 0;
    for (int i = 0; i < m_numArmies[side]; ++i) {
        army* target = &m_armies[side][i];
        if (target->is(creatureSiegeWeapon | creatureImmobilized))
            continue;
        if (target->m_topCreatureDamage == 0)
            continue;

        if (target->m_creatureType == CREATURE_WIGHT
                || target->m_creatureType == CREATURE_WRAITH) {
            if (target->m_topCreatureDamage < bestDamage)
                continue;
        } else if (target->m_topCreatureDamage < bestDamage)
            continue;

        bestIndex = i;
        bestDamage = target->m_topCreatureDamage;
    }

    if (bestIndex < 0) {
        m_nextAction = g_combatActionDefend;
        return true;
    }

    if (!isComputerAction()) {
        if (currentArmy->getController()->getSecondarySkill(
                eSecSkillFirstAid) > 0)
            return false;
    }

    m_nextAction = g_combatActionFirstAid;
    m_nextActionGridIndex = m_armies[side][bestIndex].m_gridIndex;
    m_nextActionExtra = -1;
    return true;
}

VA(0x00474040, 0x8C)
DC_ADDRESS(0x06b268, 0xb0)
MAC_ADDRESS(0x0822b4, 0xd0)
void combatManager::doAnimations()
{
    if (isQuickCombat())
        return;

    if (GameTime::isPast(g_timers[0])) {
        pollSound();
        long interval = static_cast<long>(
            combatManager::s_combatSpeedMod[g_config.m_combatSpeed] * 100.0f);
        g_timers[0] =
            GameTime::nextFrameTime(g_timers[0], interval);
    }

    if (GameTime::isPast(g_timers[8])
            && !g_processingCombatAction) {
        g_processingCombatAction = 1;
        cycleCombatScreen();
        g_processingCombatAction = 0;
    }
}

// Mac retains this helper and calls it from main, processCombatMsg and
// resetRound; Dreamcast's older source has the equivalent statements at
// those call sites.
MAC_ADDRESS(0x082384, 0x78)
void combatManager::finishCreaturePlacement()
{
    if (!m_creaturePlacement)
        return;
    m_creaturePlacement = false;
    m_actingSide = 1;
    m_actingSlot = 0;
    m_turnNumber = 0;
    if (!isQuickCombat())
        m_combatWindow->endPlacementPhase();
    resetRound();
}

// E:\gamedcs\command.cpp:291
VA(0x004740d0, 0x5AB)
DC_ADDRESS(0x06b318, 0x352)
MAC_ADDRESS(0x0823fc, 0x39c)  // anchor-vtable combatManager slot02 + dispatcher: calls automate_catapult/first_aid + ProcessCombatMsg/CheckWin/ResetRound
int combatManager::main(message& msg)
{
    int result = 1;
    doAnimations();

    bool automaticTurn = false;
    if (!isQuickCombat()
            && m_thisNetHasControl && (m_autoCombatOn || g_goSolo)) {
        if (isComputerAction()) {
            while (msg.m_id != MESSAGE_KEY_DOWN
                    && msg.m_id != MESSAGE_LEFT_BUTTON_DOWN
                    && msg.m_id != MESSAGE_LEFT_BUTTON_UP
                    && msg.m_id != MESSAGE_RIGHT_BUTTON_DOWN
                    && msg.m_id != MESSAGE_RIGHT_BUTTON_UP
                    && msg.m_id != MESSAGE_NONE)
                msg = g_inputManager->getEvent();

            if (msg.m_id != MESSAGE_NONE) {
                g_inputManager->flush();
                m_autoCombatOn = 0;
                getControl();
            }
        }
    }

    if (!m_creaturePlacement && m_nextAction == 0 && m_thisNetHasControl) {
        automaticTurn = automateFirstAidTent();

        automaticTurn |= automateTower();
        automaticTurn |= automateCatapult();
    }

    if (checkWin(&msg))
        return MESSAGE_DISPATCH_FORWARD;

    if (!isQuickCombat()
            && !automaticTurn) {
        // The retail command header retains the Dreamcast two-argument
        // prototype even though remote.cpp's Complete wrapper ignores the
        // compression out-parameter.
        CNetMsg* GetRemoteData(bool removeFromQueue,
                               bool* wasCompressed);
        void receiveChat(char* chat, int fromWho);

        CNetMsg* netMsg = GetRemoteData(true, NULL);
        if (netMsg) {
            CMessageKill killMsg(netMsg);
            switch (netMsg->m_subType) {
            case RS_COMBAT_MAIN: {
                CCombatMainMsg* combatMsg =
                    static_cast<CCombatMainMsg*>(netMsg);
                m_nextAction = combatMsg->m_nextAction;
                m_nextActionExtra = combatMsg->m_nextActionExtra;
                m_nextActionGridIndex = combatMsg->m_nextActionGridIndex;
                m_nextActionGridIndex2 = combatMsg->m_nextActionGridIndex2;
                g_logFile.log(
                    DATA_COMPGEN(0x00670218, receivedCombatActionLog,
                                 "Received action [%d]--> [%d,%d,%d]"),
                    m_nextAction, m_nextActionExtra, m_nextActionGridIndex, m_nextActionGridIndex2);
                sRand(combatMsg->m_seed);
                goto process_action;
            }

            case RS_CHAT_MSG:
                receiveChat(static_cast<CChatMsg*>(netMsg)->m_text,
                            netMsg->m_from);
                break;

            case RS_COMBAT_END_PLACEMENT:
                finishCreaturePlacement();
                nextArmy(true);
                break;

            case RS_PLAYER_DROPPED:
                if (handleCombatPlayerDrop(
                        static_cast<CPlayerDropMsg*>(netMsg)->m_dpid, msg)) {
                    killMsg.setMessage(NULL);
                    m_netMsgHandlerPause->setAbortPopupMsg(netMsg);
                    return MESSAGE_DISPATCH_FORWARD;
                }
                break;
            }
        }

        if (!m_thisNetHasControl)
            return processCombatMsg(msg);
    }

    if (m_thisNetHasControl) {
        army* currentArmy = getCurrentArmy();
        if (currentArmy->getSpellTime(SPELL_BERSERK)) {
            currentArmy->goBerserk();
            if (checkWin(&msg))
                return MESSAGE_DISPATCH_FORWARD;
        }
    }

process_action:
    if (m_nextAction == 0) {
        if (isComputerAction()) {
            checkGetAIMove();
        } else {
            result = processCombatMsg(msg);
        }
    }

    if (m_nextAction != 0)
        result = processNextAction(msg, automaticTurn);

    return result;
}

// E:\gamedcs\command.cpp:475. Build twelve legal approach records around
// the target hex. Keep the canonical CanFit, IsMoat, OffsetToFront and swap
// calls. DC562's ?swap@std@@YAXAA_N0@Z public proves bool validity flags
// despite their lowered CodeView byte records. DC517/539 assign each flag
// from one && expression; DC566..569 choose targetGroup with if/else;
// DC573-578 clears one flag before DC580's final writes (Mac 0x82bac..0x82be0
// agrees). The turn test is not army::needToTurn: DC, Mac and retail all
// inline (m_facing == 0) == (targetIndex <= 2) with no direction < 6 guard,
// while needToTurn's own DC body keeps the guard and >= 3/inequality form.
// DC reuses attack_angle's register and retail its slot for the final
// nearest-direction loop, so that loop indexes by attackAngle (91.37 -> 100).
VA(0x00474690, 0x36B)
DC_ADDRESS(0x06b66c, 0x410)
MAC_ADDRESS(0x082810, 0x4a0)  // anchor-callee: CanFit/SeedCombatPosition/GetSpeed + order-map
void combatManager::setCombatDirections(int hex)
{
    if (isComputerAction())
        return;

    int oldSide;
    int oldSlot;
    bool secondIsValid;
    long attackAngle;
    long firstHex;
    int targetIndex;
    int targetGroup;
    army* currentArmy;
    bool firstIsValid;
    long closest;
    long secondHex;

    currentArmy = getCurrentArmy();
    oldSide = currentArmy->groupToAttack;
    oldSlot = currentArmy->indexToAttack;
    currentArmy->groupToAttack = -1;
    currentArmy->indexToAttack = -1;

    g_searchArray->seedCombatPosition(currentArmy, m_currentSide,
                                     currentArmy->getSpeed(), false, -1);

    { for (int i = 0; i < COMBAT_ATTACK_ANGLE_COUNT; i++) {
            m_combatDirections[0][i] = 0;
            m_combatDirections[1][i] = -1;
        }
    }

    for (attackAngle = COMBAT_ATTACK_ANGLE_0;
         attackAngle < COMBAT_ATTACK_ANGLE_COUNT; attackAngle++) {
        targetIndex = attackAngle / 2;
        firstHex = m_adjacentCells[hex][targetIndex];
        if (!validHex(firstHex))
            continue;
        firstIsValid = m_cells[firstHex].m_validMove
                && currentArmy->canFit(firstHex, 0, NULL)
                && !g_searchArray->isMoat(firstHex);
        if (firstIsValid && currentArmy->is(creatureDoubleWide)
                && g_searchArray->isMoat(
                    firstHex + currentArmy->offsetToFront(-1)))
            firstIsValid = false;

        targetGroup = (targetIndex + 3) % 6;
        if (firstIsValid) {
            m_combatDirections[1][attackAngle] = firstHex;
            m_combatDirections[0][attackAngle] = targetGroup + const_attack_northeast;
        }

        if (!currentArmy->is(creatureDoubleWide))
            continue;

        secondHex = firstHex - currentArmy->offsetToFront(-1);
        secondIsValid = m_cells[secondHex].m_validMove
                && currentArmy->canFit(secondHex, 0, NULL)
                && !g_searchArray->isMoat(secondHex);
        if (secondIsValid && currentArmy->is(creatureDoubleWide)
                && g_searchArray->isMoat(
                    secondHex + currentArmy->offsetToFront(-1)))
            secondIsValid = false;

        if (!firstIsValid && !secondIsValid)
            continue;

        m_combatDirections[0][attackAngle] = targetGroup + const_attack_northeast;
        if (targetIndex == COMBAT_DIRECTION_1
                || targetIndex == COMBAT_DIRECTION_4) {
            if (secondIsValid)
                m_combatDirections[1][attackAngle] = secondHex;
            continue;
        }

        if ((currentArmy->m_facing == 0) == (targetIndex <= 2)) {
            std::swap(firstHex, secondHex);
            std::swap(firstIsValid, secondIsValid);
        }

        if (targetIndex >= 2 && targetIndex <= 3)
            targetGroup = const_attack_up;
        else
            targetGroup = const_attack_down;
        if (firstIsValid && secondIsValid) {
            if (attackAngle == COMBAT_ATTACK_ANGLE_5
                    || attackAngle == COMBAT_ATTACK_ANGLE_6
                    || attackAngle == COMBAT_ATTACK_ANGLE_0
                    || attackAngle == COMBAT_ATTACK_ANGLE_11)
                firstIsValid = false;
            else
                secondIsValid = false;
        }
        if (firstIsValid) {
            m_combatDirections[1][attackAngle] = firstHex;
        } else {
            m_combatDirections[1][attackAngle] = secondHex;
            m_combatDirections[0][attackAngle] = targetGroup;
        }
    }

    for (attackAngle = COMBAT_ATTACK_ANGLE_0;
         attackAngle < COMBAT_ATTACK_ANGLE_COUNT; attackAngle++) {
        if (m_combatDirections[0][attackAngle])
            continue;

        closest = COMBAT_ATTACK_ANGLE_COUNT;
        for (long j = 0; j < COMBAT_ATTACK_ANGLE_COUNT; j++) {
            if (attackAngle == j)
                continue;
            long distance = abs(attackAngle - j);
            if (distance > 6)
                distance = 6 - distance;
            if (m_combatDirections[0][j] && distance < closest) {
                closest = distance;
                m_combatDirections[0][attackAngle] = m_combatDirections[0][j];
                m_combatDirections[1][attackAngle] = m_combatDirections[1][j];
            }
        }
    }

    currentArmy->groupToAttack = oldSide;
    currentArmy->indexToAttack = oldSlot;
}

VA_COMPGEN(0x0047a670, 0x11, TREE_BEGIN, int_set)

// Original: combatManager::HighlightHex; command.cpp:860
DC_ADDRESS(0x06bde0, 0x28)
void combatManager::highlightHex(int hex)
{
    updateMouseGrid(hex, 0);
    drawFrame(true, false, false, 0, true, false);
}

// Original: combatManager::HighlightHex; command.cpp:866
DC_ADDRESS(0x06be08, 0x1c)
void combatManager::highlightHex(int x, int y)
{
    highlightHex(getGridIndex(x, y));
}

// Original: combatManager::ValidAttackHex; command.cpp:888
DC_ADDRESS(0x06be74, 0x2e)
int combatManager::validAttackHex(int hex)
{
    if (hex < 0)
        return -1;
    for (int direction = 0; direction < COMBAT_ATTACK_ANGLE_COUNT; ++direction) {
        if (m_combatDirections[1][direction] == hex)
            return direction;
    }
    return -1;
}

// E:\gamedcs\command.cpp:907. The DC line table proves this helper boundary
// and its two-comparison body. Mac retains the ordinary helper; Complete
// expands its call into ProcessCombatMsg, where retail tests the adjacent
// 21..22 pair as a signed range (jl/jg) rather than DC's two equalities.
DC_ADDRESS(0x06bea4, 0x18)
MAC_ADDRESS(0x082e98, 0x24)
int combatManager::getPointer(int inCombatCommand, int /* iHexIndex */)
{
    if (inCombatCommand >= SELECT_ENEMY_TENT
            && inCombatCommand <= const_select_tower_info)
        return SELECT_ARMY_INFO;
    return inCombatCommand;
}

// DC class function types 0x1fd5/0x4c8e declare a void member with three
// int arguments, without a procedure or inline source row. Complete adds
// an unsigned-byte "pointer changed" result consumed by ProcessCombatMsg.
// Its retained body belongs to command.cpp's retail band; no DC header
// definition or inline qualifier is inferred from that declaration.
// The standalone retail body is independently fixed by its exact field graph:
// convert the mouse/hex tuple into one of the twelve SetCombatDirections
// slots, cache that slot's destination hex, and select its combat cursor frame
// only when the frame changes.
// Mac retains the policy wrapper and abs(x), abs(y), in that order.
// CodeWarrior -O3 preserves three calls in the old abs(y)-guard followed
// by abs(x)/abs(y) spelling; it does not merge the repeated library call.
// Windows is 98.5874%; its residual is x87 ratio temporary scheduling.
// Initializing the vertical default before the guard scores 96.07%.
// Separate numerator assignment followed by /= is also byte-flat in
// Windows; the paired Mac compilation still has unresolved references.
// Mac preserves (gridX - 1)*44 + 58 and the split 86/26 vertical
// border terms: these equal the Windows 14/112 offsets. This shared
// decomposition is Windows-flat. yDifference preceding direction, named
// float ratio components, and separate x-border subtraction recover every
// Mac byte (488 bytes); Windows remains 98.5874% at its x87 scheduling wall.
// Six const/order/implicit/one-component ratio controls are Windows-flat.
// Computing both components before the zero guard drops Windows to 86.91%
// and Mac to 87.70%; the native conversion lifetime stays inside that arm.
// Double or mixed-precision ratio components lower VC6 to 95.31..95.65%;
// keep the float components that already reproduce the exact Mac body.
// A block-local float initialized with the equivalent conditional ratio
// is Windows byte-flat at 98.5874%; the compiled Mac body remains 125 words.
// Direct and compound float division are also Windows-flat: retail loads the
// numerator between the two integer-to-float conversions, while VC6 loads it
// after both. Keep the Mac-exact named components until that lifetime is found.
VA(0x00474a00, 0x198)
MAC_ADDRESS(0x082cb0, 0x1e8)  // anchor-fields combatDirections/field_132d8 + SetPointer, dc member type 0x4c8e
unsigned char combatManager::checkSetMouseDirection(int x, int y, int hex)
{
    int yDifference;
    int direction;
    float slope;

    if (isComputerAction())
        return 0;
    int xDifference = x - (gridX(hex) - 1) * 44;
    xDifference -= 58;
    int row = gridY(hex);
    if (!rowIsOdd(row))
        xDifference -= 22;
    xDifference -= 22;
    yDifference = y - 86 - row * 42;
    yDifference -= 26;

    direction = 0;
    if (xDifference < 0) {
        if (yDifference < 0)
            direction = 9;
        else
            direction = 6;
    } else if (yDifference >= 0) {
        direction = 3;
    }

    // Mac retains abs(x) then abs(y), once each, before the zero guard.
    // Its coordinate subtraction is retained as separate grid/border terms.
    xDifference = abs(xDifference);
    yDifference = abs(yDifference);
    if (yDifference == 0)
        slope = 100.0f;
    else {
        // FLAGGED FOR CLEANUP: `volatile` is a codegen lever here; nothing
        // shares the value. It pins the numerator's load between the two
        // int->float conversions (100%). The natural float components
        // `horizontal / vertical` are Mac-exact and score 98.5874%.
        volatile float horizontal = static_cast<float>(xDifference);
        slope = horizontal / yDifference;
    }

    if (direction == COMBAT_ATTACK_ANGLE_0
            || direction == COMBAT_ATTACK_ANGLE_6) {
        if (slope > 1.73)
            direction += 2;
        else if (slope > 0.58)
            direction++;
    } else {
        if (slope < 0.58)
            direction += 2;
        else if (slope < 1.73)
            direction++;
    }

    m_lastMoveToIndex = m_combatDirections[1][direction];
    if (m_combatDirections[0][direction] == m_lastAttackCursor)
        return 0;

    m_lastAttackCursor = m_combatDirections[0][direction];
    g_mouseManager->setPointer(m_combatDirections[0][direction],
                               mouseManager::COMBAT_SET);
    return 1;
}

// E:\gamedcs\command.cpp:928
// Mac retains this wrapper at all thirteen command/drawing call sites. The
// current-army argument is named.
VA(0x00474ba0, 0x4A)
DC_ADDRESS(0x06bebc, 0x1b4)
MAC_ADDRESS(0x082ebc, 0x64)  // anchor-callee IsQuickCombat + current-army forwarding
// Original is_computer_action@@AAA_NXZ proves a private bool predicate.
bool combatManager::isComputerAction()
{
    if (isQuickCombat())
        return true;
    army* currentArmy = getCurrentArmy();
    return isComputerAction(currentArmy);
}

// Complete adds this one-argument policy overload. CodeView's full class
// field lists (method types 0x4354, 0x4ca2 and 0x6700) declare only the
// nullary method above; that DC body obtains its stack through
// get_current_army before applying the policy; the retail adapter calls
// this worker with the explicit army argument.

// THE OPTIONS ARE PREFERENCE FIELDS, NOT STANDALONE GLOBALS. All four
// dwords this body reads land inside configStruct (retail .bss
// 0x698758, claimed in misc.cpp): combatCatapult (+0x44),
// combatBallista (+0x48), combatFirstAidTent (+0x4c) and
// combatAutoCreatures (+0x3c) - the same five war-machine flags
// SetDefaultCombatOptions initialises, which is what fixes the DEFAULT
// arm's field as combatAutoCreatures rather than a catch-all.

// The byte at 0x691209 is advmgr.cpp's g_goSolo. Nothing here
// contradicts that TU's reading: the address is a one-byte
// flag with two independent readers, and both do nothing but test it
// non-zero (`mov al, byte [0x691209]; test al, al`). The sound guard's
// `field_84 || g_goSolo` and this body's `g_goSolo && field_132b4`
// are both consistent with a single global "an automated/attract mode is
// running" latch; neither reader constrains the other, so the name
// stays soundmgr's.

// CASE ORDER IS THE SOURCE'S, not the case values': ballista/arrow-tower,
// catapult, first-aid tent, default. Each of the three machine arms repeats
// the same three guards verbatim.

// Only the artillery arm null-checks the owner. That asymmetry is
// retail's, not a modelling gap: the catapult and first-aid arms
// dereference get_owner's result unguarded.

// Use the controlling player, which can change when a stack is hypnotized.
VA(0x00474bf0, 0x188)
MAC_ADDRESS(0x082f20, 0x28c)  // anchor-global + retained nullary caller, retail-only overload
bool combatManager::isComputerAction(const army* currentArmy)
{
    if (isQuickCombat())
        return true;

    hero* owner = currentArmy->getController();
    switch (currentArmy->m_creatureType) {
    case CREATURE_BALLISTA:
    case CREATURE_ARROW_TOWER:
        if (m_creaturePlacement)
            return false;
        if (m_autoCombatOn && g_config.m_combatBallista)
            return true;
        if (owner == NULL)
            return true;
        if (owner->getSecondarySkill(eSecSkillBattlefieldBallistics) == 0)
            return true;
        if (g_goSolo && m_thisNetHasControl)
            return true;
        break;
    case CREATURE_CATAPULT:
        if (m_creaturePlacement)
            return false;
        if (m_autoCombatOn && g_config.m_combatCatapult)
            return true;
        if (owner->getSecondarySkill(eSecSkillSiegeBallistics) == 0)
            return true;
        if (g_goSolo && m_thisNetHasControl)
            return true;
        break;
    case CREATURE_FIRST_AID_TENT:
        if (m_creaturePlacement)
            return false;
        if (m_autoCombatOn && g_config.m_combatFirstAidTent)
            return true;
        if (owner->getSecondarySkill(eSecSkillFirstAid) == 0)
            return true;
        if (g_goSolo && m_thisNetHasControl)
            return true;
        break;
    default:
        if (m_autoCombatOn && g_config.m_combatAutoCreatures)
            return true;
        if (g_goSolo && m_thisNetHasControl)
            return true;
        break;
    }

    int side = currentArmy->getControllingSide();
    int player = m_playerIds[side];
    return player == -1 || !g_game->isHuman(player);
}

// E:\gamedcs\command.cpp:1001. The retail identity is closed by the
// command.obj order slot immediately after is_computer_action, both direct
// calls from Main, the reference-parameter decorated ABI, and the obstacle
// diagnostic literal in Dreamcast's line-1348 statement group.
// The network packet is an unnamed full-expression temporary. DC records
// only msgTemp as a named local and attributes packet construction and
// transmission to command.cpp:1176. Both historical compilers accept this
// address-of-temporary spelling. VC6 then reproduces retail's 0x60 frame:
// PeekEvent's hidden result at [-0x60,-0x40), msgTemp at [-0x40,-0x20),
// and the 20-byte placement packet at [-0x20,-0xc). The named packet local
// control overlays msgTemp with the packet and instead reserves 0x4c.
// The corrected frame does not establish a missing second use of msgTemp.
// Moving the identical g_surrenderCost definition from cmbtmgr.cpp into
// this TU leaves CodeWarrior's external-IL load unchanged; source ownership
// alone does not recover the native direct-TOC scalar access.
// Native Mac 0x83920 dispatches the complete 0/1/2 information-mode switch.
// Keeping the explicit no-info arm gives CodeWarrior the native 1/3 pivot;
// VC6 improves 94.0588 -> 94.6868% without removing any window helpers.
// Restore the unchanged -1 sentinel refresh and independently guarded
// information-window updates (DC 0x6c652..0x6c676, Mac 0x837c8..0x837e4).
// With the native getCommand member argument and const-message reference
// boundary, lane Windows rises 94.6749 -> 94.97%; all 38 available command
// and combatwindow Mac comparisons hold.
// Retail's key-down jump table sends scancode 0x48 (keypad 8) to the
// log-scroll-up arm, not keypad minus.
// The return/break shape is what C2's constant caching sees (94.97 ->
// 100%). The right-click branch, the mouse-move and key-down cases, and the
// spell and retreat buttons return directly; the other widget paths break
// to the final return. With one shared `return 1` reached from every case,
// C2 hoists the constant 1 into the entry block and caches it in EDI. With
// this shape the deselect net-control test no longer keeps 0 in ESI across
// every button arm: retail loads 0 only in the placement-end arm, and the
// spell arm's resetMouse tail cross-jumps into the surrender tail at
// `test eax,eax`. The inlined getPointer range test (jl/jg) is retail's form.
VA(0x00474d80, 0x114D)
DC_ADDRESS(0x06c070, 0xb08)
MAC_ADDRESS(0x0831ac, 0xc64)  // exhaustive command order-map + callers + literal/call graph
int combatManager::processCombatMsg(message& msg)
{
    int mouseX = msg.m_mouseX;
    int mouseY = msg.m_mouseY;
    // Dreamcast places this sole named local in the function frame before
    // the dispatch switch. Retail's PeekEvent path retains the same
    // whole-function lifetime even though the default construction folds out.
    message msgTemp;

    switch (msg.m_id) {
    case MESSAGE_WIDGET:
        if (msg.m_qualifier & MESSAGE_MODIFIER_RIGHT) {
            if (msg.m_codeX == widget::WIDGET_SELECT
                    || msg.m_codeX == widget::WIDGET_RIGHT_SELECT) {
                if (msg.m_codeY == 0 || msg.m_codeY == 1)
                    rightClick(m_lastCellIndex);
                else
                    m_combatWindow->processRightSelect(msg);
            }
            return MESSAGE_DISPATCH_CONSUME;
        }

        switch (msg.m_codeX) {
        case widget::WIDGET_SELECT:
            if (m_thisNetHasControl && msg.m_codeY >= 0 && msg.m_codeY <= 1) {
                m_combatWindow->m_heroSubWindows[0]->unShow();
                m_combatWindow->m_heroSubWindows[1]->unShow();
                m_combatWindow->m_creatureSubWindows[0]->unShow();
                m_combatWindow->m_creatureSubWindows[1]->unShow();
                m_combatWindow->m_creatureSubWindows[2]->unShow();
                m_combatWindow->m_creatureSubWindows[3]->unShow();
                drawFrame(true, false, false, 0, true, false);
                doCommand(m_combatCommand);
            }
            break;

        case widget::WIDGET_DESELECT:
            if (!m_thisNetHasControl)
                break;

            switch (msg.m_codeY) {
            case TCombatWindow::COMBAT_LEFT_COMMAND_3_ID:
                m_autoCombatOn = !m_autoCombatOn;
                if (m_autoCombatOn)
                    getControl();
                if (m_autoCombatOn
                        && isComputerAction()) {
                    m_combatWindow->m_controlSubWindow->disableAllButtons();
                }
                break;

            case TCombatWindow::COMBAT_RIGHT_COMMAND_2_ID:
                m_nextAction = g_combatActionDefend;
                break;

            case TCombatWindow::COMBAT_LEFT_COMMAND_2_ID:
                combatSystemOptions();
                break;

            case TCombatWindow::COMBAT_RIGHT_COMMAND_0_ID:
                if (!m_heroes[m_currentSide]) {
                    normalDialog(
                        (*g_generalText)[GENERAL_TEXT_COMBAT_NO_HERO_FOR_SPELL],
                        NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1,
                        0);
                } else {
                    initiateSpell(static_cast<ESpellId>(viewSpells()), 0); /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */
                    resetMouse();
                }
                return MESSAGE_DISPATCH_CONSUME;

            case TCombatWindow::COMBAT_LEFT_COMMAND_1_ID:
                normalDialog(
                    (*g_generalText)[GENERAL_TEXT_COMBAT_RETREAT_PROMPT],
                    NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                if (g_windowManager->m_dialogReturn == DIALOG_RETURN_ACCEPT)
                    m_nextAction = g_combatActionRetreat;
                resetMouse();
                return MESSAGE_DISPATCH_CONSUME;

            case TCombatWindow::COMBAT_LEFT_COMMAND_0_ID:
                if (doSurrender()) {
                    if (g_game->m_players[m_playerIds[m_currentSide]].m_resources[GOLD]
                            < g_surrenderCost) {
                        normalDialog(
                            (*g_generalText)[GENERAL_TEXT_COMBAT_NOT_ENOUGH_GOLD],
                            NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0,
                            -1, 0);
                    } else {
                        m_nextAction = g_combatActionSurrender;
                        m_nextActionExtra = g_surrenderCost;
                    }
                }
                resetMouse();
                break;

            case TCombatWindow::COMBAT_RIGHT_COMMAND_1_ID:
            case TCombatWindow::COMBAT_PLACEMENT_COMMAND_0_ID:
                m_nextAction = g_combatActionWait;
                break;

            case TCombatWindow::COMBAT_PLACEMENT_COMMAND_1_ID:
                m_lastMovedArmy = NULL;
                if (g_remoteOn) {
                    transmitRemoteData(
                        &CEndPlacementPhaseMsg(),
                        g_combatControlNetPos[1 - m_currentSide],
                        false, true);
                }
                finishCreaturePlacement();
                nextArmy(true);
                m_backgroundDrawn = 0;
                drawFrame(true, false, false, 0, true, false);
                break;
            }
            break;
        }
        break;

    case MESSAGE_MOUSE_MOVE: {
        unsigned char pointerChanged = 0;
        if ((m_autoCombatOn || g_goSolo)
                && isComputerAction())
            break;

        msgTemp = g_inputManager->peekEvent();
        if (msgTemp.m_id == MESSAGE_MOUSE_MOVE)
            break;

        int gridIndex = getGridIndex(mouseX, mouseY);
        updateMouseGrid(gridIndex, 0);

        if (!inCombatArea(mouseX, mouseY)) {
            turnOffHighlighter(true);

            m_combatWindow->m_heroSubWindows[0]->unShow();
            m_combatWindow->m_heroSubWindows[1]->unShow();
            m_combatWindow->m_creatureSubWindows[0]->unShow();
            m_combatWindow->m_creatureSubWindows[1]->unShow();
            m_combatWindow->m_creatureSubWindows[2]->unShow();
            m_combatWindow->m_creatureSubWindows[3]->unShow();
            g_windowManager->convertToHover(msg);
            g_mouseManager->setPointer(CBT_ARROW_POINTER, mouseManager::COMBAT_SET);
            m_lastCellIndex = -1;
            m_lastCommand = -99;
            return MESSAGE_DISPATCH_CONSUME;
        }

        // DC 0x6c652..0x6c676 and Mac 0x837c8..0x837e4 distinguish
        // an unchanged real cell from the unchanged -1 sentinel. The
        // sentinel still refreshes command state; only information-window
        // updates require a changed cell.
        if (gridIndex == m_lastCellIndex && gridIndex != -1) {
            if (m_combatCommand == SELECT_ATTACK)
                pointerChanged = checkSetMouseDirection(mouseX, mouseY,
                                                        gridIndex);
        } else {
            if (gridIndex != m_lastCellIndex) {
                m_combatWindow->m_heroSubWindows[0]->unShow();
                m_combatWindow->m_heroSubWindows[1]->unShow();
                m_combatWindow->m_creatureSubWindows[0]->unShow();
                m_combatWindow->m_creatureSubWindows[1]->unShow();
                m_combatWindow->m_creatureSubWindows[2]->unShow();
                m_combatWindow->m_creatureSubWindows[3]->unShow();

                if (gridIndex == COMBAT_HEX_DEFENDER_HERO) {
                    if (m_heroes[1] && g_config.m_combatArmyInfoLevel) {
                        m_combatWindow->m_heroSubWindows[1]->update(
                            *m_heroes[1], m_heroes[0],
                            m_magicTerrain
                                == COMBAT_SPELL_RESTRICTION_NO_CREATURE_SPELLS);
                        m_combatWindow->m_heroSubWindows[1]->show();
                    }
                } else if (gridIndex == COMBAT_HEX_ATTACKER_HERO) {
                    if (m_heroes[0] && g_config.m_combatArmyInfoLevel) {
                        m_combatWindow->m_heroSubWindows[0]->update(
                            *m_heroes[0], m_heroes[1],
                            m_magicTerrain
                                == COMBAT_SPELL_RESTRICTION_NO_CREATURE_SPELLS);
                        m_combatWindow->m_heroSubWindows[0]->show();
                    }
                } else if (validHex(gridIndex)) {
                    if (m_cells[gridIndex].hasArmy()) {
                        army* stack = m_cells[gridIndex].getArmy();
                        hero* owner = stack->getOwner();
                        switch (g_config.m_combatArmyInfoLevel) {
                        case TCombatOptionsWindow::CREATURE_INFO_LEVEL_NONE:
                            break;
                        case TCombatOptionsWindow::CREATURE_INFO_LEVEL_VERBOSE:
                            if (stack->getOwningSide() == 0) {
                                m_combatWindow->m_creatureSubWindows[0]->update(*stack,
                                                                            owner);
                                m_combatWindow->m_creatureSubWindows[0]->show();
                            } else if (stack->getOwningSide() == 1) {
                                m_combatWindow->m_creatureSubWindows[1]->update(*stack,
                                                                            owner);
                                m_combatWindow->m_creatureSubWindows[1]->show();
                            }
                            break;
                        case TCombatOptionsWindow::CREATURE_INFO_LEVEL_COMPACT:
                            if (stack->getOwningSide() == 0) {
                                m_combatWindow->m_creatureSubWindows[2]->update(*stack,
                                                                            owner);
                                m_combatWindow->m_creatureSubWindows[2]->show();
                            } else if (stack->getOwningSide() == 1) {
                                m_combatWindow->m_creatureSubWindows[3]->update(*stack,
                                                                            owner);
                                m_combatWindow->m_creatureSubWindows[3]->show();
                            }
                            break;
                        }
                    } else if (m_debugShowBlockedHexes
                               && (m_cells[gridIndex].m_attributes & hexcell::blocked)
                               && m_cells[gridIndex].m_obstacleIndex != -1) {
                        TObstacle& obstacle =
                            getObstacle(m_cells[gridIndex].m_obstacleIndex);
                        sprintf(g_text,
                                "Obstacle name: %s, owner: %d, visible:%s",
                                obstacle.m_shape->m_spriteName, obstacle.m_owner,
                                obstacle.m_isVisible ? "true" : "false");
                        m_combatWindow->combatMessage(g_text, false, false);
                        m_lastCellIndex = gridIndex;
                        return MESSAGE_DISPATCH_CONSUME;
                    }
                }
            }

            if (gridIndex != m_lastCellIndex)
                checkChangeHighlighter(gridIndex);

            m_lastCellIndex = gridIndex;
            m_lastCommand = -99;
            // DC 0x6c878 and Mac 0x83ac0 pass the just-stored member.
            m_combatCommand = getCommand(m_lastCellIndex);
            m_lastAttackCursor = CBT_ARROW_POINTER;
            if (m_combatCommand == SELECT_ATTACK) {
                setCombatDirections(gridIndex);
                pointerChanged = checkSetMouseDirection(mouseX, mouseY,
                                                        gridIndex);
            } else if (m_combatCommand == SELECT_CREATURE_SPELL) {
                g_mouseManager->setPointer(0, mouseManager::SPELL_SET);
            } else {
                g_mouseManager->setPointer(
                    getPointer(m_combatCommand, gridIndex),
                    mouseManager::COMBAT_SET);
            }
        }

        if (m_combatCommand != m_lastCommand
                || (m_combatCommand == SELECT_ATTACK && pointerChanged)) {
            m_lastCommand = m_combatCommand;
            combatMessage(m_combatCommand);
        }
        return MESSAGE_DISPATCH_CONSUME;
    }

    case MESSAGE_KEY_DOWN:
        switch (msg.m_codeX) {
        case KEYCODE_F5:
            setCombatViewArmy(
                (g_config.m_combatArmyInfoLevel + 1) % 3);
            break;

        case KEYCODE_F6:
            setCombatGrid(!g_config.m_showCombatGrid,
                          g_config.m_showCombatMouseHex,
                          g_config.m_combatShadeLevel, true);
            break;

        case KEYCODE_F7:
            setCombatGrid(g_config.m_showCombatGrid,
                          !g_config.m_showCombatMouseHex,
                          g_config.m_combatShadeLevel, true);
            break;

        case KEYCODE_F8:
            setCombatGrid(g_config.m_showCombatGrid,
                          g_config.m_showCombatMouseHex,
                          !g_config.m_combatShadeLevel, true);
            break;

        case KEYCODE_KP_8:
            m_combatWindow->scrollRollover(-1);
            break;

        case KEYCODE_KP_2:
            m_combatWindow->scrollRollover(1);
            break;

        case KEYCODE_F:
            if (m_creaturePlacement)
                break;
            if ((m_autoCombatOn || g_goSolo)
                    && isComputerAction())
                break;
            {
                army* currentArmy = getCurrentArmy();
                if (currentArmy->m_creatureType == CREATURE_FAERIE_DRAGON
                        && currentArmy->m_monInfo.m_hasSpell) {
                    initiateSpell(
                        static_cast<ESpellId>(currentArmy->m_faerieDragonSpell), 1); /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */
                    if (m_nextAction == g_combatActionCastHeroSpell)
                        m_nextAction = g_combatActionCastCreatureSpell;
                }
            }
            break;

        case KEYCODE_T:
            if (m_creaturePlacement)
                break;
            m_combatWindow->m_heroSubWindows[0]->unShow();
            m_combatWindow->m_heroSubWindows[1]->unShow();
            m_combatWindow->m_creatureSubWindows[0]->unShow();
            m_combatWindow->m_creatureSubWindows[1]->unShow();
            m_combatWindow->m_creatureSubWindows[2]->unShow();
            m_combatWindow->m_creatureSubWindows[3]->unShow();
            g_mouseManager->setPointer(CBT_ARROW_POINTER, mouseManager::COMBAT_SET);
            viewArmy(getCurrentArmy(), 0);
            resetMouse();
            break;
        }
        return MESSAGE_DISPATCH_CONSUME;
    }

    return MESSAGE_DISPATCH_CONSUME;
}

// Original: combatManager::GetHexXY; command.cpp:1638
DC_ADDRESS(0x06ce2c, 0x32)
void combatManager::getHexXY(int hex, int& x, int& y)
{
    x = (m_cells[hex].m_hexUlx + m_cells[hex].m_hexBrx) / 2;
    y = (m_cells[hex].m_hexUly + m_cells[hex].m_hexBry) / 2;
}

// E:\gamedcs\command.cpp:1746. The DC statement table supplies the
// round/stack/obstacle loop spine; Complete inserts the placement-phase
// handoff in front. The DC statement row requires the TurnOffHighlighter
// call in the placement path.
VA(0x00475ed0, 0x32F)
DC_ADDRESS(0x06d060, 0x268)
MAC_ADDRESS(0x083e10, 0x274)  // unique retail body + order-map
void combatManager::resetRound()
{
    m_turnNumber++;
    if (m_creaturePlacement && isComputerAction()
            && (!m_anyActionTaken || m_turnNumber >= 3)) {
        finishCreaturePlacement();

        if (g_remoteOn) {
            CEndPlacementPhaseMsg msg;
            transmitRemoteData(&msg,
                               g_combatControlNetPos[1 - m_currentSide],
                               false, true);
        }
        return;
    }

    turnOffHighlighter(true);

    m_anyActionTaken = 0;
    m_inSecondPhase = 0;
    memset(bCreatureVanish, 0, sizeof(bCreatureVanish));
    bSomeCreaturesVanish = 0;
    m_castleAttackDone = 0;

    for (int side = 0; side < 2; side++) {
        m_dohPlayedThisRound[side] = 0;
        m_yeahPlayedThisRound[side] = 0;
        m_playDoh[side] = 0;
        m_playYeah[side] = 0;
        m_spellsCast[side] = 0;
        m_turnSinceLastEnchanter[side]++;
        for (int slot = 0; slot < 20; slot++) {
            army* stack = &m_armies[side][slot];
            // DC 1788 tests creatureType at +0x34; gridIndex is the distinct
            // field at +0x38.
            if (stack->m_creatureType != CREATURE_NONE)
                stack->resetRound();
        }
    }

    if (bSomeCreaturesVanish)
        makeCreaturesVanish();

    for (TObstacle* obstacle = m_obstacles.begin();
            obstacle != m_obstacles.end(); ++obstacle) {
        if (obstacle->m_duration > 0) {
            obstacle->m_duration--;
            if (obstacle->m_duration == 0) {
                removeObstacle(obstacle - m_obstacles.begin());
                if (obstacle->m_dispelEffect != eSpellEffectNone)
                    spellEffect(obstacle->m_dispelEffect, obstacle->m_hex, 100, false);
            }
        }
    }

    if (!m_creaturePlacement
            && !isQuickCombat()) {
        m_combatWindow->combatMessage(
            (*g_generalText)[GENERAL_TEXT_COMBAT_ROUND], true, false);
    }
    m_lastMovedArmy = NULL;
}

VA(0x00476200, 0xE1)
DC_ADDRESS(0x06d2c8, 0x168)
MAC_ADDRESS(0x084084, 0x238)
void combatManager::autoResolveCombat()
{
    // ai_combat.cpp's free function is __fastcall; its one-use declaration
    // stays at block scope (a file-scope declarator changes command.obj's
    // GetCommand).
    void aiAutoCombat(hero* attackingHero, hero* defendingHero,
                        armyGroup& attackingArmy, armyGroup& defendingArmy,
                        const town* defendingTown, NewmapCell* cell);

    armyGroup localArmies[2];
    int side;
    for (side = 0; side < 2; side++)
        localArmies[side] = *m_armyGroups[side];

    aiAutoCombat(m_heroes[0], m_heroes[1], localArmies[0], localArmies[1],
                   m_defendingTown, m_combatCell);

    for (side = 0; side < 2; side++) {
        for (int slot = 0; slot < m_numArmies[side]; slot++) {
            army* stack = &m_armies[side][slot];
            if (stack->m_numTroops > 0
                    && !stack->is(creatureSiegeWeapon)
                    && stack->m_originalIndex >= 0) {
                stack->m_numTroops =
                    localArmies[side].m_numTroops[stack->m_originalIndex];
                if (stack->m_numTroops == 0)
                    stack->m_monInfo.attributes |= creatureImmobilized;
            }
        }
    }
}

VA(0x004762f0, 0xF6)
DC_ADDRESS(0x06d430, 0xd6)
MAC_ADDRESS(0x0842bc, 0x15c)
int combatManager::checkWin(message* msg)
{
    if (isQuickCombat()
            && m_turnNumber > 30)
        autoResolveCombat();

    if (!combatIsOver())
        return 0;

    m_battleOver = 1;
    m_winner = -1;
    if (isWinner(m_currentSide))
        m_winner = m_currentSide;
    if (isWinner(1 - m_currentSide)) {
        if (m_winner == -1)
            m_winner = 1 - m_currentSide;
        else
            m_winner = -1;
    }

    if (m_sideRetreated[0] || m_sideRetreated[1])
        g_combatRetreated = 1;
    if (m_sideSurrendered[0] || m_sideSurrendered[1])
        g_combatSurrendered = 1;

    doVictory(m_winner);
    msg->m_id = MESSAGE_EXECUTIVE;
    msg->m_codeX = EXECUTIVE_COMMAND_TERMINATE_LOOP;
    return 1;
}

VA(0x004763f0, 0x4D)
DC_ADDRESS(0x06d508, 0x3e)
MAC_ADDRESS(0x084418, 0x98)
bool combatManager::isOutsidePlacementBoundry(int group, int index)
{
    if (group == 0)
        return gridX(index)
            > m_placementBoundaryDepth * 2 + 1;
    return gridX(index)
        < m_placementBoundaryDepth * 2 + 15;
}

// DC command.cpp:1941 selects the two castle-only targets; 1943/1944 checks
// their fortification level inside that guard, ending in one comparison
// return.
VA(0x00476440, 0x50)
DC_ADDRESS(0x06d548, 0x42)
MAC_ADDRESS(0x0844b0, 0x84)
bool combatManager::validWallTarget(TWallTargetId wall)
{
    if (wall == WALL_TARGET_0 || wall == WALL_TARGET_6) {
        if (m_fortificationLevel < eFortificationCastle)
            return false;
    }
    if (wall == WALL_TARGET_7
        && m_fortificationLevel < eFortificationCitadel)
        return false;
    return getWallStrength(wall) > 0;
}

// E:\gamedcs\command.cpp:1964
// THE LADDER, in retail's own test order. -1 (no hex) answers 0. A
// network game in which this side is not under interactive control
// (m_thisNetHasControl clear) short-circuits the whole thing and answers
// the bare hover pair SELECT_ARMY_INFO / CBT_ARROW_POINTER. The two hero
// panels answer SELECT_TENT for the panel that belongs to the side on turn
// and SELECT_ENEMY_TENT for the other, and SELECT_NULL when that side has
// no hero at all. Then the two castle structures GetGridIndex
// answers with pseudo-hexes for, then the real grid.

// VALID_WALL_TARGET IS INLINED THREE TIMES: the fortification guard is
// hoisted ahead of the pseudo-hex test in the 255 and 254 arms, and in the
// wall loop both halves of the predicate are kept, which is why the loop
// body carries the `i == 0 || i == 6` / `i == 7` tier tests verbatim.

// TWO COMPARES look duplicated and are not: `targetSide == currentSide` and
// `bCreaturePlacement` are each tested twice, as two consecutive ifs on the
// same condition.

// THE WALL LOOP breaks on the first row whose hex matches, whether or not
// that row is a legal target.

// SEEDCOMBATPOSITION's `limit` argument is army+0xc4, the speed field of the
// embedded traits record. Dreamcast line rows 1972/2077 retain
// hexcell::HasArmy, 2033 retains ValidHex/InInvisibleColumn, and 2080/2181
// retain army::get_owning_side. One cell receiver serves HasArmy, GetArmy,
// side/slot and move flags; the wall arm writes slot before side, and
// newIndex goes into both tower slots. DC command.cpp:2129 passes
// army::get_controlling_side into the older ShotIsThroughWall signature;
// Complete's helper takes the army instead.
VA(0x00476490, 0x52A)
DC_ADDRESS(0x06d58c, 0x3fa)
MAC_ADDRESS(0x084534, 0x5a4)  // anchor-global
int combatManager::getCommand(int newIndex)
{
    if (newIndex == -1)
        return SELECT_NULL;

    if (g_remoteOn && m_thisNetHasControl == 0)
        return m_cells[newIndex].hasArmy() ? SELECT_ARMY_INFO
                                           : CBT_ARROW_POINTER;

    if (newIndex == COMBAT_HEX_DEFENDER_HERO) {
        if (m_heroes[1])
            return m_currentSide == 1 ? SELECT_TENT
                                     : SELECT_ENEMY_TENT;
        return SELECT_NULL;
    }

    if (newIndex == COMBAT_HEX_ATTACKER_HERO) {
        if (m_heroes[0])
            return m_currentSide == 0 ? SELECT_TENT
                                     : SELECT_ENEMY_TENT;
        return SELECT_NULL;
    }

    army* currentArmy = getCurrentArmy();

    if (m_fortificationLevel >= eFortificationCastle
            && newIndex == COMBAT_HEX_UPPER_TOWER) {
        if (currentArmy->is(creatureCatapult) && m_currentSide == 0
                && !m_creaturePlacement
                && validWallTarget(WALL_TARGET_0)) {
            currentArmy->indexToAttack = newIndex;
            currentArmy->groupToAttack = -1;
            return SELECT_ATTACK_WALL;
        }
        return const_select_tower_info;
    }

    if (m_fortificationLevel >= eFortificationCitadel
            && newIndex == COMBAT_HEX_KEEP) {
        if (currentArmy->is(creatureCatapult) && m_currentSide == 0
                && !m_creaturePlacement
                && validWallTarget(WALL_TARGET_7)) {
            currentArmy->indexToAttack = newIndex;
            currentArmy->groupToAttack = -1;
            return SELECT_ATTACK_WALL;
        }
        return const_select_tower_info;
    }

    if (!validHex(newIndex) || inInvisibleColumn(newIndex))
        return SELECT_NULL;

    currentArmy->groupToAttack = -1;
    currentArmy->indexToAttack = -1;
    hexcell* cell = &m_cells[newIndex];

    if (cell->hasArmy()
            && currentArmy->m_creatureType != CREATURE_CATAPULT) {
        long targetSide;
        army* target = cell->getArmy();
        targetSide = target->getOwningSide();

        if (m_creaturePlacement)
            return SELECT_ARMY_INFO;
        if (target == currentArmy)
            return SELECT_ARMY_INFO;
        if (currentArmy->m_creatureType == CREATURE_FAERIE_DRAGON
                && currentArmy->canCastSpell(newIndex))
            return SELECT_CREATURE_SPELL;
        if (targetSide == m_currentSide && currentArmy->canCastSpell(newIndex))
            return SELECT_CREATURE_SPELL;
        if (targetSide == m_currentSide
                && currentArmy->m_creatureType == CREATURE_FIRST_AID_TENT
                && target->m_topCreatureDamage > 0
                && !target->is(creatureSiegeWeapon))
            return SELECT_FIRST_AID;
        if (targetSide == m_currentSide)
            return SELECT_ARMY_INFO;

        currentArmy->groupToAttack = cell->m_armySide;
        currentArmy->indexToAttack = cell->m_armySlot;

        if (currentArmy->canShoot(NULL)) {
            if (currentArmy->m_creatureType == CREATURE_ARROW_TOWER)
                return SELECT_SPECIAL_ATTACK;
            if (shotIsThroughWall(currentArmy, currentArmy->m_gridIndex,
                                  newIndex)
                    || shotIsNotOptimal(currentArmy, target))
                return SELECT_SPECIAL_ATTACK_BROKEN;
            return SELECT_SPECIAL_ATTACK;
        }
        if (currentArmy->validPath(newIndex, 0))
            return currentArmy->m_creatureType == CREATURE_BALLISTA
                ? SELECT_SPECIAL_ATTACK : SELECT_ATTACK;

        currentArmy->groupToAttack = -1;
        currentArmy->indexToAttack = -1;
        return SELECT_NULL;
    }

    if (currentArmy->is(creatureCatapult)
            && m_fortificationLevel > eFortificationNone
            && m_currentSide == 0
            && !m_creaturePlacement) {
        // The counter is TWallTargetId-typed: it is a wall-target id
        // everywhere it is used.
        for (TWallTargetId wall = WALL_TARGET_0; wall < WALL_TARGET_COUNT;
                wall = TWallTargetId(wall + 1)) {
            if (newIndex == s_wallTargets[wall].m_targetHex) {
                if (validWallTarget(wall)) {
                    currentArmy->indexToAttack = newIndex;
                    currentArmy->groupToAttack = -1;
                    return SELECT_ATTACK_WALL;
                }
                break;
            }
        }
    }

    if (!m_creaturePlacement && currentArmy->canCastResurrect(newIndex))
        return SELECT_CREATURE_SPELL;

    if (!m_creaturePlacement
            || !isOutsidePlacementBoundry(currentArmy->getOwningSide(),
                                             newIndex)) {
        g_searchArray->seedCombatPosition(currentArmy, m_currentSide,
                                          currentArmy->m_monInfo.speed,
                                          m_creaturePlacement, -1);
        if (m_cells[newIndex].m_validMove || m_cells[newIndex].m_frontMove)
            return (currentArmy->is(creatureFlyingArmy)) ? SELECT_FLY
                                                         : SELECT_MOVE;
    }

    if (newIndex == s_wallTargets[WALL_TARGET_6].m_targetHex
            && m_fortificationLevel == eFortificationCastle)
        return const_select_tower_info;
    return SELECT_NULL;
}

// Wall target 7 and the full-castle targets 0/6 call ViewCastleBallista
// separately.
VA(0x004769c0, 0x207)
DC_ADDRESS(0x06d988, 0x1f0)
MAC_ADDRESS(0x084ad8, 0x200)
int combatManager::rightClick(int newIndex)
{
    if (newIndex == COMBAT_HEX_DEFENDER_HERO) {
        if (m_heroes[1]) {
            m_combatWindow->m_heroSubWindows[1]->update(*m_heroes[1], m_heroes[0],
                                                    m_magicTerrain == COMBAT_SPELL_RESTRICTION_NO_CREATURE_SPELLS);
            m_combatWindow->m_heroSubWindows[1]->show();
            g_windowManager->doQuickView(NULL);
            if (g_config.m_combatArmyInfoLevel)
                return 0;
            m_combatWindow->m_heroSubWindows[1]->unShow();
        }
        return 0;
    }

    if (newIndex == COMBAT_HEX_ATTACKER_HERO) {
        if (m_heroes[0]) {
            m_combatWindow->m_heroSubWindows[0]->update(*m_heroes[0], m_heroes[1],
                                                    m_magicTerrain == COMBAT_SPELL_RESTRICTION_NO_CREATURE_SPELLS);
            m_combatWindow->m_heroSubWindows[0]->show();
            g_windowManager->doQuickView(NULL);
            if (g_config.m_combatArmyInfoLevel)
                return 0;
            m_combatWindow->m_heroSubWindows[0]->unShow();
        }
        return 0;
    }

    if (newIndex == s_wallTargets[WALL_TARGET_7].m_targetHex) {
        viewCastleBallista(1);
        return 0;
    }

    if (validHex(newIndex)
            && m_cells[newIndex].hasArmy()) {
        g_mouseManager->setPointer(CBT_ARROW_POINTER, mouseManager::COMBAT_SET);
        viewArmy(m_cells[newIndex].getArmy(), 1);
        resetMouse();
        return 0;
    }
    if (m_fortificationLevel == eFortificationCastle
        && (newIndex == s_wallTargets[WALL_TARGET_0].m_targetHex
            || newIndex == s_wallTargets[WALL_TARGET_6].m_targetHex))
        viewCastleBallista(1);
    return 0;
}

// THE FIVE ORDER CASES all write the same (what, where, how) triple -
// m_nextAction the order code, m_nextActionGridIndex the target hex and
// m_nextActionExtra the companion hex - and only the melee case has a real
// second hex (m_lastMoveToIndex); the rest park -1 there. The move/fly
// arm's extra step is the wide-stack shift: when the destination cell's
// m_frontMove marks it as a tail hex, the anchor moves one column against
// the stack's facing.
VA(0x00476bd0, 0x402)
DC_ADDRESS(0x06db78, 0x2aa)
MAC_ADDRESS(0x084cd8, 0x308)
void combatManager::doCommand(int command)
{
    army* currentArmy = getCurrentArmy();

    switch (command) {
    case SELECT_MOVE:
    case SELECT_FLY:
        m_nextAction = g_combatActionMove;
        m_nextActionGridIndex = m_lastCellIndex;
        if (currentArmy->is(creatureDoubleWide) && m_cells[m_lastCellIndex].m_frontMove)
            m_nextActionGridIndex = m_lastCellIndex - currentArmy->offsetToFront(-1);
        m_nextActionExtra = -1;
        break;

    case SELECT_SPECIAL_ATTACK:
    case SELECT_SPECIAL_ATTACK_BROKEN:
        m_nextAction = AI_ORDER_SHOOT;
        m_nextActionGridIndex = m_lastCellIndex;
        m_nextActionExtra = -1;
        break;

    case SELECT_CREATURE_SPELL:
        m_nextAction = g_combatActionCastCreatureSpell;
        m_nextActionGridIndex = m_lastCellIndex;
        m_nextActionExtra = -1;
        break;

    case SELECT_ATTACK:
        m_nextActionGridIndex = m_lastCellIndex;
        m_nextAction = AI_ORDER_MOVE_AND_ATTACK;
        m_nextActionExtra = m_lastMoveToIndex;
        break;

    case SELECT_TENT:
        if (m_creaturePlacement)
            break;
        {
            int spell = viewSpells();
            if (spell == -1)
                break;
            if (m_spellsCast[m_currentSide] && !m_debugNoSpellLimit) {
                normalDialog(
                    g_generalText->GetText(GENERAL_TEXT_COMBAT_SPELL_ALREADY_CAST),
                    NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                break;
            }
            m_combatWindow->m_heroSubWindows[0]->unShow();
            m_combatWindow->m_heroSubWindows[1]->unShow();
            m_combatWindow->m_creatureSubWindows[0]->unShow();
            m_combatWindow->m_creatureSubWindows[1]->unShow();
            m_combatWindow->m_creatureSubWindows[2]->unShow();
            m_combatWindow->m_creatureSubWindows[3]->unShow();
            g_mouseManager->setPointer(CBT_ARROW_POINTER, mouseManager::COMBAT_SET);
            initiateSpell(static_cast<ESpellId>(spell), 0); /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */
            resetMouse();
        }
        break;

    case const_select_tower_info:
        g_mouseManager->setPointer(CBT_ARROW_POINTER, mouseManager::COMBAT_SET);
        viewCastleBallista(0);
        resetMouse();
        break;

    case SELECT_ARMY_INFO:
        g_mouseManager->setPointer(CBT_ARROW_POINTER, mouseManager::COMBAT_SET);
        if (!validHex(m_lastCellIndex))
            break;
        viewArmy(m_cells[m_lastCellIndex].getArmy(), 0);
        resetMouse();
        break;

    case SELECT_ATTACK_WALL:
        m_nextAction = g_combatActionAttackWall;
        m_nextActionGridIndex = m_lastCellIndex;
        m_nextActionExtra = -1;
        break;

    case SELECT_FIRST_AID:
        m_nextAction = g_combatActionFirstAid;
        m_nextActionGridIndex = m_lastCellIndex;
        m_nextActionExtra = -1;
        break;
    }
}

VA(0x00476fe0, 0x2C4)
DC_ADDRESS(0x06de24, 0x2b4)
MAC_ADDRESS(0x084fe0, 0x2a0)
void combatManager::showEagleEye(int winningGroup, int dialogTimeout)
{
    hero* winner = m_heroes[winningGroup];
    if (!winner)
        return;

    std::string msg;
    std::vector<type_dialog_resource> rewards;
    type_dialog_resource reward;

    std::set<SpellID>::iterator x =
        m_eagleEyeData[winningGroup].begin();
    while (x != m_eagleEyeData[winningGroup].end()) {
        SpellID spell = *x;
        x++;
        reward.m_resource = VICTORY_DIALOG_SPELL_ROW;
        reward.m_qualifier = spell;
        if (rewards.size() == 0) {
            // General text 222 is the "<hero> learns <spell>" opener;
            // its enum name describes those two arguments.
            msg = formatString(g_generalText->GetText(GENERAL_TEXT_EAGLE_EYE_LEARNS_SPELL_FORMAT), winner->m_name,
                                akSpellTraits[spell].m_name);
        } else {
            if (x == m_eagleEyeData[winningGroup].end()
                || rewards.size() == VICTORY_DIALOG_PAGE_SIZE - 1)
                msg += g_generalText->GetText(GENERAL_TEXT_LIST_AND);
            else
                msg += DATA_COMPGEN(0x0066032c, listSeparator, ", ");
            msg += akSpellTraits[spell].m_name;
        }
        rewards.push_back(reward);
        if (rewards.size() == VICTORY_DIALOG_PAGE_SIZE
            || x == m_eagleEyeData[winningGroup].end()) {
            msg += DATA_COMPGEN(0x006603ec, saveExtensionDot, ".");
            launchSample(
                formatString(DATA_COMPGEN(0x00670268, pickupSampleFormat,
                                           "pickup%02d.82M"),
                              sRandom(1, 7))
                    .c_str(),
                -1, 3);
            extendedDialog(msg.c_str(), rewards, -1, -1, dialogTimeout);
            rewards.clear();
        }
    }
}

VA(0x004772b0, 0x1BF)
DC_ADDRESS(0x06e0d8, 0xf0)
MAC_ADDRESS(0x085280, 0x14c)
void combatManager::showLootedArtifacts(
    std::vector<type_artifact>& lootedArtifacts, int dialogTimeout)
{
    type_artifact* artifact = lootedArtifacts.begin();
    std::string msg;
    std::vector<type_dialog_resource> rewards;
    type_dialog_resource reward;

    while (artifact != lootedArtifacts.end()) {
        reward.m_resource = VICTORY_DIALOG_ARTIFACT_ROW;
        reward.m_qualifier =
            (static_cast<unsigned short>(artifact->m_extra) << 16)
            | static_cast<unsigned short>(artifact->m_artifactId);
        rewards.push_back(reward);
        artifact++;
        if (artifact == lootedArtifacts.end()
            || rewards.size() == VICTORY_DIALOG_PAGE_SIZE) {
            launchSample(
                formatString(DATA_COMPGEN(0x00670268, pickupSampleFormat,
                                           "pickup%02d.82M"),
                              sRandom(1, 7))
                    .c_str(),
                -1, 3);
            extendedDialog(g_generalText->GetText(GENERAL_TEXT_COMBAT_CAPTURED_ARTIFACT), rewards, -1, -1,
                            dialogTimeout);
            rewards.clear();
        }
    }
}

// DC command.cpp:2624 assigns min directly to the defender's mana.
// Complete darkens the screen after freeArmies; the older port's earlier
// text drawing and extra results-dialog fade/surface setup are absent.
VA(0x00477470, 0x58C)
DC_ADDRESS(0x06e1c8, 0x6d0)
MAC_ADDRESS(0x0853cc, 0x6e4)
void combatManager::doVictory(int winningGroup)
{
    int lastAliveSideIndex = 1 - winningGroup;
    if (lastAliveSideIndex == LAST_ALIVE_ATTACKER) {
        if (m_heroes[0])
            m_heroes[0]->removeArtifact(ARTIFACT_HOLY_GRAIL);
    } else if (lastAliveSideIndex == LAST_ALIVE_DEFENDER) {
        if (m_heroes[1])
            m_heroes[1]->removeArtifact(ARTIFACT_HOLY_GRAIL);
    } else if (lastAliveSideIndex == LAST_ALIVE_NEITHER) {
        if (m_heroes[0])
            m_heroes[0]->removeArtifact(ARTIFACT_HOLY_GRAIL);
        if (m_heroes[1])
            m_heroes[1]->removeArtifact(ARTIFACT_HOLY_GRAIL);
    }

    for (int side = 0; side < 2; side++) {
        int survivingTroops = 0;
        int lastAliveSlot = -1;
        for (int slot = 0; slot < 20; slot++) {
            army* stack = &m_armies[side][slot];
            if (stack->m_creatureType != CREATURE_NONE && stack->m_numTroops > 0) {
                lastAliveSlot = slot;
                if (stack->m_numTroopsBattleResurrected > 0)
                    stack->m_numTroops -= stack->m_numTroopsBattleResurrected;
                if (stack->m_numTroops < 0)
                    stack->m_numTroops = 0;
                survivingTroops += stack->m_numTroops;
            }
        }
        if (survivingTroops == 0 && lastAliveSlot != -1)
            m_armies[side][lastAliveSlot].m_numTroops = 1;
    }

    // Necromancy. The raise is per DEAD STACK, capped at that stack's own
    // losses, and the hit-point term is the SMALLER of the dead
    // creature's and the raised creature's - so a necromancer never
    // profits from killing something tougher than a skeleton.
    m_raisedCreatureCount = 0;
    if (winningGroup != -1 && m_heroes[winningGroup]) {
        float necromancyFactor = m_heroes[winningGroup]->getNecromancyFactor(1);
        if (necromancyFactor > 0.0f) {
            m_raisedCreatureType =
                m_heroes[winningGroup]->getNecromancyCreature();
            int raisedHitPoints =
                akCreatureTypeTraits[m_raisedCreatureType].hitPoints;
            unsigned char anythingDied = 0;
            for (int slot = 0; slot < 20; slot++) {
                army* stack = &m_armies[lastAliveSideIndex][slot];
                if (stack->m_creatureType == CREATURE_NONE)
                    continue;
                int killed = stack->m_origNumTroops - stack->m_numTroops;
                if (killed <= 0)
                    continue;
                anythingDied = 1;
                int hitPoints =
                    akCreatureTypeTraits[stack->m_creatureType].hitPoints;
                if (hitPoints > raisedHitPoints)
                    hitPoints = raisedHitPoints;
                int raised = static_cast<int>(hitPoints * killed
                                              * necromancyFactor
                                              / raisedHitPoints);
                if (raised > killed)
                    raised = killed;
                m_raisedCreatureCount += raised;
            }
            if (anythingDied && m_raisedCreatureCount < 1)
                m_raisedCreatureCount = 1;
        }
    }

    updateArmyGroup(0);
    updateArmyGroup(1);
    if (m_heroes[1]) {
        m_heroes[1]->setPrimarySkill(ePriSkillAttack, m_originalAttackSkill);
        m_heroes[1]->setPrimarySkill(ePriSkillDefense, m_originalDefenseSkill);
        m_heroes[1]->setPrimarySkill(ePriSkillPower, m_originalPowerSkill);
        if (m_defendingTown) {
            m_heroes[1]->m_mana = min(m_originalMana, m_heroes[1]->m_mana);
        }
    }

    int experience = 0;
    std::vector<type_artifact> lootedArtifacts;
    if (winningGroup != -1) {
        if (m_heroes[winningGroup]) {
            calculateGainedExperience(winningGroup, &experience);
            // The LOCAL human's experience is awarded later, beside the
            // results window; a remote or AI winner gets it here.
            if (!IsLocalHuman[winningGroup])
                m_heroes[winningGroup]->giveExperience(experience, 1, true);
            raiseSkeletons(winningGroup);
            learnSpellFromEagleEye(winningGroup);
            lootDeadHero(winningGroup, lootedArtifacts);
        }
        if (m_heroes[winningGroup])
            m_heroes[winningGroup]->applyBattleWinTemps();
        if (m_heroes[lastAliveSideIndex])
            m_heroes[lastAliveSideIndex]->applyBattleLossTemps();
    } else {
        if (m_heroes[0])
            m_heroes[0]->applyBattleLossTemps();
        if (m_heroes[1])
            m_heroes[1]->applyBattleLossTemps();
    }

    freeArmies();
    if (!isQuickCombat())
        m_combatWindow->combatMessage("", false, false);
    g_mouseManager->m_noChangePointer = 0;
    g_mouseManager->setPointer(CBT_ARROW_POINTER, mouseManager::COMBAT_SET);
    g_mouseManager->showPointer(false);
    // DC command.cpp:2710 follows ShowPointer with this header helper;
    // Complete shares the pointer restoration before its result branches.
    g_mouseManager->enable();
    if (!isQuickCombat()) {
        g_windowManager->m_screenBitmap->Darken(0, 0, WINDOW_SCREEN_WIDTH,
                                                WINDOW_SCREEN_HEIGHT);
        g_windowManager->updateScreen();
    }

    int dialogtimeout = 15000;
    if (g_remoteOn && !g_thisNetGotAdventureControl) {
        g_dialogDeadline = GameTime::get() + dialogtimeout;
    } else {
        g_dialogDeadline = 0;
        dialogtimeout = 0;
    }
    if (g_goSolo)
        g_dialogDeadline = GameTime::get() + 2000;

    if (winningGroup != -1 && m_playerIds[winningGroup] != -1
        && g_game->isLocalHuman(m_playerIds[winningGroup])) {
        {
            TCombatResultsWindow resultsWindow(
                m_heroes[0], m_heroes[1], winningGroup, winningGroup,
                m_defendingTown != NULL, experience);
            g_soundManager->startMP3(
                g_combatResultMusic[g_combatResult], 1, 1);
            resultsWindow.doModal();
        }
        if (m_heroes[winningGroup]) {
            m_heroes[winningGroup]->giveExperience(
                experience, !IsLocalHuman[winningGroup], true);
            showEagleEye(winningGroup, dialogtimeout);
            showLootedArtifacts(lootedArtifacts, dialogtimeout);
        }
    } else if (!g_goSolo) {
        TCombatResultsWindow resultsWindow(
            m_heroes[0], m_heroes[1], lastAliveSideIndex, winningGroup,
            m_defendingTown != NULL, 0);
        g_soundManager->startMP3(
            g_combatResultMusic[g_combatResult], 1, 1);
        resultsWindow.doModal();
    }

    g_dialogDeadline = 0;
}

// m_currentSide is reloaded inside each scan iteration, and the accumulator
// is divided and multiplied before returning.
VA(0x00477a00, 0xB2)
DC_ADDRESS(0x06e898, 0xf8)
MAC_ADDRESS(0x085b14, 0x184)
long combatManager::getSurrenderCost()
{
    long cost = 0;

    for (int slot = 0; slot < 20; ++slot) {
        army* currentArmy = &m_armies[m_currentSide][slot];
        if (currentArmy->isActive()
            && !currentArmy->is(creatureSummoned)
            && currentArmy->m_numTroops
                > currentArmy->m_numTroopsBattleResurrected) {
            cost += (currentArmy->m_numTroops
                     - currentArmy->m_numTroopsBattleResurrected)
                  * akCreatureTypeTraits[currentArmy->m_creatureType].cost[GOLD];
        }
    }

    cost /= 2;
    cost *= m_heroes[m_currentSide]->getSurrenderCostFactor();
    return cost;
}

// E:\gamedcs\command.cpp:2800. Keep the Dreamcast-proven helper boundary:
// Complete expands this sole caller into ProcessCombatMsg and therefore has
// no standalone retail body. Complete also omits the older port's FullUpdate
// after the modal dialog, as it does in the neighbouring retreat path.
DC_ADDRESS(0x06e990, 0x80)
MAC_ADDRESS(0x085c98, 0xd4)
inline int combatManager::doSurrender()
{
    g_surrenderCost = getSurrenderCost();
    sprintf(g_text, g_generalText->GetText(GENERAL_TEXT_COMBAT_SURRENDER_OFFER_FORMAT),
            m_heroes[1 - m_currentSide]->m_name, g_surrenderCost);
    normalDialog(g_text, NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0, -1, 0,
                 -1, 0);
    return g_windowManager->m_dialogReturn == DIALOG_RETURN_ACCEPT;
}

VA(0x00477ac0, 0x95)
DC_ADDRESS(0x06ea10, 0x108)
MAC_ADDRESS(0x085d6c, 0xcc)
void combatManager::checkChangeSelector()
{
    if (isQuickCombat())
        return;

    army* currentArmy = getCurrentArmy();
    if (m_lastMovedArmy == currentArmy)
        return;

    updateGrid(0, 1);
    m_lastMovedArmy = currentArmy;
    if (!currentArmy->is(creatureImmobilized)
            && currentArmy->m_currFrameType != cs_wait) {
        currentArmy->m_currFrameType = cs_wait;
        currentArmy->m_currFrameIndex = 0;
    }
    drawFrame(true, false, false, 0, true, false);
}

VA(0x00477b60, 0xB6)
DC_ADDRESS(0x06eb18, 0xa4)
MAC_ADDRESS(0x085e38, 0xf0)
void combatManager::turnOffSelector(bool drawIt)
{
    if (!m_lastMovedArmy)
        return;

    if (drawIt) {
        resetLimitCreature();
        if (!m_lastMovedArmy->is(creatureImmobilized))
            markCreatureEffect(m_lastMovedArmy->getOwningSide(),
                               m_lastMovedArmy->index);
    }

    m_lastMovedArmy = NULL;
    if (drawIt)
        drawFrame(true, true, false, 0, true, false);
}

VA(0x00477c20, 0x1E4)
DC_ADDRESS(0x06ebbc, 0x15c)
MAC_ADDRESS(0x085f28, 0x258)
void combatManager::checkChangeHighlighter(int currentIndex)
{
    if (isQuickCombat())
        return;
    if (m_battleOver)
        return;

    army* currentArmy;
    if (validHex(currentIndex) && m_cells[currentIndex].hasArmy())
        currentArmy = m_cells[currentIndex].getArmy();
    else
        currentArmy = NULL;

    if (currentArmy && currentArmy->m_gridIndex == m_highlighterIndex)
        return;

    resetLimitCreature();
    if (m_highlighterOn) {
        if (m_cells[m_highlighterIndex].hasArmy())
            markCreatureEffect(m_cells[m_highlighterIndex].m_armySide,
                               m_cells[m_highlighterIndex].m_armySlot);
        m_highlighterOn = 0;
        m_highlighterIndex = -1;
    }

    if (currentArmy) {
        m_highlighterIndex = currentArmy->m_gridIndex;
        m_highlighterOn = 1;
        if (currentArmy->m_stdIcon->IsValidSeq(cs_fidget)
                && currentArmy->m_currFrameType != cs_fidget) {
            currentArmy->m_currFrameType = cs_fidget;
            currentArmy->m_currFrameIndex = 0;
        } else if (currentArmy->m_currFrameType != cs_wait) {
            currentArmy->m_currFrameType = cs_wait;
            currentArmy->m_currFrameIndex = 0;
        }
        int slot = currentArmy->index;
        markCreatureEffect(currentArmy->getOwningSide(), slot);
    }

    drawFrame(true, true, false, 0, true, false);
}

VA(0x00477e10, 0xC2)
DC_ADDRESS(0x06ed18, 0xa4)
MAC_ADDRESS(0x086180, 0xfc)
void combatManager::turnOffHighlighter(bool drawIt)
{
    if (!m_highlighterOn)
        return;

    if (drawIt) {
        resetLimitCreature();
        markCreatureEffect(m_cells[m_highlighterIndex].m_armySide,
                           m_cells[m_highlighterIndex].m_armySlot);
    }

    m_highlighterOn = 0;
    m_highlighterIndex = -1;
    if (drawIt)
        drawFrame(true, true, false, 0, true, false);
}

// Complete-only bool is inferred from exclusively 0/1 returns. Mac retains
// this tower-turn helper; its sole caller is main, which inlines it (hence
// the inline definition). It exits early on a false computer-action policy.
MAC_ADDRESS(0x08627c, 0x10c)
inline bool combatManager::automateTower()
{
    if (m_fortificationLevel < eFortificationCitadel)
        return false;

    army* currentArmy = getCurrentArmy();
    if (currentArmy->m_creatureType != CREATURE_ARROW_TOWER)
        return false;

    int wall;
    switch (currentArmy->m_gridIndex) {
    case COMBAT_HEX_LOWER_TOWER:
        wall = 13;
        break;
    case COMBAT_HEX_KEEP:
        wall = 14;
        break;
    case COMBAT_HEX_UPPER_TOWER:
        wall = 5;
        break;
    }

    if (m_wallLevel[wall] == 0) {
        currentArmy->m_monInfo.attributes |= creatureImmobilized;
        m_nextAction = AI_ORDER_NONE;
        return true;
    }
    if (!isComputerAction())
        return false;
    chooseArrowTowerAction();
    resetMouse();
    return true;
}

// E:\gamedcs\command.cpp:3038, the Dreamcast roster's CheckGetAIMove slot.
// get_surrender_cost is inlined here (its standalone copy is retained);
// IsActive and the canonical surrender helper remain source calls.
// FullUpdate after each dialog is DC-only.
VA(0x00477ee0, 0x3E5)
DC_ADDRESS(0x06ee60, 0x338)
MAC_ADDRESS(0x086388, 0x3c4)  // exhaustive command order-map + call graph
void combatManager::checkGetAIMove()
{
    unsigned char isHuman = 0;
    if (m_playerIds[m_currentSide] >= 0
            && g_game->isHuman(m_playerIds[m_currentSide]))
        isHuman = 1;

    if (!m_creaturePlacement && aiCheckRetreat()) {
        unsigned char proceed = 1;
        if (isHuman) {
            if (m_autoRetreatOn) {
                std::string result = formatString(
                    (*g_generalText)[GENERAL_TEXT_COMBAT_RETREAT_OVERWHELMED_FORMAT], m_heroes[m_currentSide]->m_name);
                normalDialog(result.c_str(), NORMAL_DIALOG_YESNO, -1, -1, -1, 0,
                             -1, 0, -1, 0, -1, 0);
                if (g_windowManager->m_dialogReturn
                        == DIALOG_RETURN_DECLINE) {
                    proceed = 0;
                    m_autoRetreatOn = proceed;
                }
            } else {
                proceed = 0;
            }
        }

        if (proceed) {
            long combatValue = 0;
            if (m_heroes[1 - m_currentSide] && m_heroes[m_currentSide]) {
                for (int slot = 0; slot < 20; ++slot) {
                    army* currentArmy = &m_armies[m_currentSide][slot];
                    if (currentArmy->isActive()) {
                        combatValue +=
                            akCreatureTypeTraits[currentArmy->m_creatureType].cost[GOLD]
                            * currentArmy->m_numTroops;
                    }
                }

                g_surrenderCost = getSurrenderCost();
                if ((!m_defendingTown || m_currentSide == 0)
                        && g_game->m_players[m_playerIds[m_currentSide]].m_resources[GOLD]
                            >= g_surrenderCost + 2500
                        && combatValue > g_surrenderCost + 2500) {
                    std::string msg;
                    if (isHuman) {
                        msg = formatString((*g_generalText)[GENERAL_TEXT_COMBAT_SAVE_ARMY_PROMPT_FORMAT],
                                            m_heroes[m_currentSide]->m_name,
                                            g_surrenderCost);
                        normalDialog(msg.c_str(), NORMAL_DIALOG_YESNO, -1, -1,
                                     GOLD, g_surrenderCost, -1, 0, -1, 0,
                                     -1, 0);
                        if (g_windowManager->m_dialogReturn
                                == DIALOG_RETURN_ACCEPT) {
                            m_nextAction = g_combatActionSurrender;
                            m_nextActionExtra = g_surrenderCost;
                            return;
                        }
                    }
                }
            }

            m_nextAction = g_combatActionRetreat;
            return;
        }
    }

    doCompAI(m_currentSide);
}

// E:\gamedcs\command.cpp:3131
VA(0x004782d0, 0x5B5)
DC_ADDRESS(0x06f198, 0x45c)
MAC_ADDRESS(0x08674c, 0x5ac)  // exhaustive command order-map + body MAC_ABSTRACTION_FROM(tokens1:839c88458f96,27.4105): hasBuilding preserves the getBuildingMask accessor beneath the restored town-gate call; its expanded 64-bit return changes PPC allocation.
void combatManager::getControl()
{
    m_lastCellIndex = -1;
    m_lastCommand = -99;

    if (!m_autoCombatOn && !g_goSolo)
        g_inputManager->flush();

    if (m_status == STATUS_ACTIVE
            && !isQuickCombat())
        g_mouseManager->setPointer(CBT_ARROW_POINTER, mouseManager::COMBAT_SET);

    checkChangeSelector();

    // The repeated integer zero is spelled once.
    int zero = 0;

    if (g_remoteOn != zero
            && m_playerIds[0] != -1
            && m_playerIds[1] != -1
            && g_game->isHuman(m_playerIds[1])
            && (g_game->isHuman(m_playerIds[0]) || m_playerIds[1] != zero)
            && m_playerIds[m_currentSide] >= zero
            && g_game->isHuman(m_playerIds[m_currentSide])
            && !g_game->isLocalHuman(m_playerIds[m_currentSide]))
        m_thisNetHasControl = zero;
    else
        m_thisNetHasControl = 1;

    if (m_combatWindow && m_combatWindow->m_controlSubWindow) {
        if ((m_autoCombatOn != zero || g_goSolo)
                && isComputerAction()) {
            static_cast<type_combat_sub_window*>(
                m_combatWindow->m_controlSubWindow)->disableAllButtons();
            if (m_autoCombatOn && IsHuman[m_currentSide]) {
                m_combatWindow->widgetClearStatus(
                    0x7d4, 0x1000);
                m_combatWindow->widgetSetStatus(
                    0x7d4, 0x10);
            }
        } else if (m_playerIds[m_currentSide] >= zero
                && g_game->isLocalHuman(m_playerIds[m_currentSide])) {
            m_combatWindow->broadcastMessage(
                MESSAGE_WIDGET, 0x0d,
                0x7d0, m_playerIds[m_currentSide]);

            if (!m_heroes[1 - m_currentSide] || !m_heroes[m_currentSide]
                    || (m_defendingTown && m_currentSide == 1))
                m_combatWindow->widgetSetStatus(
                    0x7d1, 0x1000);
            else
                m_combatWindow->widgetClearStatus(
                    0x7d1, 0x1000);

            if (!m_heroes[m_currentSide]
                    || (m_currentSide == 1 && m_defendingTown
                        && (m_defendingTown->m_type != TOWN_STRONGHOLD
                            || !m_defendingTown->hasBuilding(
                                SPECIAL_BUILDING_ID, true))))
                m_combatWindow->widgetSetStatus(
                    0x7d2, 0x1000);
            else
                m_combatWindow->widgetClearStatus(
                    0x7d2, 0x1000);

            m_combatWindow->widgetClearStatus(
                0x7d3, 0x1000);
            m_combatWindow->widgetClearStatus(
                0x7d4, 0x10);

            if (IsHuman[0] && IsHuman[1])
                m_combatWindow->widgetSetStatus(
                    0x7d4, 0x1000);
            else
                m_combatWindow->widgetClearStatus(
                    0x7d4, 0x1000);

            if (m_creaturePlacement) {
                m_combatWindow->widgetClearStatus(
                    0x8fc, 0x1000);
                m_combatWindow->widgetClearStatus(
                    0x7802, 0x1000);
            } else {
                m_combatWindow->widgetClearStatus(
                    0x7d6, 0x1000);
                m_combatWindow->widgetClearStatus(
                    0x7d7, 0x1000);

                if ((!m_spellsCast[m_currentSide] || m_debugNoSpellLimit)
                        && m_heroes[m_currentSide]
                        && m_heroes[m_currentSide]->isWieldingArtifact(zero)
                        && !m_creaturePlacement)
                    m_combatWindow->widgetClearStatus(
                        0x7d8, 0x1000);
                else
                    m_combatWindow->widgetSetStatus(
                        0x7d8, 0x1000);

                if (isInSecondPhase() || m_creaturePlacement)
                    m_combatWindow->widgetSetStatus(
                        0x7d9, 0x1000);
                else
                    m_combatWindow->widgetClearStatus(
                        0x7d9, 0x1000);

                if (m_creaturePlacement)
                    m_combatWindow->widgetSetStatus(
                        0x7d9, 0x1000);
                else
                    m_combatWindow->widgetClearStatus(
                        0x7da, 0x1000);
            }

            m_combatWindow->drawWindow(
                zero, WINDOW_ALL_WIDGETS_LOW, WINDOW_ALL_WIDGETS_HIGH);
            g_windowManager->updateScreen(zero, 556, 800, 44);
        } else {
            static_cast<type_combat_sub_window*>(
                m_combatWindow->m_controlSubWindow)->disableAllButtons();
        }
    }

    resetMouse();
    m_nextAction = zero;
    doSpellAI();
}

VA(0x00478890, 0x6E)
DC_ADDRESS(0x06f5f4, 0x70)
MAC_ADDRESS(0x086cf8, 0xb4)
void combatManager::resetMouse()
{
    if (isQuickCombat())
        return;

    if (m_thisNetHasControl && m_playerIds[m_currentSide] >= 0
            && g_game->isHuman(m_playerIds[m_currentSide])) {
        m_lastCellIndex = -1;
        if (m_combatWindow)
            m_combatWindow->clearCombatMessages();
        g_inputManager->forceMouseMove();
        return;
    }

    g_mouseManager->setPointer(CBT_ARROW_POINTER, mouseManager::COMBAT_SET);
}

// Original process_move_then_attack, DC command.cpp:3365: message& msg,
// forwarded to CheckWin.
VA(0x00478900, 0x290)
DC_ADDRESS(0x06f664, 0x1c0)
MAC_ADDRESS(0x086dac, 0x1f8)
unsigned char combatManager::processMoveThenAttack(message& msg)
{
    army* currentArmy = getCurrentArmy();
    int oldGridIndex = currentArmy->m_gridIndex;
    int oldFacing = currentArmy->m_facing;

    resetCyclingCreatures();
    currentArmy->m_joustBonus = 0;
    if (m_nextActionExtra != -1 && oldGridIndex != m_nextActionExtra) {
        if (currentArmy->moveTo(m_nextActionExtra, false)) {
            if (!currentArmy->is(creatureImmobilized))
                currentArmy->attackHex(m_nextActionGridIndex, false);
        }
    } else {
        if (!currentArmy->is(creatureImmobilized))
            currentArmy->attackHex(m_nextActionGridIndex, false);
        memset(m_obstacleAttackVisited, 0, COMBAT_GRID_CELLS);
        currentArmy->checkObstacleAttacks(false);
    }

    currentArmy->m_monInfo.attributes |= creatureDone;
    currentArmy->m_joustBonus = 0;
    if (m_nextActionExtra != -1 && oldGridIndex != m_nextActionExtra
            && (currentArmy->m_creatureType == army::ARMY_CREATURE_HARPY
                || currentArmy->m_creatureType
                       == army::ARMY_CREATURE_HARPY_HAG)
            && !currentArmy->is(creatureImmobilized)
            && !currentArmy->isIncapacitated()) {
        currentArmy->moveTo(oldGridIndex, false);
    }

    if (oldFacing != currentArmy->m_facing
            && !currentArmy->is(creatureImmobilized)) {
        currentArmy->setupAnimation();
        currentArmy->turn(true);
    }

    if (checkWin(&msg)) {
        g_processingCombatAction = 0;
        resetMouse();
        return 1;
    }

    checkApplyGoodMorale(m_actingSide, m_actingSlot);
    resetCycleTimers();
    return 0;
}

// Retail +0x61 scales the first-aid factor by the float 25.0 (0x63b76c).
VA(0x00478b90, 0x1E5)
DC_ADDRESS(0x06f824, 0x160)
MAC_ADDRESS(0x086fa4, 0x22c)
void combatManager::processFirstAid(army* currentArmy)
{
    if (validHex(m_nextActionGridIndex)) {
        army* targetArmy = m_cells[m_nextActionGridIndex].getArmy();
        int maximum = sRandom(
            1, static_cast<int>(
                   currentArmy->getController()->getFirstAidFactor()
                   * 25.0f));
        int result = targetArmy->m_topCreatureDamage;
        result = min(maximum, result);
        targetArmy->m_topCreatureDamage -= result;
        currentArmy->m_monInfo.attributes |= creatureDone;

        if (!isQuickCombat()) {
            SAMPLE2 sample = loadPlaySample(
                DATA_COMPGEN(0x00660a94, regenerSampleName,
                             "Regener.wav"));
            std::string text = formatString(
                g_generalText->GetText(GENERAL_TEXT_FIRST_AID_HEAL_FORMAT), currentArmy->getName(),
                targetArmy->getName(), result);
            m_combatWindow->combatMessage(text.c_str(), true, false);
            spellEffect(eSpellEffectRegeneration, targetArmy, 100, false);
            waitEndSample(sample, -1);
        }
    }
}

// E:\gamedcs\command.cpp:3461. The DC statement table fixes the local roles,
// switch domain and source calls; ResetMouse, ResetCycleTimers and
// CheckChangeSelector are inlined here. GetName -> GetArmyName,
// timer/selector calls and the text-resource getters stay; DC3653's max is
// the library's reference selector (std::max). DC3625's extra FullUpdate in
// the surrender-error arm is absent in Complete, and testRaiseDoor is
// called here. Original DC public
// ?ProcessNextAction@combatManager@@QAAHAAUmessage@@_N@Z proves bool
// automaticTurn.
VA(0x00478d80, 0x1054)
DC_ADDRESS(0x06f984, 0x82a)
MAC_ADDRESS(0x0871d0, 0xb3c)  // anchor-callee exhaustive + single-fn gap
int combatManager::processNextAction(message& msg, bool automaticTurn)
{
    if (!isQuickCombat()) {
        m_combatWindow->clearCombatMessages();
        m_combatWindow->m_heroSubWindows[0]->unShow();
        m_combatWindow->m_heroSubWindows[1]->unShow();
        m_combatWindow->m_creatureSubWindows[0]->unShow();
        m_combatWindow->m_creatureSubWindows[1]->unShow();
        m_combatWindow->m_creatureSubWindows[2]->unShow();
        m_combatWindow->m_creatureSubWindows[3]->unShow();
    }

    g_processingCombatAction = 1;
    if (!isQuickCombat()) {
        if (m_nextAction)
            g_mouseManager->setPointer(CBT_ARROW_POINTER, mouseManager::COMBAT_SET);
        updateMouseGrid(-1, 1);
        memset(m_curDrawGridShade, 0, sizeof(m_curDrawGridShade));
        if (updateGrid(0, 0))
            drawFrame(true, false, false, 0, true, false);
    }

    if (m_thisNetHasControl && g_remoteOn
            && m_playerIds[0] >= 0 && m_playerIds[1] >= 0
            && g_game->isHuman(m_playerIds[1])
            && g_game->isHuman(m_playerIds[0])) {
        int seed = GameTime::get();
        sRand(seed);
        CCombatMainMsg combatMsg(m_nextAction, m_nextActionExtra, m_nextActionGridIndex, m_nextActionGridIndex2,
                                 seed);
        g_logFile.log(
            DATA_COMPGEN(0x00670278, sendingCombatActionLog,
                         "Sending action [%d]--> [%d,%d,%d]"),
            m_nextAction, m_nextActionExtra, m_nextActionGridIndex, m_nextActionGridIndex2);
        if (!transmitRemoteData(&combatMsg,
                                g_combatControlNetPos[1 - m_currentSide],
                                false, true))
            shutDown(NULL);
    }

    army* currentArmy = getCurrentArmy();
    int returnValue = 0;

    if (checkWin(&msg)) {
        g_processingCombatAction = 0;
        resetMouse();
        return 1;
    }

    switch (m_nextAction) {
    case g_combatActionCastHeroSpell:
        m_anyActionTaken = 1;
        resetCyclingCreatures();
        // The pending-action payload is an int slot (DC CCombatMainMsg
        // m_nextActionExtra) crossing into CastSpell's DC-proven SpellID.
        castSpell(static_cast<SpellID>(m_nextActionExtra) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */,
                  m_nextActionGridIndex, 0, m_nextActionGridIndex2, eMasteryNone, 3);
        if (currentArmy->m_numTroops <= 0)
            returnValue = 1;
        resetCycleTimers();
        break;

    case g_combatActionMove:
        m_anyActionTaken = 1;
        resetCyclingCreatures();
        currentArmy->moveTo(m_nextActionGridIndex, true);
        currentArmy->m_joustBonus = 0;
        currentArmy->m_monInfo.attributes |= creatureDone;
        if (checkWin(&msg)) {
            g_processingCombatAction = 0;
            resetMouse();
            return 2;
        }
        checkApplyGoodMorale(m_actingSide, m_actingSlot);
        returnValue = 1;
        resetCycleTimers();
        break;

    case AI_ORDER_SHOOT:
        m_anyActionTaken = 1;
        resetCyclingCreatures();
        currentArmy->attackHex(m_nextActionGridIndex, true);
        currentArmy->m_monInfo.attributes |= creatureDone;
        if (checkWin(&msg)) {
            g_processingCombatAction = 0;
            resetMouse();
            return 2;
        }
        if (currentArmy->m_creatureType != CREATURE_ARROW_TOWER) {
            checkApplyGoodMorale(m_actingSide, m_actingSlot);
            memset(m_obstacleAttackVisited, 0, COMBAT_GRID_CELLS);
            currentArmy->checkObstacleAttacks(false);
        }
        returnValue = 1;
        resetCycleTimers();
        break;

    case g_combatActionCastCreatureSpell:
        m_anyActionTaken = 1;
        resetCyclingCreatures();
        currentArmy->castSpell(m_nextActionGridIndex);
        currentArmy->m_monInfo.attributes |= creatureDone;
        checkApplyGoodMorale(m_actingSide, m_actingSlot);
        returnValue = 1;
        resetCycleTimers();
        break;

    case AI_ORDER_MOVE_AND_ATTACK:
        m_anyActionTaken = 1;
        if (processMoveThenAttack(msg))
            return 2;
        returnValue = 1;
        break;

    case g_combatActionRetreat:
        if ((m_heroes[0] && m_heroes[0]->isWieldingArtifact(ARTIFACT_SHACKLES_OF_WAR))
                || (m_heroes[1] && m_heroes[1]->isWieldingArtifact(ARTIFACT_SHACKLES_OF_WAR))) {
            sprintf(g_text, (*g_generalText)[GENERAL_TEXT_SHACKLES_PREVENT_RETREAT_FORMAT],
                    m_heroes[m_currentSide]->m_name);
            normalDialog(g_text, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0,
                         -1, 0, -1, 0);
        } else {
            m_anyActionTaken = 1;
            m_sideRetreated[m_currentSide] = 1;
            resetCycleTimers();
        }
        break;

    case g_combatActionSurrender:
        if ((m_heroes[0] && m_heroes[0]->isWieldingArtifact(ARTIFACT_SHACKLES_OF_WAR))
                || (m_heroes[1] && m_heroes[1]->isWieldingArtifact(ARTIFACT_SHACKLES_OF_WAR))) {
            sprintf(g_text, (*g_generalText)[GENERAL_TEXT_SHACKLES_PREVENT_SURRENDER_FORMAT],
                    m_heroes[m_currentSide]->m_name);
            normalDialog(g_text, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0,
                         -1, 0, -1, 0);
        } else {
            m_anyActionTaken = 1;
            m_sideSurrendered[m_currentSide] = 1;
            g_game->m_players[m_playerIds[m_currentSide]].m_resources[GOLD] -= m_nextActionExtra;
            g_game->m_players[m_playerIds[1 - m_currentSide]].m_resources[GOLD] += m_nextActionExtra;
            resetCycleTimers();
        }
        break;

    case g_combatActionDefend:
        if (!currentArmy->is(creatureDone | creatureDefending)) {
            currentArmy->m_monInfo.attributes |= creatureDone;
            if (m_creaturePlacement || currentArmy->is(creatureSiegeWeapon))
                currentArmy->m_defendBonus = 0;
            else {
                std::string message;
                currentArmy->m_monInfo.attributes |= creatureDefending;
                currentArmy->m_defendBonus = std::max(
                    currentArmy->m_monInfo.defenseSkill * 20 / 100, 1);

                if (currentArmy->m_numTroops == 1)
                    message = formatString((*g_generalText)[GENERAL_TEXT_COMBAT_DEFEND_ONE_FORMAT],
                                            currentArmy->getName(),
                                            currentArmy->m_defendBonus);
                else
                    message = formatString((*g_generalText)[GENERAL_TEXT_COMBAT_DEFEND_MANY_FORMAT],
                                            currentArmy->getName(),
                                            currentArmy->m_defendBonus);
                m_combatWindow->combatMessage(message.c_str(), true, false);
            }
            currentArmy->m_monInfo.defenseSkill += currentArmy->m_defendBonus;
        }
        memset(m_obstacleAttackVisited, 0, COMBAT_GRID_CELLS);
        currentArmy->checkObstacleAttacks(false);
        returnValue = 1;
        break;

    case g_combatActionWait:
        currentArmy->m_monInfo.attributes |= creatureWaiting;
        if (!m_creaturePlacement) {
            std::string message;
            if (currentArmy->m_numTroops == 1)
                message = formatString((*g_generalText)[GENERAL_TEXT_COMBAT_WAIT_ONE_FORMAT],
                                        currentArmy->getName());
            else
                message = formatString((*g_generalText)[GENERAL_TEXT_COMBAT_WAIT_MANY_FORMAT],
                                        currentArmy->getName());
            m_combatWindow->combatMessage(message.c_str(), true, false);
        }
        memset(m_obstacleAttackVisited, 0, COMBAT_GRID_CELLS);
        currentArmy->checkObstacleAttacks(false);
        returnValue = 1;
        break;

    case g_combatActionAttackWall:
        resetCyclingCreatures();
        m_anyActionTaken = 1;
        currentArmy->attackWall(m_nextActionGridIndex);
        currentArmy->m_monInfo.attributes |= creatureDone;
        checkApplyGoodMorale(m_actingSide, m_actingSlot);
        returnValue = 1;
        resetCycleTimers();
        break;

    case g_combatActionFirstAid:
        processFirstAid(currentArmy);
        returnValue = 1;
        break;

    case AI_ORDER_NONE:
        currentArmy->m_monInfo.attributes |= creatureDone;
        returnValue = 1;
        break;
    }

    m_nextAction = 0;
    if (checkWin(&msg)) {
        g_processingCombatAction = 0;
        resetMouse();
        return 2;
    }

    testRaiseDoor();
    if (returnValue) {
        while (!nextArmy(true)) {
            resetRound();
        }
    }
    checkChangeSelector();
    updateArmyLuckAndMorale();
    g_processingCombatAction = 0;
    resetMouse();
    return 1;
}

VA(0x00479de0, 0x14F)
DC_ADDRESS(0x0701b0, 0x10a)
MAC_ADDRESS(0x087d0c, 0x164)
void combatManager::resetCyclingCreatures()
{
    int cyclingCreatures = 0;
    for (int side = 0; side < 2; side++) {
        for (int slot = 0; slot < m_numArmies[side]; slot++) {
            army* stack = &m_armies[side][slot];
            if (!stack->is(creatureImmobilized)
                    && stack->m_currFrameType == cs_fidget) {
                cyclingCreatures++;
                markCreatureEffect(side, slot);
            }
        }
    }

    if (cyclingCreatures) {
        computeMaxExtent();
        for (int side = 0; side < 2; side++) {
            for (int slot = 0; slot < m_numArmies[side]; slot++) {
                army* stack = &m_armies[side][slot];
                if (!stack->is(creatureImmobilized)) {
                    stack->m_currFrameType = cs_wait;
                    stack->m_currFrameIndex = 0;
                    stack->m_lastFidgetTime = GameTime::get();
                }
            }
        }
        cmbtHeroLastFidgetTime[0] =
            cmbtHeroLastFidgetTime[1] = GameTime::get();
        drawFrame(true, true, false, 0, true, false);
    }
}

VA(0x00479f30, 0x8B)
DC_ADDRESS(0x0702bc, 0xda)
MAC_ADDRESS(0x087e70, 0xa4)
void combatManager::resetCycleTimers()
{
    unsigned long now = GameTime::get();
    cmbtHeroLastFidgetTime[0] = now;
    cmbtHeroLastFidgetTime[1] = now;

    for (int side = 0; side < 2; side++) {
        for (int slot = 0; slot < m_numArmies[side]; slot++) {
            army* stack = &m_armies[side][slot];
            if (stack->m_monFrameInfo.m_fidgetFrequency > 51) {
                stack->m_lastFidgetTime =
                    now + 2 * random(50, stack->m_monFrameInfo.m_fidgetFrequency)
                        - stack->m_monFrameInfo.m_fidgetFrequency;
            }
        }
    }
}

// Original: combatManager::SetCombatViewArmy; command.cpp:3819
// Inlined in ProcessCombatMsg's F5 arm: preference write, frame refresh and
// WritePrefs.
DC_ADDRESS(0x070398, 0x28)
MAC_ADDRESS(0x087f14, 0x44)
void combatManager::setCombatViewArmy(int newCombatViewArmy)
{
    g_config.m_combatArmyInfoLevel = newCombatViewArmy;
    drawFrame(true, false, false, 0, true, false);
    writePrefs();
}

VA(0x00479fc0, 0x131)
DC_ADDRESS(0x0703c0, 0xb4)
MAC_ADDRESS(0x087f58, 0xec)
void combatManager::setCombatGrid(int combatShowEntireGrid,
                                  int combatShowMouseHex,
                                  int combatGridLevel,
                                  bool drawItNow)
{
    if (g_config.m_showCombatGrid == combatShowEntireGrid
            && g_config.m_showCombatMouseHex == combatShowMouseHex
            && g_config.m_combatShadeLevel == combatGridLevel)
        return;

    updateMouseGrid(-1, 0);
    g_config.m_showCombatGrid = combatShowEntireGrid;
    g_config.m_showCombatMouseHex = combatShowMouseHex;
    g_config.m_combatShadeLevel = combatGridLevel;

    m_backgroundDrawn = 0;
    if (combatGridLevel)
        setupGridForArmy(getCurrentArmy());
    if (drawItNow)
        drawFrame(true, false, false, 0, true, false);
    resetMouse();
    writePrefs();
}

// THE FIZZLE TAIL. ComputeMaxExtent refreshes m_extent and
// AddArmy hands it to the window manager as (left, top,
// right-left+1, bottom-top+1) - which is what fixes their roles as a
// left/top/right/bottom rectangle. The save/redraw/fizzle triple around
// DrawFrame(0,0,0,0,1,0) is what makes a mid-combat summon appear.
// DC command.cpp:3906/3910 calls WinMgr.h's const-SLimitData-reference
// overloads.
VA(0x0047a100, 0x1CD)
DC_ADDRESS(0x070474, 0x1dc)
MAC_ADDRESS(0x088044, 0x2f0)
army* combatManager::addArmy(int side, int monType, int monQty,
                             int gridIndex, int setAttributes,
                             int fizzleItIn)
{
    long replaced = 0;
    int slot = -1;
    { for (long candidate = 0; candidate < 20; candidate++) {
        const army* stack = &m_armies[side][candidate];
        if (stack->m_creatureType == -1) {
            slot = candidate;
            break;
        }
        if (stack->m_numTroops == 0
                && stack->is(creatureImmobilized) && stack->is(creatureSummoned)) {
            slot = candidate;
            replaced = 1;
            break;
        }
    } }
    if (slot == -1 || m_cells[gridIndex].hasArmy())
        return NULL;

    army* newArmy = &m_armies[side][slot];
    newArmy->init(monType, monQty, m_heroes[side], side, slot, gridIndex,
                  -1);
    newArmy->loadResources();
    newArmy->m_monInfo.attributes |= setAttributes;
    if (!replaced)
        m_numArmies[side]++;

    if (fizzleItIn
            && !isQuickCombat()) {
        resetLimitCreature();
        markCreatureEffect(side, slot);
        computeMaxExtent();
        g_windowManager->saveFizzleSourceX(m_extent);
        drawFrame(false, false, false, 0, true, false);
        g_windowManager->fizzleForwardX(m_extent, 75);
    }
    return newArmy;
}

VA(0x0047a2d0, 0xA7)
DC_ADDRESS(0x070650, 0xc4)
MAC_ADDRESS(0x088334, 0xe0)
std::string combatManager::getTowerString(TWallSection wall, long archers,
                                          long skill) const
{
    if (m_wallLevel[wall] <= 0) {
        return formatString(
            g_generalText->GetText(GENERAL_TEXT_COMBAT_WALL_DESTROYED_FORMAT),
            s_wallTraits[m_defendingTown->m_type][wall].m_name);
    }

    return formatString(
        g_generalText->GetText(GENERAL_TEXT_COMBAT_WALL_STATUS_FORMAT),
        s_wallTraits[m_defendingTown->m_type][wall].m_name,
        skill, archers * 2, archers * 3);
}

VA(0x0047a380, 0x180)
DC_ADDRESS(0x070714, 0x10a)
MAC_ADDRESS(0x088414, 0x190)
void combatManager::viewCastleBallista(int isQuickInfo)
{
    if (m_fortificationLevel < eFortificationCitadel)
        return;

    std::string msg;
    int numArchers;
    int skill;
    m_defendingTown->calcNumLevelArchers(&numArchers, &skill);
    msg = getTowerString(eWallSectionMainBuilding,
                           numArchers, skill);
    if (m_fortificationLevel >= eFortificationCastle) {
        msg += getTowerString(eWallSectionUpperTower,
                                (numArchers + 1) / 2, skill);
        msg += getTowerString(eWallSectionLowerTower,
                                (numArchers + 1) / 2, skill);
    }

    normalDialog(msg.c_str(),
                 isQuickInfo ? NORMAL_DIALOG_POPUP : NORMAL_DIALOG_DEFAULT,
                 -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
}

VA(0x0047a500, 0x164)
DC_ADDRESS(0x070820, 0xfe)
MAC_ADDRESS(0x0885a4, 0x16c)
bool combatManager::handleCombatPlayerDrop(unsigned long dpid, message& msg)
{
    int gamePos = g_game->getGamePosFromDPID(dpid);
    if (gamePos == -1)
        return false;

    if (gamePos != m_playerIds[0] && gamePos != m_playerIds[1]) {
        handlePlayerDrop(dpid);
        return false;
    }

    if (gamePos == m_playerIds[0]) {
        normalDialogTimeOut(
            g_generalText->GetText(GENERAL_TEXT_COMBAT_LOCAL_PLAYER_DROPPED),
            NORMAL_DIALOG_DEFAULT, 15000, -1, -1, -1, 0, -1, 0, -1, -1, 0);
        msg.m_id = MESSAGE_EXECUTIVE;
        msg.m_codeX = EXECUTIVE_COMMAND_TERMINATE_LOOP;
        return true;
    }

    normalDialogTimeOut(
        g_generalText->GetText(GENERAL_TEXT_COMBAT_REMOTE_PLAYER_DROPPED),
        NORMAL_DIALOG_DEFAULT, 15000, -1, -1, -1, 0, -1, 0, -1, -1, 0);
    m_sideRetreated[1] = 1;
    resetCycleTimers();
    checkWin(&msg);
    return true;
}
