#include "terrain.h"
#include "va.h"

#include <set>
#include <stdio.h>

#include "hero.h"
#include "cmbtmgr.h"
#include "netmsg.h"
#include "remote.h"
#include "winmgr.h"

#include "combatcontrolsubwindow.h"
#include "combatoptionswindow.h"
#include "combatresultswindow.h"
#include "combatwindow.h"
#include "command.h"
#include "creaturetype.h"
#include "drawing.h"
#include "findpath.h"
#include "game.h"
#include "advmgr.h"
#include "ai_combat.h"
#include "herospec.h"
#include "includes.h"
#include "inputmgr.h"
#include "kb.h"
#include "kbwin.h"
#include "misc.h"
#include "mousemgr.h"
#include "prefs.h"
#include "soundmgr.h"
#include "textresource.h"
#include "widget.h"

// Ballistics gives the player manual control. Under automatic control,
// a trained crew aims at the gate first. An untrained crew picks at
// random among the weakest surviving walls. A trained crew does the
// same until a wall falls, then gives the keep and towers priority.
VA(0x00473c00, 0x29F)
DC_ADDRESS(0x06af98, 0x194)
MAC_ADDRESS(0x081d04, 0x3f8)  // anchor-callee: Main's only automate callee w/ Random discriminator + order-map
DC_LOC(63, 121)
bool combatManager::automate_catapult()
{
    DATA(0x0063d54c) static const TWallTargetId walls[] = {
        eTargetUpperWall, eTargetMidUpperWall, eTargetMidLowerWall, eTargetLowerWall
    };
    const long wallCount = sizeof(walls) / sizeof(walls[0]);

    army* currentArmy = get_current_army();
    if (currentArmy->armyType != eCreatureCatapult)
        return false;

    if (fortificationLevel == eFortificationNone) {
        giNextAction = COMBAT_ACTION_SKIP_TURN;
        return true;
    }

    TWallTargetId target;
    for (target = eTargetUpperTower; target < kNumWallTargets;
            target = TWallTargetId(target + 1)) {
        if (valid_wall_target(target))
            break;
    }
    if (target == kNumWallTargets) {
        giNextAction = COMBAT_ACTION_SKIP_TURN;
        return true;
    }

    TSkillMastery skill = currentArmy->get_controller()->get_secondary_skill(
        eSecSkillSiegeBallistics);
    if (!is_computer_action() && skill > 0)
        return false;
    if (skill > 0 && valid_wall_target(eTargetGate)) {
        target = eTargetGate;
    } else {
        long count = 0;
        long index;
        for (index = 0; index < wallCount; index++) {
            if (get_wall_strength(walls[index]) > 0)
                count++;
        }

        if (count > 0 && (skill == 0 || count == wallCount)) {
            long weakest = 100;
            long strength;
            count = 0;
            for (index = 0; index < wallCount; index++) {
                strength = get_wall_strength(walls[index]);
                if (strength > 0 && strength <= weakest) {
                    if (strength < weakest)
                        count = 0;
                    count++;
                    weakest = strength;
                }
            }

            count = SRandom(1, count);
            for (index = 0; index < wallCount; index++) {
                strength = get_wall_strength(walls[index]);
                if (strength == weakest) {
                    --count;
                    if (count == 0)
                        break;
                }
            }
            target = walls[index];
        } else {
            DATA(0x00670198) static TWallTargetId towers[] = {
                eTargetGate, eTargetMainBuilding, eTargetUpperTower, eTargetLowerTower
            };
            const long towerCount = sizeof(towers) / sizeof(towers[0]);

            for (index = 0; index < towerCount; index++) {
                if (valid_wall_target(towers[index]))
                    break;
            }
            if (index < towerCount) {
                target = towers[index];
            } else {
                for (target = eTargetUpperTower; target < kNumWallTargets;
                        target = TWallTargetId(target + 1)) {
                    if (valid_wall_target(target))
                        break;
                }
            }
        }
    }

    giNextAction = COMBAT_ACTION_CATAPULT_SHOOT;
    giNextActionGridIndex = wallTargets[target].target_hex;
    giNextActionExtra = -1;
    return true;
}

// Dreamcast places the filenames directly after automate_catapult's towers
// in command.obj. Its symbol ?combatMusicFile@@3PAPADA uses char* elements.
DATA(0x006701a8) char* combatMusicFile[NUM_COMBAT_MUSIC_TRACKS] = {
    "win battle", "losecombat", "defend castle",
    "retreat battle", "surrender battle", "losecastle"
};

DATA(0x00695014) int combatMusic;
// CheckGetAIMove caches the displayed surrender price here. Defined with a
// zero: retail lays it out behind command.obj's walk-ordered .bss
// (docs/vc6/data-layout.md). Heroes II supplies the name.
DATA(0x00695030) long giSurrenderCost = 0;

// Heal a wounded stack or defend if there is none. First Aid gives
// the player the choice of target when there is one.
VA(0x00473ea0, 0x196)
DC_ADDRESS(0x06b12c, 0x13c)
MAC_ADDRESS(0x0820fc, 0x1b8)  // anchor-callee: Main's other automate callee (no-Random sibling) + order-map
DC_LOC(193, 67)
bool combatManager::automate_first_aid_tent()
{
    const army* current_army = get_current_army();
    int side = current_army->get_controlling_side();

    if (current_army->armyType != eCreatureFirstAidTent)
        return false;

    int bestIndex = NO_COMBAT_STACK;
    int bestDamage = 0;
    // Retail bug: bestType never changes, so the tent gives no preference
    // to stacks that cannot regenerate. The last tie wins.
    TCreatureType bestType = eCreatureNone;
    for (int i = 0; i < numArmies[side]; ++i) {
        army* target = &Armies[side][i];
        if (target->Is(creatureSiegeWeapon | creatureDead))
            continue;
        if (target->residualDamage == 0)
            continue;

        if (target->armyType == eCreatureWight
                || target->armyType == eCreatureWraith) {
            if (bestType != eCreatureWight && bestType != eCreatureWraith
                    && bestType != eCreatureNone)
                continue;
            if (target->residualDamage < bestDamage)
                continue;
        } else if (bestType != eCreatureWight && bestType != eCreatureWraith
                   && target->residualDamage < bestDamage)
            continue;

        bestIndex = i;
        bestDamage = target->residualDamage;
    }

    if (bestIndex < 0) {
        giNextAction = COMBAT_ACTION_ARMY_DEFENSE;
        return true;
    }

    if (!is_computer_action()) {
        if (current_army->get_controller()->get_secondary_skill(
                eSecSkillFirstAid) > 0)
            return false;
    }

    giNextAction = COMBAT_ACTION_FIRST_AID_TENT_CURE;
    giNextActionGridIndex = Armies[side][bestIndex].gridIndex;
    giNextActionExtra = -1;
    return true;
}

VA(0x00474040, 0x8C)
DC_ADDRESS(0x06b268, 0xb0)
MAC_ADDRESS(0x0822b4, 0xd0)
OD_ADDRESS(0x4cca60, 0xad)
DC_LOC(266, 19)
void combatManager::do_animations()
{
    if (!IsQuickCombat()) {
        if (GameTime::IsPast(glTimers[GLOBAL_ANIMATION_TIMER_SLOT])) {
            PollSound();
            glTimers[GLOBAL_ANIMATION_TIMER_SLOT] = GameTime::NextFrameTime(
                glTimers[GLOBAL_ANIMATION_TIMER_SLOT],
                static_cast<long>(
                    100.0f * combatManager::CombatSpeedMod[gConfig.iCombatSpeed]));
        }

        if (GameTime::IsPast(glTimers[GLOBAL_COMBAT_CYCLE_TIMER_SLOT])
                && !gbProcessingCombatAction) {
            gbProcessingCombatAction = 1;
            CycleCombatScreen();
            gbProcessingCombatAction = 0;
        }
    }
}

// Mac and SoD share this helper between Main, ProcessCombatMsg and
// ResetRound. Dreamcast ends placement inside the callers.
MAC_ADDRESS(0x082384, 0x78)
void combatManager::end_placement()
{
    if (InPlacementPhase) {
        InPlacementPhase = false;
        currArmyGroup = COMBAT_DEFENDER;
        currArmyIndex = 0;
        turn_number = 0;
        if (!IsQuickCombat())
            mainWindow->EndPlacementPhase();
        // Retail bug: This logs the next round before the first one has
        // begun. A battle without a tactics phase starts without the
        // message.
        ResetRound();
    }
}

VA(0x004740d0, 0x5AB)
DC_ADDRESS(0x06b318, 0x352)
MAC_ADDRESS(0x0823fc, 0x39c)  // anchor-vtable combatManager slot02 + dispatcher: calls automate_catapult/first_aid + ProcessCombatMsg/CheckWin/ResetRound
DC_LOC(291, 171)
int combatManager::Main(message& msg)
{
    army* currentArmy;
    int result = 1;
    do_animations();

    bool automaticTurn = false;
    if (!IsQuickCombat()
            && gbThisNetHasControl && (autoCombatOn || gbGoSolo)) {
        if (is_computer_action()) {
            while (msg.id != MESSAGE_KEY_DOWN
                    && msg.id != MESSAGE_LEFT_BUTTON_DOWN
                    && msg.id != MESSAGE_LEFT_BUTTON_UP
                    && msg.id != MESSAGE_RIGHT_BUTTON_DOWN
                    && msg.id != MESSAGE_RIGHT_BUTTON_UP
                    && msg.id != MESSAGE_NONE)
                msg = gpInputManager->GetEvent();

            if (msg.id != MESSAGE_NONE) {
                gpInputManager->Flush();
                autoCombatOn = 0;
                GetControl();
            }
        }
    }

    if (!InPlacementPhase && giNextAction == COMBAT_ACTION_NONE && gbThisNetHasControl) {
        automaticTurn = automate_first_aid_tent();

        automaticTurn |= CheckCastleAttack();
        automaticTurn |= automate_catapult();
    }

    if (CheckWin(&msg))
        return MESSAGE_DISPATCH_FORWARD;

    if (!IsQuickCombat()
            && !automaticTurn) {
        CNetMsg* netMsg = GetRemoteData(true, NULL);
        if (netMsg) {
            CMessageKill msgKill(netMsg);
            switch (netMsg->m_subType) {
            case RS_COMBAT_MAIN: {
                CCombatMainMsg* combatMsg =
                    static_cast<CCombatMainMsg*>(netMsg);
                giNextAction = combatMsg->m_nextAction;
                giNextActionExtra = combatMsg->m_nextActionExtra;
                giNextActionGridIndex = combatMsg->m_nextActionGridIndex;
                giNextActionGridIndex2 = combatMsg->m_nextActionGridIndex2;
                logFile.Log(
                    DATA_COMPGEN(0x00670218, receivedCombatActionLog,
                                 "Received action [%d]--> [%d,%d,%d]"),
                    giNextAction, giNextActionExtra, giNextActionGridIndex, giNextActionGridIndex2);
                SRand(combatMsg->m_seed);
                goto process_action;
            }

            case RS_CHAT_MSG: {
                CChatMsg* chatMsg = static_cast<CChatMsg*>(netMsg);
                ReceiveChat(chatMsg->m_sMsg, chatMsg->m_from);
                break;
            }

            case RS_COMBAT_END_PLACEMENT:
                // Retail bug: The first turn may go to a catapult, but
                // automate_catapult has already been tried in this pass. The
                // computer then plays it as a shooter, and it can fire at a
                // stack.
                end_placement();
                NextArmy(true);
                break;

            case RS_PLAYER_DROPPED: {
                CPlayerDropMsg* dropMsg = static_cast<CPlayerDropMsg*>(netMsg);
                if (HandleCombatPlayerDrop(dropMsg->m_dpid, msg)) {
                    msgKill.SetMessage(NULL);
                    netMsgHandlerPause->SetAbortPopupMsg(netMsg);
                    return MESSAGE_DISPATCH_FORWARD;
                }
                break;
            }
            }
        }

        if (!gbThisNetHasControl && !automaticTurn)
            return ProcessCombatMsg(msg);
    }

    if (gbThisNetHasControl) {
        currentArmy = get_current_army();
        if (currentArmy->get_spell_time(eSpellBerserk)) {
            currentArmy->GoBerserk();
            if (CheckWin(&msg))
                return MESSAGE_DISPATCH_FORWARD;
        }
    }

process_action:
    if (giNextAction == COMBAT_ACTION_NONE) {
        if (is_computer_action()) {
            CheckGetAIMove();
        } else {
            result = ProcessCombatMsg(msg);
        }
    }

    if (giNextAction != COMBAT_ACTION_NONE)
        result = ProcessNextAction(msg, automaticTurn);

    return result;
}

