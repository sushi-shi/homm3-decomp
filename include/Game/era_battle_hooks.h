#ifndef HOMM3_ERA_BATTLE_HOOKS_H
#define HOMM3_ERA_BATTLE_HOOKS_H

#include <string>
#include <vector>

class army;
class armyGroup;
class combatManager;
class hero;
struct type_artifact;
struct type_point;

namespace Era {
// The general hook points of a battle, see era/DESIGN.md. They say what
// happens and to which stacks. None of them knows a mechanic.
//
//   fieldChosen | battleSetup | fieldLaid | placement | battleStart | roundStart | stackTurn ...
//                                                          ^------------- next round
//   ordering | attacking  damaging  attacked | ordered | ... | battleEnds
//              ^---- each blow or shot ----^

// Rules reach the battle and its stacks from battleSetup to battleEnds.
bool battleOpen();
// The battle is decided and battleEnds asks the rules.
bool battleSettles();
// The number of a stack in the rules, -1 for one that is not in the battle.
int stackHandle(const army* stack);

// Who meets in a battle, noted before anything is spent on it.
struct BattleSides {
    int hero[2], player[2], mana[2];
    bool human, bank;
    BattleSides(const ::hero* left, const ::hero* right, int defender);
    ~BattleSides();
    // One of the heroes who fight now, also around a battle within a battle.
    static bool fights(int hero);
private:
    const BattleSides* m_outer;
    BattleSides(const BattleSides&);
    void operator=(const BattleSides&);
};
// A hero goes into a battle and has come out of it. `before` is the army at
// the beginning, NULL if the troops were not the hero's own.
void heroFights(const BattleSides& battle, const hero& who, int side);
void heroFought(const BattleSides& battle, const hero& who, int side, bool won, const armyGroup* before);
// The side whose fallen the victor's Necromancy raises.
int raisedSide(const hero& who, int side);
// The loot is taken. What the rules add to it is shown with the rest.
void looting(const hero& winner, const hero& loser, std::vector<type_artifact>& trophies);

// Both armies stand on the field, before anybody is moved.
void battleSetup(combatManager& battle);
// The place of the battle is known. Rules may change its magical ground and
// name another picture for it.
void fieldChosen(combatManager& battle, const type_point& at);
const char* fieldPicture(const char* standard);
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
// The orders of the rules for a stack of the player. One that is given while
// the turn begins waits until the player has the control.
//
//   stackTurn ---- giveOrder ----> waits ----> takeOrder
//   a click, a key: giveOrder ---------------> the engine's next order
bool expectsOrder(combatManager& battle, const army& stack);
bool giveOrder(combatManager& battle, const army& stack, int order);
void takeOrder(combatManager& battle);
// It acts now. `again` if it has already acted or waited in this round.
void stackTurn(combatManager& battle, const army& stack, bool again);
// The order that is about to be carried out. False if a rule took it back.
bool ordering(combatManager& battle);
// Nothing takes the order back any more. A rule may turn a shot to another
// stack or put another spell in place of the hero's.
void aiming(combatManager& battle);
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
enum StackNumbers { NumberReplies, NumberDefense, NumberRange, NumberRounds };
int stackNumber(const army& stack, StackNumbers number, int value, const army* other = 0, bool ranged = false,
                int spell = -1);
// The battle is decided and the last stacks still stand.
void battleEnds(combatManager& battle, int winner, bool retreat, bool surrender);
}

#endif
