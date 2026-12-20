#ifndef HOMM3_ERA_ACTIONS_H
#define HOMM3_ERA_ACTIONS_H
class army;
class combatManager;
struct type_point;

namespace Era {
int veteranHeal(const army& stack);
bool veteranResists(const army& stack);
void actionSetup(combatManager& battle, const type_point& point);
void advanceScrolls(combatManager& battle, army* actor);
void transform(army* who, army* victim);
void restoreForms(combatManager& battle);
const char* scrollHint(int spell);
}
#endif
