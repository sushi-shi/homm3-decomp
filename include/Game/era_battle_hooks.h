#ifndef HOMM3_ERA_BATTLE_HOOKS_H
#define HOMM3_ERA_BATTLE_HOOKS_H

#include <string>

class army;
class combatManager;
class hero;

namespace Era {
// The general hook points of a battle, see era/DESIGN.md. They say what
// happens and to which stacks. None of them knows a mechanic.
//
//   battleSetup | fieldLaid | placement | battleStart | roundStart | stackTurn ...
//                                                          ^------------- next round
//   ordering | attacking  damaging  attacked | ordered | ... | battleEnds
//              ^---- each blow or shot ----^

// Rules reach the battle and its stacks from battleSetup to battleEnds.
bool battleOpen();
// The battle is decided and battleEnds asks the rules.
bool battleSettles();
// The number of a stack in the rules, -1 for one that is not in the battle.
int stackHandle(const army* stack);

// Both armies stand on the field, before anybody is moved.
void battleSetup(combatManager& battle);
// The field is about to get its obstacles. True if the rules laid it.
bool fieldLaid(const combatManager& battle);
bool layingField();
// Whether the rules skipped the tactics phase of this battle.
bool fieldWithoutTactics();
// The tactics phase is over or there is none. Nobody has acted.
void battleStart(combatManager& battle);
void roundStart(combatManager& battle);
// A stack joins a battle that is under way.
void stackEntered(const army& stack);
// A stack's turn has come up, once a round. Fear, bad morale or a spell can
// still take it away.
void stackReady(const army& stack);
// It acts now. `again` if it has already acted or waited in this round.
void stackTurn(combatManager& battle, const army& stack, bool again);
// The order that is about to be carried out. False if a rule took it back.
bool ordering(combatManager& battle);
// The numbers of the stacks, which may have changed or gone meanwhile.
void ordered(combatManager& battle, int actor, int order, int hex, int target);

// Special orders that rules propose for the stack whose turn it is.
bool hasProposals();
// What a click on this stack would do now: the line for the log and the
// cursor. The keys that are held count, as they do in clickProposal.
bool hoverProposal(combatManager& battle, const army* target, std::string& line, int& cursor);
bool clickProposal(combatManager& battle, int hex);
// Whether there is one at all. With `give` it becomes the order.
bool computerProposal(combatManager& battle, bool give = true);
// Carry the chosen order out. False if no rule does it any more.
bool performing(combatManager& battle, const army* target);

// One blow or volley.
void attacking(const army& source, const army& target, bool ranged);
// True if a rule keeps the target from answering this blow.
bool attacked(const army& source, const army& target, bool ranged, int killed, int landedBase);
// The damage of a blow, a shot or a spell against one stack. `base` is the
// amount before resistances. An estimate only asks and changes nothing.
int damaging(const army* source, const army& target, const hero* caster, int spell, int base, int amount,
             bool ranged, bool estimate);
void troopsLost(const army& stack, int count);
// True while only part of a stack shoots: `count` of its creatures, at a
// percentage of their strength.
namespace World {
bool volley(const army& stack, int& count, int& percent);
}
void spellCast(combatManager& battle, int spell, int hex, int kind, int rank, int power);
// A number of a stack that the game has just worked out. The names follow
// the choice in era/schema.py.
enum StackNumbers { NumberReplies, NumberDefense, NumberRange };
int stackNumber(const army& stack, StackNumbers number, int value, const army* other = 0, bool ranged = false);
// The battle is decided and the last stacks still stand.
void battleEnds(combatManager& battle, int winner, bool retreat, bool surrender);
}

#endif
