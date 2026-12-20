#ifndef HOMM3_ERA_NIGHT_H
#define HOMM3_ERA_NIGHT_H

class hero;
class army;
class combatManager;
struct type_point;

namespace Era {
struct NightSite;
struct Company;
void readCompany(Company& row, hero* owner, int slot);
void seedNights();
bool plantNight(const type_point& point, const NightSite& site);
bool searchNight(hero* who, bool interactive);
void dawn(int owner);
void joinBattle(combatManager& battle);
void finishRescue();
void resetAssassins();
void ambush(army* active);
bool assassinOrders(hero* who);
void captureAssassins(hero* winner, hero* loser, bool interactive);
}
#endif
