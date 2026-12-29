#ifndef HOMM3_ERA_HOOKS_H
#define HOMM3_ERA_HOOKS_H

class hero;
class NewmapCell;
struct type_point;

namespace Era {
// The general hook points of the rules, see era/DESIGN.md. Each one tells
// the rules what happens and to whom. None of them knows a mechanic.

// The map is read, see MapRead in era/schema.py.
void mapRead();
// Before a step to the next square is taken. False if the hero was lost
// or taken elsewhere, so that the step does not happen.
bool stepping(const hero& who, const type_point& ahead);
// Before the game's own visit. True if a rule took the visit over.
bool visiting(const hero& who, const type_point& at, bool human);
// After the game's own visit, unless the hero was lost in it.
void visited(const hero& who, const type_point& at, bool human);
// The status bar or the right-click text of a map object, for the rules
// to extend. `text` is the game's own, with room for `size` bytes.
void looking(const NewmapCell* cell, const type_point& at, const hero* who, int player, bool popup,
             char* text, unsigned size);
}

#endif
