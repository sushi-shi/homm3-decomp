#ifndef ERA_DIFFICULTY_H
#define ERA_DIFFICULTY_H
class hero;
class NewmapCell;
struct type_point;
class armyGroup;
namespace Era {
struct Challenge;
void challenge(Challenge& options);
bool difficultyMenu();
void challengeDay();
void bankGrowth(armyGroup& group);
int crowd(const NewmapCell* cell,const type_point& point);
void crowdLeft(NewmapCell* cell,const type_point& point,int count);
void rivalTurn(int owner);
void rivalLevel(hero* who);
void rivalRecovery(hero* who,const armyGroup& before);
void rivalEquipment(hero* who,const int* priority);
int battleExperience(const hero* who,int experience);
}
#endif
