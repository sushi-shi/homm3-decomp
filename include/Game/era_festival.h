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
void festivalAction(combatManager& b,army* shooter,bool shot,bool cast,int& hex);
void endFestivalAction();
void festivalSpell(const army& target,int damage);
int sacrificePower(int hitPoints);
}
#endif
