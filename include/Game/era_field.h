#ifndef HOMM3_ERA_FIELD_H
#define HOMM3_ERA_FIELD_H
#include "era_actor.h"
struct type_point;
class army;
class hero;
class armyGroup;
class combatManager;
namespace Era {
float resistanceSet(const hero* target,const hero* caster,float chance);
// This stack goes on after its hero's order was used up.
void keepTurn(army* stack);
// The stack for the next turn: the one just chosen, or the one that keeps its turn.
army* resumeTurn(army* next);
void clearResumedTurn();
class FieldSkills {
    hero* owners[2];
    armyGroup* groups[2];
    int units[2][7],quantity[2][7];
public:
    FieldSkills();
    void begin(hero* left,hero* right,armyGroup* attack,armyGroup* defense);
    // Once the battle and its victims are dealt with.
    void reward(hero* left,hero* right,int winner,bool human);
};
}
#endif