// A double-wide attacker can reach a neighbor with either end of
// the stack. When both fit, the mouse angle breaks the tie.
//
// The turn test here has no upper bound on the direction, unlike
// army::NeedToTurn. SoD 0x4cd1a0 uses attack_angle for all three loops.
//
// Dead in retail (never read; SoD 3.1 /Od 0x4cd1a0, unconfirmed in
// Complete): oldTarget saves the previous target's address.
//
// Dead in retail (redundant; SoD 3.1 /Od 0x4cd3cb, unconfirmed in
// Complete): the next test overwrites the initial false in second_is_valid.
VA(0x00474690, 0x36B)
DC_ADDRESS(0x06b66c, 0x410)
MAC_ADDRESS(0x082810, 0x4a0)  // anchor-callee: CanFit/SeedCombatPosition/GetSpeed + order-map
DC_LOC(475, 145)
void combatManager::SetCombatDirections(int hex)
{
    long attack_angle;
    army* current_army;
    int oldSide;
    int oldSlot;
    army* oldTarget;
    int target_group;
    int target_index;
    long first_hex;
    bool first_is_valid;
    long second_hex;
    bool second_is_valid;
    int vertical_cursor;
    long j;
    long distance;
    long closest;

    if (is_computer_action())
        return;

    current_army = get_current_army();
    oldSide = current_army->groupToAttack;
    oldSlot = current_army->indexToAttack;
    oldTarget = &Armies[oldSide][oldSlot];
    current_army->groupToAttack = NO_COMBAT_STACK;
    current_army->indexToAttack = NO_COMBAT_STACK;

    gpSearchArray->SeedCombatPosition(current_army, currControl,
                                     current_army->GetSpeed(), false);

    for (attack_angle = 0; attack_angle < COMBAT_ATTACK_ANGLE_COUNT; attack_angle++) {
        attack_cursor[attack_angle] = SELECT_NULL;
        attack_hex[attack_angle] = INVALID_HEX_INDEX;
    }

    for (attack_angle = 0; attack_angle < COMBAT_ATTACK_ANGLE_COUNT; attack_angle++) {
        target_index = attack_angle / 2;
        first_hex = gAdjacentIndex[hex].adjacent[target_index];
        if (!ValidHex(first_hex))
            continue;
        first_is_valid = cell[first_hex].bValidMove
                && current_army->CanFit(first_hex, 0, NULL)
                && !gpSearchArray->is_moat(first_hex);
        if (first_is_valid && current_army->Is(creatureDoubleWide)
                && gpSearchArray->is_moat(
                    first_hex + current_army->OffsetToFront()))
            first_is_valid = false;

        target_group = (target_index + COMBAT_DIRECTION_COUNT / 2)
                     % COMBAT_DIRECTION_COUNT;
        if (first_is_valid) {
            attack_hex[attack_angle] = first_hex;
            attack_cursor[attack_angle] = static_cast<type_combat_cursor>(
                target_group + const_attack_northeast);
        }

        if (!current_army->Is(creatureDoubleWide))
            continue;

        second_is_valid = false;
        second_hex = first_hex - current_army->OffsetToFront();
        second_is_valid = cell[second_hex].bValidMove
                && current_army->CanFit(second_hex, 0, NULL)
                && !gpSearchArray->is_moat(second_hex);
        if (second_is_valid && current_army->Is(creatureDoubleWide)
                && gpSearchArray->is_moat(
                    second_hex + current_army->OffsetToFront()))
            second_is_valid = false;

        if (!first_is_valid && !second_is_valid)
            continue;

        attack_cursor[attack_angle] = static_cast<type_combat_cursor>(
            target_group + const_attack_northeast);
        if (target_index == COMBAT_DIRECTION_EAST
                || target_index == COMBAT_DIRECTION_WEST) {
            if (second_is_valid)
                attack_hex[attack_angle] = second_hex;
            continue;
        }

        if ((current_army->facing == FACING_LEFT)
                == (target_index <= COMBAT_DIRECTION_SOUTHEAST)) {
            std::swap(first_hex, second_hex);
            std::swap(first_is_valid, second_is_valid);
        }

        if (target_index >= COMBAT_DIRECTION_SOUTHEAST
                && target_index <= COMBAT_DIRECTION_SOUTHWEST)
            vertical_cursor = const_attack_up;
        else
            vertical_cursor = const_attack_down;
        if (first_is_valid && second_is_valid) {
            // The sectors on either side of vertical favor a straight
            // attack up or down when both positions fit.
            if (attack_angle == COMBAT_ATTACK_HALF_TURN - 1
                    || attack_angle == COMBAT_ATTACK_HALF_TURN
                    || attack_angle == 0
                    || attack_angle == COMBAT_ATTACK_ANGLE_COUNT - 1)
                first_is_valid = false;
            else
                second_is_valid = false;
        }
        if (first_is_valid) {
            attack_hex[attack_angle] = first_hex;
        } else {
            attack_hex[attack_angle] = second_hex;
            attack_cursor[attack_angle] = static_cast<type_combat_cursor>(vertical_cursor);
        }
    }

    for (attack_angle = 0; attack_angle < COMBAT_ATTACK_ANGLE_COUNT; attack_angle++) {
        if (attack_cursor[attack_angle])
            continue;

        closest = COMBAT_ATTACK_ANGLE_COUNT;
        for (j = 0; j < COMBAT_ATTACK_ANGLE_COUNT; j++) {
            if (attack_angle != j) {
                distance = abs(attack_angle - j);
                // Retail bug: the wrap subtracts from half a turn.
                // Seven sectors apart scores -1, beating a neighbor at 1.
                if (distance > COMBAT_ATTACK_HALF_TURN)
                    distance = COMBAT_ATTACK_HALF_TURN - distance;
                if (attack_cursor[j] != SELECT_NULL && distance < closest) {
                    closest = distance;
                    attack_cursor[attack_angle] = attack_cursor[j];
                    attack_hex[attack_angle] = attack_hex[j];
                }
            }
        }
    }

    current_army->groupToAttack = oldSide;
    current_army->indexToAttack = oldSlot;
}

VA_COMPGEN(0x0047a670, 0x11, TREE_BEGIN, SpellID_set)

