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
#include "era_talents.h"
#include "era_training.h"
#include "era_trainer.h"
#include "era_site_battle.h"
#include "era_repairs.h"
#include "era_actions.h"
#include "era_battle_hooks.h"
#include "era_deploy.h"
#include "era_garrison.h"
#include "era_field.h"
#include "era_field_training.h"
#include "era_instinct.h"
#include "era_machines.h"
#include "era_hits.h"
#include "era_emissary.h"
#include "era_health_bars.h"
#include "era_engineering.h"
#include "era_achievements.h"
#include "era_neutral.h"
#include "era_challenge.h"
#include "era_modes.h"
#include "era_mortality.h"
#include "era_magic.h"
#include "era_arcana.h"
#include "era_commanders.h"
#include "era_festival.h"
#include "era_henchmen.h"
#include "era_mastery.h"
#include "era_officers.h"
#include "era_ranks.h"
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

void snapshotBattle(BattleContext& out, const combatManager& battle)
{
    const BattleTurns& turns = BattleStorage::turns();
    out.attempt = battleAttempt();
    out.action = turns.number;
    out.round = turns.round;
    out.order = battle.giNextAction;
    out.hex = battle.giNextActionGridIndex;
    out.controller = unsigned(battle.currControl) < 2 ? int(battle.currControl) : -1;
    out.placement = battle.InPlacementPhase;
    out.quick = battle.IsQuickCombat();
}

bool snapshotStack(BattleStack& out, const army* stack)
{
    memset(&out, 0, sizeof out);
    out.side = out.slot = out.original = out.unit = out.controller = out.hex = -1;
    if (!stack || stack->armyType == eCreatureNone)
        return false;
    out.generation = stackGeneration(*stack);
    if (unsigned(stack->group) < 2) {
        out.side = stack->group;
        out.controller = stack->get_controlling_side();
    }
    if (unsigned(stack->index) <= combatManager::MAX_COMBAT_ARMIES)
        out.slot = stack->index;
    out.unit = stack->armyType;
    out.life = stack->numTroops > 0 ? 1 : 2;
    if (out.generation && commanderHasRecord(*stack))
        out.origin = 4;
    else if (stack->Is(creatureSiegeWeapon))
        out.origin = 3;
    else if (stack->Is(creatureSummoned))
        out.origin = 2;
    else {
        out.origin = 1;
        if (unsigned(stack->origPos) < 7)
            out.original = stack->origPos;
    }
    out.hex = stack->gridIndex;
    out.count = max(0, stack->numTroops);
    out.initial = max(0, stack->origNumTroops);
    out.attack = stack->sMonInfo.attackSkill;
    out.defense = stack->sMonInfo.defenseSkill;
    out.speed = stack->sMonInfo.speed;
    out.shots = stack->sMonInfo.numShots;
    out.health = stack->sMonInfo.hitPoints;
    out.wound = stack->residualDamage;
    return out.generation != 0;
}

army* resolveStack(const BattleStack& previous)
{
    if (!gpCombatManager || !previous.generation || unsigned(previous.side) >= 2 ||
        unsigned(previous.slot) > combatManager::MAX_COMBAT_ARMIES)
        return NULL;
    army& stack = gpCombatManager->Armies[previous.side][previous.slot];
    return stack.armyType == previous.unit && stackGeneration(stack) == previous.generation ? &stack : NULL;
}

