// Both DC command routines below retain army::GetName as the source boundary,
// while the original CreatureType.h body supplies its nested GetArmyName
// expansion.  Omitting that header-inline body loses 16 retail CFG blocks.
#include "terrain.h"
#include "va.h"

#include <set>
#include <stdio.h>

#include "command.h"

#include "hero.h"
#include "cmbtmgr.h"
#include "netmsg.h"
#include "remote.h"
#include "winmgr.h"

#include "combatcontrolsubwindow.h"
#include "combatoptionswindow.h"
#include "combatresultswindow.h"
#include "combatwindow.h"
#include "creaturetype.h"
#include "drawing.h"
#include "findpath.h"
#include "game.h"
#include "advmgr.h"
#include "herospec.h"
#include "homm3_quotient.h"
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

// The remaining ECombatAction rungs (cmbtmgr.h), byte-proven by
// ProcessNextAction's twelve-entry switch and spelled as NH3API's
// ECombatAction. They stay command-local integral constants rather than
// enumerators of the header enum: this TU has a measured VC6
// enum-population wall (the full thirteen-member enum moves
// combatManager::GetCommand from 100% to 99.95%).
static const int COMBAT_ACTION_ARMY_MOVE = 2;
static const int COMBAT_ACTION_ARMY_DEFENSE = 3;
static const int COMBAT_ACTION_RETREAT = 4;
static const int COMBAT_ACTION_SURRENDER = 5;
static const int COMBAT_ACTION_ARMY_WAIT = 8;
static const int COMBAT_ACTION_CATAPULT_SHOOT = 9;
static const int COMBAT_ACTION_FIRST_AID_TENT_CURE = 11;

