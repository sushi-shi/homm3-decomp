#ifndef HOMM3_ERA_NIGHT_H
#define HOMM3_ERA_NIGHT_H

class hero;
class armyGroup;
class combatManager;
struct type_point;

namespace Era {
struct Listener;
struct NightSite;
struct Company;
void readCompany(Company& row, hero* owner, int slot);
bool freeLand(const type_point& point);
bool plantNight(const type_point& point, const NightSite& site);
// Offers a hero what hides on a square. True if there was something, also if
// the hero declined it.
bool meetHidden(hero& who, const type_point& point);
void joinConflict(armyGroup& enemy);
bool openField();
void joinBattle(combatManager& battle);
void finishRescue();
// The assassins of a hero may strike again.
void rouseAssassins(int heroId);
}
#endif
