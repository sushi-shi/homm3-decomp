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
#include "homm3_quotient.h"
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

// They stay command-local integral constants rather than enumerators of
// the header enum.
static const int COMBAT_ACTION_ARMY_MOVE = 2;
static const int COMBAT_ACTION_ARMY_DEFENSE = 3;
static const int COMBAT_ACTION_RETREAT = 4;
static const int COMBAT_ACTION_SURRENDER = 5;
static const int COMBAT_ACTION_ARMY_WAIT = 8;
static const int COMBAT_ACTION_CATAPULT_SHOOT = 9;
static const int COMBAT_ACTION_FIRST_AID_TENT_CURE = 11;

// The first scan rejects a siege with no live target. Trained Ballistics then
// aims at the keep when the action is automatic; otherwise a basic catapult
// chooses a random weakest wall, while the remaining cases prefer surviving
// towers. Every successful arm writes the catapult order and its target
// combat hex. Manual positive-skill control is rejected first, then the keep
// is tested independently through valid_wall_target(eTargetGate); one index
// is reused across the wall-array scans.
bool combatManager::automate_catapult()
{
    static const TWallTargetId walls[4] = {
        eTargetUpperWall, eTargetMidUpperWall, eTargetMidLowerWall, eTargetLowerWall
    };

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

    long count;
    hero* controller = currentArmy->get_controller();
    TSkillMastery skill = controller->get_secondary_skill(
        eSecSkillSiegeBallistics);
    if (!is_computer_action()) {
        if (skill > 0)
            return false;
    }
    if (skill > 0 && valid_wall_target(eTargetGate)) {
        target = eTargetGate;
        goto issueCatapultOrder;
    }

    long index;
    count = 0;
    for (index = 0; index < 4; index++) {
        if (get_wall_strength(walls[index]) > 0)
            count++;
    }

    if (count > 0 && (skill == 0 || count == static_cast<long>(sizeof(walls) / sizeof(walls[0])))) {
        long weakest = 100;
        count = 0;
        for (index = 0; index < 4; index++) {
            long strength = get_wall_strength(walls[index]);
            if (strength <= 0 || strength > weakest)
                continue;
            if (strength < weakest)
                count = 0;
            count++;
            weakest = strength;
        }

        long choice = SRandom(1, count);
        index = 0;
        for (; index < 4; index++) {
            long strength = get_wall_strength(walls[index]);
            if (strength == weakest) {
                --choice;
                if (choice == 0)
                    break;
            }
        }
        target = walls[index];
    } else {
        static TWallTargetId towers[4] = {
            eTargetGate, eTargetMainBuilding, eTargetUpperTower, eTargetLowerTower
        };

        for (index = 0; index < 4; index++) {
            if (valid_wall_target(towers[index]))
                break;
        }
        if (index < 4) {
            target = towers[index];
        } else {
            for (target = eTargetUpperTower; target < kNumWallTargets;
                    target = TWallTargetId(target + 1)) {
                if (valid_wall_target(target))
                    break;
            }
        }
    }

issueCatapultOrder:
    giNextAction = COMBAT_ACTION_CATAPULT_SHOOT;
    giNextActionGridIndex = wallTargets[target].target_hex;
    giNextActionExtra = -1;
    return true;
}

const char* combatMusicFile[6] = { "win battle", "losecombat", "defend castle", "retreat battle", "surrender battle", "losecastle" };

int combatMusic;

bool combatManager::automate_first_aid_tent()
{
    const army* current_army = get_current_army();
    int side = current_army->get_controlling_side();

    if (current_army->armyType != eCreatureFirstAidTent)
        return false;

    int bestIndex = -1;
    int bestDamage = 0;
    for (int i = 0; i < numArmies[side]; ++i) {
        army* target = &Armies[side][i];
        if (target->Is(creatureSiegeWeapon | creatureImmobilized))
            continue;
        if (target->residualDamage == 0)
            continue;

        if (target->armyType == eCreatureWight
                || target->armyType == eCreatureWraith) {
            if (target->residualDamage < bestDamage)
                continue;
        } else if (target->residualDamage < bestDamage)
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

void combatManager::do_animations()
{
    if (IsQuickCombat())
        return;

    if (GameTime::IsPast(glTimers[0])) {
        PollSound();
        long interval = static_cast<long>(
            combatManager::CombatSpeedMod[gConfig.iCombatSpeed] * 100.0f);
        glTimers[0] =
            GameTime::NextFrameTime(glTimers[0], interval);
    }

    if (GameTime::IsPast(glTimers[8])
            && !gbProcessingCombatAction) {
        gbProcessingCombatAction = 1;
        CycleCombatScreen();
        gbProcessingCombatAction = 0;
    }
}

void combatManager::finishCreaturePlacement()
{
    if (!InPlacementPhase)
        return;
    InPlacementPhase = false;
    currArmyGroup = 1;
    currArmyIndex = 0;
    turn_number = 0;
    if (!IsQuickCombat())
        mainWindow->EndPlacementPhase();
    ResetRound();
}

int combatManager::Main(message& msg)
{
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

    if (!InPlacementPhase && giNextAction == 0 && gbThisNetHasControl) {
        automaticTurn = automate_first_aid_tent();

        automaticTurn |= automateTower();
        automaticTurn |= automate_catapult();
    }

    if (CheckWin(&msg))
        return MESSAGE_DISPATCH_FORWARD;

    if (!IsQuickCombat()
            && !automaticTurn) {
        CNetMsg* GetRemoteData(bool bRemoveFromBuffer,
                               bool* wasCompressed);
        void ReceiveChat(char* chat, int fromWho);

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
                    "Received action [%d]--> [%d,%d,%d]",
                    giNextAction, giNextActionExtra, giNextActionGridIndex, giNextActionGridIndex2);
                SRand(combatMsg->m_seed);
                goto process_action;
            }

            case RS_CHAT_MSG:
                ReceiveChat(static_cast<CChatMsg*>(netMsg)->m_sMsg,
                            netMsg->m_from);
                break;

            case RS_COMBAT_END_PLACEMENT:
                finishCreaturePlacement();
                NextArmy(true);
                break;

            case RS_PLAYER_DROPPED:
                if (HandleCombatPlayerDrop(
                        static_cast<CPlayerDropMsg*>(netMsg)->m_dpid, msg)) {
                    msgKill.SetMessage(NULL);
                    netMsgHandlerPause->SetAbortPopupMsg(netMsg);
                    return MESSAGE_DISPATCH_FORWARD;
                }
                break;
            }
        }

        if (!gbThisNetHasControl)
            return ProcessCombatMsg(msg);
    }

    if (gbThisNetHasControl) {
        army* currentArmy = get_current_army();
        if (currentArmy->get_spell_time(eSpellBerserk)) {
            currentArmy->GoBerserk();
            if (CheckWin(&msg))
                return MESSAGE_DISPATCH_FORWARD;
        }
    }

process_action:
    if (giNextAction == 0) {
        if (is_computer_action()) {
            CheckGetAIMove();
        } else {
            result = ProcessCombatMsg(msg);
        }
    }

    if (giNextAction != 0)
        result = ProcessNextAction(msg, automaticTurn);

    return result;
}