// Dreamcast CodeView names this private nullary member and its two static
// TWallTargetId arrays; Complete adds the fourth tower target. The first scan
// rejects a siege with no live target. Trained Ballistics then aims at the
// keep when the action is automatic; otherwise a basic catapult chooses a
// random weakest wall, while the remaining cases prefer surviving towers.
// Every successful arm writes the catapult order and its target combat hex.
// Manual positive-skill control is rejected first, then the keep is tested
// independently through valid_wall_target(eTargetGate); one index is reused
// across the wall-array scans. DC 179..181 stores the order directly (action,
// grid index, then extra).
VA(0x00473c00, 0x29F)
DC_ADDRESS(0x06af98, 0x194)
MAC_ADDRESS(0x081d04, 0x3f8)  // anchor-callee: Main's only automate callee w/ Random discriminator + order-map
DC_LOC(63, 121)
bool combatManager::automate_catapult()
{
    DATA(0x0063d54c) static const TWallTargetId walls[4] = {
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

    TSkillMastery skill = currentArmy->get_controller()->get_secondary_skill(
        eSecSkillSiegeBallistics);
    if (!is_computer_action() && skill > 0)
        return false;
    if (skill > 0 && valid_wall_target(eTargetGate)) {
        target = eTargetGate;
    } else {
        long count = 0;
        long index;
        for (index = 0; index < 4; index++) {
            if (get_wall_strength(walls[index]) > 0)
                count++;
        }

        if (count > 0 && (skill == 0 || count == static_cast<long>(sizeof(walls) / sizeof(walls[0])))) {
            long weakest = 100;
            long strength;
            count = 0;
            for (index = 0; index < 4; index++) {
                strength = get_wall_strength(walls[index]);
                if (strength > 0 && strength <= weakest) {
                    if (strength < weakest)
                        count = 0;
                    count++;
                    weakest = strength;
                }
            }

            // Dreamcast and Mac call SRandom here; the draw reuses count.
            count = SRandom(1, count);
            for (index = 0; index < 4; index++) {
                strength = get_wall_strength(walls[index]);
                if (strength == weakest) {
                    --count;
                    if (count == 0)
                        break;
                }
            }
            target = walls[index];
        } else {
            DATA(0x00670198) static TWallTargetId towers[4] = {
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
    }

    giNextAction = COMBAT_ACTION_CATAPULT_SHOOT;
    giNextActionGridIndex = wallTargets[target].target_hex;
    giNextActionExtra = -1;
    return true;
}

// Dreamcast defines both in command.obj (its .data holds combatMusicFile
// directly behind automate_catapult's towers, as retail's 0x670198/0x6701a8
// do, and combatMusic is command.obj's .bss). Initial contents recovered from
// the pinned Complete image.
DATA(0x006701a8) const char* combatMusicFile[6] = { "win battle", "losecombat", "defend castle", "retreat battle", "surrender battle", "losecastle" };

DATA(0x00695014) int combatMusic;
// CheckGetAIMove caches the displayed surrender price here. Defined with a
// zero: retail lays it out behind command.obj's walk-ordered .bss
// (docs/vc6/data-layout.md). No surviving symbol supplies a spelling.
DATA(0x00695030) long g_surrenderCost = 0;

// The DC signature and sole local identify the
// current-stack scan. The final two stores follow DC's separate statement
// groups: store the target grid first, then clear giNextActionExtra. The
// Complete-only pointer overload of is_computer_action is used here.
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

    int bestIndex = -1;
    int bestDamage = 0;
    // Retail bug: bestType is never updated, so a Wight or Wraith (which
    // regenerate) is never passed over for a living stack; the tent simply
    // treats the most damaged stack.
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
        if (GameTime::IsPast(glTimers[0])) {
            PollSound();
            glTimers[0] = GameTime::NextFrameTime(
                glTimers[0],
                static_cast<long>(
                    100.0f * combatManager::CombatSpeedMod[gConfig.iCombatSpeed]));
        }

        if (GameTime::IsPast(glTimers[8])
                && !gbProcessingCombatAction) {
            gbProcessingCombatAction = 1;
            CycleCombatScreen();
            gbProcessingCombatAction = 0;
        }
    }
}

// Mac retains this helper and calls it from main, ProcessCombatMsg and
// ResetRound; Dreamcast's older source has the equivalent statements at
// those call sites.
MAC_ADDRESS(0x082384, 0x78)
void combatManager::finishCreaturePlacement()
{
    if (InPlacementPhase) {
        InPlacementPhase = false;
        currArmyGroup = 1;
        currArmyIndex = 0;
        turn_number = 0;
        if (!IsQuickCombat())
            mainWindow->EndPlacementPhase();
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

    if (!InPlacementPhase && giNextAction == 0 && gbThisNetHasControl) {
        automaticTurn = automate_first_aid_tent();

        automaticTurn |= automateTower();
        automaticTurn |= automate_catapult();
    }

    if (CheckWin(&msg))
        return MESSAGE_DISPATCH_FORWARD;

    if (!IsQuickCombat()
            && !automaticTurn) {
        // The retail command header retains the Dreamcast two-argument
        // prototype even though remote.cpp's Complete wrapper ignores the
        // compression out-parameter.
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
                finishCreaturePlacement();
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

// Build twelve legal approach records around the target hex. Keep the
// canonical CanFit, IsMoat, OffsetToFront and swap calls. DC517/539 assign
// each validity flag from one && expression; DC566..569 choose target_group
// with if/else; DC573-578 clears one flag before DC580's final writes (Mac
// 0x82bac..0x82be0 agrees). The turn test is not army::NeedToTurn: DC, Mac and
// retail all inline (m_facing == 0) == (target_index <= 2) with no direction <
// 6 guard, while NeedToTurn's own DC body keeps the guard and >= 3/inequality
// form. DC reuses attack_angle's register and retail its slot for the final
// nearest-direction loop, so that loop indexes by attack_angle (91.37 -> 100).
// SoD 3.1 /Od 0x4cd1a0 declares every local at the top (frame -8..-0x40),
// runs all three loops on attack_angle and keeps the vertical cursor apart
// from target_group.
// Dead in retail (never read; SoD 3.1 /Od 0x4cd1a0, unconfirmed in
// Complete): the old target's address.
// Dead in retail (redundant; SoD 3.1 /Od 0x4cd3cb, unconfirmed in
// Complete): second_is_valid cleared before it is computed.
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
    current_army->groupToAttack = -1;
    current_army->indexToAttack = -1;

    gpSearchArray->SeedCombatPosition(current_army, currControl,
                                     current_army->GetSpeed(), false, -1);

    for (attack_angle = COMBAT_ATTACK_ANGLE_0;
         attack_angle < COMBAT_ATTACK_ANGLE_COUNT; attack_angle++) {
        attack_cursor[attack_angle] = SELECT_NULL;
        attack_hex[attack_angle] = -1;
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
            attack_hex[attack_angle] = first_hex;
            attack_cursor[attack_angle] = static_cast<type_combat_cursor>(
                target_group + const_attack_northeast);
        }

        if (!current_army->Is(creatureDoubleWide))
            continue;

        second_is_valid = false;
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

        attack_cursor[attack_angle] = static_cast<type_combat_cursor>(
            target_group + const_attack_northeast);
        if (target_index == COMBAT_DIRECTION_EAST
                || target_index == COMBAT_DIRECTION_WEST) {
            if (second_is_valid)
                attack_hex[attack_angle] = second_hex;
            continue;
        }

        if ((current_army->facing == 0) == (target_index <= 2)) {
            std::swap(first_hex, second_hex);
            std::swap(first_is_valid, second_is_valid);
        }

        if (target_index >= 2 && target_index <= 3)
            vertical_cursor = const_attack_up;
        else
            vertical_cursor = const_attack_down;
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
            attack_hex[attack_angle] = first_hex;
        } else {
            attack_hex[attack_angle] = second_hex;
            attack_cursor[attack_angle] = static_cast<type_combat_cursor>(vertical_cursor);
        }
    }

    for (attack_angle = COMBAT_ATTACK_ANGLE_0;
         attack_angle < COMBAT_ATTACK_ANGLE_COUNT; attack_angle++) {
        if (attack_cursor[attack_angle])
            continue;

        closest = COMBAT_ATTACK_ANGLE_COUNT;
        for (j = 0; j < COMBAT_ATTACK_ANGLE_COUNT; j++) {
            if (attack_angle != j) {
                distance = abs(attack_angle - j);
                if (distance > 6)
                    distance = 6 - distance;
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

// The Dreamcast cursor controls between SetCombatDirections and ResetRound
// include HighlightHex, ValidAttackHex and GetHexXY. SoD and Mac omit
// those definitions. Complete selects a direction from the mouse position.
//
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
// Without `quotient` (below) Windows was 98.5874%: x87 ratio temporary scheduling.
// Initializing the vertical default before the guard scores 96.07%.
// Separate numerator assignment followed by /= is also byte-flat in
// Windows; the paired Mac compilation still has unresolved references.
// Mac preserves (GridX - 1)*44 + 58 and the split 86/26 vertical
// border terms: these equal the Windows 14/112 offsets. This shared
// decomposition is Windows-flat. yDifference preceding direction, named
// float ratio components, and separate x-border subtraction recover every
// Mac byte (488 bytes); Windows stayed 98.5874% at its x87 scheduling wall.
// Six const/order/implicit/one-component ratio controls are Windows-flat.
// Computing both components before the zero guard drops Windows to 86.91%
// and Mac to 87.70%; the native conversion lifetime stays inside that arm.
// Double or mixed-precision ratio components lower VC6 to 95.31..95.65%;
// keep the float components that already reproduce the exact Mac body.
// A block-local float initialized with the equivalent conditional ratio
// is Windows byte-flat at 98.5874%; the compiled Mac body remains 125 words.
// Direct and compound float division are also Windows-flat: retail loads the
// numerator between the two integer-to-float conversions, while VC6 loads it
// after both. The named components recovered every Mac byte; the offset
// quotient helper with the conversions as its arguments reaches Windows 100%
// (with the named components it stays 98.5874%).
// SoD 3.1 /Od 0x4cd7f0 declares the four locals at the top, calls GridY
// twice (no row local), splits the vertical border into -5 and -21 around
// the second x subtraction and builds the direction with +=.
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
    xDifference = x - (GridX(hex) - 1) * 44;
    xDifference -= 58;
    if (!RowIsOdd(GridY(hex)))
        xDifference -= 22;
    yDifference = y - 86 - GridY(hex) * 42;
    yDifference -= 5;
    xDifference -= 22;
    yDifference -= 21;

    direction = 0;
    if (xDifference < 0) {
        if (yDifference < 0)
            direction += 9;
        else
            direction += 6;
    } else if (yDifference >= 0) {
        direction += 3;
    }

    // Mac retains abs(x) then abs(y), once each, before the zero guard.
    // Its coordinate subtraction is retained as separate grid/border terms.
    // The SoD 3.1 /Od slope (0x4cd8f8) loads both operands before dividing
    // (fild; fild; fdivp), the checked quotient's form.
    xDifference = abs(xDifference);
    yDifference = abs(yDifference);
    if (yDifference == 0)
        slope = 100.0f;
    else {
        slope = checked_quotient(static_cast<float>(xDifference),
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

    lastMoveToIndex = attack_hex[direction];
    if (attack_cursor[direction] == last_attack_cursor)
        return false;

    last_attack_cursor = attack_cursor[direction];
    gpMouseManager->SetPointer(attack_cursor[direction],
                               mouseManager::COMBAT_SET);
    return true;
}

// The DC line table proves this helper boundary
// and its two-comparison body. Mac retains the ordinary helper; Complete
// expands its call into ProcessCombatMsg, where retail tests the adjacent
// 21..22 pair as a signed range (jl/jg) rather than DC's two equalities.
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

// Mac retains this wrapper at all thirteen command/drawing call sites. The
// current-army argument is named.
VA(0x00474ba0, 0x4A)
DC_ADDRESS(0x06bebc, 0x1b4)
MAC_ADDRESS(0x082ebc, 0x64)  // anchor-callee IsQuickCombat + current-army forwarding
OD_ADDRESS(0x4cdab0, 0x3f)
DC_LOC(928, 62)
bool combatManager::is_computer_action()
{
    if (IsQuickCombat())
        return true;
    army* currentArmy = get_current_army();
    return is_computer_action(currentArmy);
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

// The byte at 0x691209 is advmgr.cpp's gbGoSolo. Nothing here
// contradicts that TU's reading: the address is a one-byte
// flag with two independent readers, and both do nothing but test it
// non-zero (`mov al, byte [0x691209]; test al, al`). The sound guard's
// `field_84 || gbGoSolo` and this body's `gbGoSolo && field_132b4`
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
    return iPlayer[side] == -1 || !gpGame->IsHuman(iPlayer[side]);
}

// The retail identity is closed by the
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
// With the native GetCommand member argument and const-message reference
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
// spell arm's ResetMouse tail cross-jumps into the surrender tail at
// `test eax,eax`. The inlined GetPointer range test (jl/jg) is retail's form.
VA(0x00474d80, 0x114D)
DC_ADDRESS(0x06c070, 0xb08)
MAC_ADDRESS(0x0831ac, 0xc64)  // exhaustive command order-map + callers + literal/call graph
DC_LOC(1001, 517)
int combatManager::ProcessCombatMsg(message& msg)
{
    int mouseX = msg.mouseX;
    int mouseY = msg.mouseY;
    // Dreamcast places this sole named local in the function frame before
    // the dispatch switch. Retail's PeekEvent path retains the same
    // whole-function lifetime even though the default construction folds out.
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

            case TCombatWindow::COMBAT_OPTIONS_ID:
                CombatSystemOptions();
                break;

            case TCombatWindow::COMBAT_CAST_SPELL_ID:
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

            case TCombatWindow::COMBAT_RETREAT_ID:
                NormalDialog(
                    (*GameText)[GENERAL_TEXT_COMBAT_RETREAT_PROMPT],
                    NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                if (gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT)
                    giNextAction = COMBAT_ACTION_RETREAT;
                ResetMouse();
                return MESSAGE_DISPATCH_CONSUME;

            case TCombatWindow::COMBAT_SURRENDER_ID:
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

            case TCombatWindow::COMBAT_WAIT_ID:
            case TCombatWindow::COMBAT_PLACEMENT_NEXT_ID:
                giNextAction = COMBAT_ACTION_ARMY_WAIT;
                break;

            case TCombatWindow::COMBAT_END_PLACEMENT_ID:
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

        // DC 0x6c652..0x6c676 and Mac 0x837c8..0x837e4 distinguish
        // an unchanged real cell from the unchanged -1 sentinel. The
        // sentinel still refreshes command state; only information-window
        // updates require a changed cell.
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
                                == MAGIC_TERRAIN_CURSED_GROUND);
                        mainWindow->m_heroSubWindows[1]->Show();
                    }
                } else if (gridIndex == LEFT_GENERAL_GRIDINDEX) {
                    if (Heroes[0] && gConfig.iCombatViewArmy) {
                        mainWindow->m_heroSubWindows[0]->Update(
                            *Heroes[0], Heroes[1],
                            m_magicTerrain
                                == MAGIC_TERRAIN_CURSED_GROUND);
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
            lastCommand = -99;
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
                        && currentArmy->sMonInfo.m_numSpells) {
                    InitiateSpell(currentArmy->getFaerieDragonSpell(), 1);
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

// The DC statement table supplies the
// round/stack/obstacle loop spine; Complete inserts the placement-phase
// handoff in front. The DC statement row requires the TurnOffHighlighter
// call in the placement path.
VA(0x00475ed0, 0x32F)
DC_ADDRESS(0x06d060, 0x268)
MAC_ADDRESS(0x083e10, 0x274)  // unique retail body + order-map
DC_LOC(1746, 74)
void combatManager::ResetRound()
{
    turn_number++;
    if (InPlacementPhase && is_computer_action()
            && (!any_action_taken || turn_number >= 3)) {
        finishCreaturePlacement();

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
            // DC 1788 tests creatureType at +0x34; gridIndex is the distinct
            // field at +0x38.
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
                RemoveObstacle(iter - Obstacles.begin());
                if (obstacle.dispel_effect != eSpellEffectNone)
                    SpellEffect(obstacle.dispel_effect, obstacle.grid_index, 100, false);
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
    // ai_combat.cpp's free function is __fastcall; its one-use declaration
    // stays at block scope (a file-scope declarator changes command.obj's
    // GetCommand).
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

VA(0x004763f0, 0x4D)
DC_ADDRESS(0x06d508, 0x3e)
MAC_ADDRESS(0x084418, 0x98)
OD_ADDRESS(0x4cf6f0, 0x61)
DC_LOC(1923, 3)
bool combatManager::is_outside_placement_boundry(int group, int index)
{
    if (group == 0)
        return GridX(index)
            > BattleTacticsAdvantage * 2 + 1;
    return GridX(index)
        < BattleTacticsAdvantage * 2 + 15;
}

// DC command.cpp:1941 selects the two castle-only targets; 1943/1944 checks
// their fortification level inside that guard, ending in one comparison
// return.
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

// E:\gamedcs\command.cpp:1964
// THE LADDER, in retail's own test order. -1 (no hex) answers 0. A
// network game in which this side is not under interactive control
// (gbThisNetHasControl clear) short-circuits the whole thing and answers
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
DC_LOC(1964, 234)
int combatManager::GetCommand(int newIndex)
{
    if (newIndex == -1)
        return SELECT_NULL;

    if (gbRemoteOn && gbThisNetHasControl == 0) {
        hexcell* tcell = &cell[newIndex];
        if (tcell->HasArmy())
            return SELECT_ARMY_INFO;
        else
            return CBT_ARROW_POINTER;
    }

    if (newIndex == RIGHT_GENERAL_GRIDINDEX) {
        if (Heroes[1]) {
            if (currControl == 1)
                return SELECT_TENT;
            else
                return SELECT_ENEMY_TENT;
        }
        return SELECT_NULL;
    }

    if (newIndex == LEFT_GENERAL_GRIDINDEX) {
        if (Heroes[0]) {
            if (currControl == 0)
                return SELECT_TENT;
            else
                return SELECT_ENEMY_TENT;
        }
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
        if (currentArmy->ValidPath(newIndex, false)) {
            if (currentArmy->armyType == eCreatureBallista)
                return SELECT_SPECIAL_ATTACK;
            else
                return SELECT_ATTACK;
        }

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

// Wall target 7 and the full-castle targets 0/6 call ViewCastleBallista
// separately.
VA(0x004769c0, 0x207)
DC_ADDRESS(0x06d988, 0x1f0)
MAC_ADDRESS(0x084ad8, 0x200)
OD_ADDRESS(0x4cff40, 0x1ee)
DC_LOC(2210, 55)
int combatManager::RightClick(int newIndex)
{
    if (newIndex == RIGHT_GENERAL_GRIDINDEX) {
        if (Heroes[1]) {
            mainWindow->m_heroSubWindows[1]->Update(*Heroes[1], Heroes[0],
                                                    m_magicTerrain == MAGIC_TERRAIN_CURSED_GROUND);
            mainWindow->m_heroSubWindows[1]->Show();
            gpWindowManager->DoQuickView(NULL);
            if (!gConfig.iCombatViewArmy)
                mainWindow->m_heroSubWindows[1]->UnShow();
        }
        return 0;
    }

    if (newIndex == LEFT_GENERAL_GRIDINDEX) {
        if (Heroes[0]) {
            mainWindow->m_heroSubWindows[0]->Update(*Heroes[0], Heroes[1],
                                                    m_magicTerrain == MAGIC_TERRAIN_CURSED_GROUND);
            mainWindow->m_heroSubWindows[0]->Show();
            gpWindowManager->DoQuickView(NULL);
            if (!gConfig.iCombatViewArmy)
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
            || newIndex == wallTargets[eTargetLowerTower].target_hex)) {
        ViewCastleBallista(1);
        return 0;
    }
    return 0;
}

// THE FIVE ORDER CASES all write the same (what, where, how) triple -
// giNextAction the order code, giNextActionGridIndex the target hex and
// giNextActionExtra the companion hex - and only the melee case has a real
// second hex (lastMoveToIndex); the rest park -1 there. The move/fly
// arm's extra step is the wide-stack shift: when the destination cell's
// front_move marks it as a tail hex, the anchor moves one column against
// the stack's facing.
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
                    (*GameText)[GENERAL_TEXT_COMBAT_SPELL_ALREADY_CAST],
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
            // General text 222 is the "<hero> learns <spell>" opener;
            // its enum name describes those two arguments.
            msg = format_string((*GameText)[GENERAL_TEXT_EAGLE_EYE_LEARNS_SPELL_FORMAT], winningHero->name,
                                akSpellTraits[spell].m_name);
        } else {
            if (x == EagleEyeSpellLearned[winning_group].end()
                || rewards.size() == VICTORY_DIALOG_PAGE_SIZE - 1)
                msg += (*GameText)[GENERAL_TEXT_LIST_AND];
            else
                msg += DATA_COMPGEN(0x0066032c, listSeparator, ", ");
            msg += akSpellTraits[spell].m_name;
        }
        rewards.push_back(reward);
        if (rewards.size() == VICTORY_DIALOG_PAGE_SIZE
            || x == EagleEyeSpellLearned[winning_group].end()) {
            msg += DATA_COMPGEN(0x006603ec, saveExtensionDot, ".");
            launch_sample(
                format_string(DATA_COMPGEN(0x00670268, pickupSampleFormat,
                                           "pickup%02d.82M"),
                              SRandom(1, 7))
                    .c_str(),
                -1, 3);
            extended_dialog(msg.c_str(), rewards, -1, -1, dialog_timeout);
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
            || rewards.size() == VICTORY_DIALOG_PAGE_SIZE) {
            launch_sample(
                format_string(DATA_COMPGEN(0x00670268, pickupSampleFormat,
                                           "pickup%02d.82M"),
                              SRandom(1, 7))
                    .c_str(),
                -1, 3);
            extended_dialog((*GameText)[GENERAL_TEXT_COMBAT_CAPTURED_ARTIFACT], rewards, -1, -1,
                            dialog_timeout);
            rewards.clear();
        }
    }
}

// DC command.cpp:2624 assigns min directly to the defender's mana.
// Complete darkens the screen after FreeArmies; the older port's earlier
// text drawing and extra results-dialog fade/surface setup are absent.
VA(0x00477470, 0x58C)
DC_ADDRESS(0x06e1c8, 0x6d0)
MAC_ADDRESS(0x0853cc, 0x6e4)
DC_LOC(2504, 262)
void combatManager::DoVictory(int winningGroup)
{
    int iLastAliveSideIndex = 1 - winningGroup;
    if (iLastAliveSideIndex == LOSING_SIDE_ATTACKER) {
        if (Heroes[0])
            Heroes[0]->remove_artifact(eArtifactHolyGrail);
    } else if (iLastAliveSideIndex == LOSING_SIDE_DEFENDER) {
        if (Heroes[1])
            Heroes[1]->remove_artifact(eArtifactHolyGrail);
    } else if (iLastAliveSideIndex == LOSING_SIDE_BOTH) {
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
    // DC command.cpp:2710 follows ShowPointer with this header helper;
    // Complete shares the pointer restoration before its result branches.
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

// Keep the Dreamcast-proven helper boundary:
// Complete expands this sole caller into ProcessCombatMsg and therefore has
// no standalone retail body. Complete also omits the older port's FullUpdate
// after the modal dialog, as it does in the neighbouring retreat path.
DC_ADDRESS(0x06e990, 0x80)
MAC_ADDRESS(0x085c98, 0xd4)
DC_LOC(2800, 9)
inline int combatManager::DoSurrender()
{
    g_surrenderCost = get_surrender_cost();
    sprintf(gText, (*GameText)[GENERAL_TEXT_COMBAT_SURRENDER_OFFER_FORMAT],
            Heroes[1 - currControl]->name, g_surrenderCost);
    NormalDialog(gText, NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0, -1, 0,
                 -1, 0);
    return gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT;
}

// SoD 3.1 /Od 0x4d1720 form: one guarding if.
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
        DrawFrame(true, false, false, 0, true, false);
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
            DrawFrame(true, true, false, 0, true, false);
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
        MarkCreatureEffect(currentArmy->group, currentArmy->index);
    }

    DrawFrame(true, true, false, 0, true, false);
}

// SoD 3.1 /Od 0x4d1b30 form: one guarding if.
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
        highlighterIndex = -1;
        if (draw_it)
            DrawFrame(true, true, false, 0, true, false);
    }
}

// Complete-only bool is inferred from exclusively 0/1 returns. Mac retains
// this tower-turn helper; its sole caller is main, which inlines it (hence
// the inline definition). It exits early on a false computer-action policy.
MAC_ADDRESS(0x08627c, 0x10c)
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

// the Dreamcast roster's CheckGetAIMove slot.
// get_surrender_cost is inlined here (its standalone copy is retained);
// IsActive and the canonical surrender helper remain source calls.
// FullUpdate after each dialog is DC-only.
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

VA(0x004782d0, 0x5B5)
DC_ADDRESS(0x06f198, 0x45c)
MAC_ADDRESS(0x08674c, 0x5ac)  // exhaustive command order-map + body MAC_ABSTRACTION_FROM(tokens1:839c88458f96,27.4105): HasBuilding preserves the get_building_mask accessor beneath the restored town-gate call; its expanded 64-bit return changes PPC allocation.
DC_LOC(3131, 181)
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
                        && (combatTown->townType != eTownStronghold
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

// Original process_move_then_attack, DC command.cpp:3365: message& msg,
// forwarded to CheckWin.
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
                || current_army->armyType
                       == eCreatureHarpyHag)
            && !current_army->Is(creatureDead)
            && !current_army->IsIncapacitated()) {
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

// Retail +0x61 scales the first-aid factor by the float 25.0 (0x63b76c).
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
    int result = SRandom(
        1, static_cast<int>(
               current_army->get_controller()->GetFirstAidFactor()
               * 25.0f));
    result = min(result, targetArmy->residualDamage);
    targetArmy->residualDamage -= result;
    current_army->sMonInfo.attributes |= creatureDone;

    if (!IsQuickCombat()) {
        SAMPLE2 sample = LoadPlaySample(
            DATA_COMPGEN(0x00660a94, regenerSampleName,
                         "Regener.wav"));
        std::string text = format_string(
            (*GameText)[GENERAL_TEXT_FIRST_AID_HEAL_FORMAT], current_army->GetName(),
            targetArmy->GetName(), result);
        mainWindow->combat_message(text.c_str(), true, false);
        SpellEffect(eSpellEffectRegenerate, targetArmy, 100, false);
        WaitEndSample(sample, -1);
    }
}

// The DC statement table fixes the local roles,
// switch domain and source calls; ResetMouse, ResetCycleTimers and
// CheckChangeSelector are inlined here. GetName -> GetArmyName,
// timer/selector calls and the text-resource getters stay; DC3653's max is
// the by-value int wrapper (?max@@YAHHH@Z). DC3625's extra FullUpdate in
// the surrender-error arm is absent in Complete, and TestRaiseDoor is
// called here.
// SoD 3.1 /Od 0x4d2f10 form: the normal-path result local.
VA(0x00478d80, 0x1054)
DC_ADDRESS(0x06f984, 0x82a)
MAC_ADDRESS(0x0871d0, 0xb3c)  // anchor-callee exhaustive + single-fn gap
DC_LOC(3461, 272)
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

    int result = 1;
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
    cmbtHeroLastFidgetTime[0] =
        cmbtHeroLastFidgetTime[1] = GameTime::Get();
    DrawFrame(true, true, false, 0, true, false);
}

// Dreamcast command.cpp:3800 is the inner `for` at scope depth 1 (the outer
// loop has no block), 3802 its first body statement at depth 3 (braced), and
// 3805 -> 3808 the unbraced fidget test (depth 4 -> 5).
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
    cmbtHeroLastFidgetTime[0] = now;
    cmbtHeroLastFidgetTime[1] = now;

    for (side = 0; side < NUM_SIDES; side++)
        for (slot = 0; slot < numArmies[side]; slot++) {
            stack = &Armies[side][slot];
            if (stack->sMonFrameInfo.iFidgetFrequency > 51)
                stack->iLastFidgetTime =
                    now + 2 * Random(50, stack->sMonFrameInfo.iFidgetFrequency)
                        - stack->sMonFrameInfo.iFidgetFrequency;
        }
}

// Inlined in ProcessCombatMsg's F5 arm: preference write, frame refresh and
// WritePrefs.
DC_ADDRESS(0x070398, 0x28)
MAC_ADDRESS(0x087f14, 0x44)
DC_LOC(3819, 5)
void combatManager::SetCombatViewArmy(int iNewCombatViewArmy)
{
    gConfig.iCombatViewArmy = iNewCombatViewArmy;
    DrawFrame(true, false, false, 0, true, false);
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

// THE FIZZLE TAIL. ComputeMaxExtent refreshes Extent and
// AddArmy hands it to the window manager as (left, top,
// right-left+1, bottom-top+1) - which is what fixes their roles as a
// left/top/right/bottom rectangle. The save/redraw/fizzle triple around
// DrawFrame(0,0,0,0,1,0) is what makes a mid-combat summon appear.
// DC command.cpp:3906/3910 calls WinMgr.h's const-SLimitData-reference
// overloads.
VA(0x0047a100, 0x1CD)
DC_ADDRESS(0x070474, 0x1dc)
MAC_ADDRESS(0x088044, 0x2f0)
DC_LOC(3867, 45)
army* combatManager::AddArmy(int iSide, int iMonType, int iMonQty,
                             int iGridIndex, int iSetAttributes,
                             int bFizzleItIn)
{
    long candidate;
    int iSlot = -1;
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
    if (iSlot == -1 || cell[iGridIndex].HasArmy())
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
    DrawFrame(false, false, false, 0, true, false);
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

    NormalDialog(msg.c_str(),
                 bIsQuickInfo ? NORMAL_DIALOG_POPUP : NORMAL_DIALOG_DEFAULT,
                 -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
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

    if (gamePos != iPlayer[0] && gamePos != iPlayer[1]) {
        HandlePlayerDrop(dpid);
        return false;
    }

    if (gamePos == iPlayer[0]) {
        NormalDialogTimeOut(
            (*GameText)[GENERAL_TEXT_COMBAT_CURRENT_PLAYER_LEFT],
            NORMAL_DIALOG_DEFAULT, 15000, -1, -1, -1, 0, -1, 0, -1, -1, 0);
        msg.id = MESSAGE_EXECUTIVE;
        msg.codeX = EXECUTIVE_COMMAND_TERMINATE_LOOP;
        return true;
    }

    NormalDialogTimeOut(
        (*GameText)[GENERAL_TEXT_COMBAT_OTHER_PLAYER_LEFT],
        NORMAL_DIALOG_DEFAULT, 15000, -1, -1, -1, 0, -1, 0, -1, -1, 0);
    SideRetreated[1] = 1;
    ResetCycleTimers();
    CheckWin(&msg);
    return true;
}
