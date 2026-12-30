#ifndef HOMM3_ERA_BATTLE_HOOKS_H
#define HOMM3_ERA_BATTLE_HOOKS_H

#include "era_choices.h"
#include "spell_type.h"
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
//   ordering | attacking  damaging  struck  attacked | ordered | ... | battleEnds
//                         ^- each stack -^
//              ^-------- each blow or shot --------^

// Rules reach the battle and its stacks from battleSetup to battleEnds.
bool battleOpen();
// The battle is decided and battleEnds asks the rules.
bool battleSettles();
// The number of a stack in the rules, -1 for one that is not in the battle.
int stackHandle(const army* stack);
// The same for a copy that the computer weighs its moves on.
int originalStack(const army* stack);

// The side whose fallen the victor's Necromancy raises.
int raisedSide(const hero& who, int side);
// The loot is taken. What the rules add to it is shown with the rest.
void looting(const hero& winner, const hero& loser, std::vector<type_artifact>& trophies);

// Before the first stack is formed. From here on the rules can see the battle.
void battleOpens(combatManager& battle);
// A stack has the numbers of its creature and its hero, `again` after a
// change of shape. armiesFormed tells of all that have taken the field.
void stackFormed(const army& stack, bool again);
void armiesFormed(combatManager& battle);
// Abilities that a rule gives a stack, numbered in the catalog behind the
// attributes of the game's creatures. The computer's copies have them too.
enum StackTrait {
    TraitFearless = 32, TraitFearsome, TraitReborn, TraitFarShot, TraitOverWalls, TraitCloseShot, TraitCharge,
    TraitCheerful, TraitShelter, TraitReturns, TraitRevivable, TraitUnique, TraitEnd
};
inline bool addedTrait(int trait) { return trait >= TraitFearless && trait < TraitEnd; }
bool marked(const army* stack, StackTrait trait);
void markStack(const army& stack, int trait, bool on);
// Damage reaches a stack. False if the rules hold all of it off.
bool landing(army& target, int& damage);
// The health that the first creature gets back as its turn begins.
int regenerated(const army& stack, int amount);

// Both armies stand on the field, before anybody is moved.
void battleSetup(combatManager& battle);
// The place of the battle is known. Rules may change its ground, name another
// picture for it and keep the war machines out.
void fieldChosen(combatManager& battle, const type_point& at);
const char* fieldPicture(const char* standard);
bool fieldWithoutMachines();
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

// The creatures of a stack came from one of the seven places of an army and
// go home to it. War machines, summons, clones and officers do not.
bool permanent(const army& stack);

// One blow or volley.
void attacking(const army& source, const army& target, bool ranged);
// A blow or a shot has cost this stack health. `beside` for one that it was
// not aimed at.
void struck(const army& source, const army& target, int lost, bool ranged, bool beside);
// The keep or a tower of a town shoots, before the shot counts.
void towerShot(const army& target);
// True if a rule keeps the target from answering this blow.
bool attacked(const army& source, const army& target, bool ranged, int killed, int lost, int landedBase);
// The damage of a blow, a shot or a spell against one stack. `base` is the
// amount before resistances. An estimate only asks and changes nothing.
int damaging(const army* source, const army& target, const hero* caster, int spell, int base, int amount,
             bool ranged, bool estimate);
void troopsLost(const army& stack, int count);
// True while only part of a stack shoots: `count` of its creatures, at a
// percentage of their strength.
namespace World {
bool volley(const army& stack, int& count, int& percent);
// What the commands of a stack do to the next trap, shot or spell.
int trapHex();
int fixedShot();
bool bombarded();
int blastDamage(int spell, int usual);
int blastReaches(const army& target, int spell);
// Draws the field if a rule has changed how many creatures a stack has.
void showCounts();
}
void spellCast(combatManager& battle, int spell, int hex, int kind, int rank, int power);
// A spell is about to strike the one enemy that it was aimed at. The stack
// that takes it, which a rule may have changed, and in `reflection` the hex of
// a stack to which that one throws it back.
army* spellReaches(combatManager& battle, army& target, int spell, int caster, int& reflection);
// A number of a stack that the game has just worked out. The names follow
// the choice in era/schema.py.
enum StackNumbers {
    NumberReplies = StackNumberNumberReplies, NumberDefense = StackNumberNumberDefense,
    NumberRange = StackNumberNumberRange, NumberRounds = StackNumberNumberRounds, NumberWorth = StackNumberNumberWorth,
    NumberArmor = StackNumberNumberArmor, NumberHatred = StackNumberNumberHatred,
    NumberStare = StackNumberNumberStare, NumberDoubleBlow = StackNumberNumberDoubleBlow,
    NumberParry = StackNumberNumberParry, NumberResistance = StackNumberNumberResistance,
    NumberKeepsSpells = StackNumberNumberKeepsSpells, NumberSpellDamage = StackNumberNumberSpellDamage,
    NumberMorale = StackNumberNumberMorale, NumberLuck = StackNumberNumberLuck,
    NumberFailure = StackNumberNumberFailure, NumberReflection = StackNumberNumberReflection, NumberAnswer = StackNumberNumberAnswer, NumberBlows = StackNumberNumberBlows
};
int stackNumber(const army& stack, StackNumbers number, int value, const army* other = NULL, bool ranged = false,
                int spell = eSpellNone, bool friendly = false);
// `base` when it is not the value that other rules begin with.
int stackNumber(const army& stack, StackNumbers number, int value, int base, int spell);
// A spell takes hold of a stack or leaves it.
class SpellTaken {
    const army& m_stack;
    const hero* m_caster;
    int m_spell, m_rank;
    SpellTaken(const SpellTaken&);
    void operator=(const SpellTaken&);
public:
    SpellTaken(const army& stack, int spell, int rank, const hero* caster)
        : m_stack(stack), m_caster(caster), m_spell(spell), m_rank(rank) {}
    ~SpellTaken();
};
void spellLeft(const army& stack, int spell);
// The .def file of an effect while a spell with that effect is cast.
const char* spellPicture(int effect, const char* standard);
// A blow that the rules held off since the last call of this function.
bool heldOff();
// Whether a tactics phase came before the first round.
bool arranged();
void setArranged(bool phase);
// Whether a stack strikes back at a blow, or shoots back at a shot, of another.
enum Reply { NoReply, ReplyAfter, ReplyBefore };
Reply answers(const army& stack, const army& attacker, bool ranged);
// The percentage of a spell that fails in the end.
int failure(const army& stack, int spell, int percent, bool friendly);
// What an order brings beyond the blows or shots of the creature itself.
int extraBlows(const army& source, const army& target, bool ranged);
// How often the towers of a siege shoot in their turn.
int towerShots(const combatManager& battle);
// The battle is decided and the last stacks still stand.
void battleEnds(combatManager& battle, int winner, bool retreat, bool surrender);
}

#endif
