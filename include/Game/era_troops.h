#ifndef HOMM3_ERA_TROOPS_H
#define HOMM3_ERA_TROOPS_H

#include "armygrp.h"
#include <vector>

class armyGroup;
class combatManager;
class hero;
class town;

namespace Era {
// The numbers that rules save with the troops of an army go where the troops
// go. The game tells of every move before it changes the armies. How a
// number is shared is declared with its field, see Store::Share.
//
// A place is named like a Troop handle of the rules, see era_world_impl.h.
// The armies of heroes and towns and the guards of garrisons, mines,
// dwellings, banks and events keep numbers. A band on the map and the armies
// that the computer only imagines do not: they have no place, -1.
namespace Troops {

// The troops of a place with what they carry, one number per shared field.
struct Load {
    int unit, count;
    std::vector<int> values;
};

int place(const armyGroup& group, int slot);
bool keeps(int place);
// The hero in whose army the place is, -1 for other armies.
int heroOf(int place);

int get(int place, const char* name);
// False if nobody stands there, the field was never shared, the number is
// above its limit or the saved game is full.
bool set(int place, const char* name, int value);
// Something there belongs to the stack as a whole and would be lost with it.
bool burdened(const armyGroup& group, int slot);

// Changes with every new occupant of a place, 0 without a place. Not saved.
int occupant(int place);
void newOccupants();

Load look(const armyGroup& group, int slot);
int valueOf(const Load& load, const char* name);
// What would become of a stack as it becomes a better kind.
Load trained(const Load& before, int unit);

// The two places of a move.
enum End { From, To, Ends };

// Each of these comes before the game changes the armies. False means that
// the change must not happen.
//
// The stack is gone.
void leave(armyGroup& group, int slot);
// `count` newcomers, or fewer with a negative count.
bool recruit(armyGroup& group, int slot, int type, int count);
// Troops go from one place to another, which then holds `size` of them. As
// they join, one side may be trained into the creature `joined`. With
// `guestsFirst` the first of two numbers is that of the arriving stack.
bool transfer(armyGroup& from, int slot, armyGroup& to, int other, int size, int joined = eCreatureNone,
              bool guestsFirst = false);
// What the two would carry then, without a change.
bool split(const Load& from, const Load& to, int left, int right, int type, bool guestsFirst, Load after[Ends]);
bool swap(armyGroup& from, int slot, armyGroup& to, int other);
bool train(armyGroup& group, int slot, int type);
// Other creatures take the place of the same number of troops. What each of the
// troops had is gone. What belongs to the stack as a whole stays with
// `originalRepairs`.
void transform(armyGroup& group, int slot, int type);

// These change the army themselves.
//
// The same troops in another shape. They keep everything.
void become(armyGroup& group, int slot, int type, int count = 0);
// Other troops, or more or fewer of the same kind.
void put(armyGroup& group, int slot, int type, int count);

// The game has changed the army directly. A kind that nobody announced is
// either a better one or stands for other troops.
void settle(armyGroup& group);
// A place without troops keeps nothing of the last ones.
void clean(armyGroup& group);
// A hero takes a place on the map with new troops. Those of the same place
// inherit everything that all creatures of the former stack had together.
void arrive(hero& who);
// The survivors of a battle are back in their places.
void comeHome(const combatManager& battle);

// A window keeps an army of its own for as long as it is open. That army has
// no place, and its troops would lose what they carry. This holds it for them.
//
//     army of a hero             army of the window
//     [ A 20, x=300 ]  ------->  [ A 20 ]  x=300 is here
class Shelter {
    Shelter* m_parent;
    const armyGroup* m_group;
    Load m_loads[armyGroup::ARMY_GROUP_SLOT_COUNT];
    Shelter(const Shelter&);
    void operator=(const Shelter&);
public:
    // Holds nothing without `on` or if the army has places.
    Shelter(const armyGroup& group, bool on);
    ~Shelter();
    bool covers(const armyGroup& group) const { return m_group == &group; }
    Load& at(int slot) { return m_loads[slot]; }
};

// Joining two armies works on copies and can fail when both have seven kinds
// of creatures. The origin of each stack is carried until it succeeds.
class Merge {
    int m_sources[armyGroup::ARMY_GROUP_SLOT_COUNT];
public:
    Merge();
    void absorb(int slot, int source);
    void combine(int slot, int other);
    bool commit(const armyGroup& target, const armyGroup& after, const armyGroup* source = NULL);
};

// The computer moves and buys troops in many steps. Only the outermost trade
// settles the armies at its end. A trial that is not committed changes nothing.
class Trade {
    enum { First, Second, Groups };
    Trade* m_parent;
    armyGroup* m_groups[Groups];
    Load m_before[Groups * armyGroup::ARMY_GROUP_SLOT_COUNT];
    Trade(const Trade&);
    void operator=(const Trade&);
public:
    Trade(armyGroup& first, armyGroup* second);
    ~Trade();
    static bool covers(const armyGroup& group);
    // The recruits of a camp are greener than those of a dwelling: their
    // share is rounded down.
    void commit(bool camp = false);
};
}
}

#endif