void clearRounds()
{
    BattleTurns& turns = BattleStorage::turns();
    turns.round = turns.turn = -1;
    turns.number = 0;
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
void endTactics(combatManager& battle)
{
    battleStart(battle);
    addSiteTroops(battle, true);
    santaGuards(battle);
    reinforce(battle);
    clearResumedTurn();
    guardsPlaced(battle);
    deployTraining(battle);
    rivalsPlaced(battle);
    raidersHurry(battle);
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
    const bool first = !turns.round;
    Rules::startRound(turns.round + 1);
    roundStart(battle);
    if (first)
        disarmRound(battle);
    battleAction(battle, EnvironmentRound, NULL);
    battleAction(battle, RoundBegins, NULL);
    defendPass(battle,turns.round);
    if (first)
        battleSkills(battle);
    instinctRound(battle);
    machineRound(battle);
    if (first)
        rivalsRound(battle);
    trainingRound(battle,first && turns.turn==1);
    regroup(battle);
    if (first) {
        challengeRound(battle);
        meritNotes();
    }
    nextRound(battle);
    if (first) {
        setupModes(battle);
        // OnBattleRound_Quit, after every other script.
        battleAuras(battle);
    }
    Rules::field(battle, false);
}

static bool strikes(const combatManager& b)
{
    return b.giNextAction==COMBAT_ACTION_ARMY_MELEE_ATTACK || b.giNextAction==COMBAT_ACTION_ARMY_SHOOT_ATTACK;
}

// The engine's order for Emissaries, the scripts, then the spells of CrExpBon (0x75C96C).
void beforeAction(combatManager& b)
{
    emissaryOrder(b);
    actionScripts(b);
    const int hex=b.giNextActionGridIndex;
    if (b.giNextAction==COMBAT_ACTION_CAST_SPELL) {
        b.giNextActionExtra=tacticalChoice(b,b.giNextActionExtra,hex);
        battleAction(b, AimHeroSpell, b.get_current_army(), COMBAT_ACTION_CAST_SPELL,
                     COMBAT_ACTION_CAST_SPELL, hex, b.ValidHex(hex) ? b.cell[hex].get_army() : NULL);
        castBegin(b,b.giNextActionExtra,hex);
    } else if (!b.InPlacementPhase && strikes(b) && combatManager::ValidHex(hex) && b.cell[hex].get_army())
        talentCast(*b.get_current_army(),*b.cell[hex].get_army(),false);
}

// The scripts run in file order. Each sees the earlier scripts' effects.
void actionScripts(combatManager& b)
{
    BattleTurns& turns = BattleStorage::turns();
    turns.number = turns.number == INT_MAX ? 1 : turns.number + 1;
    ActionRecord& action = turns.action;
    army* actor=b.get_current_army();
    int& order=b.giNextAction;
    int& hex=b.giNextActionGridIndex;
    const bool fight=!b.InPlacementPhase;
    ordering(b);
    if (fight && actor && (strikes(b) || order == COMBAT_ACTION_ARMY_MOVE ||
            order == COMBAT_ACTION_ARMY_WAIT || order == COMBAT_ACTION_ARMY_DEFENSE) &&
        b.is_computer_action())
        autoAction(actor);
    // Both controllers choose a particular stack. Never consume a new
    // occupant of the chosen hex if a pre-order effect replaced either one.
    BattleStack recipient;
    const bool ability = order == COMBAT_ACTION_STACK_ABILITY && combatManager::ValidHex(hex) &&
                         snapshotStack(recipient, b.cell[hex].get_army());
    snapshotStack(action.actor, actor);
    action.requested = order;
    action.placement = b.InPlacementPhase;
    action.active = true;
    counterSpell(b);
    if (fight && order == COMBAT_ACTION_CAST_SPELL)
        reflectMagic(b);
    battleAction(b, BeforeOrder, actor, action.requested);
    if (order==COMBAT_ACTION_FIRST_AID_TENT_CURE && combatManager::ValidHex(hex))
        tentCure(b,actor,b.cell[hex].get_army());
    battleAction(b, ResolveOrder, actor, action.requested);
    if (fight)
        castLots(b,strikes(b) ? actor : NULL,hex,order==COMBAT_ACTION_ARMY_SHOOT_ATTACK);
    // At 0x75C96C ERA fires BG0 during Tactics too. The commander (11795)
    // and Ballista (31531) draw even when neither is on the field.
    beginAction(b,actor,order,hex);
    if (fight) {
        officerAuras(b,false);
        masterOrder(b,actor,order,hex,b.giNextActionExtra);
    }
    if (order!=COMBAT_ACTION_CAST_SPELL)
        stackWeek(b);
    battleAction(b, OrderModifiers, actor, action.requested, order, hex,
                 combatManager::ValidHex(hex) ? b.cell[hex].get_army() : NULL);
    if (order!=COMBAT_ACTION_CAST_SPELL)
        stackLesson(b);
    festivalAction(b,actor,order==COMBAT_ACTION_ARMY_SHOOT_ATTACK,order==COMBAT_ACTION_CAST_SPELL,hex);
    if (fight) {
        measureAction(actor,order,hex);
        if (order==COMBAT_ACTION_CATAPULT_SHOOT)
            catapultChance();
        // A stack in fright still walks, but strikes nobody.
        if (strikes(b) && fear(actor)) {
            hex=combatManager::INVALID_HEX_INDEX;
            actor->sMonInfo.attributes|=creatureDone;
            // Option 760, lines 1074-1078. The acting stack shows fear
            // here even though its move still follows.
            if (!b.IsQuickCombat() && b.mainWindow) {
                launch_sample("FEAR.wav");
                b.SpellEffect(eSpellEffectFear,actor,combatManager::DEFAULT_FRAME_DELAY,false);
            }
        }
        if (order!=COMBAT_ACTION_CAST_SPELL)
            reinforce(actor);
    }
    if (order>COMBAT_ACTION_CAST_SPELL)
        restoreMode(b);
    if (order == COMBAT_ACTION_STACK_ABILITY &&
        (!ability || !actor || resolveStack(action.actor) != actor ||
         !combatManager::ValidHex(hex) || !b.cell[hex].get_army() ||
         resolveStack(recipient) != b.cell[hex].get_army())) {
        order = COMBAT_ACTION_NONE;
        hex = combatManager::INVALID_HEX_INDEX;
    }
    action.order = order;
    action.hex = hex;
    snapshotStack(action.target, combatManager::ValidHex(hex) ? b.cell[hex].get_army() : NULL);
}

void actionEnds(combatManager& b)
{
    ActionRecord& action = BattleStorage::turns().action;
    commanderSecondSpell(b);
    instinctEnd();
    if (action.active)
        battleAction(b, ConcludingOrder, resolveStack(action.actor), action.requested,
                     action.order, action.hex, resolveStack(action.target), action.placement);
    // Only machines that deferred their report to the whole volley act here.
    army* gun = resolveStack(action.actor);
    if (action.active && action.order == COMBAT_ACTION_ARMY_SHOOT_ATTACK && gun)
        machineShot(gun, resolveStack(action.target), VolleyDone);
    officerTaught();
    if (action.active)
        ordered(b, action.actor.generation, action.order, action.hex, action.target.generation);
    if (action.active)
        battleAction(b, ActedStack, resolveStack(action.actor), action.requested,
                     action.order, action.hex, resolveStack(action.target), action.placement);
    endAction(b, resolveStack(action.actor));
    endFestivalAction();
    reinforcementEnds();
    trainerAfterCast(b);
}

void afterAction(combatManager& b)
{
    ActionRecord& action = BattleStorage::turns().action;
    if (b.bBattleOver) {
        // DoVictory has dismissed the stacks.
        action.active = false;
        leaveHospital();
        action.morale = false;
        return;
    }
    if (action.active) {
        action.active = false;
        battleAction(b, AfterOrder, resolveStack(action.actor), action.requested,
                     action.order, action.hex, resolveStack(action.target), action.placement);
    }
    henchAction(b);
    closeAction(b);
    officerAuras(b,false);
    castEnd(b);
    action.morale = false;
    woundsSeen();
}

}
