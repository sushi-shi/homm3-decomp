#ifndef HOMM3_ERA_MORTALITY_H
#define HOMM3_ERA_MORTALITY_H

class hero;
class combatManager;
namespace Era {
bool revive(hero* who);
void fallen(hero* who);
void restoreHeroes();
void loadHero(int id);
void loadHeroes();
void returnHero(int id);
void battleAuras(combatManager& battle);
int specialtyPicture(int id);
}
#endif
