#ifndef HOMM3_ERA_TROOP_VIEW_H
#define HOMM3_ERA_TROOP_VIEW_H

#include <string>
#include <vector>

#include "era_none.h"
#include "era_troops.h"

class army;
class armyGroup;
class heroWindow;

namespace Era {
// What the game's own windows show and ask about troops. The rules know what
// the numbers that they keep with the troops mean, the windows have a place
// for it.

// Whom the window of a creature tells about: a stack in battle, one of an army, or just
// a kind of creature.
struct CreatureSubject {
    const army* fighter;
    armyGroup* group;
    int slot;
    int unit;
    CreatureSubject() : fighter(0), group(0), slot(NoSlot), unit(NotSet) {}
};

// A picture in the larger window of a creature.
struct ViewPicture {
    std::string file;
    int frame;
    std::string text;
    std::string hint;
};
// The pictures that rules have for it. True if they have more to tell, see inspecting.
bool creatureShown(const CreatureSubject& subject, std::vector<ViewPicture>& pictures);
// The person asks for more. True if there is an answer or nothing to add. A popup lasts
// as long as the right button is down.
bool inspecting(const CreatureSubject& subject, bool popup);

// What the window of a stack in battle tells about its abilities, NULL for nothing.
const char* abilities(const army& stack, const char* usual);

// The number of a troop with the marks of the rules in a line above it. `text` holds the
// number and takes the marks too.
void showCount(heroWindow& window, int label, const armyGroup& group, int slot, char* text);
void showCount(heroWindow& window, int label, const CreatureSubject& subject);

// Before the troops of a place are dismissed. False if a rule keeps them.
bool dismissing(const armyGroup& group, int slot);

// The army and the specific occupant that a dialog offered.
class StackSelection {
    const armyGroup* m_group;
    int m_slot, m_place, m_owner, m_generation, m_unit, m_count;
public:
    StackSelection(const armyGroup* group, int slot);
    int place() const { return m_place; }
    int unit() const { return m_unit; }
    // The same troops still stand there and belong to the same player.
    bool current(const armyGroup* group, int slot) const;
};

// The split window lets rules tell what becomes of the troops before the player commits
// the transfer.
class SplitHint {
    StackSelection m_left, m_right;
    Troops::Load m_from, m_to;
public:
    SplitHint(const armyGroup& source, int from, const armyGroup& target, int to);
    void show(heroWindow& window, int label, int left, int right) const;
    bool confirm(armyGroup& source, int from, armyGroup& target, int to, int right) const;
};
// Both parts of the split that `Splitting` tells about, NULL at any other time.
const Troops::Load* splitParts();
}

#endif
