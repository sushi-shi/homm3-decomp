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
void sail(army& stack);
void counterSpell(combatManager& b);
// The stack for the next turn: the one just chosen, or the one that keeps its turn.
army* resumeTurn(army* next);
void clearResumedTurn();
void battleSkills(combatManager& b);
int fightBand(hero* h,int unit,int count);
// Called when a hero leaves a square, "p" is the next one. True when the hero
// fell in a battle.
bool scoutStep(hero* h, const type_point& p);
bool scoutLand(hero* h);
// Any creature that wanders the map and is weaker than a Blood Dragon.
bool mayStray(int unit);
class FieldSkills {
    MemoryActor m_map;
    hero* owners[2];
    armyGroup* groups[2];
    int units[2][7],quantity[2][7],mana[2];
    void aid(hero* who,int side);
    void seal(int side,bool human);
public:
    FieldSkills();
    ~FieldSkills();
    void begin(hero* left,hero* right,armyGroup* attack,armyGroup* defense,bool human);
    void finish();
    // Once the battle and its victims are dealt with.
    void reward(hero* left,hero* right,int winner,bool human);
};
}
#endif