// Pick one of twelve approaches from the mouse position. Even if the
// pointer stays the same, the stack's destination may change.
//
// Dreamcast declares a void member with three int arguments (0x4c8e).
// ProcessCombatMsg on Windows uses the return value to refresh the
// pointer. Mac keeps both GridY calls and the split border offsets.
VA(0x00474a00, 0x198)
MAC_ADDRESS(0x082cb0, 0x1e8)  // anchor-fields combatDirections/field_132d8 + SetPointer, dc member type 0x4c8e
bool combatManager::CheckSetMouseDirection(int x, int y, int hex)
{
    int xDifference;
    int yDifference;
    int direction;
    float slope;

    if (is_computer_action())
        return false;

    // Mouse sectors around the target T. Sectors 0 and 1 share the
    // northeast neighbor, 2 and 3 the east neighbor, and so on.
    // The slope is |dx| / |dy|, so the two cutoffs approximate
    // the tangents of 30 and 60 degrees from vertical.
    //
    //           11   0
    //        10         1
    //       9            2
    //              T
    //       8            3
    //         7         4
    //            6   5
    xDifference = x - (GridX(hex) - 1) * COMBAT_HEX_WIDTH;
    xDifference -= COMBAT_GRID_LEFT;
    if (!RowIsOdd(GridY(hex)))
        xDifference -= COMBAT_HEX_WIDTH / 2;
    yDifference = y - COMBAT_GRID_TOP - GridY(hex) * COMBAT_HEX_ROW_STEP;
    yDifference -= COMBAT_HEX_OVERLAP / 2;
    xDifference -= COMBAT_HEX_WIDTH / 2;
    yDifference -= COMBAT_HEX_ROW_STEP / 2;

    direction = 0;
    if (xDifference < 0) {
        if (yDifference < 0)
            direction += 3 * COMBAT_ATTACK_QUARTER_TURN;
        else
            direction += COMBAT_ATTACK_HALF_TURN;
    } else if (yDifference >= 0) {
        direction += COMBAT_ATTACK_QUARTER_TURN;
    }

    // Mac takes each absolute value once. SoD 0x4cd8f8 converts both
    // integers before the division.
    xDifference = abs(xDifference);
    yDifference = abs(yDifference);
    if (yDifference == 0)
        slope = 100.0f;
    else {
        slope = (static_cast<float>(xDifference)) /
                (static_cast<float>(yDifference));
    }

    if (direction == 0 || direction == COMBAT_ATTACK_HALF_TURN) {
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

    lastMoveToIndex = attack_hex[direction];
    if (attack_cursor[direction] == last_attack_cursor)
        return false;

    last_attack_cursor = attack_cursor[direction];
    gpMouseManager->SetPointer(attack_cursor[direction],
                               mouseManager::COMBAT_SET);
    return true;
}

// An enemy hero and an arrow tower use the army information pointer.
DC_ADDRESS(0x06bea4, 0x18)
MAC_ADDRESS(0x082e98, 0x24)
DC_LOC(907, 9)
int combatManager::GetPointer(int inCombatCommand, int iHexIndex)
{
    switch (inCombatCommand) {
    case SELECT_ENEMY_TENT:
    case const_select_tower_info:
        return SELECT_ARMY_INFO;
    }
    return inCombatCommand;
}

// Mac retains this shortcut in both command and drawing code.
VA(0x00474ba0, 0x4A)
DC_ADDRESS(0x06bebc, 0x1b4)
MAC_ADDRESS(0x082ebc, 0x64)  // anchor-callee IsQuickCombat + current-army forwarding
OD_ADDRESS(0x4cdab0, 0x3f)
DC_LOC(928, 62)
bool combatManager::is_computer_action() const
{
    if (IsQuickCombat())
        return true;
    const army* currentArmy = get_current_army();
    return is_computer_action(currentArmy);
}

// Hypnotize can put a stack under the other player's control.
// Only the artillery check allows a missing hero.
//
// Dreamcast has only the no-argument member. SoD 0x4cdb50 and Mac
// 0x82f20 retain this overload and read the three skill levels directly.
VA(0x00474bf0, 0x188)
MAC_ADDRESS(0x082f20, 0x28c)  // anchor-global + retained nullary caller, retail-only overload
bool combatManager::is_computer_action(const army* currentArmy) const
{
    if (IsQuickCombat())
        return true;

    hero* owner = currentArmy->get_controller();
    switch (currentArmy->armyType) {
    case eCreatureBallista:
    case eCreatureArrowTower:
        if (InPlacementPhase)
            return false;
        if (autoCombatOn && gConfig.AutoBallista)
            return true;
        if (owner == NULL)
            return true;
        if (owner->SSLevel[eSecSkillBattlefieldBallistics] == eMasteryNone)
            return true;
        if (gbGoSolo && gbThisNetHasControl)
            return true;
        break;
    case eCreatureCatapult:
        if (InPlacementPhase)
            return false;
        if (autoCombatOn && gConfig.AutoCatapult)
            return true;
        if (owner->SSLevel[eSecSkillSiegeBallistics] == eMasteryNone)
            return true;
        if (gbGoSolo && gbThisNetHasControl)
            return true;
        break;
    case eCreatureFirstAidTent:
        if (InPlacementPhase)
            return false;
        if (autoCombatOn && gConfig.AutoFirstAidTent)
            return true;
        if (owner->SSLevel[eSecSkillFirstAid] == eMasteryNone)
            return true;
        if (gbGoSolo && gbThisNetHasControl)
            return true;
        break;
    default:
        if (autoCombatOn && gConfig.AutoCreatures)
            return true;
        if (gbGoSolo && gbThisNetHasControl)
            return true;
        break;
    }

    int side = currentArmy->get_controlling_side();
    return iPlayer[side] == NO_PLAYER || !gpGame->IsHuman(iPlayer[side]);
}

// Dreamcast records msgTemp as the only named local and constructs
// the placement packet at the send. VC6 gives this temporary, msgTemp
// and the PeekEvent result separate slots in the 0x60-byte frame.
// Mac 0x83920 retains all three information settings. A single shared
// return for every branch makes VC6 save the result across the switch.
VA(0x00474d80, 0x114D)
DC_ADDRESS(0x06c070, 0xb08)
MAC_ADDRESS(0x0831ac, 0xc64)  // exhaustive command order-map + callers + literal/call graph
DC_LOC(1001, 517)
int combatManager::ProcessCombatMsg(message& msg)
{
    int gridIndex;
    int mouseX = msg.mouseX;
    int mouseY = msg.mouseY;
    // Dead in retail (never read; SoD 3.1 /Od 0x4cde51, unconfirmed in
    // Complete): every path consumes the message without consulting result.
    int result = 0;
    message msgTemp;

    switch (msg.id) {
    case MESSAGE_WIDGET:
        if (msg.qualifier & MESSAGE_MODIFIER_RIGHT) {
            if (msg.codeX == widget::WIDGET_SELECT
                    || msg.codeX == widget::WIDGET_RIGHT_SELECT) {
                if (msg.codeY == TCombatWindow::COMBAT_FIELD_ID
                        || msg.codeY == TCombatWindow::COMBAT_CHAT_TEXT_ID)
                    RightClick(lastCellIndex);
                else
                    mainWindow->ProcessRightSelect(msg);
            }
            break;
        }

        switch (msg.codeX) {
        case widget::WIDGET_SELECT:
            if (!gbThisNetHasControl)
                break;

            switch (msg.codeY) {
            case TCombatWindow::COMBAT_FIELD_ID:
            case TCombatWindow::COMBAT_CHAT_TEXT_ID:
                mainWindow->m_heroSubWindows[COMBAT_ATTACKER]->UnShow();
                mainWindow->m_heroSubWindows[COMBAT_DEFENDER]->UnShow();
                mainWindow->m_creatureSubWindows[TCombatWindow::VERBOSE_LEFT]->UnShow();
                mainWindow->m_creatureSubWindows[TCombatWindow::VERBOSE_RIGHT]->UnShow();
                mainWindow->m_creatureSubWindows[TCombatWindow::COMPACT_LEFT]->UnShow();
                mainWindow->m_creatureSubWindows[TCombatWindow::COMPACT_RIGHT]->UnShow();
                DrawFrame();
                DoCommand(combatCommand);
                break;
            }
            break;

        case widget::WIDGET_DESELECT:
            if (!gbThisNetHasControl)
                break;

            switch (msg.codeY) {
            case TCombatWindow::COMBAT_AUTO_COMBAT_ID:
                autoCombatOn = !autoCombatOn;
                if (autoCombatOn)
                    GetControl();
                if (autoCombatOn
                        && is_computer_action()) {
                    mainWindow->m_controlSubWindow->DisableAllButtons();
                }
                break;

            case TCombatWindow::COMBAT_DEFEND_ID:
                giNextAction = COMBAT_ACTION_ARMY_DEFENSE;
                break;

            case TCombatWindow::COMBAT_WAIT_ID:
            case TCombatWindow::COMBAT_PLACEMENT_NEXT_ID:
                giNextAction = COMBAT_ACTION_ARMY_WAIT;
                break;

            case TCombatWindow::COMBAT_OPTIONS_ID:
                CombatSystemOptions();
                break;

            case TCombatWindow::COMBAT_CAST_SPELL_ID:
                if (!Heroes[currControl]) {
                    NormalDialog((*GameText)[GENERAL_TEXT_COMBAT_NO_HERO_FOR_SPELL],
                                 NORMAL_DIALOG_DEFAULT);
                    break;
                }
                InitiateSpell(ViewSpells(), eCasterHero);
                ResetMouse();
                break;

            case TCombatWindow::COMBAT_RETREAT_ID:
                NormalDialog((*GameText)[GENERAL_TEXT_COMBAT_RETREAT_PROMPT],
                             NORMAL_DIALOG_YESNO);
                if (gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT)
                    giNextAction = COMBAT_ACTION_RETREAT;
                ResetMouse();
                break;

            case TCombatWindow::COMBAT_SURRENDER_ID:
                if (DoSurrender() == 1) {
                    if (gpGame->player[iPlayer[currControl]].resources[GOLD]
                            < giSurrenderCost) {
                        NormalDialog((*GameText)[GENERAL_TEXT_COMBAT_NOT_ENOUGH_GOLD],
                                     NORMAL_DIALOG_DEFAULT);
                    } else {
                        giNextAction = COMBAT_ACTION_SURRENDER;
                        giNextActionExtra = giSurrenderCost;
                    }
                }
                ResetMouse();
                break;

            case TCombatWindow::COMBAT_END_PLACEMENT_ID:
                m_selectorArmy = NULL;
                if (gbRemoteOn) {
                    TransmitRemoteData(
                        &CEndPlacementPhaseMsg(),
                        iCombatControlNetPos[1 - currControl],
                        false, true);
                }
                end_placement();
                NextArmy(true);
                bBackgroundDrawn = 0;
                DrawFrame();
                break;
            }
            break;
        }
        break;

    case MESSAGE_MOUSE_MOVE: {
        bool pointerChanged = false;
        if ((autoCombatOn || gbGoSolo)
                && is_computer_action())
            break;

        msgTemp = gpInputManager->PeekEvent();
        if (msgTemp.id == MESSAGE_MOUSE_MOVE)
            break;

        gridIndex = GetGridIndex(mouseX, mouseY);
        UpdateMouseGrid(gridIndex, 0);

        if (!InCombatArea(mouseX, mouseY)) {
            TurnOffHighlighter(true);

            mainWindow->m_heroSubWindows[COMBAT_ATTACKER]->UnShow();
            mainWindow->m_heroSubWindows[COMBAT_DEFENDER]->UnShow();
            mainWindow->m_creatureSubWindows[TCombatWindow::VERBOSE_LEFT]->UnShow();
            mainWindow->m_creatureSubWindows[TCombatWindow::VERBOSE_RIGHT]->UnShow();
            mainWindow->m_creatureSubWindows[TCombatWindow::COMPACT_LEFT]->UnShow();
            mainWindow->m_creatureSubWindows[TCombatWindow::COMPACT_RIGHT]->UnShow();
            gpWindowManager->ConvertToHover(msg);
            gpMouseManager->SetPointer(CBT_ARROW_POINTER, mouseManager::COMBAT_SET);
            lastCellIndex = INVALID_HEX_INDEX;
            lastCommand = COMBAT_COMMAND_UNSET;
            return MESSAGE_DISPATCH_CONSUME;
        }

        // Refresh the command off the grid even if the pointer was
        // already off it. A change of hex also hides the old panels.
        if (gridIndex != lastCellIndex || gridIndex == INVALID_HEX_INDEX) {
            if (gridIndex != lastCellIndex) {
                mainWindow->m_heroSubWindows[COMBAT_ATTACKER]->UnShow();
                mainWindow->m_heroSubWindows[COMBAT_DEFENDER]->UnShow();
                mainWindow->m_creatureSubWindows[TCombatWindow::VERBOSE_LEFT]->UnShow();
                mainWindow->m_creatureSubWindows[TCombatWindow::VERBOSE_RIGHT]->UnShow();
                mainWindow->m_creatureSubWindows[TCombatWindow::COMPACT_LEFT]->UnShow();
                mainWindow->m_creatureSubWindows[TCombatWindow::COMPACT_RIGHT]->UnShow();

                if (gridIndex == RIGHT_GENERAL_GRIDINDEX) {
                    if (Heroes[COMBAT_DEFENDER] && gConfig.iCombatViewArmy) {
                        mainWindow->m_heroSubWindows[COMBAT_DEFENDER]->Update(
                            *Heroes[COMBAT_DEFENDER], Heroes[COMBAT_ATTACKER],
                            m_magicTerrain
                                == MAGIC_TERRAIN_CURSED_GROUND);
                        mainWindow->m_heroSubWindows[COMBAT_DEFENDER]->Show();
                    }
                } else if (gridIndex == LEFT_GENERAL_GRIDINDEX) {
                    if (Heroes[COMBAT_ATTACKER] && gConfig.iCombatViewArmy) {
                        mainWindow->m_heroSubWindows[COMBAT_ATTACKER]->Update(
                            *Heroes[COMBAT_ATTACKER], Heroes[COMBAT_DEFENDER],
                            m_magicTerrain
                                == MAGIC_TERRAIN_CURSED_GROUND);
                        mainWindow->m_heroSubWindows[COMBAT_ATTACKER]->Show();
                    }
                } else if (ValidHex(gridIndex)) {
                    if (cell[gridIndex].HasArmy()) {
                        army* stack = cell[gridIndex].get_army();
                        hero* owner = stack->get_owner();
                        switch (gConfig.iCombatViewArmy) {
                        case TCombatOptionsWindow::CREATURE_INFO_LEVEL_VERBOSE:
                            if (stack->get_owning_side() == COMBAT_ATTACKER) {
                                mainWindow->m_creatureSubWindows[
                                    TCombatWindow::VERBOSE_LEFT]->Update(
                                        *stack, owner);
                                mainWindow->m_creatureSubWindows[
                                    TCombatWindow::VERBOSE_LEFT]->Show();
                            } else if (stack->get_owning_side() == COMBAT_DEFENDER) {
                                mainWindow->m_creatureSubWindows[
                                    TCombatWindow::VERBOSE_RIGHT]->Update(
                                        *stack, owner);
                                mainWindow->m_creatureSubWindows[
                                    TCombatWindow::VERBOSE_RIGHT]->Show();
                            }
                            break;
                        case TCombatOptionsWindow::CREATURE_INFO_LEVEL_COMPACT:
                            if (stack->get_owning_side() == COMBAT_ATTACKER) {
                                mainWindow->m_creatureSubWindows[
                                    TCombatWindow::COMPACT_LEFT]->Update(
                                        *stack, owner);
                                mainWindow->m_creatureSubWindows[
                                    TCombatWindow::COMPACT_LEFT]->Show();
                            } else if (stack->get_owning_side() == COMBAT_DEFENDER) {
                                mainWindow->m_creatureSubWindows[
                                    TCombatWindow::COMPACT_RIGHT]->Update(
                                        *stack, owner);
                                mainWindow->m_creatureSubWindows[
                                    TCombatWindow::COMPACT_RIGHT]->Show();
                            }
                            break;
                        }
                    } else if (DebugShowBlockedHexes
                               && (cell[gridIndex].attributes & hexcell::IS_BLOCKED)
                               && cell[gridIndex].obstacleIndex != -1) {
                        TObstacle& obstacle =
                            Obstacles[cell[gridIndex].obstacleIndex];
                        sprintf(gText,
                                "Obstacle name: %s, owner: %d, visible:%s",
                                obstacle.info->FileName, obstacle.owner,
                                obstacle.is_visible ? "true" : "false");
                        mainWindow->combat_message(gText, false, false);
                        lastCellIndex = gridIndex;
                        return MESSAGE_DISPATCH_CONSUME;
                    }
                }
            }

            if (gridIndex != lastCellIndex)
                CheckChangeHighlighter(gridIndex);

            lastCellIndex = gridIndex;
            lastCommand = COMBAT_COMMAND_UNSET;
            // DC 0x6c878 and Mac 0x83ac0 pass the just-stored member.
            combatCommand = GetCommand(lastCellIndex);
            last_attack_cursor = CBT_ARROW_POINTER;
            if (combatCommand == SELECT_ATTACK) {
                SetCombatDirections(gridIndex);
                pointerChanged = CheckSetMouseDirection(mouseX, mouseY,
                                                        gridIndex);
            } else if (combatCommand == SELECT_CREATURE_SPELL) {
                gpMouseManager->SetPointer(0, mouseManager::SPELL_SET);
            } else {
                gpMouseManager->SetPointer(
                    GetPointer(combatCommand, gridIndex),
                    mouseManager::COMBAT_SET);
            }
        } else {
            if (combatCommand == SELECT_ATTACK)
                pointerChanged = CheckSetMouseDirection(mouseX, mouseY,
                                                        gridIndex);
        }

        if (combatCommand != lastCommand
                || (combatCommand == SELECT_ATTACK && pointerChanged)) {
            lastCommand = combatCommand;
            CombatMessage(combatCommand);
        }
        return MESSAGE_DISPATCH_CONSUME;
    }

    case MESSAGE_KEY_DOWN:
        switch (msg.codeX) {
        case KEYCODE_F5:
            SetCombatViewArmy(
                (gConfig.iCombatViewArmy + 1)
                % TCombatOptionsWindow::CREATURE_INFO_LEVEL_COUNT);
            break;

        case KEYCODE_F6:
            SetCombatGrid(!gConfig.bCombatShowEntireGrid,
                          gConfig.bCombatShowMouseHex,
                          gConfig.iCombatGridLevel, true);
            break;

        case KEYCODE_F7:
            SetCombatGrid(gConfig.bCombatShowEntireGrid,
                          !gConfig.bCombatShowMouseHex,
                          gConfig.iCombatGridLevel, true);
            break;

        case KEYCODE_F8:
            SetCombatGrid(gConfig.bCombatShowEntireGrid,
                          gConfig.bCombatShowMouseHex,
                          !gConfig.iCombatGridLevel, true);
            break;

        case KEYCODE_UP:
            mainWindow->scroll_rollover(-1);
            break;

        case KEYCODE_DOWN:
            mainWindow->scroll_rollover(1);
            break;

        case KEYCODE_F: {
            if (InPlacementPhase)
                break;
            if ((autoCombatOn || gbGoSolo)
                    && is_computer_action())
                break;
            army* currentArmy = get_current_army();
            if (currentArmy->armyType != eCreatureFaerieDragon
                    || !currentArmy->sMonInfo.m_numSpells)
                break;
            InitiateSpell(currentArmy->get_dragon_spell(), eCasterCreature);
            if (giNextAction == COMBAT_ACTION_CAST_SPELL)
                giNextAction = COMBAT_ACTION_ARMY_CAST_SPELL;
            break;
        }

        case KEYCODE_T:
            if (InPlacementPhase)
                break;
            mainWindow->m_heroSubWindows[COMBAT_ATTACKER]->UnShow();
            mainWindow->m_heroSubWindows[COMBAT_DEFENDER]->UnShow();
            mainWindow->m_creatureSubWindows[TCombatWindow::VERBOSE_LEFT]->UnShow();
            mainWindow->m_creatureSubWindows[TCombatWindow::VERBOSE_RIGHT]->UnShow();
            mainWindow->m_creatureSubWindows[TCombatWindow::COMPACT_LEFT]->UnShow();
            mainWindow->m_creatureSubWindows[TCombatWindow::COMPACT_RIGHT]->UnShow();
            gpMouseManager->SetPointer(CBT_ARROW_POINTER, mouseManager::COMBAT_SET);
            ViewArmy(get_current_army(), 0);
            ResetMouse();
            break;
        }
        break;
    }

    return MESSAGE_DISPATCH_CONSUME;
}

// The computer ends placement after an idle pass or when the third
// pass would begin. end_placement starts the first combat round.
VA(0x00475ed0, 0x32F)
DC_ADDRESS(0x06d060, 0x268)
MAC_ADDRESS(0x083e10, 0x274)  // unique retail body + order-map
DC_LOC(1746, 74)
void combatManager::ResetRound()
{
    turn_number++;
    if (InPlacementPhase && is_computer_action()
            && (!any_action_taken || turn_number >= 3)) {
        end_placement();

        if (gbRemoteOn)
            TransmitRemoteData(&CEndPlacementPhaseMsg(),
                               iCombatControlNetPos[1 - currControl],
                               false, true);
        return;
    }

    TurnOffHighlighter(true);

    any_action_taken = false;
    in_second_phase = false;
    memset(bCreatureVanish, 0, sizeof(bCreatureVanish));
    bSomeCreaturesVanish = false;
    CastleAttackDone = 0;

    for (int side = 0; side < NUM_SIDES; side++) {
        DohPlayedThisRound[side] = 0;
        YeahPlayedThisRound[side] = 0;
        PlayDoh[side] = 0;
        PlayYeah[side] = 0;
        bSpellsCast[side] = 0;
        m_turnSinceLastEnchanter[side]++;
        for (int slot = 0; slot < MAX_COMBAT_ARMIES; slot++) {
            army* stack = &Armies[side][slot];
            if (stack->armyType != eCreatureNone)
                stack->ResetRound();
        }
    }

    if (bSomeCreaturesVanish)
        MakeCreaturesVanish();

    for (TObstacle* iter = Obstacles.begin(); iter != Obstacles.end();
            ++iter) {
        TObstacle& obstacle = *iter;
        if (obstacle.duration > 0) {
            obstacle.duration--;
            if (obstacle.duration == 0) {
                // Retail bug: a Force Field or Fire Wall that a spell
                // removed is still in the list and still counts down. When
                // its time is up, the game releases its sprite again, which
                // is NULL by now, and crashes.
                RemoveObstacle(iter - Obstacles.begin());
                if (obstacle.dispel_effect != eSpellEffectNone)
                    SpellEffect(obstacle.dispel_effect, obstacle.grid_index,
                                DEFAULT_FRAME_DELAY, false);
            }
        }
    }

    if (!InPlacementPhase
            && !IsQuickCombat()) {
        mainWindow->combat_message(
            (*GameText)[GENERAL_TEXT_COMBAT_ROUND], true, false);
    }
    m_selectorArmy = NULL;
}

VA(0x00476200, 0xE1)
DC_ADDRESS(0x06d2c8, 0x168)
MAC_ADDRESS(0x084084, 0x238)
OD_ADDRESS(0x4cf370, 0x167)
DC_LOC(1826, 26)
void combatManager::auto_resolve_combat()
{
    armyGroup local_armies[NUM_SIDES];
    int side;
    for (side = 0; side < NUM_SIDES; side++)
        local_armies[side] = *ArmyGroups[side];

    AI_auto_combat(Heroes[COMBAT_ATTACKER], Heroes[COMBAT_DEFENDER],
                   local_armies[COMBAT_ATTACKER], local_armies[COMBAT_DEFENDER],
                   combatTown, EventCell);

    for (side = 0; side < NUM_SIDES; side++) {
        for (int slot = 0; slot < numArmies[side]; slot++) {
            army* stack = &Armies[side][slot];
            if (stack->numTroops > 0
                    && !stack->Is(creatureSiegeWeapon)
                    && stack->origPos >= 0) {
                stack->numTroops =
                    local_armies[side].numTroops[stack->origPos];
                if (stack->numTroops == 0)
                    stack->sMonInfo.attributes |= creatureDead;
            }
        }
    }
}

VA(0x004762f0, 0xF6)
DC_ADDRESS(0x06d430, 0xd6)
MAC_ADDRESS(0x0842bc, 0x15c)
OD_ADDRESS(0x4cf530, 0x15f)
DC_LOC(1861, 49)
int combatManager::CheckWin(message* msg)
{
    if (IsQuickCombat()
            && turn_number > 30)
        auto_resolve_combat();

    if (!CombatIsOver())
        return 0;

    bBattleOver = 1;
    winner = COMBAT_WINNER_NONE;
    if (IsWinner(currControl))
        winner = currControl;
    if (IsWinner(1 - currControl)) {
        if (winner == COMBAT_WINNER_NONE)
            winner = 1 - currControl;
        else
            winner = COMBAT_WINNER_NONE;
    }

    if (SideRetreated[COMBAT_ATTACKER] || SideRetreated[COMBAT_DEFENDER])
        gbRetreatWin = true;
    if (SideSurrendered[COMBAT_ATTACKER] || SideSurrendered[COMBAT_DEFENDER])
        gbSurrenderWin = true;

    DoVictory(winner);
    msg->id = MESSAGE_EXECUTIVE;
    msg->codeX = EXECUTIVE_COMMAND_TERMINATE_LOOP;
    return 1;
}

VA(0x004763f0, 0x4D)
DC_ADDRESS(0x06d508, 0x3e)
MAC_ADDRESS(0x084418, 0x98)
OD_ADDRESS(0x4cf6f0, 0x61)
DC_LOC(1923, 3)
bool combatManager::is_outside_placement_boundry(int group, int index)
{
    if (group == COMBAT_ATTACKER)
        return GridX(index) > BattleTacticsAdvantage * TACTICS_COLUMNS_PER_LEVEL
            + COMBAT_GRID_FIRST_PLAYABLE_COLUMN;
    return GridX(index) < BattleTacticsAdvantage * TACTICS_COLUMNS_PER_LEVEL
        + COMBAT_GRID_LAST_PLAYABLE_COLUMN;
}

// A Citadel adds the keep. Only a Castle has the outer towers.
VA(0x00476440, 0x50)
DC_ADDRESS(0x06d548, 0x42)
MAC_ADDRESS(0x0844b0, 0x84)
OD_ADDRESS(0x4cf770, 0x5c)
DC_LOC(1940, 8)
bool combatManager::valid_wall_target(TWallTargetId wall)
{
    if (wall == eTargetUpperTower || wall == eTargetLowerTower) {
        if (fortificationLevel < eFortificationCastle)
            return false;
    }
    if (wall == eTargetMainBuilding
        && fortificationLevel < eFortificationCitadel)
        return false;
    return get_wall_strength(wall) > 0;
}

// A hover chooses both the pointer and the possible action. The first
// matching wall section wins the hit test even when already destroyed.
//
// Evidence: Dreamcast passes the controlling side to ShotIsThroughWall. Windows
// passes the stack and seeds movement from its creature speed.
VA(0x00476490, 0x52A)
DC_ADDRESS(0x06d58c, 0x3fa)
MAC_ADDRESS(0x084534, 0x5a4)  // anchor-global
DC_LOC(1964, 234)
int combatManager::GetCommand(int newIndex)
{
    if (newIndex == INVALID_HEX_INDEX)
        return SELECT_NULL;

    if (gbRemoteOn && gbThisNetHasControl == 0) {
        // Retail bug: the hero and tower hit codes also reach this test,
        // even though they lie beyond the cell array.
        hexcell* tcell = &cell[newIndex];
        if (tcell->HasArmy())
            return SELECT_ARMY_INFO;
        else
            return CBT_ARROW_POINTER;
    }

    if (newIndex == RIGHT_GENERAL_GRIDINDEX) {
        if (Heroes[COMBAT_DEFENDER]) {
            if (currControl == COMBAT_DEFENDER)
                return SELECT_TENT;
            else
                return SELECT_ENEMY_TENT;
        }
        return SELECT_NULL;
    }

    if (newIndex == LEFT_GENERAL_GRIDINDEX) {
        if (Heroes[COMBAT_ATTACKER]) {
            if (currControl == COMBAT_ATTACKER)
                return SELECT_TENT;
            else
                return SELECT_ENEMY_TENT;
        }
        return SELECT_NULL;
    }

    army* currentArmy = get_current_army();

    if (fortificationLevel >= eFortificationCastle
            && newIndex == UPPER_TOWER_GRIDINDEX) {
        if (currentArmy->Is(creatureCatapult) && currControl == COMBAT_ATTACKER
                && !InPlacementPhase
                && valid_wall_target(eTargetUpperTower)) {
            currentArmy->indexToAttack = newIndex;
            currentArmy->groupToAttack = NO_COMBAT_STACK;
            return SELECT_ATTACK_WALL;
        }
        return const_select_tower_info;
    }

    if (fortificationLevel >= eFortificationCitadel
            && newIndex == MAIN_BUILDING_GRIDINDEX) {
        if (currentArmy->Is(creatureCatapult) && currControl == COMBAT_ATTACKER
                && !InPlacementPhase
                && valid_wall_target(eTargetMainBuilding)) {
            currentArmy->indexToAttack = newIndex;
            currentArmy->groupToAttack = NO_COMBAT_STACK;
            return SELECT_ATTACK_WALL;
        }
        return const_select_tower_info;
    }

    if (!ValidHex(newIndex) || InInvisibleColumn(newIndex))
        return SELECT_NULL;

    currentArmy->groupToAttack = NO_COMBAT_STACK;
    currentArmy->indexToAttack = NO_COMBAT_STACK;
    hexcell* tcell = &cell[newIndex];

    if (tcell->HasArmy()
            && currentArmy->armyType != eCreatureCatapult) {
        army* target = tcell->get_army();
        long targetSide = target->get_owning_side();

        if (InPlacementPhase)
            return SELECT_ARMY_INFO;
        if (target == currentArmy)
            return SELECT_ARMY_INFO;
        if (currentArmy->armyType == eCreatureFaerieDragon
                && currentArmy->can_cast_spell(newIndex))
            return SELECT_CREATURE_SPELL;
        if (targetSide == currControl && currentArmy->can_cast_spell(newIndex))
            return SELECT_CREATURE_SPELL;
        if (targetSide == currControl
                && currentArmy->armyType == eCreatureFirstAidTent
                && target->residualDamage > 0
                && !target->Is(creatureSiegeWeapon))
            return SELECT_FIRST_AID;
        if (targetSide == currControl)
            return SELECT_ARMY_INFO;

        currentArmy->groupToAttack = tcell->armyGroup;
        currentArmy->indexToAttack = tcell->armyIndex;

        if (currentArmy->can_shoot(NULL)) {
            if (currentArmy->armyType == eCreatureArrowTower)
                return SELECT_SPECIAL_ATTACK;
            if (ShotIsThroughWall(currentArmy, currentArmy->gridIndex,
                                  newIndex)
                    || ShotIsNotOptimal(currentArmy, target))
                return SELECT_SPECIAL_ATTACK_BROKEN;
            return SELECT_SPECIAL_ATTACK;
        }
        // Retail bug: a First Aid Tent cannot fight, but it is offered a strike
        // at an enemy beside it. The tent has no pictures for an attack, so
        // carrying it out can crash the game.
        if (currentArmy->ValidPath(newIndex, false)) {
            if (currentArmy->armyType == eCreatureBallista)
                return SELECT_SPECIAL_ATTACK;
            else
                return SELECT_ATTACK;
        }

        currentArmy->groupToAttack = NO_COMBAT_STACK;
        currentArmy->indexToAttack = NO_COMBAT_STACK;
        return SELECT_NULL;
    }

    if (currentArmy->Is(creatureCatapult)
            && fortificationLevel > eFortificationNone
            && currControl == COMBAT_ATTACKER
            && !InPlacementPhase) {
        for (TWallTargetId wall = eTargetUpperTower; wall < kNumWallTargets;
                wall = TWallTargetId(wall + 1)) {
            if (newIndex == wallTargets[wall].target_hex) {
                if (valid_wall_target(wall)) {
                    currentArmy->indexToAttack = newIndex;
                    currentArmy->groupToAttack = NO_COMBAT_STACK;
                    return SELECT_ATTACK_WALL;
                }
                break;
            }
        }
    }

    if (!InPlacementPhase && currentArmy->can_cast_resurrect(newIndex))
        return SELECT_CREATURE_SPELL;

    if (!InPlacementPhase
            || !is_outside_placement_boundry(currentArmy->get_owning_side(),
                                             newIndex)) {
        gpSearchArray->SeedCombatPosition(currentArmy, currControl,
                                          currentArmy->sMonInfo.speed,
                                          InPlacementPhase);
        if (cell[newIndex].bValidMove || cell[newIndex].front_move) {
            if (currentArmy->Is(creatureFlyingArmy))
                return SELECT_FLY;
            else
                return SELECT_MOVE;
        }
    }

    if (newIndex == wallTargets[eTargetLowerTower].target_hex
            && fortificationLevel == eFortificationCastle)
        return const_select_tower_info;
    return SELECT_NULL;
}

VA(0x004769c0, 0x207)
DC_ADDRESS(0x06d988, 0x1f0)
MAC_ADDRESS(0x084ad8, 0x200)
OD_ADDRESS(0x4cff40, 0x1ee)
DC_LOC(2210, 55)
int combatManager::RightClick(int newIndex)
{
    if (newIndex == RIGHT_GENERAL_GRIDINDEX) {
        if (Heroes[COMBAT_DEFENDER]) {
            mainWindow->m_heroSubWindows[COMBAT_DEFENDER]->Update(
                *Heroes[COMBAT_DEFENDER], Heroes[COMBAT_ATTACKER],
                m_magicTerrain == MAGIC_TERRAIN_CURSED_GROUND);
            mainWindow->m_heroSubWindows[COMBAT_DEFENDER]->Show();
            gpWindowManager->DoQuickView(NULL);
            if (!gConfig.iCombatViewArmy)
                mainWindow->m_heroSubWindows[COMBAT_DEFENDER]->UnShow();
        }
        return 0;
    }

    if (newIndex == LEFT_GENERAL_GRIDINDEX) {
        if (Heroes[COMBAT_ATTACKER]) {
            mainWindow->m_heroSubWindows[COMBAT_ATTACKER]->Update(
                *Heroes[COMBAT_ATTACKER], Heroes[COMBAT_DEFENDER],
                m_magicTerrain == MAGIC_TERRAIN_CURSED_GROUND);
            mainWindow->m_heroSubWindows[COMBAT_ATTACKER]->Show();
            gpWindowManager->DoQuickView(NULL);
            if (!gConfig.iCombatViewArmy)
                mainWindow->m_heroSubWindows[COMBAT_ATTACKER]->UnShow();
        }
        return 0;
    }

    if (newIndex == wallTargets[eTargetMainBuilding].target_hex) {
        ViewCastleBallista(1);
        return 0;
    }

    if (ValidHex(newIndex)
            && cell[newIndex].HasArmy()) {
        gpMouseManager->SetPointer(CBT_ARROW_POINTER, mouseManager::COMBAT_SET);
        ViewArmy(cell[newIndex].get_army(), 1);
        ResetMouse();
        return 0;
    }
    if (fortificationLevel == eFortificationCastle
        && (newIndex == wallTargets[eTargetUpperTower].target_hex
            || newIndex == wallTargets[eTargetLowerTower].target_hex)) {
        ViewCastleBallista(1);
        return 0;
    }
    return 0;
}

// A melee order carries two hexes, the target and where to stand.
// A click on a wide stack's second destination hex moves the anchor
// one column against the stack's facing.
VA(0x00476bd0, 0x402)
DC_ADDRESS(0x06db78, 0x2aa)
MAC_ADDRESS(0x084cd8, 0x308)
OD_ADDRESS(0x4d01b0, 0x35e)
DC_LOC(2279, 129)
void combatManager::DoCommand(int command)
{
    army* currentArmy = get_current_army();

    switch (command) {
    case SELECT_MOVE:
    case SELECT_FLY:
        giNextAction = COMBAT_ACTION_ARMY_MOVE;
        giNextActionGridIndex = lastCellIndex;
        if (currentArmy->Is(creatureDoubleWide) && cell[lastCellIndex].front_move)
            giNextActionGridIndex = lastCellIndex - currentArmy->OffsetToFront();
        giNextActionExtra = -1;
        break;

    case SELECT_SPECIAL_ATTACK:
    case SELECT_SPECIAL_ATTACK_BROKEN:
        giNextAction = COMBAT_ACTION_ARMY_SHOOT_ATTACK;
        giNextActionGridIndex = lastCellIndex;
        giNextActionExtra = -1;
        break;

    case SELECT_CREATURE_SPELL:
        giNextAction = COMBAT_ACTION_ARMY_CAST_SPELL;
        giNextActionGridIndex = lastCellIndex;
        giNextActionExtra = -1;
        break;

    case SELECT_ATTACK:
        giNextActionGridIndex = lastCellIndex;
        giNextAction = COMBAT_ACTION_ARMY_MELEE_ATTACK;
        giNextActionExtra = lastMoveToIndex;
        break;

    case SELECT_TENT:
        if (InPlacementPhase)
            break;
        {
            SpellID spell = ViewSpells();
            if (spell == eSpellNone)
                break;
            if (bSpellsCast[currControl] && !DebugNoSpellLimit) {
                NormalDialog((*GameText)[GENERAL_TEXT_COMBAT_SPELL_ALREADY_CAST],
                             NORMAL_DIALOG_DEFAULT);
                break;
            }
            mainWindow->m_heroSubWindows[COMBAT_ATTACKER]->UnShow();
            mainWindow->m_heroSubWindows[COMBAT_DEFENDER]->UnShow();
            mainWindow->m_creatureSubWindows[TCombatWindow::VERBOSE_LEFT]->UnShow();
            mainWindow->m_creatureSubWindows[TCombatWindow::VERBOSE_RIGHT]->UnShow();
            mainWindow->m_creatureSubWindows[TCombatWindow::COMPACT_LEFT]->UnShow();
            mainWindow->m_creatureSubWindows[TCombatWindow::COMPACT_RIGHT]->UnShow();
            gpMouseManager->SetPointer(CBT_ARROW_POINTER, mouseManager::COMBAT_SET);
            InitiateSpell(spell, eCasterHero);
            ResetMouse();
        }
        break;

    case const_select_tower_info:
        gpMouseManager->SetPointer(CBT_ARROW_POINTER, mouseManager::COMBAT_SET);
        ViewCastleBallista(0);
        ResetMouse();
        break;

    case SELECT_ARMY_INFO:
        gpMouseManager->SetPointer(CBT_ARROW_POINTER, mouseManager::COMBAT_SET);
        if (!ValidHex(lastCellIndex))
            break;
        ViewArmy(cell[lastCellIndex].get_army(), 0);
        ResetMouse();
        break;

    case SELECT_ATTACK_WALL:
        giNextAction = COMBAT_ACTION_CATAPULT_SHOOT;
        giNextActionGridIndex = lastCellIndex;
        giNextActionExtra = -1;
        break;

    case SELECT_FIRST_AID:
        giNextAction = COMBAT_ACTION_FIRST_AID_TENT_CURE;
        giNextActionGridIndex = lastCellIndex;
        giNextActionExtra = -1;
        break;
    }
}

VA(0x00476fe0, 0x2C4)
DC_ADDRESS(0x06de24, 0x2b4)
MAC_ADDRESS(0x084fe0, 0x2a0)
OD_ADDRESS(0x4d05f0, 0x2cf)
DC_LOC(2423, 46)
void combatManager::show_eagle_eye(int winning_group, int dialog_timeout)
{
    hero* winningHero = Heroes[winning_group];
    if (!winningHero)
        return;

    std::string msg;
    std::vector<type_dialog_resource> rewards;
    type_dialog_resource reward;

    std::set<SpellID>::iterator x =
        EagleEyeSpellLearned[winning_group].begin();
    while (x != EagleEyeSpellLearned[winning_group].end()) {
        SpellID spell = *x;
        x++;
        reward.resource = RES_SPELL;
        reward.qualifier = spell;
        if (rewards.size() == 0) {
            msg = format_string((*GameText)[GENERAL_TEXT_EAGLE_EYE_LEARNS_SPELL_FORMAT], winningHero->name,
                                akSpellTraits[spell].m_name);
        } else {
            // Insert " and " before the last spell on each page.
            if (x == EagleEyeSpellLearned[winning_group].end()
                || rewards.size() == TNormalDialogInfo::NORMAL_DIALOG_ICON_COUNT - 1)
                msg += (*GameText)[GENERAL_TEXT_LIST_AND];
            else
                msg += DATA_COMPGEN(0x0066032c, listSeparator, ", ");
            msg += akSpellTraits[spell].m_name;
        }
        rewards.push_back(reward);
        if (rewards.size() == TNormalDialogInfo::NORMAL_DIALOG_ICON_COUNT
            || x == EagleEyeSpellLearned[winning_group].end()) {
            msg += DATA_COMPGEN(0x006603ec, saveExtensionDot, ".");
            launch_sample(
                format_string(DATA_COMPGEN(0x00670268, pickupSampleFormat,
                                           "pickup%02d.82M"),
                              SRandom(1, PICKUP_SAMPLE_COUNT))
                    .c_str());
            extended_dialog(msg.c_str(), rewards, DIALOG_CENTER, DIALOG_CENTER,
                            dialog_timeout);
            rewards.clear();
        }
    }
}

VA(0x004772b0, 0x1BF)
DC_ADDRESS(0x06e0d8, 0xf0)
MAC_ADDRESS(0x085280, 0x14c)
OD_ADDRESS(0x4d0980, 0x15b)
DC_LOC(2475, 21)
void combatManager::show_looted_artifacts(
    std::vector<type_artifact>& looted_artifacts, int dialog_timeout)
{
    type_artifact* artifact = looted_artifacts.begin();
    // Dead in retail (never read; SoD 3.1 /Od 0x4d09b6, confirmed in
    // Complete): the empty string is constructed and destroyed.
    std::string msg;
    std::vector<type_dialog_resource> rewards;
    type_dialog_resource reward;

    while (artifact != looted_artifacts.end()) {
        reward.resource = RES_ARTIFACT;
        reward.qualifier =
            static_cast<unsigned short>(artifact->type)
            | (static_cast<unsigned short>(artifact->spell) << 16);
        rewards.push_back(reward);
        artifact++;
        if (artifact == looted_artifacts.end()
            || rewards.size() == TNormalDialogInfo::NORMAL_DIALOG_ICON_COUNT) {
            launch_sample(
                format_string(DATA_COMPGEN(0x00670268, pickupSampleFormat,
                                           "pickup%02d.82M"),
                              SRandom(1, PICKUP_SAMPLE_COUNT))
                    .c_str());
            extended_dialog((*GameText)[GENERAL_TEXT_COMBAT_CAPTURED_ARTIFACT], rewards,
                            DIALOG_CENTER, DIALOG_CENTER, dialog_timeout);
            rewards.clear();
        }
    }
}

// Dreamcast restores the mouse with an extra Enable after ShowPointer.
// SoD 0x4d108b proceeds directly to the rest of the victory sequence.
VA(0x00477470, 0x58C)
DC_ADDRESS(0x06e1c8, 0x6d0)
MAC_ADDRESS(0x0853cc, 0x6e4)
DC_LOC(2504, 262)
void combatManager::DoVictory(int winningGroup)
{
    int iLastAliveSideIndex = 1 - winningGroup;
    if (iLastAliveSideIndex == COMBAT_ATTACKER && Heroes[COMBAT_ATTACKER]) {
        Heroes[COMBAT_ATTACKER]->remove_artifact(eArtifactHolyGrail);
    } else if (iLastAliveSideIndex == COMBAT_DEFENDER && Heroes[COMBAT_DEFENDER]) {
        Heroes[COMBAT_DEFENDER]->remove_artifact(eArtifactHolyGrail);
    } else if (iLastAliveSideIndex == LOSING_SIDE_BOTH) {
        if (Heroes[COMBAT_ATTACKER])
            Heroes[COMBAT_ATTACKER]->remove_artifact(eArtifactHolyGrail);
        if (Heroes[COMBAT_DEFENDER])
            Heroes[COMBAT_DEFENDER]->remove_artifact(eArtifactHolyGrail);
    }

    for (int side = 0; side < NUM_SIDES; side++) {
        int survivingTroops = 0;
        int lastAliveSlot = -1;
        for (int slot = 0; slot < MAX_COMBAT_ARMIES; slot++) {
            army* stack = &Armies[side][slot];
            if (stack->armyType == eCreatureNone)
                continue;
            if (stack->numTroops > 0) {
                lastAliveSlot = slot;
                if (stack->numTroopsBattleResurrected > 0)
                    stack->numTroops -= stack->numTroopsBattleResurrected;
                if (stack->numTroops < 0)
                    stack->numTroops = 0;
                survivingTroops += stack->numTroops;
            }
        }
        // Retail bug: war machines, arrow towers, clones and summoned
        // creatures count as survivors too. If all real stacks were raised
        // only for this battle, a First Aid Tent is enough to leave the
        // hero without an army.
        if (survivingTroops == 0 && lastAliveSlot != -1)
            Armies[side][lastAliveSlot].numTroops = 1;
    }

    // Raise troops from each stack separately. Count at most the raised
    // creature's hit points per casualty. If the total rounds down to zero,
    // any casualties still yield one creature.
    SkeletonsCreated = 0;
    if (winningGroup != COMBAT_WINNER_NONE && Heroes[winningGroup]) {
        float necromancyFactor = Heroes[winningGroup]->GetNecromancyFactor(true);
        if (necromancyFactor > 0.0f) {
            skeleton_type =
                Heroes[winningGroup]->getNecromancyCreature();
            int raisedHitPoints =
                akCreatureTypeTraits[skeleton_type].hitPoints;
            bool anythingDied = false;
            for (int slot = 0; slot < MAX_COMBAT_ARMIES; slot++) {
                army* stack = &Armies[iLastAliveSideIndex][slot];
                // Retail bug: Summoned elementals and clones count too, so
                // necromancy raises troops from creatures that were never in
                // the army.
                if (stack->armyType != eCreatureNone) {
                    int killed = stack->origNumTroops - stack->numTroops;
                    if (killed > 0) {
                        anythingDied = true;
                        int hitPoints =
                            akCreatureTypeTraits[stack->armyType].hitPoints;
                        if (hitPoints > raisedHitPoints)
                            hitPoints = raisedHitPoints;
                        int lostHitPoints = hitPoints * killed;
                        int raised = static_cast<int>(
                            lostHitPoints * necromancyFactor / raisedHitPoints);
                        if (raised > killed)
                            raised = killed;
                        SkeletonsCreated += raised;
                    }
                }
            }
            if (anythingDied && SkeletonsCreated < 1)
                SkeletonsCreated = 1;
        }
    }

    UpdateArmyGroup(COMBAT_ATTACKER);
    UpdateArmyGroup(COMBAT_DEFENDER);
    if (Heroes[COMBAT_DEFENDER]) {
        Heroes[COMBAT_DEFENDER]->SetPrimarySkill(ePriSkillAttack, OriginalAttackSkill);
        Heroes[COMBAT_DEFENDER]->SetPrimarySkill(ePriSkillDefense, OriginalDefenseSkill);
        Heroes[COMBAT_DEFENDER]->SetPrimarySkill(ePriSkillPower, OriginalPowerSkill);
        if (combatTown) {
            Heroes[COMBAT_DEFENDER]->mana =
                min(original_mana, Heroes[COMBAT_DEFENDER]->mana);
        }
    }

    int iExperience = 0;
    std::vector<type_artifact> looted_artifacts;
    if (winningGroup != COMBAT_WINNER_NONE && Heroes[winningGroup]) {
        CalculateGainedExperience(winningGroup, &iExperience);
        // A local winner gets experience after the results window closes.
        if (!IsLocalHuman[winningGroup])
            Heroes[winningGroup]->GiveExperience(
                iExperience, !IsLocalHuman[winningGroup]);
        RaiseUndead(winningGroup);
        LearnSpellFromEagleEye(winningGroup);
        LootDeadHero(winningGroup, looted_artifacts);
    }
    if (winningGroup != COMBAT_WINNER_NONE) {
        if (Heroes[winningGroup])
            Heroes[winningGroup]->ApplyBattleWinTemps();
        if (Heroes[iLastAliveSideIndex])
            Heroes[iLastAliveSideIndex]->ApplyBattleLossTemps();
    } else {
        if (Heroes[COMBAT_ATTACKER])
            Heroes[COMBAT_ATTACKER]->ApplyBattleLossTemps();
        if (Heroes[COMBAT_DEFENDER])
            Heroes[COMBAT_DEFENDER]->ApplyBattleLossTemps();
    }

    FreeArmies();
    if (!IsQuickCombat())
        mainWindow->combat_message("", false, false);
    gpMouseManager->bNoChangePointer = 0;
    gpMouseManager->SetPointer(CBT_ARROW_POINTER, mouseManager::COMBAT_SET);
    gpMouseManager->ShowPointer(false);
    if (!IsQuickCombat()) {
        gpWindowManager->screenBitmap->Darken(0, 0, SCREEN_WIDTH,
                                                SCREEN_HEIGHT);
        gpWindowManager->UpdateScreen();
    }

    int DIALOG_TIMEOUT = DIALOG_TIMEOUT_MS;
    if (gbRemoteOn && !gbThisNetGotAdventureControl) {
        giDialogTimeout = GameTime::Get() + DIALOG_TIMEOUT;
    } else {
        giDialogTimeout = 0;
        DIALOG_TIMEOUT = 0;
    }
    if (gbGoSolo)
        giDialogTimeout = GameTime::Get() + SOLO_DIALOG_TIMEOUT_MS;

    if (winningGroup != COMBAT_WINNER_NONE && iPlayer[winningGroup] != NO_PLAYER
        && gpGame->IsLocalHuman(iPlayer[winningGroup])) {
        {
            TCombatResultsWindow results_window(
                Heroes[COMBAT_ATTACKER], Heroes[COMBAT_DEFENDER],
                winningGroup, winningGroup,
                combatTown != NULL, iExperience);
            gpSoundManager->StartMP3(
                combatMusicFile[combatMusic], MILES_PLAY_ONCE);
            results_window.DoModal();
        }
        if (Heroes[winningGroup]) {
            Heroes[winningGroup]->GiveExperience(
                iExperience, !IsLocalHuman[winningGroup]);
            show_eagle_eye(winningGroup, DIALOG_TIMEOUT);
            show_looted_artifacts(looted_artifacts, DIALOG_TIMEOUT);
        }
    } else if (!gbGoSolo) {
        TCombatResultsWindow results_window(
            Heroes[COMBAT_ATTACKER], Heroes[COMBAT_DEFENDER],
            1 - winningGroup, winningGroup,
            combatTown != NULL, 0);
        gpSoundManager->StartMP3(
            combatMusicFile[combatMusic], MILES_PLAY_ONCE);
        results_window.DoModal();
    }

    giDialogTimeout = 0;
}

// Drop the odd gold piece before applying the hero's surrender discount.
VA(0x00477a00, 0xB2)
DC_ADDRESS(0x06e898, 0xf8)
MAC_ADDRESS(0x085b14, 0x184)
OD_ADDRESS(0x4d1520, 0xf5)
DC_LOC(2770, 22)
long combatManager::get_surrender_cost()
{
    long cost = 0;

    for (int slot = 0; slot < MAX_COMBAT_ARMIES; ++slot) {
        army* currentArmy = &Armies[currControl][slot];
        // Retail bug: War machines are not skipped, so the price also covers
        // half of what they cost.
        if (currentArmy->IsActive()
            && !currentArmy->Is(creatureSummoned)
            && currentArmy->numTroops
                > currentArmy->numTroopsBattleResurrected) {
            cost += (currentArmy->numTroops
                     - currentArmy->numTroopsBattleResurrected)
                  * akCreatureTypeTraits[currentArmy->armyType].cost[GOLD];
        }
    }

    cost /= 2;
    cost *= Heroes[currControl]->GetSurrenderCostFactor();
    return cost;
}

// Windows omits Dreamcast's FullUpdate after both the surrender and
// retreat dialogs.
DC_ADDRESS(0x06e990, 0x80)
MAC_ADDRESS(0x085c98, 0xd4)
DC_LOC(2800, 9)
int combatManager::DoSurrender()
{
    giSurrenderCost = get_surrender_cost();
    sprintf(gText, (*GameText)[GENERAL_TEXT_COMBAT_SURRENDER_OFFER_FORMAT],
            Heroes[1 - currControl]->name, giSurrenderCost);
    NormalDialog(gText, NORMAL_DIALOG_YESNO);
    return gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT;
}

VA(0x00477ac0, 0x95)
DC_ADDRESS(0x06ea10, 0x108)
MAC_ADDRESS(0x085d6c, 0xcc)
OD_ADDRESS(0x4d1720, 0x9e)
DC_LOC(2818, 43)
void combatManager::CheckChangeSelector()
{
    if (IsQuickCombat())
        return;

    army* currentArmy = get_current_army();
    if (m_selectorArmy != currentArmy) {
        UpdateGrid(0, 1);
        m_selectorArmy = currentArmy;
        if (!currentArmy->Is(creatureDead)
                && currentArmy->currFrameType != cs_wait) {
            currentArmy->currFrameType = cs_wait;
            currentArmy->currFrameIndex = 0;
        }
        DrawFrame();
    }
}

VA(0x00477b60, 0xB6)
DC_ADDRESS(0x06eb18, 0xa4)
MAC_ADDRESS(0x085e38, 0xf0)
OD_ADDRESS(0x4d17f0, 0xac)
DC_LOC(2869, 17)
void combatManager::TurnOffSelector(bool draw_it)
{
    if (m_selectorArmy) {
        if (draw_it) {
            ResetLimitCreature();
            if (!m_selectorArmy->Is(creatureDead))
                MarkCreatureEffect(m_selectorArmy->group,
                                   m_selectorArmy->index);
        }

        m_selectorArmy = NULL;
        if (draw_it)
            DrawFrame(true, true);
    }
}

VA(0x00477c20, 0x1E4)
DC_ADDRESS(0x06ebbc, 0x15c)
MAC_ADDRESS(0x085f28, 0x258)
OD_ADDRESS(0x4d18d0, 0x1db)
DC_LOC(2894, 62)
void combatManager::CheckChangeHighlighter(int current_index)
{
    if (IsQuickCombat() || bBattleOver)
        return;

    army* currentArmy;
    if (ValidHex(current_index) && cell[current_index].HasArmy())
        currentArmy = cell[current_index].get_army();
    else
        currentArmy = NULL;

    if (currentArmy && currentArmy->gridIndex == highlighterIndex)
        return;

    ResetLimitCreature();
    if (highlighterOn) {
        if (cell[highlighterIndex].HasArmy())
            MarkCreatureEffect(cell[highlighterIndex].armyGroup,
                               cell[highlighterIndex].armyIndex);
        highlighterOn = false;
        highlighterIndex = INVALID_HEX_INDEX;
    }

    if (currentArmy) {
        highlighterIndex = currentArmy->gridIndex;
        highlighterOn = true;
        if (currentArmy->stdIcon->IsValidSeq(cs_fidget)
                && currentArmy->currFrameType != cs_fidget) {
            currentArmy->currFrameType = cs_fidget;
            currentArmy->currFrameIndex = 0;
        } else if (currentArmy->currFrameType != cs_wait) {
            currentArmy->currFrameType = cs_wait;
            currentArmy->currFrameIndex = 0;
        }
        MarkCreatureEffect(currentArmy->group, currentArmy->index);
    }

    DrawFrame(true, true);
}

VA(0x00477e10, 0xC2)
DC_ADDRESS(0x06ed18, 0xa4)
MAC_ADDRESS(0x086180, 0xfc)
OD_ADDRESS(0x4d1b30, 0xad)
DC_LOC(2964, 19)
void combatManager::TurnOffHighlighter(bool draw_it)
{
    if (highlighterOn) {
        if (draw_it) {
            ResetLimitCreature();
            MarkCreatureEffect(cell[highlighterIndex].armyGroup,
                               cell[highlighterIndex].armyIndex);
        }

        highlighterOn = false;
        highlighterIndex = INVALID_HEX_INDEX;
        if (draw_it)
            DrawFrame(true, true);
    }
}

// A destroyed tower loses its turn. A surviving tower fires
// automatically unless the player controls it.
//
// Dreamcast's void CheckCastleAttack at 0x6edbc fires a whole volley.
// SoD 0x4d1c10 and Mac retain a Boolean helper for the active tower.
// Complete expands this newer version in Main.
MAC_ADDRESS(0x08627c, 0x10c)
bool combatManager::CheckCastleAttack()
{
    if (fortificationLevel < eFortificationCitadel)
        return false;

    army* currentArmy = get_current_army();
    if (currentArmy->armyType != eCreatureArrowTower)
        return false;

    TWallSection wall;
    switch (currentArmy->gridIndex) {
    case LOWER_TOWER_DRAW_GRIDINDEX:
        wall = eWallSectionLowerTower;
        break;
    case MAIN_BUILDING_GRIDINDEX:
        wall = eWallSectionMainBuilding;
        break;
    case UPPER_TOWER_GRIDINDEX:
        wall = eWallSectionUpperTower;
        break;
    }

    if (wallLevel[wall] == 0) {
        currentArmy->sMonInfo.attributes |= creatureDead;
        giNextAction = COMBAT_ACTION_SKIP_TURN;
        return true;
    }
    if (!is_computer_action())
        return false;
    chooseArrowTowerAction();
    ResetMouse();
    return true;
}

// Windows omits Dreamcast's FullUpdate after the surrender dialogs.
VA(0x00477ee0, 0x3E5)
DC_ADDRESS(0x06ee60, 0x338)
MAC_ADDRESS(0x086388, 0x3c4)  // exhaustive command order-map + call graph
DC_LOC(3038, 85)
void combatManager::CheckGetAIMove()
{
    bool isHuman = false;
    if (iPlayer[currControl] >= 0
            && gpGame->IsHuman(iPlayer[currControl]))
        isHuman = true;

    bool proceed = false;
    if (!InPlacementPhase && AICheckRetreat()) {
        proceed = true;
        if (isHuman) {
            if (!auto_retreat_on) {
                proceed = false;
            } else {
                std::string result = format_string(
                    (*GameText)[GENERAL_TEXT_COMBAT_RETREAT_OVERWHELMED_FORMAT], Heroes[currControl]->name);
                NormalDialog(result.c_str(), NORMAL_DIALOG_YESNO);
                if (gpWindowManager->dialogReturn
                        == DIALOG_RETURN_DECLINE) {
                    proceed = false;
                    auto_retreat_on = false;
                }
            }
        }
    }

    if (proceed) {
        long combatValue = 0;
        if (Heroes[1 - currControl] && Heroes[currControl]) {
            for (int slot = 0; slot < MAX_COMBAT_ARMIES; ++slot) {
                army* currentArmy = &Armies[currControl][slot];
                if (currentArmy->IsActive()) {
                    combatValue += currentArmy->numTroops
                        * akCreatureTypeTraits[currentArmy->armyType].cost[GOLD];
                }
            }

            giSurrenderCost = get_surrender_cost();
            if ((!combatTown || currControl == COMBAT_ATTACKER)
                    && gpGame->player[iPlayer[currControl]].resources[GOLD]
                        >= giSurrenderCost + DEFAULT_HERO_GOLD_COST
                    && combatValue > giSurrenderCost + DEFAULT_HERO_GOLD_COST) {
                std::string msg;
                if (isHuman) {
                    msg = format_string((*GameText)[GENERAL_TEXT_COMBAT_SAVE_ARMY_PROMPT_FORMAT],
                                        Heroes[currControl]->name,
                                        giSurrenderCost);
                    NormalDialog(msg.c_str(), NORMAL_DIALOG_YESNO,
                                 DIALOG_CENTER, DIALOG_CENTER, GOLD, giSurrenderCost);
                    if (gpWindowManager->dialogReturn
                            == DIALOG_RETURN_ACCEPT) {
                        giNextAction = COMBAT_ACTION_SURRENDER;
                        giNextActionExtra = giSurrenderCost;
                        return;
                    }
                }
            }
        }

        giNextAction = COMBAT_ACTION_RETREAT;
        return;
    }

    DoCompAI(currControl);
}

VA(0x004782d0, 0x5B5)
DC_ADDRESS(0x06f198, 0x45c)
MAC_ADDRESS(0x08674c, 0x5ac)  // exhaustive command order-map + body MAC_ABSTRACTION_FROM(tokens1:839c88458f96,27.4105): HasBuilding preserves the get_building_mask accessor beneath the restored town-gate call; its expanded 64-bit return changes PPC allocation.
DC_LOC(3131, 181)
void combatManager::GetControl()
{
    lastCellIndex = INVALID_HEX_INDEX;
    lastCommand = COMBAT_COMMAND_UNSET;

    if (!autoCombatOn && !gbGoSolo)
        gpInputManager->Flush();

    if (status == STATUS_ACTIVE
            && !IsQuickCombat())
        gpMouseManager->SetPointer(CBT_ARROW_POINTER, mouseManager::COMBAT_SET);

    CheckChangeSelector();

    // Retail bug: the last test compares the defender's player number with 0,
    // so a computer attacker is treated specially only against player 0.
    if (!gbRemoteOn
            || iPlayer[COMBAT_ATTACKER] == NO_PLAYER || iPlayer[COMBAT_DEFENDER] == NO_PLAYER
            || !gpGame->IsHuman(iPlayer[COMBAT_DEFENDER])
            || (!gpGame->IsHuman(iPlayer[COMBAT_ATTACKER])
                && iPlayer[COMBAT_DEFENDER] == 0))
        gbThisNetHasControl = 1;
    else if (iPlayer[currControl] >= 0
             && gpGame->IsHuman(iPlayer[currControl])
             && !gpGame->IsLocalHuman(iPlayer[currControl]))
        gbThisNetHasControl = 0;
    else
        gbThisNetHasControl = 1;

    if (mainWindow && mainWindow->m_controlSubWindow) {
        if ((autoCombatOn || gbGoSolo)
                && is_computer_action()) {
            mainWindow->m_controlSubWindow->DisableAllButtons();
            if (autoCombatOn && IsHuman[currControl]) {
                mainWindow->WidgetClearStatus(
                    TCombatWindow::COMBAT_AUTO_COMBAT_ID, widget::WIDGET_DIMMED_NODRAW);
                mainWindow->WidgetSetStatus(
                    TCombatWindow::COMBAT_AUTO_COMBAT_ID, widget::WIDGET_HIGHLIGHTED);
            }
        } else if (iPlayer[currControl] >= 0
                && gpGame->IsLocalHuman(iPlayer[currControl])) {
            mainWindow->BroadcastMessage(
                MESSAGE_WIDGET, widget::WIDGET_SET_PLAYER_PALETTE_COLORS,
                TCombatWindow::COMBAT_CONTROL_BACKGROUND_ID, iPlayer[currControl]);

            if (!Heroes[1 - currControl] || !Heroes[currControl]
                    || (combatTown && currControl == COMBAT_DEFENDER))
                mainWindow->WidgetSetStatus(
                    TCombatWindow::COMBAT_SURRENDER_ID, widget::WIDGET_DIMMED_NODRAW);
            else
                mainWindow->WidgetClearStatus(
                    TCombatWindow::COMBAT_SURRENDER_ID, widget::WIDGET_DIMMED_NODRAW);

            if (!Heroes[currControl]
                    || (currControl == COMBAT_DEFENDER && combatTown
                        && (combatTown->townType != eTownStronghold
                            || !combatTown->HasBuilding(const_escape_tunnel, true))))
                mainWindow->WidgetSetStatus(
                    TCombatWindow::COMBAT_RETREAT_ID, widget::WIDGET_DIMMED_NODRAW);
            else
                mainWindow->WidgetClearStatus(
                    TCombatWindow::COMBAT_RETREAT_ID, widget::WIDGET_DIMMED_NODRAW);

            mainWindow->WidgetClearStatus(
                TCombatWindow::COMBAT_OPTIONS_ID, widget::WIDGET_DIMMED_NODRAW);
            mainWindow->WidgetClearStatus(
                TCombatWindow::COMBAT_AUTO_COMBAT_ID, widget::WIDGET_HIGHLIGHTED);

            if (IsHuman[COMBAT_ATTACKER] && IsHuman[COMBAT_DEFENDER])
                mainWindow->WidgetSetStatus(
                    TCombatWindow::COMBAT_AUTO_COMBAT_ID, widget::WIDGET_DIMMED_NODRAW);
            else
                mainWindow->WidgetClearStatus(
                    TCombatWindow::COMBAT_AUTO_COMBAT_ID, widget::WIDGET_DIMMED_NODRAW);

            if (InPlacementPhase) {
                mainWindow->WidgetClearStatus(
                    TCombatWindow::COMBAT_PLACEMENT_NEXT_ID, widget::WIDGET_DIMMED_NODRAW);
                mainWindow->WidgetClearStatus(
                    TCombatWindow::COMBAT_END_PLACEMENT_ID, widget::WIDGET_DIMMED_NODRAW);
            } else {
                mainWindow->WidgetClearStatus(
                    TCombatWindow::COMBAT_LOG_SCROLL_UP_ID, widget::WIDGET_DIMMED_NODRAW);
                mainWindow->WidgetClearStatus(
                    TCombatWindow::COMBAT_LOG_SCROLL_DOWN_ID, widget::WIDGET_DIMMED_NODRAW);

                if ((bSpellsCast[currControl] && !DebugNoSpellLimit)
                        || !Heroes[currControl]
                        || !Heroes[currControl]->IsWieldingArtifact(eArtifactSpellbook)
                        || InPlacementPhase)
                    mainWindow->WidgetSetStatus(
                        TCombatWindow::COMBAT_CAST_SPELL_ID, widget::WIDGET_DIMMED_NODRAW);
                else
                    mainWindow->WidgetClearStatus(
                        TCombatWindow::COMBAT_CAST_SPELL_ID, widget::WIDGET_DIMMED_NODRAW);

                if (is_in_second_phase() || InPlacementPhase)
                    mainWindow->WidgetSetStatus(
                        TCombatWindow::COMBAT_WAIT_ID, widget::WIDGET_DIMMED_NODRAW);
                else
                    mainWindow->WidgetClearStatus(
                        TCombatWindow::COMBAT_WAIT_ID, widget::WIDGET_DIMMED_NODRAW);

                // During placement, dim Wait again. During a normal turn,
                // enable Defend.
                //
                // Evidence: Both Windows builds use these two different IDs.
                if (InPlacementPhase)
                    mainWindow->WidgetSetStatus(
                        TCombatWindow::COMBAT_WAIT_ID, widget::WIDGET_DIMMED_NODRAW);
                else
                    mainWindow->WidgetClearStatus(
                        TCombatWindow::COMBAT_DEFEND_ID, widget::WIDGET_DIMMED_NODRAW);
            }

            mainWindow->DrawWindow(false);
            gpWindowManager->UpdateScreen(0, COMBAT_AREA_HEIGHT,
                SCREEN_WIDTH, SCREEN_HEIGHT - COMBAT_AREA_HEIGHT);
        } else {
            mainWindow->m_controlSubWindow->DisableAllButtons();
        }
    }

    ResetMouse();
    giNextAction = COMBAT_ACTION_NONE;
    DoSpellAI();
}

VA(0x00478890, 0x6E)
DC_ADDRESS(0x06f5f4, 0x70)
MAC_ADDRESS(0x086cf8, 0xb4)
OD_ADDRESS(0x4d29c0, 0xb6)
DC_LOC(3320, 34)
void combatManager::ResetMouse()
{
    if (IsQuickCombat())
        return;

    if (gbThisNetHasControl && iPlayer[currControl] >= 0
            && gpGame->IsHuman(iPlayer[currControl])) {
        lastCellIndex = INVALID_HEX_INDEX;
        if (mainWindow)
            mainWindow->ClearCombatMessages();
        gpInputManager->ForceMouseMove();
        return;
    }

    gpMouseManager->SetPointer(CBT_ARROW_POINTER, mouseManager::COMBAT_SET);
}

VA(0x00478900, 0x290)
DC_ADDRESS(0x06f664, 0x1c0)
MAC_ADDRESS(0x086dac, 0x1f8)
OD_ADDRESS(0x4d2ab0, 0x1e7)
DC_LOC(3365, 60)
bool combatManager::process_move_then_attack(message& msg)
{
    army* current_army = get_current_army();
    int oldFacing = current_army->facing;
    int oldGridIndex = current_army->gridIndex;

    ResetCyclingCreatures();
    current_army->joustBonus = 0;
    if (giNextActionExtra != -1 && oldGridIndex != giNextActionExtra) {
        if (current_army->move_to(giNextActionExtra, false)) {
            if (!current_army->Is(creatureDead))
                current_army->attack_hex(giNextActionGridIndex, false);
        }
    } else {
        if (!current_army->Is(creatureDead))
            current_army->attack_hex(giNextActionGridIndex, false);
        memset(m_obstacleAttackVisited, 0, COMBAT_GRID_CELLS);
        current_army->check_obstacle_attacks(false);
    }

    current_army->sMonInfo.attributes |= creatureDone;
    current_army->joustBonus = 0;
    if (giNextActionExtra != -1 && oldGridIndex != giNextActionExtra
            && (current_army->armyType == eCreatureHarpy
                || current_army->armyType == eCreatureHarpyHag)
            && !current_army->Is(creatureDead)
            && !current_army->IsIncapacitated()) {
        // Retail bug: Bind does not stop the return. A Harpy that a Dendroid
        // has just bound flies home and stays rooted there, because the
        // Dendroid no longer holds the binding and cannot release it.
        current_army->move_to(oldGridIndex, false);
    }

    if (oldFacing != current_army->facing
            && !current_army->Is(creatureDead)) {
        current_army->SetupAnimation();
        current_army->Turn(true);
    }

    if (CheckWin(&msg)) {
        gbProcessingCombatAction = 0;
        ResetMouse();
        return true;
    }

    CheckApplyGoodMorale(currArmyGroup, currArmyIndex);
    ResetCycleTimers();
    return false;
}

VA(0x00478b90, 0x1E5)
DC_ADDRESS(0x06f824, 0x160)
MAC_ADDRESS(0x086fa4, 0x22c)
OD_ADDRESS(0x4d2d10, 0x193)
DC_LOC(3431, 28)
void combatManager::process_first_aid(army* current_army)
{
    if (!ValidHex(giNextActionGridIndex))
        return;

    hexcell* targetCell = &cell[giNextActionGridIndex];
    army* targetArmy = targetCell->get_army();
    int healed = SRandom(
        1, static_cast<int>(
               current_army->get_controller()->GetFirstAidFactor()
               * 25.0f));
    healed = min(healed, targetArmy->residualDamage);
    targetArmy->residualDamage -= healed;
    current_army->sMonInfo.attributes |= creatureDone;

    if (!IsQuickCombat()) {
        SAMPLE2 sample = LoadPlaySample(
            DATA_COMPGEN(0x00660a94, regenerSampleName,
                         "Regener.wav"));
        std::string result = format_string(
            (*GameText)[GENERAL_TEXT_FIRST_AID_HEAL_FORMAT], current_army->GetName(),
            targetArmy->GetName(), healed);
        mainWindow->combat_message(result.c_str(), true, false);
        SpellEffect(eSpellEffectRegenerate, targetArmy,
                    DEFAULT_FRAME_DELAY, false);
        WaitEndSample(sample);
    }
}

// SoD 0x4d2f10 keeps the normal return value in a local. Dreamcast
// uses the two-int max overload and refreshes the screen once more
// on a failed surrender.
VA(0x00478d80, 0x1054)
DC_ADDRESS(0x06f984, 0x82a)
MAC_ADDRESS(0x0871d0, 0xb3c)  // anchor-callee exhaustive + single-fn gap
DC_LOC(3461, 272)
int combatManager::ProcessNextAction(message& msg, bool automaticTurn)
{
    if (!IsQuickCombat()) {
        mainWindow->ClearCombatMessages();
        mainWindow->m_heroSubWindows[COMBAT_ATTACKER]->UnShow();
        mainWindow->m_heroSubWindows[COMBAT_DEFENDER]->UnShow();
        mainWindow->m_creatureSubWindows[TCombatWindow::VERBOSE_LEFT]->UnShow();
        mainWindow->m_creatureSubWindows[TCombatWindow::VERBOSE_RIGHT]->UnShow();
        mainWindow->m_creatureSubWindows[TCombatWindow::COMPACT_LEFT]->UnShow();
        mainWindow->m_creatureSubWindows[TCombatWindow::COMPACT_RIGHT]->UnShow();
    }

    int result = 1;
    gbProcessingCombatAction = 1;
    if (!IsQuickCombat()) {
        if (giNextAction)
            gpMouseManager->SetPointer(CBT_ARROW_POINTER, mouseManager::COMBAT_SET);
        UpdateMouseGrid(INVALID_HEX_INDEX, 1);
        memset(iCurDrawGridShade, 0, sizeof(iCurDrawGridShade));
        if (UpdateGrid(0, 0))
            DrawFrame();
    }

    if (gbThisNetHasControl && gbRemoteOn
            && iPlayer[COMBAT_ATTACKER] >= 0 && iPlayer[COMBAT_DEFENDER] >= 0
            && gpGame->IsHuman(iPlayer[COMBAT_DEFENDER])
            && gpGame->IsHuman(iPlayer[COMBAT_ATTACKER])) {
        int seed = GameTime::Get();
        SRand(seed);
        CCombatMainMsg msg(giNextAction, giNextActionExtra, giNextActionGridIndex, giNextActionGridIndex2,
                                 seed);
        logFile.Log(
            DATA_COMPGEN(0x00670278, sendingCombatActionLog,
                         "Sending action [%d]--> [%d,%d,%d]"),
            giNextAction, giNextActionExtra, giNextActionGridIndex, giNextActionGridIndex2);
        if (!TransmitRemoteData(&msg,
                                iCombatControlNetPos[1 - currControl],
                                false, true))
            ShutDown(NULL);
    }

    army* currentArmy = get_current_army();
    int iReturn = 0;

    if (CheckWin(&msg)) {
        gbProcessingCombatAction = 0;
        ResetMouse();
        return 1;
    }

    switch (giNextAction) {
    case COMBAT_ACTION_CAST_SPELL:
        any_action_taken = true;
        ResetCyclingCreatures();
        // The pending-action payload is an int slot (DC CCombatMainMsg
        // giNextActionExtra) crossing into CastSpell's DC-proven SpellID.
        CastSpell(static_cast<SpellID>(giNextActionExtra) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */,
                  giNextActionGridIndex, eCasterHero, giNextActionGridIndex2, eMasteryNone, 3);
        // Retail bug: a Blind that Magic Mirror sends back to the active
        // stack does not end its turn. The blinded stack still acts.
        if (currentArmy->numTroops <= 0)
            iReturn = 1;
        ResetCycleTimers();
        break;

    case COMBAT_ACTION_ARMY_MOVE:
        any_action_taken = true;
        ResetCyclingCreatures();
        currentArmy->move_to(giNextActionGridIndex, true);
        currentArmy->joustBonus = 0;
        currentArmy->sMonInfo.attributes |= creatureDone;
        if (CheckWin(&msg)) {
            gbProcessingCombatAction = 0;
            ResetMouse();
            return 2;
        }
        CheckApplyGoodMorale(currArmyGroup, currArmyIndex);
        iReturn = 1;
        ResetCycleTimers();
        break;

    case COMBAT_ACTION_ARMY_SHOOT_ATTACK:
        any_action_taken = true;
        ResetCyclingCreatures();
        currentArmy->attack_hex(giNextActionGridIndex, true);
        currentArmy->sMonInfo.attributes |= creatureDone;
        if (CheckWin(&msg)) {
            gbProcessingCombatAction = 0;
            ResetMouse();
            return 2;
        }
        if (currentArmy->armyType != eCreatureArrowTower) {
            CheckApplyGoodMorale(currArmyGroup, currArmyIndex);
            memset(m_obstacleAttackVisited, 0, COMBAT_GRID_CELLS);
            currentArmy->check_obstacle_attacks(false);
        }
        iReturn = 1;
        ResetCycleTimers();
        break;

    case COMBAT_ACTION_ARMY_CAST_SPELL:
        any_action_taken = true;
        ResetCyclingCreatures();
        currentArmy->cast_spell(giNextActionGridIndex);
        currentArmy->sMonInfo.attributes |= creatureDone;
        // Retail bug: unlike a move or a shot, a creature's spell is not
        // followed by a check for the end of the battle. The caster can
        // still get good morale after it killed the last enemy.
        CheckApplyGoodMorale(currArmyGroup, currArmyIndex);
        iReturn = 1;
        ResetCycleTimers();
        break;

    case COMBAT_ACTION_ARMY_MELEE_ATTACK:
        any_action_taken = true;
        if (process_move_then_attack(msg))
            return 2;
        iReturn = 1;
        break;

    case COMBAT_ACTION_RETREAT:
        if ((Heroes[COMBAT_ATTACKER]
                && Heroes[COMBAT_ATTACKER]->IsWieldingArtifact(eArtifactShacklesOfWar))
            || (Heroes[COMBAT_DEFENDER]
                && Heroes[COMBAT_DEFENDER]->IsWieldingArtifact(eArtifactShacklesOfWar))) {
            sprintf(gText, (*GameText)[GENERAL_TEXT_SHACKLES_PREVENT_RETREAT_FORMAT],
                    Heroes[currControl]->name);
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT);
            break;
        }
        any_action_taken = true;
        SideRetreated[currControl] = 1;
        ResetCycleTimers();
        break;

    case COMBAT_ACTION_SURRENDER:
        if ((Heroes[COMBAT_ATTACKER]
                && Heroes[COMBAT_ATTACKER]->IsWieldingArtifact(eArtifactShacklesOfWar))
            || (Heroes[COMBAT_DEFENDER]
                && Heroes[COMBAT_DEFENDER]->IsWieldingArtifact(eArtifactShacklesOfWar))) {
            sprintf(gText, (*GameText)[GENERAL_TEXT_SHACKLES_PREVENT_SURRENDER_FORMAT],
                    Heroes[currControl]->name);
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT);
            break;
        }
        any_action_taken = true;
        SideSurrendered[currControl] = 1;
        gpGame->player[iPlayer[currControl]].resources[GOLD] -= giNextActionExtra;
        gpGame->player[iPlayer[1 - currControl]].resources[GOLD] += giNextActionExtra;
        ResetCycleTimers();
        break;

    case COMBAT_ACTION_ARMY_DEFENSE:
        // Retail bug: a stack that defended last round, died before its
        // turn and is raised while others wait is still marked as
        // defending. Defend then does nothing and does not end the turn, so
        // the computer orders it forever.
        if (!currentArmy->Is(creatureDone | creatureDefending)) {
            currentArmy->sMonInfo.attributes |= creatureDone;
            if (InPlacementPhase || currentArmy->Is(creatureSiegeWeapon))
                currentArmy->DefendBonus = 0;
            else {
                std::string message;
                currentArmy->sMonInfo.attributes |= creatureDefending;
                currentArmy->DefendBonus = max(
                    currentArmy->sMonInfo.defenseSkill * 20 / 100, 1);

                if (currentArmy->numTroops == 1)
                    message = format_string((*GameText)[GENERAL_TEXT_COMBAT_DEFEND_ONE_FORMAT],
                                            currentArmy->GetName(),
                                            currentArmy->DefendBonus);
                else
                    message = format_string((*GameText)[GENERAL_TEXT_COMBAT_DEFEND_MANY_FORMAT],
                                            currentArmy->GetName(),
                                            currentArmy->DefendBonus);
                mainWindow->combat_message(message.c_str(), true, false);
            }
            currentArmy->sMonInfo.defenseSkill += currentArmy->DefendBonus;
        }
        memset(m_obstacleAttackVisited, 0, COMBAT_GRID_CELLS);
        currentArmy->check_obstacle_attacks(false);
        iReturn = 1;
        break;

    case COMBAT_ACTION_ARMY_WAIT:
        currentArmy->sMonInfo.attributes |= creatureWaiting;
        if (!InPlacementPhase) {
            std::string message;
            if (currentArmy->numTroops == 1)
                message = format_string((*GameText)[GENERAL_TEXT_COMBAT_WAIT_ONE_FORMAT],
                                        currentArmy->GetName());
            else
                message = format_string((*GameText)[GENERAL_TEXT_COMBAT_WAIT_MANY_FORMAT],
                                        currentArmy->GetName());
            mainWindow->combat_message(message.c_str(), true, false);
        }
        memset(m_obstacleAttackVisited, 0, COMBAT_GRID_CELLS);
        currentArmy->check_obstacle_attacks(false);
        iReturn = 1;
        break;

    case COMBAT_ACTION_CATAPULT_SHOOT:
        ResetCyclingCreatures();
        any_action_taken = true;
        currentArmy->AttackWall(giNextActionGridIndex);
        currentArmy->sMonInfo.attributes |= creatureDone;
        CheckApplyGoodMorale(currArmyGroup, currArmyIndex);
        iReturn = 1;
        ResetCycleTimers();
        break;

    case COMBAT_ACTION_FIRST_AID_TENT_CURE:
        process_first_aid(currentArmy);
        iReturn = 1;
        break;

    case COMBAT_ACTION_SKIP_TURN:
        currentArmy->sMonInfo.attributes |= creatureDone;
        iReturn = 1;
        break;
    }

    giNextAction = COMBAT_ACTION_NONE;
    if (CheckWin(&msg)) {
        gbProcessingCombatAction = 0;
        ResetMouse();
        return 2;
    }

    TestRaiseDoor();
    if (iReturn) {
        // Retail bug: Bad morale is rolled here, before
        // UpdateArmyLuckAndMorale has seen a new stack. Demons raised by a
        // Pit Lord can freeze from the morale of whoever used that slot
        // before.
        while (!NextArmy(true)) {
            ResetRound();
        }
    }
    // Retail bug: When the turn does not end, as after a hero's spell,
    // nobody clears the input queue. A key pressed during the animation acts
    // once it is over.
    CheckChangeSelector();
    // Retail bug: this comes after the next stack was chosen. When Sorrow
    // or Mirth ends with the round, the first stack of the new round still
    // rolls for bad morale with the old value.
    UpdateArmyLuckAndMorale();
    gbProcessingCombatAction = 0;
    ResetMouse();
    return result;
}

