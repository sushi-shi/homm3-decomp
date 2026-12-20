#ifndef HOMM3_ERA_TRAINING_H
#define HOMM3_ERA_TRAINING_H
class hero;
class armyGroup;
namespace Era {
void trainHero(hero* who, bool notify);
void teachSpell(hero* who, bool weekly, bool notify);
void skillMorning(hero* who, bool rivals);
void skillMorning(int owner);
bool toggleRogues(hero* who, bool right);
int tacticsSpeed(const hero* who);
bool replaceTactics();

class Disarmed {
    armyGroup* group;
    int before[7], after[7];
public:
    Disarmed();
    void apply(const hero* who, armyGroup* target);
    void restore();
};
}
#endif
