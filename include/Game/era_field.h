#ifndef HOMM3_ERA_FIELD_H
#define HOMM3_ERA_FIELD_H
class army;
class hero;
class armyGroup;
class combatManager;
namespace Era {
void skillFactors(bool load);
float tunedFactor(int skill, int rank, float original);
int pathSpeed(int mastery, int slowest);
float resistanceSet(const hero* who);
bool counterSpell(hero* enemy);
void battleSkills(combatManager& b);
void openingVolley(combatManager& b);
int volleyDamage(const army* source,int damage);
bool scoutStep(hero* h);
class FieldSkills {
    hero* owners[2];
    armyGroup* groups[2];
    int units[2][7],quantity[2][7],mana[2];
    void aid(int side);
public:
    FieldSkills();
    void begin(hero* left,hero* right,armyGroup* attack,armyGroup* defense);
    void finish(int winner);
};
}
#endif
