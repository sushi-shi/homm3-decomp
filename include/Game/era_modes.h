#ifndef ERA_MODES_H
#define ERA_MODES_H
class army;
class combatManager;
namespace Era {
int selectedUnit(const combatManager& battle);
bool switchMode(combatManager& battle, int key);
void restoreMode(combatManager& battle);
bool keepBlind(const army& shooter, const army& target);
}
#endif
