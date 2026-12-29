#ifndef HOMM3_ERA_ROUNDS_H
#define HOMM3_ERA_ROUNDS_H

class army;
class combatManager;
class widget;
struct message;

namespace Era {

struct BattleContext;
struct BattleStack;
void snapshotBattle(BattleContext& out, const combatManager& battle);
// A prediction copy still supplies its stats but returns false and has
// no generation. A corpse keeps its slot until another stack reuses it.
bool snapshotStack(BattleStack& out, const army* stack);
// Reacquire the same creature and spawn. The caller checks any required
// owner, life, count, position and stat values before applying a change.
army* resolveStack(const BattleStack& previous);

// The rounds of a battle as the scripts count them: 0 is the first one, with
// and without a tactics phase. The game's turn_number is 1 in that round after
// a tactics phase and 0 without one.
//
//   no tactics   endTactics | first stack up | fieldVisible | 0 | 1 | 2 ...
//   tactics      first stack up | fieldVisible | placement | endTactics | 0 | 1 ...
//                                                                         ^ ResetRound

// The setup of a battle. Until round 0 the number is negative.
void clearRounds();
int roundNow();
// OnAfterTacticsPhase. Without such a phase it comes before the first stack is chosen.
void endTactics(combatManager& battle);
// Round 0. "turn" is the game's number for it.
void firstRound(combatManager& battle, int turn);
// The line of a new round in the log. The first round has one too if there is no placement.
void roundLine(combatManager& battle, int round);
// Opens the window with the whole log if the message asks for it.
void battleLog(combatManager& battle, const message& msg);
// Shows all spells on the stack with their rounds. False if there are none.
bool activeSpells(const army& stack, const widget* beside = 0);
// ResetRound: true if a round starts that the scripts have not seen yet.
bool countRound(const combatManager& battle);
// The original scripts' OnBattleRound. Later rounds come once the first stack
// is ready for its new turn and before any other: what a script casts here on
// a later stack loses a round at once.
void battleRound(combatManager& battle);

// The three moments of an action:
//
//   beforeAction | strike, shot, spell ... | actionEnds | next stack, new round | afterAction
//   BG0                                      0x479508                             BG1 (0x75D306)
//
// OnBeforeBattleAction. The scripts can still change the action.
void beforeAction(combatManager& battle);
void actionScripts(combatManager& battle);
// OnBattleActionEnd. An action that ends the battle by a walk, a blow or a shot does not get here.
void actionEnds(combatManager& battle);
// OnAfterBattleAction. It speaks of the side that is on turn by then, and comes behind the last action as well.
void afterAction(combatManager& battle);

}

#endif