VA(0x00479de0, 0x14F)
DC_ADDRESS(0x0701b0, 0x10a)
MAC_ADDRESS(0x087d0c, 0x164)
OD_ADDRESS(0x4d3ed0, 0x1a1)
DC_LOC(3742, 40)
void combatManager::ResetCyclingCreatures()
{
    int side;
    int cyclingCreatures = 0;
    for (side = 0; side < NUM_SIDES; side++) {
        for (int slot = 0; slot < numArmies[side]; slot++) {
            army* stack = &Armies[side][slot];
            if (!stack->Is(creatureDead)
                    && stack->currFrameType == cs_fidget) {
                cyclingCreatures++;
                MarkCreatureEffect(side, slot);
            }
        }
    }

    if (!cyclingCreatures)
        return;

    ComputeMaxExtent();
    for (side = 0; side < NUM_SIDES; side++) {
        for (int slot = 0; slot < numArmies[side]; slot++) {
            army* stack = &Armies[side][slot];
            if (!stack->Is(creatureDead)) {
                stack->currFrameType = cs_wait;
                stack->currFrameIndex = 0;
                stack->iLastFidgetTime = GameTime::Get();
            }
        }
    }
    cmbtHeroLastFidgetTime[COMBAT_ATTACKER] =
        cmbtHeroLastFidgetTime[COMBAT_DEFENDER] = GameTime::Get();
    DrawFrame(true, true);
}

