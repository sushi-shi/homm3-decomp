#ifndef ERA_MODES_H
#define ERA_MODES_H
class combatManager;
namespace Era {
int selectedUnit(const combatManager& battle);
// The key 1, 2 or 3 chooses melee, shooting or the spell of the stack.
bool switchMode(combatManager& battle, int digit);
void restoreMode(combatManager& battle);
}
#endif
