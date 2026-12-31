#include "era.h"
#include "era_none.h"
#include "era_rounds.h"
#include "era_battle_keys.h"
#include "era_marked_spells.h"
#include "era_beasts.h"
#include "era_attack_choice.h"
#include "era_repairs.h"
#include "era_rematch.h"
#include "era_before_battle.h"
#include "era_arcana.h"
#include "era_gear.h"
#include "era_specialist.h"
#include "era_factions.h"
#include "era_machines.h"
#include "era_gifts.h"
#include "era_hooks.h"
#include "era_actions.h"
#include "era_battle_hooks.h"
#include "era_battle_bars.h"
#include "era_skills.h"
#include "era_input.h"
#include "era_health_bars.h"
#include "era_troops.h"
#include "era_sites.h"
#include "terrain.h"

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
#include "textntry.h"
#include "command.h"
#include "creaturetype.h"
#include "drawing.h"
#include "findpath.h"
#include "button.h"
#include "game.h"
#include "hdoptions.h"
#include "hdtext.h"
#include "advmgr.h"
#include "ai_combat.h"
#include "herospec.h"
#include "includes.h"
#include "inputmgr.h"
#include "kb.h"
#include "kbwin.h"
#include "mainmenu.h"
#include "misc.h"
#include "mousemgr.h"
#include "prefs.h"
#include "screengeometry.h"
#include "soundmgr.h"
#include "textresource.h"
#include "widget.h"
#include "canvas.h"