// Offset each stack's next idle animation from the same clock reading.
VA(0x00479f30, 0x8B)
DC_ADDRESS(0x0702bc, 0xda)
MAC_ADDRESS(0x087e70, 0xa4)
OD_ADDRESS(0x4d40e0, 0xd3)
DC_LOC(3790, 20)
void combatManager::ResetCycleTimers()
{
    int side;
    int slot;
    army* stack;
    unsigned long now = GameTime::Get();
    cmbtHeroLastFidgetTime[COMBAT_ATTACKER] = now;
    cmbtHeroLastFidgetTime[COMBAT_DEFENDER] = now;

    for (side = 0; side < NUM_SIDES; side++)
        for (slot = 0; slot < numArmies[side]; slot++) {
            stack = &Armies[side][slot];
            if (stack->sMonFrameInfo.iFidgetFrequency > 51)
                stack->iLastFidgetTime =
                    now + 2 * Random(50, stack->sMonFrameInfo.iFidgetFrequency)
                        - stack->sMonFrameInfo.iFidgetFrequency;
        }
}

DC_ADDRESS(0x070398, 0x28)
MAC_ADDRESS(0x087f14, 0x44)
DC_LOC(3819, 5)
void combatManager::SetCombatViewArmy(int iNewCombatViewArmy)
{
    gConfig.iCombatViewArmy = iNewCombatViewArmy;
    DrawFrame();
    WritePrefs();
}

