#ifndef HOMM3_ERA_GEAR_H
#define HOMM3_ERA_GEAR_H
#include "fixed_ints.h"
#include "era_input.h"

class hero;
class town;
class combatManager;
class army;
class NewmapCell;
struct TCreatureTypeTraits;
namespace Era {
bool relicAvailable(int id);
void configureGear(bool loading);
void resetGear();
int gearLesson(int item);
bool temporaryEquipment();
int gearBonus(int item,int skill);
bool gearLessons();
// Battle-only equipment must not teach skills. Loot is a lasting transfer.
class BattleGear {
public:
    enum Phase { Temporary, Loot };
    explicit BattleGear(Phase phase=Temporary);
    ~BattleGear();

private:
    bool m_previous;
};
void enableGear(int id);
void offerGateKey(hero* who, town* city);
void gateDay();
bool gateLocked(const NewmapCell& cell);
}
#endif
