#ifndef HOMM3_ERA_MORTALITY_H
#define HOMM3_ERA_MORTALITY_H

class hero;
class combatManager;
namespace Era {
bool revive(hero* who);
void fallen(hero* who, bool escaped);
void restoreHeroes();
void loadHero(int id);
void loadHeroes();
void battleAuras(combatManager& battle);
int rebornLevel(const hero* caster, int spell);
}
#endif