VA(0x00479fc0, 0x131)
DC_ADDRESS(0x0703c0, 0xb4)
MAC_ADDRESS(0x087f58, 0xec)
OD_ADDRESS(0x4d4240, 0xaf)
DC_LOC(3836, 23)
void combatManager::SetCombatGrid(int bCombatShowEntireGrid,
                                  int bCombatShowMouseHex,
                                  int iCombatGridLevel,
                                  bool draw_it_now)
{
    if (gConfig.bCombatShowEntireGrid == bCombatShowEntireGrid
            && gConfig.bCombatShowMouseHex == bCombatShowMouseHex
            && gConfig.iCombatGridLevel == iCombatGridLevel)
        return;

    UpdateMouseGrid(INVALID_HEX_INDEX, 0);
    gConfig.bCombatShowEntireGrid = bCombatShowEntireGrid;
    gConfig.bCombatShowMouseHex = bCombatShowMouseHex;
    gConfig.iCombatGridLevel = iCombatGridLevel;

    bBackgroundDrawn = 0;
    if (iCombatGridLevel)
        SetupGridForArmy(get_current_army());
    if (draw_it_now)
        DrawFrame();
    ResetMouse();
    WritePrefs();
}

// Fade the summoned stack into its updated bounding rectangle.
//
// Dreamcast calls the window manager overloads that take an SLimitData
// by const reference. Its right and bottom edges are inclusive.
VA(0x0047a100, 0x1CD)
DC_ADDRESS(0x070474, 0x1dc)
MAC_ADDRESS(0x088044, 0x2f0)
DC_LOC(3867, 45)
army* combatManager::AddArmy(int iSide, int iMonType, int iMonQty,
                             int iGridIndex, int iSetAttributes,
                             int bFizzleItIn)
{
    long candidate;
    int iSlot = NO_COMBAT_STACK;
    long replaced = 0;
    for (candidate = 0; candidate < MAX_COMBAT_ARMIES; candidate++) {
        if (Armies[iSide][candidate].armyType == eCreatureNone) {
            iSlot = candidate;
            break;
        }
        if (Armies[iSide][candidate].numTroops == 0
                && Armies[iSide][candidate].Is(creatureDead)
                && Armies[iSide][candidate].Is(creatureSummoned)) {
            iSlot = candidate;
            replaced = 1;
            break;
        }
    }
    if (iSlot == NO_COMBAT_STACK || cell[iGridIndex].HasArmy())
        return NULL;

    army* newArmy = &Armies[iSide][iSlot];
    newArmy->Init(iMonType, iMonQty, Heroes[iSide], iSide, iSlot, iGridIndex,
                  -1);
    newArmy->LoadResources();
    newArmy->sMonInfo.attributes |= iSetAttributes;
    if (!replaced)
        numArmies[iSide]++;

    if (!bFizzleItIn || IsQuickCombat())
        return newArmy;

    ResetLimitCreature();
    MarkCreatureEffect(iSide, iSlot);
    ComputeMaxExtent();
    gpWindowManager->SaveFizzleSourceX(Extent);
    DrawFrame(false);
    gpWindowManager->FizzleForwardX(Extent, 75);
    return newArmy;
}

