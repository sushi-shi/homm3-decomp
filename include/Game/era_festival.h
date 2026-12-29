#ifndef ERA_FESTIVAL_H
#define ERA_FESTIVAL_H
#include "creaturetype.h"
class army;
class combatManager;
namespace Era {
void endFestival();
bool mixFestival(bool known);
void festivalDay(bool loading,bool first);
int spellDiscount(int amount);
}
#endif
