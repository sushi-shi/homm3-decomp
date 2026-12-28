#ifndef HOMM3_ERA_GEAR_H
#define HOMM3_ERA_GEAR_H

#include "fixed_ints.h"

class hero;
class town;
class combatManager;
struct TCreatureTypeTraits;
namespace Era {
bool relicAvailable(int id);
void dailyRelics(hero* who);
int towerShots(const combatManager& battle);
void configureGear(bool loading);
void resetGear();
void gearChange(hero* who,int item,bool equip);
int gearBonus(int item,int skill);
bool gearToggle(hero* who,int item);
void gearPower(const hero* who,int unit,TCreatureTypeTraits& stats);
int negotiate(const hero* who,i32& strength);
void weeklyEquipment(int player);
void weeklyGear(hero* who,bool human);
void gearAuras(combatManager& battle);
bool offerMedal(town* city);
}
#endif