VA(0x0047a2d0, 0xA7)
DC_ADDRESS(0x070650, 0xc4)
MAC_ADDRESS(0x088334, 0xe0)
OD_ADDRESS(0x4d45f0, 0xd2)
DC_LOC(3922, 7)
std::string combatManager::get_tower_string(TWallSection wall, long archers,
                                          long skill) const
{
    if (wallLevel[wall] <= 0)
        return format_string(
            (*GameText)[GENERAL_TEXT_COMBAT_TOWER_DESTROYED_FORMAT],
            akWallTraits[combatTown->townType][wall].name);

    return format_string(
        (*GameText)[GENERAL_TEXT_COMBAT_TOWER_STATUS_FORMAT],
        akWallTraits[combatTown->townType][wall].name,
        // Retail bug: Each archer deals 2 to 4, and the attack skill shown
        // beside it has no effect.
        skill, archers * 2, archers * 3);
}

VA(0x0047a380, 0x180)
DC_ADDRESS(0x070714, 0x10a)
MAC_ADDRESS(0x088414, 0x190)
OD_ADDRESS(0x4d4700, 0x184)
DC_LOC(3932, 19)
void combatManager::ViewCastleBallista(int bIsQuickInfo)
{
    if (fortificationLevel < eFortificationCitadel)
        return;

    int iNumArchers;
    int iSkill;
    std::string msg;
    combatTown->CalcNumLevelArchers(&iNumArchers, &iSkill);
    msg = get_tower_string(eWallSectionMainBuilding,
                           iNumArchers, iSkill);
    if (fortificationLevel >= eFortificationCastle) {
        msg += get_tower_string(eWallSectionUpperTower,
                                (iNumArchers + 1) / 2, iSkill);
        msg += get_tower_string(eWallSectionLowerTower,
                                (iNumArchers + 1) / 2, iSkill);
    }

    NormalDialog(msg.c_str(), bIsQuickInfo ? NORMAL_DIALOG_POPUP : NORMAL_DIALOG_DEFAULT);
}