// Build twelve legal approach records around the target hex.
void combatManager::SetCombatDirections(int hex)
{
    if (is_computer_action())
        return;

    int oldSide;
    int oldSlot;
    bool second_is_valid;
    long attack_angle;
    long first_hex;
    int target_index;
    int target_group;
    army* current_army;
    bool first_is_valid;
    long closest;
    long second_hex;

    current_army = get_current_army();
    oldSide = current_army->groupToAttack;
    oldSlot = current_army->indexToAttack;
    current_army->groupToAttack = -1;
    current_army->indexToAttack = -1;

    gpSearchArray->SeedCombatPosition(current_army, currControl,
                                     current_army->GetSpeed(), false, -1);

    for (int i = 0; i < COMBAT_ATTACK_ANGLE_COUNT; i++) {
        m_combatDirections[0][i] = 0;
        m_combatDirections[1][i] = -1;
    }

    for (attack_angle = COMBAT_ATTACK_ANGLE_0;
         attack_angle < COMBAT_ATTACK_ANGLE_COUNT; attack_angle++) {
        target_index = attack_angle / 2;
        first_hex = gAdjacentIndex[hex].adjacent[target_index];
        if (!ValidHex(first_hex))
            continue;
        first_is_valid = cell[first_hex].bValidMove
                && current_army->CanFit(first_hex, 0, NULL)
                && !gpSearchArray->is_moat(first_hex);
        if (first_is_valid && current_army->Is(creatureDoubleWide)
                && gpSearchArray->is_moat(
                    first_hex + current_army->OffsetToFront(-1)))
            first_is_valid = false;

        target_group = (target_index + 3) % 6;
        if (first_is_valid) {
            m_combatDirections[1][attack_angle] = first_hex;
            m_combatDirections[0][attack_angle] = target_group + const_attack_northeast;
        }

        if (!current_army->Is(creatureDoubleWide))
            continue;

        second_hex = first_hex - current_army->OffsetToFront(-1);
        second_is_valid = cell[second_hex].bValidMove
                && current_army->CanFit(second_hex, 0, NULL)
                && !gpSearchArray->is_moat(second_hex);
        if (second_is_valid && current_army->Is(creatureDoubleWide)
                && gpSearchArray->is_moat(
                    second_hex + current_army->OffsetToFront(-1)))
            second_is_valid = false;

        if (!first_is_valid && !second_is_valid)
            continue;

        m_combatDirections[0][attack_angle] = target_group + const_attack_northeast;
        if (target_index == COMBAT_DIRECTION_EAST
                || target_index == COMBAT_DIRECTION_WEST) {
            if (second_is_valid)
                m_combatDirections[1][attack_angle] = second_hex;
            continue;
        }

        if ((current_army->facing == 0) == (target_index <= 2)) {
            std::swap(first_hex, second_hex);
            std::swap(first_is_valid, second_is_valid);
        }

        if (target_index >= 2 && target_index <= 3)
            target_group = const_attack_up;
        else
            target_group = const_attack_down;
        if (first_is_valid && second_is_valid) {
            if (attack_angle == COMBAT_ATTACK_ANGLE_5
                    || attack_angle == COMBAT_ATTACK_ANGLE_6
                    || attack_angle == COMBAT_ATTACK_ANGLE_0
                    || attack_angle == COMBAT_ATTACK_ANGLE_11)
                first_is_valid = false;
            else
                second_is_valid = false;
        }
        if (first_is_valid) {
            m_combatDirections[1][attack_angle] = first_hex;
        } else {
            m_combatDirections[1][attack_angle] = second_hex;
            m_combatDirections[0][attack_angle] = target_group;
        }
    }

    for (attack_angle = COMBAT_ATTACK_ANGLE_0;
         attack_angle < COMBAT_ATTACK_ANGLE_COUNT; attack_angle++) {
        if (m_combatDirections[0][attack_angle])
            continue;

        closest = COMBAT_ATTACK_ANGLE_COUNT;
        for (long j = 0; j < COMBAT_ATTACK_ANGLE_COUNT; j++) {
            if (attack_angle == j)
                continue;
            long distance = abs(attack_angle - j);
            if (distance > 6)
                distance = 6 - distance;
            if (m_combatDirections[0][j] && distance < closest) {
                closest = distance;
                m_combatDirections[0][attack_angle] = m_combatDirections[0][j];
                m_combatDirections[1][attack_angle] = m_combatDirections[1][j];
            }
        }
    }

    current_army->groupToAttack = oldSide;
    current_army->indexToAttack = oldSlot;
}

void combatManager::HighlightHex(int hex)
{
    UpdateMouseGrid(hex, 0);
    DrawFrame(true, false, false, 0, true, false);
}

void combatManager::HighlightHex(int x, int y)
{
    HighlightHex(GetGridIndex(x, y));
}

int combatManager::ValidAttackHex(int hex)
{
    if (hex < 0)
        return -1;
    for (int direction = 0; direction < COMBAT_ATTACK_ANGLE_COUNT; ++direction) {
        if (m_combatDirections[1][direction] == hex)
            return direction;
    }
    return -1;
}

int combatManager::GetPointer(int inCombatCommand, int iHexIndex)
{
    if (inCombatCommand >= SELECT_ENEMY_TENT
            && inCombatCommand <= const_select_tower_info)
        return SELECT_ARMY_INFO;
    return inCombatCommand;
}

bool combatManager::CheckSetMouseDirection(int x, int y, int hex)
{
    int yDifference;
    int direction;
    float slope;

    if (is_computer_action())
        return false;
    int xDifference = x - (GridX(hex) - 1) * 44;
    xDifference -= 58;
    int row = GridY(hex);
    if (!RowIsOdd(row))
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

    xDifference = abs(xDifference);
    yDifference = abs(yDifference);
    if (yDifference == 0)
        slope = 100.0f;
    else {
        slope = quotient(static_cast<float>(xDifference),
                         static_cast<float>(yDifference));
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

    lastMoveToIndex = m_combatDirections[1][direction];
    if (m_combatDirections[0][direction] == last_attack_cursor)
        return false;

    last_attack_cursor = m_combatDirections[0][direction];
    gpMouseManager->SetPointer(m_combatDirections[0][direction],
                               mouseManager::COMBAT_SET);
    return true;
}

// The current-army argument is named.
bool combatManager::is_computer_action()
{
    if (IsQuickCombat())
        return true;
    army* currentArmy = get_current_army();
    return is_computer_action(currentArmy);
}

// THE OPTIONS ARE PREFERENCE FIELDS, NOT STANDALONE GLOBALS. All four
// dwords this body reads land inside configStruct: combatCatapult,
// combatBallista, combatFirstAidTent and combatAutoCreatures - the same
// five war-machine flags SetDefaultCombatOptions initialises, which is
// what fixes the DEFAULT arm's field as combatAutoCreatures rather than
// a catch-all.

// The byte is advmgr.cpp's gbGoSolo. Nothing here contradicts that TU's
// reading: the address is a one-byte flag with two independent readers,
// and both do nothing but test it non-zero. The sound guard's `field_84
// || gbGoSolo` and this body's `gbGoSolo && field_132b4` are both
// consistent with a single global "an automated/attract mode is running"
// latch; neither reader constrains the other, so the name stays
// soundmgr's.

// CASE ORDER IS THE SOURCE'S, not the case values': ballista/arrow-tower,
// catapult, first-aid tent, default. Each of the three machine arms repeats
// the same three guards verbatim.

// Only the artillery arm null-checks the owner.

// Use the controlling player, which can change when a stack is hypnotized.
bool combatManager::is_computer_action(const army* currentArmy)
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
        if (owner->get_secondary_skill(eSecSkillBattlefieldBallistics) == eMasteryNone)
            return true;
        if (gbGoSolo && gbThisNetHasControl)
            return true;
        break;
    case eCreatureCatapult:
        if (InPlacementPhase)
            return false;
        if (autoCombatOn && gConfig.AutoCatapult)
            return true;
        if (owner->get_secondary_skill(eSecSkillSiegeBallistics) == eMasteryNone)
            return true;
        if (gbGoSolo && gbThisNetHasControl)
            return true;
        break;
    case eCreatureFirstAidTent:
        if (InPlacementPhase)
            return false;
        if (autoCombatOn && gConfig.AutoFirstAidTent)
            return true;
        if (owner->get_secondary_skill(eSecSkillFirstAid) == eMasteryNone)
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
    int player = iPlayer[side];
    return player == -1 || !gpGame->IsHuman(player);
}