// Ballistics gives the player manual control. Under automatic control,
// a trained crew aims at the gate first. An untrained crew picks at
// random among the weakest surviving walls. A trained crew does the
// same until a wall falls, then gives the keep and towers priority.
bool combatManager::automate_catapult()
{
    static const TWallTargetId walls[] = {
        eTargetUpperWall, eTargetMidUpperWall, eTargetMidLowerWall, eTargetLowerWall
    };
    const i32 wallCount = sizeof(walls) / sizeof(walls[0]);

    army* currentArmy = get_current_army();
    if (currentArmy->armyType != eCreatureCatapult || Era::fieldCatapult(currentArmy))
        return false;

    // A Catapult left in an unled garrison has no crew to fire at the walls.
    if (fortificationLevel == eFortificationNone || (Era::plugins() && !currentArmy->get_controller())) {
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
        i32 count = 0;
        i32 index;
        for (index = 0; index < wallCount; index++) {
            if (get_wall_strength(walls[index]) > 0)
                count++;
        }

        if (count > 0 && (skill == 0 || count == wallCount)) {
            i32 weakest = 100;
            i32 strength;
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
            static TWallTargetId towers[] = {
                eTargetGate, eTargetMainBuilding, eTargetUpperTower, eTargetLowerTower
            };
            const i32 towerCount = sizeof(towers) / sizeof(towers[0]);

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

const char* const combatMusicFile[NUM_COMBAT_MUSIC_TRACKS] = {
    "win battle", "losecombat", "defend castle",
    "retreat battle", "surrender battle", "losecastle"
};

i32 combatMusic;
// CheckGetAIMove caches the displayed surrender price here. Heroes II
// supplies the name.
i32 giSurrenderCost = 0;

// Heal a wounded stack or defend if there is none. First Aid gives
// the player the choice of target when there is one.
bool combatManager::automate_first_aid_tent()
{
    const army* current_army = get_current_army();
    i32 side = current_army->get_controlling_side();

    if (current_army->armyType != eCreatureFirstAidTent)
        return false;

    // A rule can offer more patients. The player chooses among them.
    const bool automatic = is_computer_action();
    if (Era::computerProposal(*this, automatic))
        return automatic;

    i32 bestIndex = NO_COMBAT_STACK;
    i32 bestDamage = 0;
    // Retail bug: bestType never changes, so the tent gives no preference
    // to stacks that cannot regenerate. The last tie wins.
    TCreatureType bestType = eCreatureNone;
    for (i32 i = 0; i < numArmies[side]; ++i) {
        army* target = &Armies[side][i];
        if (target->Is(creatureSiegeWeapon | creatureDead))
            continue;
        i32 loss = target->residualDamage;
        if (loss == 0)
            continue;

        if (target->armyType == eCreatureWight
                || target->armyType == eCreatureWraith) {
            if (bestType != eCreatureWight && bestType != eCreatureWraith
                    && bestType != eCreatureNone)
                continue;
            if (loss < bestDamage)
                continue;
        } else if (bestType != eCreatureWight && bestType != eCreatureWraith
                   && loss < bestDamage)
            continue;

        bestIndex = i;
        bestDamage = loss;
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
    if (!IsQuickCombat()) {
        if (GameTime::IsPast(glTimers[GLOBAL_ANIMATION_TIMER_SLOT])) {
            PollSound();
            glTimers[GLOBAL_ANIMATION_TIMER_SLOT] = GameTime::NextFrameTime(
                glTimers[GLOBAL_ANIMATION_TIMER_SLOT],
                static_cast<i32>(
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

bool combatManager::LocalHumanAgainstComputer() const
{
    for (i32 side = 0; side < NUM_SIDES; side++) {
        const i32 other = iPlayer[opposite_combat_side(ECombatSide(side))];
        if (iPlayer[side] >= 0 && gpGame->IsLocalHuman(iPlayer[side])
            && (other < 0 || !gpGame->IsHuman(other)))
            return true;
    }
    return false;
}

army* combatManager::StackUnderPointer(const message& msg)
{
    const i32 pointerX = msg.mouseX - mainWindow->x;
    const i32 pointerY = msg.mouseY - mainWindow->y;
    army* queued = mainWindow->QueueStackAt(pointerX, pointerY);
    if (queued)
        return queued;
    if (!InCombatArea(pointerX, pointerY))
        return NULL;
    const i32 hex = GetGridIndex(pointerX, pointerY);
    if (!ValidHex(hex) || !cell[hex].HasArmy())
        return NULL;
    return cell[hex].get_army();
}

// Quick combat takes over the rest of the battle (HD edition).
void combatManager::FinishQuickly()
{
    m_quickCombatBeforeFinish = gConfig.QuickCombat;
    gConfig.QuickCombat = true;
    m_quickFinish = true;
    giNextAction = COMBAT_ACTION_NONE;
    Era::closeBattleBars();
}

// The battle window's own controls, on every player's turn: the queue's
// hover and right click, the mouse wheel over the panel's messages, and Z,
// which shows or hides the queue in the HD layouts.
bool combatManager::HandleWindowKeys(message& msg)
{
    if (mainWindow->HandleQueueMessage(msg))
        return true;

    // Anywhere over the battle, a line back for each turn of the wheel
    // away from the player and a line on for each turn towards them.
    if (msg.id == MESSAGE_MOUSE_WHEEL && mainWindow->WheelScrollsMessages()) {
        mainWindow->scroll_rollover(msg.codeX > 0 ? -1 : 1);
        return true;
    }

    // Another stack's movement range follows the pointer, and the left
    // Shift or Ctrl key (ShowHoverRange).
    if (HDHoverExtensions()) {
        const bool keyHeld = KeyHeld(platform::keyLeftShift) || KeyHeld(platform::keyControl);
        if (msg.id == MESSAGE_MOUSE_MOVE || keyHeld != m_rangeKeyHeld) {
            m_rangeKeyHeld = keyHeld;
            ShowHoverRange(msg.id == MESSAGE_MOUSE_MOVE ? StackUnderPointer(msg) : m_pointerStack);
        }
    }

    // Q hands the rest of a battle of the local player's against the
    // computer (or neutrals) to quick combat; never between two humans.
    // Such a battle runs on the local machine alone, network games
    // included.
    if (msg.id == MESSAGE_KEY_DOWN && msg.codeX == KEYCODE_Q && gHDOptions.active
        && !mainWindow->m_chatEdit->focus && !bBattleOver && LocalHumanAgainstComputer()) {
        NormalDialog(HDText("QuickFinishBattle", "Finish with {Quick Combat}?"),
                     NORMAL_DIALOG_YESNO);
        if (gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT) {
            FinishQuickly();
        } else {
            ResetMouse();
        }
        return true;
    }

    // The combat log opens with H, with the log button and by a click on
    // the message area; the button and the click work while the player
    // types a chat line too.
    if (mainWindow->HasCombatLog()) {
        const bool typing = mainWindow->m_chatEdit->focus;
        bool open = false;
        if (msg.id == MESSAGE_KEY_DOWN && msg.codeX == KEYCODE_H && !typing)
            open = true;
        else if (msg.id == MESSAGE_WIDGET && msg.codeX == widget::WIDGET_DESELECT
                 && !(msg.qualifier & MESSAGE_MODIFIER_RIGHT)
                 && (msg.codeY == TCombatControlSubWindow::COMBAT_LOG_ID
                     || msg.codeY == TCombatControlSubWindow::COMBAT_LOG_AREA_ID))
            open = true;
        if (open) {
            mainWindow->ShowCombatLog();
            return true;
        }
        // L leaves the battle for the load screen, as on the adventure map.
        if (msg.id == MESSAGE_KEY_DOWN && msg.codeX == KEYCODE_L && !gbRemoteOn && !typing) {
            NormalDialog((*GameText)[GENERAL_TEXT_LOAD_GAME_PROMPT], NORMAL_DIALOG_YESNO);
            if (gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT)
                LeaveBattle(TMainMenu::LOAD_GAME_ID);
            ResetMouse();
            return true;
        }
    }
    if (msg.id == MESSAGE_KEY_DOWN && msg.codeX == KEYCODE_Z
        && mainWindow->CanShowBattleQueue() && !mainWindow->m_chatEdit->focus) {
        mainWindow->SetBattleQueueShown(!gHDOptions.battleQueue);
        button::PlayClickSound();
        return true;
    }
    // I keeps the heroes' panels up, or lets them go with the pointer.
    if (msg.id == MESSAGE_KEY_DOWN && msg.codeX == KEYCODE_I
        && TCombatWindow::HeroPanelsBeside() && !mainWindow->m_chatEdit->focus) {
        mainWindow->SetHeroPanelsAlways(!gHDOptions.battleHeroInfoAlways);
        return true;
    }
    return false;
}

void combatManager::end_placement()
{
    if (InPlacementPhase) {
        InPlacementPhase = false;
        // Retail bug: the original's next frame still shows the shades of
        // the phase.
        bBackgroundDrawn = 0;
        currArmyGroup = COMBAT_DEFENDER;
        currArmyIndex = 0;
        turn_number = 0;
        if (!IsQuickCombat())
            mainWindow->EndPlacementPhase();
        Era::endTactics(*this, true);
        Era::firstRound(*this, 1);
        // Retail bug: This logs the next round before the first one has
        // begun. A battle without a tactics phase starts without the
        // message.
        ResetRound();
    }
}

i32 combatManager::Main(message& msg)
{
    army* currentArmy;
    i32 result = 1;
    Era::refreshHealthBars();
    // The music queued behind the opening fanfare (HD edition) starts once
    // the fanfare has ended, unless the battle has turned quick.
    gpSoundManager->StartQueuedMP3(!gConfig.QuickCombat);
    if (mainWindow && !IsQuickCombat() && HandleWindowKeys(msg))
        return MESSAGE_DISPATCH_CONSUME;
    if (Era::battleKey(*this, msg))
        return MESSAGE_DISPATCH_CONSUME;
    Era::battleLog(*this, msg);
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
                    "Received action [%d]--> [%d,%d,%d]",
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
                if (mainWindow) {
                    mainWindow->UpdateBattleQueue();
                    mainWindow->ShowHeroPanels();
                }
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
            default:
                // Ignore messages unrelated to the current combat action.
                break;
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

    // Validate the player's order before battle scripts can change the
    // caster's balance. Free scripted spells do not go through this path.
    if (giNextAction == COMBAT_ACTION_CAST_SPELL && Era::plugins() &&
        gbThisNetHasControl && IsLocalHuman[currControl] && !is_computer_action() &&
        !Era::canPayBattleSpell(*this, currControl, SpellID(giNextActionExtra))) {
        giNextAction = COMBAT_ACTION_NONE;
        return MESSAGE_DISPATCH_CONSUME;
    }

    if (giNextAction != COMBAT_ACTION_NONE) {
        result = ProcessNextAction(msg, automaticTurn);
        Era::afterAction(*this);
        Era::refreshBattleBars(*this);
    }

    return result;
}

// A double-wide attacker can reach a neighbor with either end of
// the stack. When both fit, the mouse angle breaks the tie.
//
// The turn test here has no upper bound on the direction, unlike
// army::NeedToTurn.
void combatManager::SetCombatDirections(i32 hex)
{
    i32 attack_angle;
    army* current_army;
    i32 oldSide;
    i32 oldSlot;
    i32 first_hex;
    bool first_is_valid;
    i32 second_hex;
    bool second_is_valid;
    i32 vertical_cursor;
    i32 j;
    i32 distance;
    i32 closest;

    if (is_computer_action())
        return;

    current_army = get_current_army();
    oldSide = current_army->groupToAttack;
    oldSlot = current_army->indexToAttack;
    current_army->groupToAttack = NO_COMBAT_STACK;
    current_army->indexToAttack = NO_COMBAT_STACK;

    gpSearchArray->SeedCombatPosition(current_army, currControl,
                                     current_army->GetSpeed(), false);

    for (attack_angle = 0; attack_angle < COMBAT_ATTACK_ANGLE_COUNT; attack_angle++) {
        attack_cursor[attack_angle] = SELECT_NULL;
        attack_hex[attack_angle] = INVALID_HEX_INDEX;
    }

    for (attack_angle = 0; attack_angle < COMBAT_ATTACK_ANGLE_COUNT; attack_angle++) {
        const ECombatDirection neighbor = ECombatDirection(attack_angle / 2);
        first_hex = gAdjacentIndex[hex][neighbor];
        if (!ValidHex(first_hex))
            continue;
        first_is_valid = cell[first_hex].bValidMove
                && current_army->CanFit(first_hex, 0, NULL)
                && !gpSearchArray->is_moat(first_hex);
        if (first_is_valid && current_army->Is(creatureDoubleWide)
                && gpSearchArray->is_moat(
                    first_hex + current_army->OffsetToFront()))
            first_is_valid = false;

        const ECombatDirection attackDirection = OppositeDirection(neighbor);
        if (first_is_valid) {
            attack_hex[attack_angle] = first_hex;
            attack_cursor[attack_angle] = static_cast<type_combat_cursor>(
                attackDirection + const_attack_northeast);
        }

        if (!current_army->Is(creatureDoubleWide))
            continue;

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
            attackDirection + const_attack_northeast);
        if (neighbor == COMBAT_DIRECTION_EAST
                || neighbor == COMBAT_DIRECTION_WEST) {
            if (second_is_valid)
                attack_hex[attack_angle] = second_hex;
            continue;
        }

        if ((current_army->facing == FACING_LEFT)
                == (neighbor <= COMBAT_DIRECTION_SOUTHEAST)) {
            std::swap(first_hex, second_hex);
            std::swap(first_is_valid, second_is_valid);
        }

        if (neighbor >= COMBAT_DIRECTION_SOUTHEAST
                && neighbor <= COMBAT_DIRECTION_SOUTHWEST)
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

// Pick one of twelve approaches from the mouse position. Even if the
// pointer stays the same, the stack's destination may change.
bool combatManager::CheckSetMouseDirection(i32 x, i32 y, i32 hex)
{
    i32 xDifference;
    i32 yDifference;
    i32 direction;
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
    // The HD edition's pointer shadow moves to where the attacker will
    // stand.
    if (HDHoverExtensions()) {
        std::vector<i32> standing;
        if (ValidHex(lastMoveToIndex)) {
            const army* attacker = get_current_army();
            standing.push_back(lastMoveToIndex);
            if (attacker->Is(creatureDoubleWide))
                standing.push_back(lastMoveToIndex + attacker->OffsetToFront());
        }
        UpdateMouseGrid(lastMoveToIndex, standing, false);
    }
    if (attack_cursor[direction] == last_attack_cursor)
        return false;

    last_attack_cursor = attack_cursor[direction];
    gpMouseManager->SetPointer(attack_cursor[direction],
                               mouseManager::COMBAT_SET);
    return true;
}

// In the tactics phase the HD edition lets the player take up any of the
// stacks still to place by clicking it, instead of stepping to it with
// Next; war machines stay where they are.
static bool IsTacticsChoice(const army* stack, const army* current, ECombatSide side)
{
    return stack != current && stack->get_controlling_side() == side
        && (stack->armyType < eCreatureCatapult
            || (Era::plugins() && !stack->Is(creatureSiegeWeapon)))
        && !stack->Is(creatureDead);
}

bool combatManager::TacticsSelect(i32 hex)
{
    if (!HDHoverExtensions() || !InPlacementPhase || !ValidHex(hex)
        || !cell[hex].HasArmy() || is_computer_action())
        return false;
    army* stack = cell[hex].get_army();
    if (!IsTacticsChoice(stack, get_current_army(), currControl))
        return false;
    SetNextArmy(stack->group, stack->index);
    CheckChangeSelector();
    UpdateGrid(false, true);
    DrawFrame();
    ResetMouse();
    return true;
}

// An enemy hero and an arrow tower use the army information pointer.
i32 combatManager::GetPointer(i32 inCombatCommand, i32 iHexIndex)
{
    // A stack the tactics phase can take up next shows the plain arrow.
    if (HDHoverExtensions() && InPlacementPhase && ValidHex(iHexIndex)
        && cell[iHexIndex].HasArmy()
        && IsTacticsChoice(cell[iHexIndex].get_army(), get_current_army(), currControl))
        return CBT_ARROW_POINTER;
    switch (inCombatCommand) {
    case SELECT_ENEMY_TENT:
    case const_select_tower_info:
        return SELECT_ARMY_INFO;
    }
    return inCombatCommand;
}

bool combatManager::is_computer_action() const
{
    if (IsQuickCombat())
        return true;
    const army* currentArmy = get_current_army();
    return is_computer_action(currentArmy);
}

// Hypnotize can put a stack under the other player's control.
// In ERA a machine added as a creature can be left in an unled garrison.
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
        if (!Era::heroNumber(Era::HeroNumberAim, owner, owner->SSLevel[eSecSkillBattlefieldBallistics]))
            return true;
        if (gbGoSolo && gbThisNetHasControl)
            return true;
        break;
    case eCreatureCatapult: {
        if (InPlacementPhase)
            return false;
        // Field Catapults take ranged orders. Siege Catapults attack walls.
        const bool field = Era::fieldCatapult(currentArmy);
        if (autoCombatOn && (field ? gConfig.AutoCreatures : gConfig.AutoCatapult))
            return true;
        if (owner == NULL && Era::plugins())
            return true;
        if (!field && owner->SSLevel[eSecSkillSiegeBallistics] == eMasteryNone)
            return true;
        if (gbGoSolo && gbThisNetHasControl)
            return true;
        break;
    }
    case eCreatureFirstAidTent:
        if (InPlacementPhase)
            return false;
        if (autoCombatOn && gConfig.AutoFirstAidTent)
            return true;
        if (owner == NULL && Era::plugins())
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

    i32 side = currentArmy->get_controlling_side();
    return iPlayer[side] == NO_PLAYER || !gpGame->IsHuman(iPlayer[side]);
}

i32 combatManager::ProcessCombatMsg(message& msg)
{
    const bool typing = (msg.id == MESSAGE_KEY_DOWN || msg.id == MESSAGE_KEY_UP) &&
                        mainWindow && mainWindow->m_chatEdit && mainWindow->m_chatEdit->focus;
    if (!typing && Era::battleBarInput(*this, msg))
        return MESSAGE_DISPATCH_CONSUME;
    if (!typing && Era::screenInput(Era::BattleScreen, msg, u32(currControl) < NUM_SIDES ? Heroes[currControl] : NULL))
        return MESSAGE_DISPATCH_CONSUME;
    i32 gridIndex;
    // The battlefield's coordinates.
    i32 mouseX = msg.mouseX - gScreen.battleX;
    i32 mouseY = msg.mouseY - gScreen.battleY;
    message msgTemp;

    switch (msg.id) {
    case MESSAGE_WIDGET:
        if (msg.qualifier & MESSAGE_MODIFIER_RIGHT) {
            if (msg.codeX == widget::WIDGET_SELECT
                    || msg.codeX == widget::WIDGET_RIGHT_SELECT) {
                if (msg.codeY == TCombatWindow::COMBAT_FIELD_ID
                        || msg.codeY == TCombatWindow::COMBAT_CHAT_TEXT_ID) {
                    RightClick(lastCellIndex);
                }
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
                if (TacticsSelect(lastCellIndex))
                    break;
                mainWindow->m_heroSubWindows[COMBAT_ATTACKER]->UnShow();
                mainWindow->m_heroSubWindows[COMBAT_DEFENDER]->UnShow();
                mainWindow->m_creatureSubWindows[TCombatWindow::VERBOSE_LEFT]->UnShow();
                mainWindow->m_creatureSubWindows[TCombatWindow::VERBOSE_RIGHT]->UnShow();
                mainWindow->m_creatureSubWindows[TCombatWindow::COMPACT_LEFT]->UnShow();
                mainWindow->m_creatureSubWindows[TCombatWindow::COMPACT_RIGHT]->UnShow();
                DrawFrame();
                if (!InPlacementPhase && ValidHex(lastCellIndex) &&
                    Era::clickProposal(*this, lastCellIndex)) {
                    // The order is given.
                } else {
                    DoCommand(combatCommand);
                }
                break;
            }
            break;

        case widget::WIDGET_DESELECT:
            if (!gbThisNetHasControl)
                break;

            switch (msg.codeY) {
            case TCombatWindow::COMBAT_AUTO_COMBAT_ID:
                // The HD edition asks before a network battle goes automatic.
                if (HDHoverExtensions() && gbRemoteOn && !autoCombatOn) {
                    NormalDialog(HDText("AutoCombatConfirm",
                                        "Are you sure you want to activate Auto Combat?"),
                                 NORMAL_DIALOG_YESNO);
                    if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT) {
                        ResetMouse();
                        break;
                    }
                }
                if (Era::finishAtOnce(*this))
                    break;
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

            case TCombatWindow::COMBAT_ATTACK_CHOICE_ID:
                Era::nextAttack(*this);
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
                    CEndPlacementPhaseMsg endPlacement;
                    TransmitRemoteData(&endPlacement,
                                       iCombatControlNetPos[opposite_combat_side(currControl)],
                                       false, true);
                }
                end_placement();
                NextArmy(true);
                if (mainWindow) {
                    mainWindow->UpdateBattleQueue();
                    mainWindow->ShowHeroPanels();
                }
                Era::refreshBattleBars(*this);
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
            // A stack pointed at in the battle queue stays highlighted.
            if (!mainWindow->m_queueHovered)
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
            Era::pointAtBar(*this, mouseX, mouseY);
            return MESSAGE_DISPATCH_CONSUME;
        }

        Era::markQueueStack(*this, gridIndex);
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
            std::string action;
            i32 cursor;
            if (!InPlacementPhase && ValidHex(gridIndex) &&
                Era::hoverProposal(*this, cell[gridIndex].get_army(), action, cursor)) {
                if (cursor == SELECT_CREATURE_SPELL)
                    gpMouseManager->SetPointer(0, mouseManager::SPELL_SET);
                else
                    gpMouseManager->SetPointer(cursor, mouseManager::COMBAT_SET);
                mainWindow->combat_message(action.c_str(), false, false);
            } else {
                CombatMessage(combatCommand);
            }
        }
        return MESSAGE_DISPATCH_CONSUME;
    }

    case MESSAGE_KEY_UP:
        if ((msg.codeX == KEYCODE_LEFT_SHIFT || msg.codeX == KEYCODE_RIGHT_SHIFT) &&
            gbThisNetHasControl && !InPlacementPhase && giNextAction == COMBAT_ACTION_NONE &&
            Era::hasProposals())
            ResetMouse();
        break;

    case MESSAGE_KEY_DOWN:
        switch (msg.codeX) {
        case KEYCODE_LEFT_SHIFT: case KEYCODE_RIGHT_SHIFT:
            if (gbThisNetHasControl && !InPlacementPhase && giNextAction == COMBAT_ACTION_NONE &&
                Era::hasProposals())
                ResetMouse();
            break;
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
            i32 spell = Era::givenSpell(*currentArmy);
            if (spell >= 0) {
                InitiateSpell(SpellID(spell),eCasterCreature);
                if (giNextAction == COMBAT_ACTION_CAST_SPELL) {
                    giNextAction = COMBAT_ACTION_ARMY_CAST_SPELL;
                    // Summoning asks for no place, and the stack points at itself.
                    if (Era::Catalog::spellElemental(spell))
                        giNextActionGridIndex = currentArmy->gridIndex;
                }
                break;
            }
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
void combatManager::ResetRound()
{
    turn_number++;
    bool counted = Era::countRound(*this);
    if (InPlacementPhase && is_computer_action()
            && (!any_action_taken || turn_number >= 3)) {
        end_placement();

        if (gbRemoteOn) {
            CEndPlacementPhaseMsg endPlacement;
            TransmitRemoteData(&endPlacement,
                               iCombatControlNetPos[opposite_combat_side(currControl)],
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

    for (i32 side = 0; side < NUM_SIDES; side++) {
        DohPlayedThisRound[side] = 0;
        YeahPlayedThisRound[side] = 0;
        PlayDoh[side] = 0;
        PlayYeah[side] = 0;
        bSpellsCast[side] = 0;
        m_turnSinceLastEnchanter[side]++;
        for (i32 slot = 0; slot < MAX_COMBAT_ARMIES; slot++) {
            army* stack = &Armies[side][slot];
            if (stack->armyType != eCreatureNone) {
                stack->ResetRound();
                if (counted) {
                    counted = false;
                    Era::battleRound(*this);
                }
            }
        }
    }

    if (bSomeCreaturesVanish)
        MakeCreaturesVanish();

    for (std::vector<TObstacle>::iterator iter = Obstacles.begin(); iter != Obstacles.end();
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
        if (Era::plugins()) {
            Era::roundLine(*this, Era::roundNow());
        } else {
            std::string text = (*GameText)[GENERAL_TEXT_COMBAT_ROUND];
            // HD+ adds the number of the round, highlighted.
            if (gHDOptions.active && gHDOptions.hdPlus) {
                char number[24];
                sprintf(number, " {(%d)}", turn_number + 1);
                text += number;
            }
            mainWindow->combat_message(text.c_str(), true, false);
        }
    }
    m_selectorArmy = NULL;
}

void combatManager::auto_resolve_combat()
{
    armyGroup local_armies[NUM_SIDES];
    i32 side;
    for (side = 0; side < NUM_SIDES; side++)
        local_armies[side] = *ArmyGroups[side];

    AI_auto_combat(Heroes[COMBAT_ATTACKER], Heroes[COMBAT_DEFENDER],
                   local_armies[COMBAT_ATTACKER], local_armies[COMBAT_DEFENDER],
                   combatTown, EventCell);

    for (side = 0; side < NUM_SIDES; side++) {
        for (i32 slot = 0; slot < numArmies[side]; slot++) {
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

i32 combatManager::CheckWin(message* msg)
{
    // ERA lets a quick battle go on for 100 rounds before it is only estimated.
    const i32 quickCombatRounds = Era::plugins() && !m_quickFinish ? 100 : 30;
    if (IsQuickCombat()
            && turn_number > quickCombatRounds) {
        // A battle finished with Q gives control back instead, and counts
        // its rounds from 1 again.
        if (m_quickFinish) {
            gConfig.QuickCombat = m_quickCombatBeforeFinish;
            m_quickFinish = false;
            turn_number = 1;
            if (mainWindow) {
                bBackgroundDrawn = false;
                DrawFrame();
                mainWindow->DrawWindow(true);
            }
            Era::openBattleBars(*this);
        } else {
            auto_resolve_combat();
        }
    }

    if (!CombatIsOver())
        return 0;

    bBattleOver = 1;
    Era::closeBattleBars();
    winner = COMBAT_WINNER_NONE;
    if (IsWinner(currControl))
        winner = currControl;
    const ECombatSide other = opposite_combat_side(currControl);
    if (IsWinner(other)) {
        if (winner == COMBAT_WINNER_NONE)
            winner = other;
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

bool combatManager::is_outside_placement_boundry(i32 group, i32 index)
{
    if (group == COMBAT_ATTACKER)
        return GridX(index) > BattleTacticsAdvantage * TACTICS_COLUMNS_PER_LEVEL
            + COMBAT_GRID_FIRST_PLAYABLE_COLUMN;
    return GridX(index) < BattleTacticsAdvantage * TACTICS_COLUMNS_PER_LEVEL
        + COMBAT_GRID_LAST_PLAYABLE_COLUMN;
}

// A Citadel adds the keep. Only a Castle has the outer towers.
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
i32 combatManager::GetCommand(i32 newIndex)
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
            && (currentArmy->armyType != eCreatureCatapult || Era::fieldCatapult(currentArmy))) {
        army* target = tcell->get_army();
        i32 targetSide = target->get_owning_side();

        if (InPlacementPhase)
            return SELECT_ARMY_INFO;
        if (target == currentArmy) {
            // In ERA a click on a wide stack's own anchor hex moves it
            // one hex back, as if the anchor were its second hex.
            const i32 back = newIndex - currentArmy->OffsetToFront();
            if (Era::plugins() && currentArmy->Is(creatureDoubleWide)
                && !currentArmy->Is(creatureSiegeWeapon)
                && newIndex == currentArmy->gridIndex
                && !currentArmy->spellInfluence[eSpellBind]
                && currentArmy->GetSpeed() > 0
                && !InInvisibleColumn(back) && Era::freeAttackHex(back))
                return currentArmy->Is(creatureFlyingArmy) ? SELECT_FLY : SELECT_MOVE;
            return SELECT_ARMY_INFO;
        }
        if ((currentArmy->armyType == eCreatureFaerieDragon || currentArmy->armyType == eCreatureSantaGremlin ||
             Era::attackChoice() == Era::CastAttack)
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
        // Retail bug: a First Aid Tent cannot fight, but it is offered a
        // strike at an enemy beside it. The tent has no pictures for an
        // attack, so carrying it out can crash the game.
#if HOMM3_FIX_BUGS
        if (currentArmy->armyType != eCreatureFirstAidTent
            && currentArmy->ValidPath(newIndex, false)) {
#else
        if (currentArmy->ValidPath(newIndex, false)) {
#endif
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

i32 combatManager::RightClick(i32 newIndex)
{
    if ((newIndex == LEFT_GENERAL_GRIDINDEX || newIndex == RIGHT_GENERAL_GRIDINDEX) &&
        Era::showSpecialty(*this, newIndex - LEFT_GENERAL_GRIDINDEX))
        return 0;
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
        army* stack = cell[newIndex].get_army();
        // In ERA the window stays open until OK, so that its parts can be
        // clicked, except for the stacks of the person whose turn it is: the
        // left button does the same for those.
        const bool popup = !Era::plugins()
            || (stack->get_owning_side() == currControl && IsLocalHuman[currControl]);
        ViewArmy(stack, popup);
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
void combatManager::DoCommand(i32 command)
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

void combatManager::show_eagle_eye(i32 winning_group, i32 dialog_timeout)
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
            msg = format_string((*GameText)[GENERAL_TEXT_EAGLE_EYE_LEARNS_SPELL_FORMAT], winningHero->get_name(),
                                akSpellTraits[spell].m_name);
        } else {
            // Insert " and " before the last spell on each page.
            if (x == EagleEyeSpellLearned[winning_group].end()
                || rewards.size() == TNormalDialogInfo::NORMAL_DIALOG_ICON_COUNT - 1)
                msg += (*GameText)[GENERAL_TEXT_LIST_AND];
            else
                msg += ", ";
            msg += akSpellTraits[spell].m_name;
        }
        rewards.push_back(reward);
        if (rewards.size() == TNormalDialogInfo::NORMAL_DIALOG_ICON_COUNT
            || x == EagleEyeSpellLearned[winning_group].end()) {
            msg += ".";
            launch_sample(
                format_string("pickup%02d.82M",
                              SRandom(1, PICKUP_SAMPLE_COUNT))
                    .c_str());
            extended_dialog(msg.c_str(), rewards, DIALOG_CENTER, DIALOG_CENTER,
                            dialog_timeout);
            rewards.clear();
        }
    }
}

void combatManager::show_looted_artifacts(
    std::vector<type_artifact>& looted_artifacts, i32 dialog_timeout)
{
    std::vector<type_artifact>::iterator artifact = looted_artifacts.begin();
    // Never read. The empty string is constructed and destroyed.
    std::string msg;
    std::vector<type_dialog_resource> rewards;
    type_dialog_resource reward;

    while (artifact != looted_artifacts.end()) {
        reward.resource = RES_ARTIFACT;
        reward.qualifier =
            static_cast<u16>(artifact->type)
            | (static_cast<u16>(artifact->spell) << 16);
        rewards.push_back(reward);
        artifact++;
        if (artifact == looted_artifacts.end()
            || rewards.size() == TNormalDialogInfo::NORMAL_DIALOG_ICON_COUNT) {
            launch_sample(
                format_string("pickup%02d.82M",
                              SRandom(1, PICKUP_SAMPLE_COUNT))
                    .c_str());
            extended_dialog((*GameText)[GENERAL_TEXT_COMBAT_CAPTURED_ARTIFACT], rewards,
                            DIALOG_CENTER, DIALOG_CENTER, dialog_timeout);
            rewards.clear();
        }
    }
}

void combatManager::DoVictory(i32 winningGroup)
{
    Era::keepBattleSettings();
    Era::castOver();
    Era::battleEnds(*this, winningGroup, gbRetreatWin, gbSurrenderWin);
    const bool guest = Era::randomLeader();
    Era::BattleOutcome outcome(winningGroup, Heroes[COMBAT_ATTACKER], guest ? NULL : Heroes[COMBAT_DEFENDER],
                               combatTown != NULL, false, gbRetreatWin, gbSurrenderWin);
    i32 iLastAliveSideIndex = 1 - winningGroup;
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

    // Creatures raised during the battle leave with it, but a side keeps
    // one creature when nothing else survives. Summoned stacks and clones
    // also vanish after the battle; the original counted them as
    // survivors, so a side left with them and raised creatures ended with
    // an empty army. With HD+ only the side's own stacks count.
    for (i32 side = 0; side < NUM_SIDES; side++) {
        i32 survivingTroops = 0;
        i32 lastAliveSlot = -1;
        for (i32 slot = 0; slot < MAX_COMBAT_ARMIES; slot++) {
            army* stack = &Armies[side][slot];
            if (stack->armyType == eCreatureNone)
                continue;
            if (gHDOptions.hdPlus
                    && (stack->origPos == NO_ARMY_SLOT || stack->Is(creatureDead)
                        || stack->Is(creatureClone)))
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
    if (winningGroup != COMBAT_WINNER_NONE && Heroes[winningGroup] && !(guest && winningGroup == COMBAT_DEFENDER)) {
        float necromancyFactor = Heroes[winningGroup]->GetNecromancyFactor(true);
        if (necromancyFactor > 0.0f) {
            skeleton_type =
                Heroes[winningGroup]->getNecromancyCreature();
            i32 raisedHitPoints =
                akCreatureTypeTraits[skeleton_type].hitPoints;
            bool anythingDied = false;
            const i32 casualties = outcome.casualties();
            for (i32 slot = 0; slot < MAX_COMBAT_ARMIES; slot++) {
                army* stack = &Armies[casualties][slot];
                // Retail bug: Summoned elementals and clones count too, so
                // necromancy raises troops from creatures that were never in
                // the army.
                if (stack->armyType != eCreatureNone) {
                    i32 killed = stack->origNumTroops - stack->numTroops;
                    if (killed > 0) {
                        anythingDied = true;
                        i32 hitPoints =
                            akCreatureTypeTraits[stack->armyType].hitPoints;
                        if (hitPoints > raisedHitPoints)
                            hitPoints = raisedHitPoints;
                        i32 lostHitPoints = hitPoints * killed;
                        i32 raised = static_cast<i32>(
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
    Era::Troops::comeHome(*this);
    if (Heroes[COMBAT_DEFENDER]) {
        Heroes[COMBAT_DEFENDER]->SetPrimarySkill(ePriSkillAttack, OriginalAttackSkill);
        Heroes[COMBAT_DEFENDER]->SetPrimarySkill(ePriSkillDefense, OriginalDefenseSkill);
        Heroes[COMBAT_DEFENDER]->SetPrimarySkill(ePriSkillPower, OriginalPowerSkill);
        if (combatTown) {
            Heroes[COMBAT_DEFENDER]->mana =
                min(original_mana, Heroes[COMBAT_DEFENDER]->mana);
        }
    }

    i32 iExperience = 0;
    std::vector<type_artifact> looted_artifacts;
    if (winningGroup != COMBAT_WINNER_NONE && Heroes[winningGroup] && !(guest && winningGroup == COMBAT_DEFENDER)) {
        CalculateGainedExperience(winningGroup, &iExperience);
        iExperience = outcome.experience(iExperience);
        // A local winner gets experience after the results window closes.
        if (!IsLocalHuman[winningGroup])
            Heroes[winningGroup]->GiveExperience(
                iExperience, !IsLocalHuman[winningGroup]);
        RaiseUndead(winningGroup);
        LearnSpellFromEagleEye(winningGroup);
        LootDeadHero(winningGroup, looted_artifacts);
        if (!gbRetreatWin && !gbSurrenderWin && Heroes[iLastAliveSideIndex])
            Era::looting(*Heroes[winningGroup], *Heroes[iLastAliveSideIndex], looted_artifacts);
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
        gpWindowManager->screenBitmap->Darken(0, 0, gScreen.width,
                                                gScreen.height);
        gpWindowManager->UpdateScreen();
    }

    i32 DIALOG_TIMEOUT = DIALOG_TIMEOUT_MS;
    if (gbRemoteOn && !gbThisNetGotAdventureControl) {
        giDialogTimeout = GameTime::Get() + DIALOG_TIMEOUT;
    } else {
        giDialogTimeout = 0;
        DIALOG_TIMEOUT = 0;
    }
    if (gbGoSolo)
        giDialogTimeout = GameTime::Get() + SOLO_DIALOG_TIMEOUT_MS;

    const bool localWin = winningGroup != COMBAT_WINNER_NONE && iPlayer[winningGroup] != NO_PLAYER
        && gpGame->IsLocalHuman(iPlayer[winningGroup]);
    if (localWin || (!gbGoSolo && !Era::unseenBattle()))
        outcome.screen();
    if (localWin) {
        {
            TCombatResultsWindow results_window(
                Heroes[COMBAT_ATTACKER], Heroes[COMBAT_DEFENDER],
                winningGroup, winningGroup,
                combatTown != NULL, iExperience);
            StartResultMusic(combatMusicFile[combatMusic]);
            results_window.DoModal();
            Era::answerResults(gpWindowManager->dialogReturn);
            if (Era::plugins())
                EndResultMusic();
        }
        // While the rules run they fight the battle again (era_rematch.h).
        if (m_replayOffered && !Era::plugins()
            && gpWindowManager->dialogReturn == TCombatResultsWindow::REPLAY_BATTLE_ID) {
            m_replayChosen = true;
            return;
        }
        if (Heroes[winningGroup] && !Era::rematchAsked()) {
            Heroes[winningGroup]->GiveExperience(
                iExperience, !IsLocalHuman[winningGroup]);
            show_eagle_eye(winningGroup, DIALOG_TIMEOUT);
            show_looted_artifacts(looted_artifacts, DIALOG_TIMEOUT);
        }
    } else if (!gbGoSolo && !Era::unseenBattle()) {
        TCombatResultsWindow results_window(
            Heroes[COMBAT_ATTACKER], Heroes[COMBAT_DEFENDER],
            1 - winningGroup, winningGroup,
            combatTown != NULL, 0);
        StartResultMusic(combatMusicFile[combatMusic]);
        results_window.DoModal();
        Era::answerResults(gpWindowManager->dialogReturn);
        if (Era::plugins())
            EndResultMusic();
        if (m_replayOffered && !Era::plugins()
            && gpWindowManager->dialogReturn == TCombatResultsWindow::REPLAY_BATTLE_ID)
            m_replayChosen = true;
    }

    giDialogTimeout = 0;
}

// Shackles in ERA bind two opposing heroes. Eligibility to offer a
// surrender is separate, including for direct and computer orders.
bool combatManager::shacklesHold() const
{
    const hero* left = Heroes[COMBAT_ATTACKER];
    const hero* right = Heroes[COMBAT_DEFENDER];
    if (Era::plugins() && (!left || !right))
        return false;
    return (left && left->IsWieldingArtifact(eArtifactShacklesOfWar))
        || (right && right->IsWieldingArtifact(eArtifactShacklesOfWar));
}

// Drop the odd gold piece before applying the hero's surrender discount.
i32 combatManager::get_surrender_cost()
{
    i32 cost = 0;

    for (i32 slot = 0; slot < MAX_COMBAT_ARMIES; ++slot) {
        army* currentArmy = &Armies[currControl][slot];
        // Retail bug: War machines are not skipped, so the price also covers
        // half of what they cost.
        if (currentArmy->IsActive()
            && !currentArmy->Is(creatureSummoned)
            && currentArmy->numTroops
                > currentArmy->numTroopsBattleResurrected) {
            cost += (currentArmy->numTroops
                     - currentArmy->numTroopsBattleResurrected)
                  * Era::combatPrice(Heroes[currControl], currentArmy->armyType);
        }
    }

    cost /= 2;
    cost = static_cast<float>(cost) * Heroes[currControl]->GetSurrenderCostFactor();
    return cost;
}

bool combatManager::canSurrender() const
{
    return iPlayer[COMBAT_ATTACKER] >= 0 && iPlayer[COMBAT_DEFENDER] >= 0 &&
           (!Era::plugins() || (Heroes[COMBAT_ATTACKER] && Heroes[COMBAT_DEFENDER]));
}

i32 combatManager::DoSurrender()
{
    if (!canSurrender())
        return 0;
    giSurrenderCost = get_surrender_cost();
    sprintf(gText, (*GameText)[GENERAL_TEXT_COMBAT_SURRENDER_OFFER_FORMAT],
            Heroes[opposite_combat_side(currControl)]->get_name(), giSurrenderCost);
    NormalDialog(gText, NORMAL_DIALOG_YESNO);
    return gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT;
}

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

void combatManager::CheckChangeHighlighter(i32 current_index)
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
    if (!Era::towerShots(*this)) {
        if (!is_computer_action())
            Era::towersBlocked(*this);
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

    bool proceed = false;
    if (!InPlacementPhase && AICheckRetreat()) {
        proceed = true;
        if (isHuman) {
            if (!auto_retreat_on) {
                proceed = false;
            } else {
                std::string result = format_string(
                    (*GameText)[GENERAL_TEXT_COMBAT_RETREAT_OVERWHELMED_FORMAT], Heroes[currControl]->get_name());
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
        i32 combatValue = 0;
        if (iPlayer[opposite_combat_side(currControl)] >= 0 && Heroes[opposite_combat_side(currControl)] && Heroes[currControl]) {
            for (i32 slot = 0; slot < MAX_COMBAT_ARMIES; ++slot) {
                army* currentArmy = &Armies[currControl][slot];
                if (currentArmy->IsActive()) {
                    combatValue += currentArmy->numTroops
                        * Era::combatPrice(Heroes[currControl], currentArmy->armyType);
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
                                        Heroes[currControl]->get_name(),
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

    Era::offerAttacks(*this);
    SetControlButtons();

    ResetMouse();
    giNextAction = COMBAT_ACTION_NONE;
    DoSpellAI();
    Era::takeOrder(*this);
}

// Enable the panel's buttons for the side whose turn it is.
void combatManager::SetControlButtons()
{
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

            if (iPlayer[opposite_combat_side(currControl)] < 0 || Era::randomLeader() || !Heroes[opposite_combat_side(currControl)] || !Heroes[currControl]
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
                if (InPlacementPhase)
                    mainWindow->WidgetSetStatus(
                        TCombatWindow::COMBAT_WAIT_ID, widget::WIDGET_DIMMED_NODRAW);
                else
                    mainWindow->WidgetClearStatus(
                        TCombatWindow::COMBAT_DEFEND_ID, widget::WIDGET_DIMMED_NODRAW);
            }

            mainWindow->DrawWindow(false);
            UpdateBattle(0, COMBAT_AREA_HEIGHT, LAYOUT_WIDTH,
                         gScreen.battleHeight - COMBAT_AREA_HEIGHT);
        } else {
            mainWindow->m_controlSubWindow->DisableAllButtons();
        }
    }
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

bool combatManager::process_move_then_attack(message& msg)
{
    army* current_army = get_current_army();
    const EFacing oldFacing = current_army->facing;
    i32 oldGridIndex = current_army->gridIndex;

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
            && !Era::staysAfterAttack(*current_army)
            && (Era::fliesBack(current_army->armyType) || Era::marked(current_army, Era::TraitReturns))
            && !current_army->Is(creatureDead)
            && !current_army->IsIncapacitated()
            && !(Era::plugins() && current_army->spellInfluence[eSpellBind])) {
        // Retail bug: Bind does not stop the return. A Harpy that a Dendroid
        // has just bound flies home and stays rooted there, because the
        // Dendroid no longer holds the binding and cannot release it.
        i32 home = oldGridIndex;
        // A wide stack that turned around stands one hex off.
        if (Era::plugins() && current_army->Is(creatureDoubleWide)
            && current_army->facing != initial_combat_facing(current_army->group))
            home += current_army->group == COMBAT_ATTACKER ? 1 : -1;
        current_army->move_to(home, false);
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

void combatManager::process_first_aid(army* current_army)
{
    if (!ValidHex(giNextActionGridIndex))
        return;

    hexcell* targetCell = &cell[giNextActionGridIndex];
    army* targetArmy = targetCell->get_army();
    current_army->sMonInfo.attributes |= creatureDone;
    // A rule can heal in its own way and tells about it itself.
    if (Era::performing(*this, targetArmy))
        return;
    hero* healer = current_army->get_controller();
    i32 low = 1;
    i32 high = healer ? static_cast<i32>(healer->GetFirstAidFactor() * 25.0f) : 25;
    Era::tentHealing(healer, current_army->numTroops, low, high);
    const i32 healed = min(SRandom(low, high), targetArmy->residualDamage);
    targetArmy->residualDamage -= healed;

    if (!IsQuickCombat()) {
        SAMPLE2 sample = LoadPlaySample(
            "Regener.wav");
        std::string result = format_string(
            (*GameText)[GENERAL_TEXT_FIRST_AID_HEAL_FORMAT], current_army->GetName(),
            targetArmy->GetName(), healed);
        mainWindow->combat_message(result.c_str(), true, false);
        SpellEffect(eSpellEffectRegenerate, targetArmy,
                    DEFAULT_FRAME_DELAY, false);
        WaitEndSample(sample);
    }
}

i32 combatManager::ProcessNextAction(message& msg, bool automaticTurn)
{
    // In a network battle the HD edition asks before the local player's
    // hero casts Death Ripple or Armageddon, which strike every stack.
    if (HDHoverExtensions() && gbRemoteOn && giNextAction == COMBAT_ACTION_CAST_SPELL
        && (giNextActionExtra == eSpellDeathRipple || giNextActionExtra == eSpellFirestorm)
        && gbThisNetHasControl && !gbGoSolo && !autoCombatOn && !IsQuickCombat()
        && iPlayer[currControl] >= 0 && gpGame->IsLocalHuman(iPlayer[currControl])) {
        sprintf(gText, HDText("SpellConfirm",
                              "%s damages all creatures!\nAre you sure you want to cast the spell?"),
                akSpellTraits[giNextActionExtra].m_name);
        NormalDialog(gText, NORMAL_DIALOG_YESNO);
        if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT) {
            giNextAction = COMBAT_ACTION_NONE;
            ResetMouse();
            return MESSAGE_DISPATCH_CONSUME;
        }
    }
    // A shown second movement range ends with the action.
    m_hoverRangeStack = NULL;

    if (!IsQuickCombat()) {
        mainWindow->ClearCombatMessages();
        mainWindow->m_heroSubWindows[COMBAT_ATTACKER]->UnShow();
        mainWindow->m_heroSubWindows[COMBAT_DEFENDER]->UnShow();
        mainWindow->m_creatureSubWindows[TCombatWindow::VERBOSE_LEFT]->UnShow();
        mainWindow->m_creatureSubWindows[TCombatWindow::VERBOSE_RIGHT]->UnShow();
        mainWindow->m_creatureSubWindows[TCombatWindow::COMPACT_LEFT]->UnShow();
        mainWindow->m_creatureSubWindows[TCombatWindow::COMPACT_RIGHT]->UnShow();
    }

    i32 result = 1;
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
        i32 seed = GameTime::Get();
        SRand(seed);
        CCombatMainMsg msg(giNextAction, giNextActionExtra, giNextActionGridIndex, giNextActionGridIndex2,
                                 seed);
        logFile.Log(
            "Sending action [%d]--> [%d,%d,%d]",
            giNextAction, giNextActionExtra, giNextActionGridIndex, giNextActionGridIndex2);
        if (!TransmitRemoteData(&msg,
                                iCombatControlNetPos[opposite_combat_side(currControl)],
                                false, true))
            ShutDown(NULL);
    }

    army* currentArmy = get_current_army();
    i32 iReturn = 0;

    if (CheckWin(&msg)) {
        gbProcessingCombatAction = 0;
        ResetMouse();
        return 1;
    }

    // Keep the chosen identities only for this order. A script may move
    // either stack or uncover a different corpse on the same hex.
    const bool sacrifice = Era::plugins() && giNextAction == COMBAT_ACTION_CAST_SPELL &&
                           giNextActionExtra == eSpellSacrifice;
    SacrificeTargets chosen;
    if (sacrifice)
        chosen = sacrifice_targets(giNextActionGridIndex, giNextActionGridIndex2, eCasterHero);
    Era::beforeAction(*this);
    switch (giNextAction) {
    case COMBAT_ACTION_STACK_ABILITY:
        ResetCyclingCreatures();
        if (ValidHex(giNextActionGridIndex) && Era::performing(*this,
                cell[giNextActionGridIndex].get_army())) {
            currentArmy->sMonInfo.attributes |= creatureDone;
            any_action_taken = true;
            iReturn = 1;
        }
        ResetCycleTimers();
        break;

    case COMBAT_ACTION_CAST_SPELL:
        if (sacrifice && giNextActionExtra == eSpellSacrifice &&
            !chosen.unchanged(sacrifice_targets(giNextActionGridIndex, giNextActionGridIndex2, eCasterHero)))
            break;
        any_action_taken = true;
        ResetCyclingCreatures();
        CastSpell(static_cast<SpellID>(giNextActionExtra),
                  giNextActionGridIndex, eCasterHero, giNextActionGridIndex2, eMasteryNone, 3);
        // Retail bug: a Blind that Magic Mirror sends back to the active
        // stack does not end its turn. The blinded stack still acts.
        if (currentArmy->numTroops <= 0)
            iReturn = 1;
        if (!IsQuickCombat() && Era::plugins())
            Era::offerAttacks(*this, true);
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

    case COMBAT_ACTION_ARMY_MELEE_ATTACK: {
        any_action_taken = true;
        if (process_move_then_attack(msg))
            return 2;
        iReturn = 1;
        break;
    }

    case COMBAT_ACTION_RETREAT:
        if (shacklesHold()) {
            sprintf(gText, (*GameText)[GENERAL_TEXT_SHACKLES_PREVENT_RETREAT_FORMAT],
                    Heroes[currControl]->get_name());
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT);
            break;
        }
        any_action_taken = true;
        SideRetreated[currControl] = 1;
        ResetCycleTimers();
        break;

    case COMBAT_ACTION_SURRENDER:
        if (shacklesHold()) {
            if (!Heroes[currControl])
                break;
            sprintf(gText, (*GameText)[GENERAL_TEXT_SHACKLES_PREVENT_SURRENDER_FORMAT],
                    Heroes[currControl]->get_name());
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT);
            break;
        }
        if (!canSurrender())
            break;
        any_action_taken = true;
        SideSurrendered[currControl] = 1;
        gpGame->player[iPlayer[currControl]].resources[GOLD] -= giNextActionExtra;
        gpGame->player[iPlayer[opposite_combat_side(currControl)]].resources[GOLD] += giNextActionExtra;
        ResetCycleTimers();
        break;

    case COMBAT_ACTION_ARMY_DEFENSE:
        // Retail bug: a stack that defended last round, died before its
        // turn and is raised while others wait is still marked as
        // defending. Defend then does nothing and does not end the turn, so
        // the computer orders it forever.
#if HOMM3_FIX_BUGS
        if (currentArmy->Is(creatureDefending) && !currentArmy->Is(creatureDone)) {
            currentArmy->sMonInfo.defenseSkill -= currentArmy->DefendBonus;
            currentArmy->sMonInfo.attributes &= ~creatureDefending;
        }
#endif
        if (!currentArmy->Is(creatureDone | creatureDefending)) {
            currentArmy->sMonInfo.attributes |= creatureDone;
            if (InPlacementPhase || currentArmy->Is(creatureSiegeWeapon))
                currentArmy->DefendBonus = 0;
            else {
                std::string message;
                currentArmy->sMonInfo.attributes |= creatureDefending;
                currentArmy->DefendBonus = max(
                    currentArmy->sMonInfo.defenseSkill * 20 / 100, 1);
                currentArmy->DefendBonus = Era::stackNumber(*currentArmy, Era::NumberParry, currentArmy->DefendBonus);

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
    Era::actionEnds(*this);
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
    if (mainWindow && !IsQuickCombat()) {
        mainWindow->UpdateBattleQueue();
        mainWindow->ShowHeroPanels();
    }
    ResetMouse();
    return result;
}

void combatManager::ResetCyclingCreatures()
{
    i32 side;
    i32 cyclingCreatures = 0;
    for (side = 0; side < NUM_SIDES; side++) {
        for (i32 slot = 0; slot < numArmies[side]; slot++) {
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
        for (i32 slot = 0; slot < numArmies[side]; slot++) {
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
void combatManager::ResetCycleTimers()
{
    i32 side;
    i32 slot;
    army* stack;
    u32 now = GameTime::Get();
    cmbtHeroLastFidgetTime[COMBAT_ATTACKER] = now;
    cmbtHeroLastFidgetTime[COMBAT_DEFENDER] = now;

    for (side = 0; side < NUM_SIDES; side++)
        for (slot = 0; slot < numArmies[side]; slot++) {
            stack = &Armies[side][slot];
            if (stack->sMonFrameInfo.iFidgetFrequency > 51)
                stack->iLastFidgetTime =
                    now + 2 * DisplayRandom(50, stack->sMonFrameInfo.iFidgetFrequency)
                        - stack->sMonFrameInfo.iFidgetFrequency;
        }
}

void combatManager::SetCombatViewArmy(i32 iNewCombatViewArmy)
{
    gConfig.iCombatViewArmy = iNewCombatViewArmy;
    DrawFrame();
    WritePrefs();
}

void combatManager::SetCombatGrid(i32 bCombatShowEntireGrid,
                                  i32 bCombatShowMouseHex,
                                  i32 iCombatGridLevel,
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

bool combatManager::openArmySlot(const army& old)
{
    return old.armyType == eCreatureNone ||
           (!old.numTroops && old.Is(creatureDead) && old.Is(creatureSummoned));
}

#if HOMM3_FIX_BUGS
bool combatManager::has_army_slot(i32 side) const
{
    for (i32 slot = 0; slot < MAX_COMBAT_ARMIES; ++slot)
        if (openArmySlot(Armies[side][slot]))
            return true;
    return false;
}
#endif

army* combatManager::AddArmy(ECombatSide iSide, TCreatureType iMonType, i32 iMonQty,
                             i32 iGridIndex, i32 iSetAttributes,
                             i32 bFizzleItIn)
{
    for (i32 slot = 0; slot < MAX_COMBAT_ARMIES; ++slot)
        if (openArmySlot(Armies[iSide][slot]))
            return placeArmyAt(iSide, slot, iMonType, iMonQty, iGridIndex, iSetAttributes, bFizzleItIn);
    return NULL;
}

// Fade the summoned stack into its updated bounding rectangle.
//
// Its right and bottom edges are inclusive.
army* combatManager::placeArmyAt(ECombatSide iSide, i32 iSlot, TCreatureType iMonType,
                                  i32 iMonQty, i32 iGridIndex, i32 iSetAttributes, i32 bFizzleItIn,
                                  i32 retainedGeneration)
{
    if (u32(iSide) >= NUM_SIDES || u32(iSlot) >= MAX_COMBAT_ARMIES ||
        !ValidHex(iGridIndex) || cell[iGridIndex].HasArmy() || !openArmySlot(Armies[iSide][iSlot]))
        return NULL;
    const bool replaced = Armies[iSide][iSlot].armyType != eCreatureNone;
    army* newArmy = &Armies[iSide][iSlot];
    if (retainedGeneration && retainedGeneration != Era::stackGeneration(*newArmy))
        return NULL;
    newArmy->Init(iMonType, iMonQty, Heroes[iSide], iSide, iSlot, iGridIndex,
                  Era::NoSlot, NULL, retainedGeneration != 0);
    newArmy->LoadResources();
    newArmy->sMonInfo.attributes |= iSetAttributes;
    if (!replaced)
        numArmies[iSide]++;
    if (!retainedGeneration)
        Era::stackEntered(*newArmy);

    if (!bFizzleItIn || IsQuickCombat())
        return newArmy;

    ResetLimitCreature();
    MarkCreatureEffect(iSide, iSlot);
    ComputeMaxExtent();
    gpWindowManager->SaveFizzleSourceX(OnBattleScreen(Extent));
    DrawFrame(false);
    const i32 summonFadeTime = 75;
    i32 duration = summonFadeTime;
    const float speed = CombatSpeedMod[gConfig.iCombatSpeed];
    if (Era::plugins() && speed < 1.0f)
        duration = static_cast<i32>(duration * 1.5f * speed);
    gpWindowManager->FizzleForwardX(OnBattleScreen(Extent), duration);
    return newArmy;
}

std::string combatManager::get_tower_string(TWallSection wall, i32 archers,
                                          i32 skill) const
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

void combatManager::ViewCastleBallista(i32 bIsQuickInfo)
{
    if (fortificationLevel < eFortificationCitadel)
        return;

    i32 iNumArchers;
    i32 iSkill;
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

bool combatManager::HandleCombatPlayerDrop(u32 dpid, message& msg)
{
    i32 gamePos = gpGame->GetGamePosFromDPID(dpid);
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