VA(0x0047a500, 0x164)
DC_ADDRESS(0x070820, 0xfe)
MAC_ADDRESS(0x0885a4, 0x16c)
OD_ADDRESS(0x4d48f0, 0x10c)
DC_LOC(3953, 44)
bool combatManager::HandleCombatPlayerDrop(unsigned long dpid, message& msg)
{
    int gamePos = gpGame->GetGamePosFromDPID(dpid);
    if (gamePos == -1)
        return false;

    if (gamePos != iPlayer[COMBAT_ATTACKER] && gamePos != iPlayer[COMBAT_DEFENDER]) {
        HandlePlayerDrop(dpid);
        return false;
    }

    if (gamePos == iPlayer[COMBAT_ATTACKER]) {
        NormalDialogTimeOut((*GameText)[GENERAL_TEXT_COMBAT_CURRENT_PLAYER_LEFT],
                            NORMAL_DIALOG_DEFAULT, DIALOG_TIMEOUT_MS);
        msg.id = MESSAGE_EXECUTIVE;
        msg.codeX = EXECUTIVE_COMMAND_TERMINATE_LOOP;
        return true;
    }

    NormalDialogTimeOut((*GameText)[GENERAL_TEXT_COMBAT_OTHER_PLAYER_LEFT],
                        NORMAL_DIALOG_DEFAULT, DIALOG_TIMEOUT_MS);
    SideRetreated[COMBAT_DEFENDER] = 1;
    ResetCycleTimers();
    CheckWin(&msg);
    return true;
}
