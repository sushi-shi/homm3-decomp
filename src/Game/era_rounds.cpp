#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "textresource.h"
#include "era.h"
#include "era_rule_battle.h"
#include "era_rounds.h"
#include "era_rematch.h"
#include "era_attack_choice.h"
#include "era_battle.h"
#include "era_training.h"
#include "era_trainer.h"
#include "era_repairs.h"
#include "era_actions.h"
#include "era_battle_hooks.h"
#include "era_field.h"
#include "era_machines.h"
#include "era_emissary.h"
#include "era_health_bars.h"
#include "era_modes.h"
#include "era_specialty.h"
#include "era_magic.h"
#include "era_arcana.h"
#include "era_gifts.h"
#include "era_sites.h"
#include "era_skills.h"
#include "army.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "misc.h"
#include "soundmgr.h"
#include "spelleffect_type.h"
#include "bridge.h"
#include "battle_turns.h"
#include <limits.h>
#include <string.h>

namespace Era {

void clearRounds()
{
    BattleTurns& turns = BattleStorage::turns();
    turns.round = turns.turn = -1;
    memset(&turns.action, 0, sizeof turns.action);
    clearAttackOrders();
    emissaryBattle();
    woundsSeen();
}

int roundNow()
{
    return BattleStorage::turns().round;
}

// _NoMoreTactic (0x75D04A), then the scripts by the number of their file.
void endTactics(combatManager& battle, bool placement)
{
    setArranged(placement);
    clearResumedTurn();
    battleStart(battle);
    Rules::field(battle, true);
}

void firstRound(combatManager& battle, int turn)
{
    BattleTurns& turns = BattleStorage::turns();
    turns.round = 0;
    turns.turn = turn;
    battleRound(battle);
}

// "wog native dialogs.era" (0x1001B900) puts the number behind the game's line.
void roundLine(combatManager& battle, int round)
{
    std::string text = (*GameText)[GENERAL_TEXT_COMBAT_ROUND];
    if (plugins())
        text += format_string(" {(%d)}", round+1);
    battle.mainWindow->combat_message(text.c_str(), true, false);
}

bool countRound(const combatManager& battle)
{
    BattleTurns& turns = BattleStorage::turns();
    if (battle.InPlacementPhase || battle.turn_number == turns.turn)
        return false;
    turns.turn = battle.turn_number;
    ++turns.round;
    return true;
}

// The files with the highest number come first, those without one by name.
void battleRound(combatManager& battle)
{
    BattleTurns& turns = BattleStorage::turns();
    Rules::startRound(turns.round + 1);
    roundStart(battle);
    // The stack that was about to move may be gone.
    if (World::bombarded())
        battle.NextArmy(false);
    Rules::field(battle, false);
}

// The engine's order for Emissaries, the scripts, then the spells of CrExpBon (0x75C96C).
void beforeAction(combatManager& b)
{
    emissaryOrder(b);
    actionScripts(b);
    if (b.giNextAction==COMBAT_ACTION_CAST_SPELL)
        castBegin(b,b.giNextActionExtra);
}

// The stack on a hex by its number, 0 for none.
static int occupant(const combatManager& b, int hex)
{
    const army* stack = combatManager::ValidHex(hex) ? b.cell[hex].get_army() : NULL;
    return stack ? stackGeneration(*stack) : 0;
}

// The scripts run in file order. Each sees the earlier scripts' effects.
void actionScripts(combatManager& b)
{
    ActionRecord& action = BattleStorage::turns().action;
    army* actor=b.get_current_army();
    int& order=b.giNextAction;
    int& hex=b.giNextActionGridIndex;
    const bool fight=!b.InPlacementPhase;
    ordering(b);
    if (fight && actor && (order == COMBAT_ACTION_ARMY_MELEE_ATTACK || order == COMBAT_ACTION_ARMY_SHOOT_ATTACK ||
            order == COMBAT_ACTION_ARMY_MOVE ||
            order == COMBAT_ACTION_ARMY_WAIT || order == COMBAT_ACTION_ARMY_DEFENSE) &&
        b.is_computer_action())
        computerProposal(b);
    // Both controllers choose a particular stack. Never consume a new
    // occupant of the chosen hex if a pre-order effect replaced either one.
    const int recipient = order == COMBAT_ACTION_STACK_ABILITY ? occupant(b, hex) : 0;
    action.actor = actor ? stackGeneration(*actor) : 0;
    action.active = true;
    aiming(b);
    if (order>COMBAT_ACTION_CAST_SPELL)
        restoreMode(b);
    if (order == COMBAT_ACTION_STACK_ABILITY &&
        (!recipient || !actor || stackGeneration(*actor) != action.actor || occupant(b, hex) != recipient)) {
        order = COMBAT_ACTION_NONE;
        hex = combatManager::INVALID_HEX_INDEX;
    }
    action.order = order;
    action.hex = hex;
    action.target = occupant(b, hex);
}

void actionEnds(combatManager& b)
{
    ActionRecord& action = BattleStorage::turns().action;
    if (action.active)
        ordered(b, action.actor, action.order, action.hex, action.target);
    trainerAfterCast(b);
}

void afterAction(combatManager& b)
{
    ActionRecord& action = BattleStorage::turns().action;
    if (b.bBattleOver) {
        // DoVictory has dismissed the stacks.
        action.active = false;
        returnLoans();
        return;
    }
    action.active = false;
    castEnd();
    woundsSeen();
}

}
