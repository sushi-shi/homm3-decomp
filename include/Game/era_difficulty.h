#ifndef ERA_DIFFICULTY_H
#define ERA_DIFFICULTY_H
class hero;
class armyGroup;
namespace Era {
struct Challenge;
void challenge(Challenge& options);
bool difficultyMenu();
void rivalTurn(int owner);
void rivalLevel(hero* who);
void rivalRecovery(hero* who,const armyGroup& before);
void rivalEquipment(hero* who,const int* priority);
int battleExperience(const hero* who,int experience);
}
#endif
