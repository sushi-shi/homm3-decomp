#ifndef HOMM3_ERA_FIELD_H
#define HOMM3_ERA_FIELD_H
struct type_point;
class army;
class hero;
class combatManager;
namespace Era {
float resistanceSet(const hero* target,const hero* caster,float chance);
// This stack goes on after its hero's order was used up.
void keepTurn(army* stack);
// The stack for the next turn: the one just chosen, or the one that keeps its turn.
army* resumeTurn(army* next);
void clearResumedTurn();
void forgetPlacement(hero* left,hero* right);
}
#endif