int combatManager::ProcessCombatMsg(message& msg)
{
    int mouseX = msg.mouseX;
    int mouseY = msg.mouseY;
    message msgTemp;

    switch (msg.id) {
    case MESSAGE_WIDGET:
        if (msg.qualifier & MESSAGE_MODIFIER_RIGHT) {
            if (msg.codeX == widget::WIDGET_SELECT
                    || msg.codeX == widget::WIDGET_RIGHT_SELECT) {
                if (msg.codeY == 0 || msg.codeY == 1)
                    RightClick(lastCellIndex);
                else
                    mainWindow->ProcessRightSelect(msg);
            }
            return MESSAGE_DISPATCH_CONSUME;
        }

        switch (msg.codeX) {
        case widget::WIDGET_SELECT:
            if (gbThisNetHasControl && msg.codeY >= 0 && msg.codeY <= 1) {
                mainWindow->m_heroSubWindows[0]->UnShow();
                mainWindow->m_heroSubWindows[1]->UnShow();
                mainWindow->m_creatureSubWindows[0]->UnShow();
                mainWindow->m_creatureSubWindows[1]->UnShow();
                mainWindow->m_creatureSubWindows[2]->UnShow();
                mainWindow->m_creatureSubWindows[3]->UnShow();
                DrawFrame(true, false, false, 0, true, false);
                DoCommand(combatCommand);
            }
            break;

        case widget::WIDGET_DESELECT:
            if (!gbThisNetHasControl)
                break;

            switch (msg.codeY) {
            case TCombatWindow::COMBAT_LEFT_COMMAND_3_ID:
                autoCombatOn = !autoCombatOn;
                if (autoCombatOn)
                    GetControl();
                if (autoCombatOn
                        && is_computer_action()) {
                    mainWindow->m_controlSubWindow->DisableAllButtons();
                }
                break;

            case TCombatWindow::COMBAT_RIGHT_COMMAND_2_ID:
                giNextAction = COMBAT_ACTION_ARMY_DEFENSE;
                break;

            case TCombatWindow::COMBAT_LEFT_COMMAND_2_ID:
                CombatSystemOptions();
                break;

            case TCombatWindow::COMBAT_RIGHT_COMMAND_0_ID:
                if (!Heroes[currControl]) {
                    NormalDialog(
                        (*GameText)[GENERAL_TEXT_COMBAT_NO_HERO_FOR_SPELL],
                        NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1,
                        0);
                } else {
                    InitiateSpell(ViewSpells(), 0);
                    ResetMouse();
                }
                return MESSAGE_DISPATCH_CONSUME;

            case TCombatWindow::COMBAT_LEFT_COMMAND_1_ID:
                NormalDialog(
                    (*GameText)[GENERAL_TEXT_COMBAT_RETREAT_PROMPT],
                    NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                if (gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT)
                    giNextAction = COMBAT_ACTION_RETREAT;
                ResetMouse();
                return MESSAGE_DISPATCH_CONSUME;

            case TCombatWindow::COMBAT_LEFT_COMMAND_0_ID:
                if (DoSurrender()) {
                    if (gpGame->player[iPlayer[currControl]].resources[GOLD]
                            < g_surrenderCost) {
                        NormalDialog(
                            (*GameText)[GENERAL_TEXT_COMBAT_NOT_ENOUGH_GOLD],
                            NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0,
                            -1, 0);
                    } else {
                        giNextAction = COMBAT_ACTION_SURRENDER;
                        giNextActionExtra = g_surrenderCost;
                    }
                }
                ResetMouse();
                break;

            case TCombatWindow::COMBAT_RIGHT_COMMAND_1_ID:
            case TCombatWindow::COMBAT_PLACEMENT_COMMAND_0_ID:
                giNextAction = COMBAT_ACTION_ARMY_WAIT;
                break;

            case TCombatWindow::COMBAT_PLACEMENT_COMMAND_1_ID:
                m_selectorArmy = NULL;
                if (gbRemoteOn) {
                    TransmitRemoteData(
                        &CEndPlacementPhaseMsg(),
                        iCombatControlNetPos[1 - currControl],
                        false, true);
                }
                finishCreaturePlacement();
                NextArmy(true);
                bBackgroundDrawn = 0;
                DrawFrame(true, false, false, 0, true, false);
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

        int gridIndex = GetGridIndex(mouseX, mouseY);
        UpdateMouseGrid(gridIndex, 0);

        if (!InCombatArea(mouseX, mouseY)) {
            TurnOffHighlighter(true);

            mainWindow->m_heroSubWindows[0]->UnShow();
            mainWindow->m_heroSubWindows[1]->UnShow();
            mainWindow->m_creatureSubWindows[0]->UnShow();
            mainWindow->m_creatureSubWindows[1]->UnShow();
            mainWindow->m_creatureSubWindows[2]->UnShow();
            mainWindow->m_creatureSubWindows[3]->UnShow();
            gpWindowManager->ConvertToHover(msg);
            gpMouseManager->SetPointer(CBT_ARROW_POINTER, mouseManager::COMBAT_SET);
            lastCellIndex = INVALID_HEX_INDEX;
            lastCommand = -99;
            return MESSAGE_DISPATCH_CONSUME;
        }

        // The sentinel still refreshes command state; only
        // information-window updates require a changed cell.
        if (gridIndex == lastCellIndex && gridIndex != INVALID_HEX_INDEX) {
            if (combatCommand == SELECT_ATTACK)
                pointerChanged = CheckSetMouseDirection(mouseX, mouseY,
                                                        gridIndex);
        } else {
            if (gridIndex != lastCellIndex) {
                mainWindow->m_heroSubWindows[0]->UnShow();
                mainWindow->m_heroSubWindows[1]->UnShow();
                mainWindow->m_creatureSubWindows[0]->UnShow();
                mainWindow->m_creatureSubWindows[1]->UnShow();
                mainWindow->m_creatureSubWindows[2]->UnShow();
                mainWindow->m_creatureSubWindows[3]->UnShow();

                if (gridIndex == RIGHT_GENERAL_GRIDINDEX) {
                    if (Heroes[1] && gConfig.iCombatViewArmy) {
                        mainWindow->m_heroSubWindows[1]->Update(
                            *Heroes[1], Heroes[0],
                            m_magicTerrain
                                == COMBAT_SPELL_RESTRICTION_NO_CREATURE_SPELLS);
                        mainWindow->m_heroSubWindows[1]->Show();
                    }
                } else if (gridIndex == LEFT_GENERAL_GRIDINDEX) {
                    if (Heroes[0] && gConfig.iCombatViewArmy) {
                        mainWindow->m_heroSubWindows[0]->Update(
                            *Heroes[0], Heroes[1],
                            m_magicTerrain
                                == COMBAT_SPELL_RESTRICTION_NO_CREATURE_SPELLS);
                        mainWindow->m_heroSubWindows[0]->Show();
                    }
                } else if (ValidHex(gridIndex)) {
                    if (cell[gridIndex].HasArmy()) {
                        army* stack = cell[gridIndex].get_army();
                        hero* owner = stack->get_owner();
                        switch (gConfig.iCombatViewArmy) {
                        case TCombatOptionsWindow::CREATURE_INFO_LEVEL_NONE:
                            break;
                        case TCombatOptionsWindow::CREATURE_INFO_LEVEL_VERBOSE:
                            if (stack->get_owning_side() == 0) {
                                mainWindow->m_creatureSubWindows[0]->Update(*stack,
                                                                            owner);
                                mainWindow->m_creatureSubWindows[0]->Show();
                            } else if (stack->get_owning_side() == 1) {
                                mainWindow->m_creatureSubWindows[1]->Update(*stack,
                                                                            owner);
                                mainWindow->m_creatureSubWindows[1]->Show();
                            }
                            break;
                        case TCombatOptionsWindow::CREATURE_INFO_LEVEL_COMPACT:
                            if (stack->get_owning_side() == 0) {
                                mainWindow->m_creatureSubWindows[2]->Update(*stack,
                                                                            owner);
                                mainWindow->m_creatureSubWindows[2]->Show();
                            } else if (stack->get_owning_side() == 1) {
                                mainWindow->m_creatureSubWindows[3]->Update(*stack,
                                                                            owner);
                                mainWindow->m_creatureSubWindows[3]->Show();
                            }
                            break;
                        }
                    } else if (DebugShowBlockedHexes
                               && (cell[gridIndex].attributes & hexcell::IS_BLOCKED)
                               && cell[gridIndex].obstacleIndex != -1) {
                        TObstacle& obstacle =
                            GetObstacle(cell[gridIndex].obstacleIndex);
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
            lastCommand = -99;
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
                (gConfig.iCombatViewArmy + 1) % 3);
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

        case KEYCODE_KP_8:
            mainWindow->scroll_rollover(-1);
            break;

        case KEYCODE_KP_2:
            mainWindow->scroll_rollover(1);
            break;

        case KEYCODE_F:
            if (InPlacementPhase)
                break;
            if ((autoCombatOn || gbGoSolo)
                    && is_computer_action())
                break;
            {
                army* currentArmy = get_current_army();
                if (currentArmy->armyType == eCreatureFaerieDragon
                        && currentArmy->sMonInfo.m_hasSpell) {
                    InitiateSpell(
                        static_cast<SpellID>(currentArmy->m_faerieDragonSpell), 1);
                    if (giNextAction == COMBAT_ACTION_CAST_SPELL)
                        giNextAction = COMBAT_ACTION_ARMY_CAST_SPELL;
                }
            }
            break;

        case KEYCODE_T:
            if (InPlacementPhase)
                break;
            mainWindow->m_heroSubWindows[0]->UnShow();
            mainWindow->m_heroSubWindows[1]->UnShow();
            mainWindow->m_creatureSubWindows[0]->UnShow();
            mainWindow->m_creatureSubWindows[1]->UnShow();
            mainWindow->m_creatureSubWindows[2]->UnShow();
            mainWindow->m_creatureSubWindows[3]->UnShow();
            gpMouseManager->SetPointer(CBT_ARROW_POINTER, mouseManager::COMBAT_SET);
            ViewArmy(get_current_army(), 0);
            ResetMouse();
            break;
        }
        return MESSAGE_DISPATCH_CONSUME;
    }

    return MESSAGE_DISPATCH_CONSUME;
}

void combatManager::GetHexXY(int hex, int& x, int& y)
{
    x = (cell[hex].hexULX + cell[hex].hexBRX) / 2;
    y = (cell[hex].hexULY + cell[hex].hexBRY) / 2;
}

void combatManager::ResetRound()
{
    turn_number++;
    if (InPlacementPhase && is_computer_action()
            && (!any_action_taken || turn_number >= 3)) {
        finishCreaturePlacement();

        if (gbRemoteOn) {
            CEndPlacementPhaseMsg msg;
            TransmitRemoteData(&msg,
                               iCombatControlNetPos[1 - currControl],
                               false, true);
        }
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

    for (TObstacle* obstacle = Obstacles.begin();
            obstacle != Obstacles.end(); ++obstacle) {
        if (obstacle->duration > 0) {
            obstacle->duration--;
            if (obstacle->duration == 0) {
                RemoveObstacle(obstacle - Obstacles.begin());
                if (obstacle->dispel_effect != eSpellEffectNone)
                    SpellEffect(obstacle->dispel_effect, obstacle->grid_index, 100, false);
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

void combatManager::auto_resolve_combat()
{
    // ai_combat.cpp's free function is __fastcall; its one-use declaration
    // stays at block scope.
    void AI_auto_combat(hero* attacking_hero, hero* defending_hero,
                        armyGroup& attacking_army, armyGroup& defending_army,
                        const town* defending_town, NewmapCell* cell);

    armyGroup local_armies[NUM_SIDES];
    int side;
    for (side = 0; side < NUM_SIDES; side++)
        local_armies[side] = *ArmyGroups[side];

    AI_auto_combat(Heroes[0], Heroes[1], local_armies[0], local_armies[1],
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
                    stack->sMonInfo.attributes |= creatureImmobilized;
            }
        }
    }
}

int combatManager::CheckWin(message* msg)
{
    if (IsQuickCombat()
            && turn_number > 30)
        auto_resolve_combat();

    if (!CombatIsOver())
        return 0;

    bBattleOver = 1;
    winner = -1;
    if (IsWinner(currControl))
        winner = currControl;
    if (IsWinner(1 - currControl)) {
        if (winner == -1)
            winner = 1 - currControl;
        else
            winner = -1;
    }

    if (SideRetreated[0] || SideRetreated[1])
        gbRetreatWin = true;
    if (SideSurrendered[0] || SideSurrendered[1])
        gbSurrenderWin = true;

    DoVictory(winner);
    msg->id = MESSAGE_EXECUTIVE;
    msg->codeX = EXECUTIVE_COMMAND_TERMINATE_LOOP;
    return 1;
}

bool combatManager::is_outside_placement_boundry(int group, int index)
{
    if (group == 0)
        return GridX(index)
            > BattleTacticsAdvantage * 2 + 1;
    return GridX(index)
        < BattleTacticsAdvantage * 2 + 15;
}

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

// A network game in which this side is not under interactive control
// (gbThisNetHasControl clear) short-circuits the whole thing and answers
// the bare hover pair SELECT_ARMY_INFO / CBT_ARROW_POINTER. The two hero
// panels answer SELECT_TENT for the panel that belongs to the side on turn
// and SELECT_ENEMY_TENT for the other, and SELECT_NULL when that side has
// no hero at all. Then the two castle structures GetGridIndex answers with
// pseudo-hexes for, then the real grid.

// TWO COMPARES look duplicated and are not: `targetSide == currentSide` and
// `bCreaturePlacement` are each tested twice, as two consecutive ifs on the
// same condition.

// THE WALL LOOP breaks on the first row whose hex matches, whether or not
// that row is a legal target.

// SEEDCOMBATPOSITION's `limit` argument is army+0xc4, the speed field of the
// embedded traits record. One cell receiver serves HasArmy, GetArmy,
// side/slot and move flags; the wall arm writes slot before side, and
// newIndex goes into both tower slots.
int combatManager::GetCommand(int newIndex)
{
    if (newIndex == -1)
        return SELECT_NULL;

    if (gbRemoteOn && gbThisNetHasControl == 0)
        return cell[newIndex].HasArmy() ? SELECT_ARMY_INFO
                                           : CBT_ARROW_POINTER;

    if (newIndex == RIGHT_GENERAL_GRIDINDEX) {
        if (Heroes[1])
            return currControl == 1 ? SELECT_TENT
                                     : SELECT_ENEMY_TENT;
        return SELECT_NULL;
    }

    if (newIndex == LEFT_GENERAL_GRIDINDEX) {
        if (Heroes[0])
            return currControl == 0 ? SELECT_TENT
                                     : SELECT_ENEMY_TENT;
        return SELECT_NULL;
    }

    army* currentArmy = get_current_army();

    if (fortificationLevel >= eFortificationCastle
            && newIndex == UPPER_TOWER_GRIDINDEX) {
        if (currentArmy->Is(creatureCatapult) && currControl == 0
                && !InPlacementPhase
                && valid_wall_target(eTargetUpperTower)) {
            currentArmy->indexToAttack = newIndex;
            currentArmy->groupToAttack = -1;
            return SELECT_ATTACK_WALL;
        }
        return const_select_tower_info;
    }

    if (fortificationLevel >= eFortificationCitadel
            && newIndex == MAIN_BUILDING_GRIDINDEX) {
        if (currentArmy->Is(creatureCatapult) && currControl == 0
                && !InPlacementPhase
                && valid_wall_target(eTargetMainBuilding)) {
            currentArmy->indexToAttack = newIndex;
            currentArmy->groupToAttack = -1;
            return SELECT_ATTACK_WALL;
        }
        return const_select_tower_info;
    }

    if (!ValidHex(newIndex) || InInvisibleColumn(newIndex))
        return SELECT_NULL;

    currentArmy->groupToAttack = -1;
    currentArmy->indexToAttack = -1;
    hexcell* tcell = &cell[newIndex];

    if (tcell->HasArmy()
            && currentArmy->armyType != eCreatureCatapult) {
        long targetSide;
        army* target = tcell->get_army();
        targetSide = target->get_owning_side();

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
        if (currentArmy->ValidPath(newIndex, false))
            return currentArmy->armyType == eCreatureBallista
                ? SELECT_SPECIAL_ATTACK : SELECT_ATTACK;

        currentArmy->groupToAttack = -1;
        currentArmy->indexToAttack = -1;
        return SELECT_NULL;
    }

    if (currentArmy->Is(creatureCatapult)
            && fortificationLevel > eFortificationNone
            && currControl == 0
            && !InPlacementPhase) {
        // The counter is TWallTargetId-typed: it is a wall-target id
        // everywhere it is used.
        for (TWallTargetId wall = eTargetUpperTower; wall < kNumWallTargets;
                wall = TWallTargetId(wall + 1)) {
            if (newIndex == wallTargets[wall].target_hex) {
                if (valid_wall_target(wall)) {
                    currentArmy->indexToAttack = newIndex;
                    currentArmy->groupToAttack = -1;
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
                                          InPlacementPhase, -1);
        if (cell[newIndex].bValidMove || cell[newIndex].front_move)
            return (currentArmy->Is(creatureFlyingArmy)) ? SELECT_FLY
                                                         : SELECT_MOVE;
    }

    if (newIndex == wallTargets[eTargetLowerTower].target_hex
            && fortificationLevel == eFortificationCastle)
        return const_select_tower_info;
    return SELECT_NULL;
}

// Wall target 7 and the full-castle targets 0/6 call ViewCastleBallista
// separately.
int combatManager::RightClick(int newIndex)
{
    if (newIndex == RIGHT_GENERAL_GRIDINDEX) {
        if (Heroes[1]) {
            mainWindow->m_heroSubWindows[1]->Update(*Heroes[1], Heroes[0],
                                                    m_magicTerrain == COMBAT_SPELL_RESTRICTION_NO_CREATURE_SPELLS);
            mainWindow->m_heroSubWindows[1]->Show();
            gpWindowManager->DoQuickView(NULL);
            if (gConfig.iCombatViewArmy)
                return 0;
            mainWindow->m_heroSubWindows[1]->UnShow();
        }
        return 0;
    }

    if (newIndex == LEFT_GENERAL_GRIDINDEX) {
        if (Heroes[0]) {
            mainWindow->m_heroSubWindows[0]->Update(*Heroes[0], Heroes[1],
                                                    m_magicTerrain == COMBAT_SPELL_RESTRICTION_NO_CREATURE_SPELLS);
            mainWindow->m_heroSubWindows[0]->Show();
            gpWindowManager->DoQuickView(NULL);
            if (gConfig.iCombatViewArmy)
                return 0;
            mainWindow->m_heroSubWindows[0]->UnShow();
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
            || newIndex == wallTargets[eTargetLowerTower].target_hex))
        ViewCastleBallista(1);
    return 0;
}

// THE FIVE ORDER CASES all write the same (what, where, how) triple -
// giNextAction the order code, giNextActionGridIndex the target hex and
// giNextActionExtra the companion hex - and only the melee case has a real
// second hex (lastMoveToIndex); the rest park -1 there. The move/fly
// arm's extra step is the wide-stack shift: when the destination cell's
// front_move marks it as a tail hex, the anchor moves one column against
// the stack's facing.
void combatManager::DoCommand(int command)
{
    army* currentArmy = get_current_army();

    switch (command) {
    case SELECT_MOVE:
    case SELECT_FLY:
        giNextAction = COMBAT_ACTION_ARMY_MOVE;
        giNextActionGridIndex = lastCellIndex;
        if (currentArmy->Is(creatureDoubleWide) && cell[lastCellIndex].front_move)
            giNextActionGridIndex = lastCellIndex - currentArmy->OffsetToFront(-1);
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
                NormalDialog(
                    GameText->GetText(GENERAL_TEXT_COMBAT_SPELL_ALREADY_CAST),
                    NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                break;
            }
            mainWindow->m_heroSubWindows[0]->UnShow();
            mainWindow->m_heroSubWindows[1]->UnShow();
            mainWindow->m_creatureSubWindows[0]->UnShow();
            mainWindow->m_creatureSubWindows[1]->UnShow();
            mainWindow->m_creatureSubWindows[2]->UnShow();
            mainWindow->m_creatureSubWindows[3]->UnShow();
            gpMouseManager->SetPointer(CBT_ARROW_POINTER, mouseManager::COMBAT_SET);
            InitiateSpell(spell, 0);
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
            // General text 222 is the "<hero> learns <spell>" opener;
            // its enum name describes those two arguments.
            msg = format_string(GameText->GetText(GENERAL_TEXT_EAGLE_EYE_LEARNS_SPELL_FORMAT), winningHero->name,
                                akSpellTraits[spell].m_name);
        } else {
            if (x == EagleEyeSpellLearned[winning_group].end()
                || rewards.size() == VICTORY_DIALOG_PAGE_SIZE - 1)
                msg += GameText->GetText(GENERAL_TEXT_LIST_AND);
            else
                msg += ", ";
            msg += akSpellTraits[spell].m_name;
        }
        rewards.push_back(reward);
        if (rewards.size() == VICTORY_DIALOG_PAGE_SIZE
            || x == EagleEyeSpellLearned[winning_group].end()) {
            msg += ".";
            launch_sample(
                format_string("pickup%02d.82M",
                              SRandom(1, 7))
                    .c_str(),
                -1, 3);
            extended_dialog(msg.c_str(), rewards, -1, -1, dialog_timeout);
            rewards.clear();
        }
    }
}

void combatManager::show_looted_artifacts(
    std::vector<type_artifact>& looted_artifacts, int dialog_timeout)
{
    type_artifact* artifact = looted_artifacts.begin();
    std::string msg;
    std::vector<type_dialog_resource> rewards;
    type_dialog_resource reward;

    while (artifact != looted_artifacts.end()) {
        reward.resource = RES_ARTIFACT;
        reward.qualifier =
            (static_cast<unsigned short>(artifact->spell) << 16)
            | static_cast<unsigned short>(artifact->type);
        rewards.push_back(reward);
        artifact++;
        if (artifact == looted_artifacts.end()
            || rewards.size() == VICTORY_DIALOG_PAGE_SIZE) {
            launch_sample(
                format_string("pickup%02d.82M",
                              SRandom(1, 7))
                    .c_str(),
                -1, 3);
            extended_dialog(GameText->GetText(GENERAL_TEXT_COMBAT_CAPTURED_ARTIFACT), rewards, -1, -1,
                            dialog_timeout);
            rewards.clear();
        }
    }
}

// Complete darkens the screen after FreeArmies; the older port's earlier
// text drawing and extra results-dialog fade/surface setup are absent.
void combatManager::DoVictory(int winningGroup)
{
    int iLastAliveSideIndex = 1 - winningGroup;
    if (iLastAliveSideIndex == LAST_ALIVE_ATTACKER) {
        if (Heroes[0])
            Heroes[0]->remove_artifact(eArtifactHolyGrail);
    } else if (iLastAliveSideIndex == LAST_ALIVE_DEFENDER) {
        if (Heroes[1])
            Heroes[1]->remove_artifact(eArtifactHolyGrail);
    } else if (iLastAliveSideIndex == LAST_ALIVE_NEITHER) {
        if (Heroes[0])
            Heroes[0]->remove_artifact(eArtifactHolyGrail);
        if (Heroes[1])
            Heroes[1]->remove_artifact(eArtifactHolyGrail);
    }

    for (int side = 0; side < NUM_SIDES; side++) {
        int survivingTroops = 0;
        int lastAliveSlot = -1;
        for (int slot = 0; slot < MAX_COMBAT_ARMIES; slot++) {
            army* stack = &Armies[side][slot];
            if (stack->armyType != eCreatureNone && stack->numTroops > 0) {
                lastAliveSlot = slot;
                if (stack->numTroopsBattleResurrected > 0)
                    stack->numTroops -= stack->numTroopsBattleResurrected;
                if (stack->numTroops < 0)
                    stack->numTroops = 0;
                survivingTroops += stack->numTroops;
            }
        }
        if (survivingTroops == 0 && lastAliveSlot != -1)
            Armies[side][lastAliveSlot].numTroops = 1;
    }

    // Necromancy. The raise is per DEAD STACK, capped at that stack's own
    // losses, and the hit-point term is the SMALLER of the dead
    // creature's and the raised creature's - so a necromancer never
    // profits from killing something tougher than a skeleton.
    SkeletonsCreated = 0;
    if (winningGroup != -1 && Heroes[winningGroup]) {
        float necromancyFactor = Heroes[winningGroup]->GetNecromancyFactor(true);
        if (necromancyFactor > 0.0f) {
            skeleton_type =
                Heroes[winningGroup]->getNecromancyCreature();
            int raisedHitPoints =
                akCreatureTypeTraits[skeleton_type].hitPoints;
            bool anythingDied = false;
            for (int slot = 0; slot < MAX_COMBAT_ARMIES; slot++) {
                army* stack = &Armies[iLastAliveSideIndex][slot];
                if (stack->armyType == eCreatureNone)
                    continue;
                int killed = stack->origNumTroops - stack->numTroops;
                if (killed <= 0)
                    continue;
                anythingDied = true;
                int hitPoints =
                    akCreatureTypeTraits[stack->armyType].hitPoints;
                if (hitPoints > raisedHitPoints)
                    hitPoints = raisedHitPoints;
                int raised = static_cast<int>(hitPoints * killed
                                              * necromancyFactor
                                              / raisedHitPoints);
                if (raised > killed)
                    raised = killed;
                SkeletonsCreated += raised;
            }
            if (anythingDied && SkeletonsCreated < 1)
                SkeletonsCreated = 1;
        }
    }

    UpdateArmyGroup(0);
    UpdateArmyGroup(1);
    if (Heroes[1]) {
        Heroes[1]->SetPrimarySkill(ePriSkillAttack, OriginalAttackSkill);
        Heroes[1]->SetPrimarySkill(ePriSkillDefense, OriginalDefenseSkill);
        Heroes[1]->SetPrimarySkill(ePriSkillPower, OriginalPowerSkill);
        if (combatTown) {
            Heroes[1]->mana = min(original_mana, Heroes[1]->mana);
        }
    }

    int iExperience = 0;
    std::vector<type_artifact> looted_artifacts;
    if (winningGroup != -1) {
        if (Heroes[winningGroup]) {
            CalculateGainedExperience(winningGroup, &iExperience);
            // The LOCAL human's experience is awarded later, beside the
            // results window; a remote or AI winner gets it here.
            if (!IsLocalHuman[winningGroup])
                Heroes[winningGroup]->GiveExperience(iExperience, 1, true);
            RaiseSkeletons(winningGroup);
            LearnSpellFromEagleEye(winningGroup);
            LootDeadHero(winningGroup, looted_artifacts);
        }
        if (Heroes[winningGroup])
            Heroes[winningGroup]->ApplyBattleWinTemps();
        if (Heroes[iLastAliveSideIndex])
            Heroes[iLastAliveSideIndex]->ApplyBattleLossTemps();
    } else {
        if (Heroes[0])
            Heroes[0]->ApplyBattleLossTemps();
        if (Heroes[1])
            Heroes[1]->ApplyBattleLossTemps();
    }

    FreeArmies();
    if (!IsQuickCombat())
        mainWindow->combat_message("", false, false);
    gpMouseManager->bNoChangePointer = 0;
    gpMouseManager->SetPointer(CBT_ARROW_POINTER, mouseManager::COMBAT_SET);
    gpMouseManager->ShowPointer(false);
    gpMouseManager->Enable();
    if (!IsQuickCombat()) {
        gpWindowManager->screenBitmap->Darken(0, 0, WINDOW_SCREEN_WIDTH,
                                                WINDOW_SCREEN_HEIGHT);
        gpWindowManager->UpdateScreen();
    }

    int DIALOG_TIMEOUT = 15000;
    if (gbRemoteOn && !gbThisNetGotAdventureControl) {
        giDialogTimeout = GameTime::Get() + DIALOG_TIMEOUT;
    } else {
        giDialogTimeout = 0;
        DIALOG_TIMEOUT = 0;
    }
    if (gbGoSolo)
        giDialogTimeout = GameTime::Get() + 2000;

    if (winningGroup != -1 && iPlayer[winningGroup] != -1
        && gpGame->IsLocalHuman(iPlayer[winningGroup])) {
        {
            TCombatResultsWindow results_window(
                Heroes[0], Heroes[1], winningGroup, winningGroup,
                combatTown != NULL, iExperience);
            gpSoundManager->StartMP3(
                combatMusicFile[combatMusic], 1, true);
            results_window.DoModal();
        }
        if (Heroes[winningGroup]) {
            Heroes[winningGroup]->GiveExperience(
                iExperience, !IsLocalHuman[winningGroup], true);
            show_eagle_eye(winningGroup, DIALOG_TIMEOUT);
            show_looted_artifacts(looted_artifacts, DIALOG_TIMEOUT);
        }
    } else if (!gbGoSolo) {
        TCombatResultsWindow results_window(
            Heroes[0], Heroes[1], iLastAliveSideIndex, winningGroup,
            combatTown != NULL, 0);
        gpSoundManager->StartMP3(
            combatMusicFile[combatMusic], 1, true);
        results_window.DoModal();
    }

    giDialogTimeout = 0;
}

// currControl is reloaded inside each scan iteration, and the accumulator
// is divided and multiplied before returning.
long combatManager::get_surrender_cost()
{
    long cost = 0;

    for (int slot = 0; slot < MAX_COMBAT_ARMIES; ++slot) {
        army* currentArmy = &Armies[currControl][slot];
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

inline int combatManager::DoSurrender()
{
    g_surrenderCost = get_surrender_cost();
    sprintf(gText, GameText->GetText(GENERAL_TEXT_COMBAT_SURRENDER_OFFER_FORMAT),
            Heroes[1 - currControl]->name, g_surrenderCost);
    NormalDialog(gText, NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0, -1, 0,
                 -1, 0);
    return gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT;
}

void combatManager::CheckChangeSelector()
{
    if (IsQuickCombat())
        return;

    army* currentArmy = get_current_army();
    if (m_selectorArmy == currentArmy)
        return;

    UpdateGrid(0, 1);
    m_selectorArmy = currentArmy;
    if (!currentArmy->Is(creatureImmobilized)
            && currentArmy->currFrameType != cs_wait) {
        currentArmy->currFrameType = cs_wait;
        currentArmy->currFrameIndex = 0;
    }
    DrawFrame(true, false, false, 0, true, false);
}

void combatManager::TurnOffSelector(bool draw_it)
{
    if (!m_selectorArmy)
        return;

    if (draw_it) {
        ResetLimitCreature();
        if (!m_selectorArmy->Is(creatureImmobilized))
            MarkCreatureEffect(m_selectorArmy->get_owning_side(),
                               m_selectorArmy->index);
    }

    m_selectorArmy = NULL;
    if (draw_it)
        DrawFrame(true, true, false, 0, true, false);
}

void combatManager::CheckChangeHighlighter(int current_index)
{
    if (IsQuickCombat())
        return;
    if (bBattleOver)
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
        highlighterIndex = -1;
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
        int slot = currentArmy->index;
        MarkCreatureEffect(currentArmy->get_owning_side(), slot);
    }

    DrawFrame(true, true, false, 0, true, false);
}

void combatManager::TurnOffHighlighter(bool draw_it)
{
    if (!highlighterOn)
        return;

    if (draw_it) {
        ResetLimitCreature();
        MarkCreatureEffect(cell[highlighterIndex].armyGroup,
                           cell[highlighterIndex].armyIndex);
    }

    highlighterOn = false;
    highlighterIndex = -1;
    if (draw_it)
        DrawFrame(true, true, false, 0, true, false);
}

inline bool combatManager::automateTower()
{
    if (fortificationLevel < eFortificationCitadel)
        return false;

    army* currentArmy = get_current_army();
    if (currentArmy->armyType != eCreatureArrowTower)
        return false;

    int wall;
    switch (currentArmy->gridIndex) {
    case LOWER_TOWER_DRAW_GRIDINDEX:
        wall = 13;
        break;
    case MAIN_BUILDING_GRIDINDEX:
        wall = 14;
        break;
    case UPPER_TOWER_GRIDINDEX:
        wall = 5;
        break;
    }

    if (wallLevel[wall] == 0) {
        currentArmy->sMonInfo.attributes |= creatureImmobilized;
        giNextAction = COMBAT_ACTION_SKIP_TURN;
        return true;
    }
    if (!is_computer_action())
        return false;
    chooseArrowTowerAction();
    ResetMouse();
    return true;
}

void combatManager::CheckGetAIMove()
{
    bool isHuman = false;
    if (iPlayer[currControl] >= 0
            && gpGame->IsHuman(iPlayer[currControl]))
        isHuman = true;

    if (!InPlacementPhase && AICheckRetreat()) {
        bool proceed = true;
        if (isHuman) {
            if (auto_retreat_on) {
                std::string result = format_string(
                    (*GameText)[GENERAL_TEXT_COMBAT_RETREAT_OVERWHELMED_FORMAT], Heroes[currControl]->name);
                NormalDialog(result.c_str(), NORMAL_DIALOG_YESNO, -1, -1, -1, 0,
                             -1, 0, -1, 0, -1, 0);
                if (gpWindowManager->dialogReturn
                        == DIALOG_RETURN_DECLINE) {
                    proceed = false;
                    auto_retreat_on = proceed;
                }
            } else {
                proceed = false;
            }
        }

        if (proceed) {
            long combatValue = 0;
            if (Heroes[1 - currControl] && Heroes[currControl]) {
                for (int slot = 0; slot < MAX_COMBAT_ARMIES; ++slot) {
                    army* currentArmy = &Armies[currControl][slot];
                    if (currentArmy->IsActive()) {
                        combatValue +=
                            akCreatureTypeTraits[currentArmy->armyType].cost[GOLD]
                            * currentArmy->numTroops;
                    }
                }

                g_surrenderCost = get_surrender_cost();
                if ((!combatTown || currControl == 0)
                        && gpGame->player[iPlayer[currControl]].resources[GOLD]
                            >= g_surrenderCost + 2500
                        && combatValue > g_surrenderCost + 2500) {
                    std::string msg;
                    if (isHuman) {
                        msg = format_string((*GameText)[GENERAL_TEXT_COMBAT_SAVE_ARMY_PROMPT_FORMAT],
                                            Heroes[currControl]->name,
                                            g_surrenderCost);
                        NormalDialog(msg.c_str(), NORMAL_DIALOG_YESNO, -1, -1,
                                     GOLD, g_surrenderCost, -1, 0, -1, 0,
                                     -1, 0);
                        if (gpWindowManager->dialogReturn
                                == DIALOG_RETURN_ACCEPT) {
                            giNextAction = COMBAT_ACTION_SURRENDER;
                            giNextActionExtra = g_surrenderCost;
                            return;
                        }
                    }
                }
            }

            giNextAction = COMBAT_ACTION_RETREAT;
            return;
        }
    }

    DoCompAI(currControl);
}

void combatManager::GetControl()
{
    lastCellIndex = INVALID_HEX_INDEX;
    lastCommand = -99;

    if (!autoCombatOn && !gbGoSolo)
        gpInputManager->Flush();

    if (status == STATUS_ACTIVE
            && !IsQuickCombat())
        gpMouseManager->SetPointer(CBT_ARROW_POINTER, mouseManager::COMBAT_SET);

    CheckChangeSelector();

    // The repeated integer zero is spelled once.
    int zero = 0;

    if (gbRemoteOn != zero
            && iPlayer[0] != -1
            && iPlayer[1] != -1
            && gpGame->IsHuman(iPlayer[1])
            && (gpGame->IsHuman(iPlayer[0]) || iPlayer[1] != zero)
            && iPlayer[currControl] >= zero
            && gpGame->IsHuman(iPlayer[currControl])
            && !gpGame->IsLocalHuman(iPlayer[currControl]))
        gbThisNetHasControl = zero;
    else
        gbThisNetHasControl = 1;

    if (mainWindow && mainWindow->m_controlSubWindow) {
        if ((autoCombatOn != zero || gbGoSolo)
                && is_computer_action()) {
            static_cast<type_combat_sub_window*>(
                mainWindow->m_controlSubWindow)->DisableAllButtons();
            if (autoCombatOn && IsHuman[currControl]) {
                mainWindow->WidgetClearStatus(
                    0x7d4, 0x1000);
                mainWindow->WidgetSetStatus(
                    0x7d4, 0x10);
            }
        } else if (iPlayer[currControl] >= zero
                && gpGame->IsLocalHuman(iPlayer[currControl])) {
            mainWindow->BroadcastMessage(
                MESSAGE_WIDGET, 0x0d,
                0x7d0, iPlayer[currControl]);

            if (!Heroes[1 - currControl] || !Heroes[currControl]
                    || (combatTown && currControl == 1))
                mainWindow->WidgetSetStatus(
                    0x7d1, 0x1000);
            else
                mainWindow->WidgetClearStatus(
                    0x7d1, 0x1000);

            if (!Heroes[currControl]
                    || (currControl == 1 && combatTown
                        && (combatTown->townType != TOWN_STRONGHOLD
                            || !combatTown->HasBuilding(
                                SPECIAL_BUILDING_ID, true))))
                mainWindow->WidgetSetStatus(
                    0x7d2, 0x1000);
            else
                mainWindow->WidgetClearStatus(
                    0x7d2, 0x1000);

            mainWindow->WidgetClearStatus(
                0x7d3, 0x1000);
            mainWindow->WidgetClearStatus(
                0x7d4, 0x10);

            if (IsHuman[0] && IsHuman[1])
                mainWindow->WidgetSetStatus(
                    0x7d4, 0x1000);
            else
                mainWindow->WidgetClearStatus(
                    0x7d4, 0x1000);

            if (InPlacementPhase) {
                mainWindow->WidgetClearStatus(
                    0x8fc, 0x1000);
                mainWindow->WidgetClearStatus(
                    0x7802, 0x1000);
            } else {
                mainWindow->WidgetClearStatus(
                    0x7d6, 0x1000);
                mainWindow->WidgetClearStatus(
                    0x7d7, 0x1000);

                if ((!bSpellsCast[currControl] || DebugNoSpellLimit)
                        && Heroes[currControl]
                        && Heroes[currControl]->IsWieldingArtifact(zero)
                        && !InPlacementPhase)
                    mainWindow->WidgetClearStatus(
                        0x7d8, 0x1000);
                else
                    mainWindow->WidgetSetStatus(
                        0x7d8, 0x1000);

                if (is_in_second_phase() || InPlacementPhase)
                    mainWindow->WidgetSetStatus(
                        0x7d9, 0x1000);
                else
                    mainWindow->WidgetClearStatus(
                        0x7d9, 0x1000);

                if (InPlacementPhase)
                    mainWindow->WidgetSetStatus(
                        0x7d9, 0x1000);
                else
                    mainWindow->WidgetClearStatus(
                        0x7da, 0x1000);
            }

            mainWindow->DrawWindow(
                zero, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
            gpWindowManager->UpdateScreen(zero, 556, 800, 44);
        } else {
            static_cast<type_combat_sub_window*>(
                mainWindow->m_controlSubWindow)->DisableAllButtons();
        }
    }

    ResetMouse();
    giNextAction = zero;
    DoSpellAI();
}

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

// message& msg, forwarded to CheckWin.
bool combatManager::process_move_then_attack(message& msg)
{
    army* current_army = get_current_army();
    int oldGridIndex = current_army->gridIndex;
    int oldFacing = current_army->facing;

    ResetCyclingCreatures();
    current_army->joustBonus = 0;
    if (giNextActionExtra != -1 && oldGridIndex != giNextActionExtra) {
        if (current_army->move_to(giNextActionExtra, false)) {
            if (!current_army->Is(creatureImmobilized))
                current_army->attack_hex(giNextActionGridIndex, false);
        }
    } else {
        if (!current_army->Is(creatureImmobilized))
            current_army->attack_hex(giNextActionGridIndex, false);
        memset(m_obstacleAttackVisited, 0, COMBAT_GRID_CELLS);
        current_army->check_obstacle_attacks(false);
    }

    current_army->sMonInfo.attributes |= creatureDone;
    current_army->joustBonus = 0;
    if (giNextActionExtra != -1 && oldGridIndex != giNextActionExtra
            && (current_army->armyType == eCreatureHarpy
                || current_army->armyType
                       == eCreatureHarpyHag)
            && !current_army->Is(creatureImmobilized)
            && !current_army->IsIncapacitated()) {
        current_army->move_to(oldGridIndex, false);
    }

    if (oldFacing != current_army->facing
            && !current_army->Is(creatureImmobilized)) {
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

void combatManager::process_first_aid(army* current_army)
{
    if (ValidHex(giNextActionGridIndex)) {
        army* targetArmy = cell[giNextActionGridIndex].get_army();
        int maximum = SRandom(
            1, static_cast<int>(
                   current_army->get_controller()->GetFirstAidFactor()
                   * 25.0f));
        int result = targetArmy->residualDamage;
        result = min(maximum, result);
        targetArmy->residualDamage -= result;
        current_army->sMonInfo.attributes |= creatureDone;

        if (!IsQuickCombat()) {
            SAMPLE2 sample = LoadPlaySample(
                "Regener.wav");
            std::string text = format_string(
                GameText->GetText(GENERAL_TEXT_FIRST_AID_HEAL_FORMAT), current_army->GetName(),
                targetArmy->GetName(), result);
            mainWindow->combat_message(text.c_str(), true, false);
            SpellEffect(eSpellEffectRegenerate, targetArmy, 100, false);
            WaitEndSample(sample, -1);
        }
    }
}

int combatManager::ProcessNextAction(message& msg, bool automaticTurn)
{
    if (!IsQuickCombat()) {
        mainWindow->ClearCombatMessages();
        mainWindow->m_heroSubWindows[0]->UnShow();
        mainWindow->m_heroSubWindows[1]->UnShow();
        mainWindow->m_creatureSubWindows[0]->UnShow();
        mainWindow->m_creatureSubWindows[1]->UnShow();
        mainWindow->m_creatureSubWindows[2]->UnShow();
        mainWindow->m_creatureSubWindows[3]->UnShow();
    }

    gbProcessingCombatAction = 1;
    if (!IsQuickCombat()) {
        if (giNextAction)
            gpMouseManager->SetPointer(CBT_ARROW_POINTER, mouseManager::COMBAT_SET);
        UpdateMouseGrid(-1, 1);
        memset(iCurDrawGridShade, 0, sizeof(iCurDrawGridShade));
        if (UpdateGrid(0, 0))
            DrawFrame(true, false, false, 0, true, false);
    }

    if (gbThisNetHasControl && gbRemoteOn
            && iPlayer[0] >= 0 && iPlayer[1] >= 0
            && gpGame->IsHuman(iPlayer[1])
            && gpGame->IsHuman(iPlayer[0])) {
        int seed = GameTime::Get();
        SRand(seed);
        CCombatMainMsg msg(giNextAction, giNextActionExtra, giNextActionGridIndex, giNextActionGridIndex2,
                                 seed);
        logFile.Log(
            "Sending action [%d]--> [%d,%d,%d]",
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
        CastSpell(static_cast<SpellID>(giNextActionExtra),
                  giNextActionGridIndex, 0, giNextActionGridIndex2, eMasteryNone, 3);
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
        if ((Heroes[0] && Heroes[0]->IsWieldingArtifact(eArtifactShacklesOfWar))
                || (Heroes[1] && Heroes[1]->IsWieldingArtifact(eArtifactShacklesOfWar))) {
            sprintf(gText, (*GameText)[GENERAL_TEXT_SHACKLES_PREVENT_RETREAT_FORMAT],
                    Heroes[currControl]->name);
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0,
                         -1, 0, -1, 0);
        } else {
            any_action_taken = true;
            SideRetreated[currControl] = 1;
            ResetCycleTimers();
        }
        break;

    case COMBAT_ACTION_SURRENDER:
        if ((Heroes[0] && Heroes[0]->IsWieldingArtifact(eArtifactShacklesOfWar))
                || (Heroes[1] && Heroes[1]->IsWieldingArtifact(eArtifactShacklesOfWar))) {
            sprintf(gText, (*GameText)[GENERAL_TEXT_SHACKLES_PREVENT_SURRENDER_FORMAT],
                    Heroes[currControl]->name);
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0,
                         -1, 0, -1, 0);
        } else {
            any_action_taken = true;
            SideSurrendered[currControl] = 1;
            gpGame->player[iPlayer[currControl]].resources[GOLD] -= giNextActionExtra;
            gpGame->player[iPlayer[1 - currControl]].resources[GOLD] += giNextActionExtra;
            ResetCycleTimers();
        }
        break;

    case COMBAT_ACTION_ARMY_DEFENSE:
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

    giNextAction = 0;
    if (CheckWin(&msg)) {
        gbProcessingCombatAction = 0;
        ResetMouse();
        return 2;
    }

    TestRaiseDoor();
    if (iReturn) {
        while (!NextArmy(true)) {
            ResetRound();
        }
    }
    CheckChangeSelector();
    UpdateArmyLuckAndMorale();
    gbProcessingCombatAction = 0;
    ResetMouse();
    return 1;
}

void combatManager::ResetCyclingCreatures()
{
    int cyclingCreatures = 0;
    for (int side = 0; side < NUM_SIDES; side++) {
        for (int slot = 0; slot < numArmies[side]; slot++) {
            army* stack = &Armies[side][slot];
            if (!stack->Is(creatureImmobilized)
                    && stack->currFrameType == cs_fidget) {
                cyclingCreatures++;
                MarkCreatureEffect(side, slot);
            }
        }
    }

    if (cyclingCreatures) {
        ComputeMaxExtent();
        for (int side = 0; side < NUM_SIDES; side++) {
            for (int slot = 0; slot < numArmies[side]; slot++) {
                army* stack = &Armies[side][slot];
                if (!stack->Is(creatureImmobilized)) {
                    stack->currFrameType = cs_wait;
                    stack->currFrameIndex = 0;
                    stack->iLastFidgetTime = GameTime::Get();
                }
            }
        }
        cmbtHeroLastFidgetTime[0] =
            cmbtHeroLastFidgetTime[1] = GameTime::Get();
        DrawFrame(true, true, false, 0, true, false);
    }
}

void combatManager::ResetCycleTimers()
{
    unsigned long now = GameTime::Get();
    cmbtHeroLastFidgetTime[0] = now;
    cmbtHeroLastFidgetTime[1] = now;

    for (int side = 0; side < NUM_SIDES; side++)
        for (int slot = 0; slot < numArmies[side]; slot++) {
            army* stack = &Armies[side][slot];
            if (stack->sMonFrameInfo.iFidgetFrequency > 51)
                stack->iLastFidgetTime =
                    now + 2 * Random(50, stack->sMonFrameInfo.iFidgetFrequency)
                        - stack->sMonFrameInfo.iFidgetFrequency;
        }
}

void combatManager::SetCombatViewArmy(int iNewCombatViewArmy)
{
    gConfig.iCombatViewArmy = iNewCombatViewArmy;
    DrawFrame(true, false, false, 0, true, false);
    WritePrefs();
}

void combatManager::SetCombatGrid(int bCombatShowEntireGrid,
                                  int bCombatShowMouseHex,
                                  int iCombatGridLevel,
                                  bool draw_it_now)
{
    if (gConfig.bCombatShowEntireGrid == bCombatShowEntireGrid
            && gConfig.bCombatShowMouseHex == bCombatShowMouseHex
            && gConfig.iCombatGridLevel == iCombatGridLevel)
        return;

    UpdateMouseGrid(-1, 0);
    gConfig.bCombatShowEntireGrid = bCombatShowEntireGrid;
    gConfig.bCombatShowMouseHex = bCombatShowMouseHex;
    gConfig.iCombatGridLevel = iCombatGridLevel;

    bBackgroundDrawn = 0;
    if (iCombatGridLevel)
        SetupGridForArmy(get_current_army());
    if (draw_it_now)
        DrawFrame(true, false, false, 0, true, false);
    ResetMouse();
    WritePrefs();
}

// THE FIZZLE TAIL. ComputeMaxExtent refreshes m_extent and AddArmy
// hands it to the window manager as (left, top, right-left+1,
// bottom-top+1) - which is what fixes their roles as a
// left/top/right/bottom rectangle. The save/redraw/fizzle triple around
// DrawFrame(0,0,0,0,1,0) is what makes a mid-combat summon appear.
army* combatManager::AddArmy(int iSide, int iMonType, int iMonQty,
                             int iGridIndex, int iSetAttributes,
                             int bFizzleItIn)
{
    long replaced = 0;
    int iSlot = -1;
    for (long candidate = 0; candidate < MAX_COMBAT_ARMIES; candidate++) {
        const army* stack = &Armies[iSide][candidate];
        if (stack->armyType == eCreatureNone) {
            iSlot = candidate;
            break;
        }
        if (stack->numTroops == 0
                && stack->Is(creatureImmobilized) && stack->Is(creatureSummoned)) {
            iSlot = candidate;
            replaced = 1;
            break;
        }
    }
    if (iSlot == -1 || cell[iGridIndex].HasArmy())
        return NULL;

    army* newArmy = &Armies[iSide][iSlot];
    newArmy->Init(iMonType, iMonQty, Heroes[iSide], iSide, iSlot, iGridIndex,
                  -1);
    newArmy->LoadResources();
    newArmy->sMonInfo.attributes |= iSetAttributes;
    if (!replaced)
        numArmies[iSide]++;

    if (bFizzleItIn
            && !IsQuickCombat()) {
        ResetLimitCreature();
        MarkCreatureEffect(iSide, iSlot);
        ComputeMaxExtent();
        gpWindowManager->SaveFizzleSourceX(Extent);
        DrawFrame(false, false, false, 0, true, false);
        gpWindowManager->FizzleForwardX(Extent, 75);
    }
    return newArmy;
}

std::string combatManager::get_tower_string(TWallSection wall, long archers,
                                          long skill) const
{
    if (wallLevel[wall] <= 0)
        return format_string(
            GameText->GetText(GENERAL_TEXT_COMBAT_TOWER_DESTROYED_FORMAT),
            akWallTraits[combatTown->townType][wall].name);

    return format_string(
        GameText->GetText(GENERAL_TEXT_COMBAT_TOWER_STATUS_FORMAT),
        akWallTraits[combatTown->townType][wall].name,
        skill, archers * 2, archers * 3);
}

void combatManager::ViewCastleBallista(int bIsQuickInfo)
{
    if (fortificationLevel < eFortificationCitadel)
        return;

    std::string msg;
    int iNumArchers;
    int iSkill;
    combatTown->CalcNumLevelArchers(&iNumArchers, &iSkill);
    msg = get_tower_string(eWallSectionMainBuilding,
                           iNumArchers, iSkill);
    if (fortificationLevel >= eFortificationCastle) {
        msg += get_tower_string(eWallSectionUpperTower,
                                (iNumArchers + 1) / 2, iSkill);
        msg += get_tower_string(eWallSectionLowerTower,
                                (iNumArchers + 1) / 2, iSkill);
    }

    NormalDialog(msg.c_str(),
                 bIsQuickInfo ? NORMAL_DIALOG_POPUP : NORMAL_DIALOG_DEFAULT,
                 -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
}

bool combatManager::HandleCombatPlayerDrop(unsigned long dpid, message& msg)
{
    int gamePos = gpGame->GetGamePosFromDPID(dpid);
    if (gamePos == -1)
        return false;

    if (gamePos != iPlayer[0] && gamePos != iPlayer[1]) {
        HandlePlayerDrop(dpid);
        return false;
    }

    if (gamePos == iPlayer[0]) {
        NormalDialogTimeOut(
            GameText->GetText(GENERAL_TEXT_COMBAT_LOCAL_PLAYER_DROPPED),
            NORMAL_DIALOG_DEFAULT, 15000, -1, -1, -1, 0, -1, 0, -1, -1, 0);
        msg.id = MESSAGE_EXECUTIVE;
        msg.codeX = EXECUTIVE_COMMAND_TERMINATE_LOOP;
        return true;
    }

    NormalDialogTimeOut(
        GameText->GetText(GENERAL_TEXT_COMBAT_REMOTE_PLAYER_DROPPED),
        NORMAL_DIALOG_DEFAULT, 15000, -1, -1, -1, 0, -1, 0, -1, -1, 0);
    SideRetreated[1] = 1;
    ResetCycleTimers();
    CheckWin(&msg);
    return true;
}
