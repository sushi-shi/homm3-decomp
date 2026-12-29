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
int towerShots(const combatManager& battle);
bool relicMorale(const hero* who,const army& unit);
void configureGear(bool loading);
void resetGear();
void makeMinor(int item);
int gearLesson(int item);
bool temporaryEquipment();
int gearBonus(int item,int skill);
void gearPower(const hero* who,int unit,TCreatureTypeTraits& stats);
int negotiate(const hero* who);
i32 renown(const hero* who,i32 strength);
i32 heroBlast(const combatManager& battle,const hero* caster,i32 damage);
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
class MemoryActor;
struct Listener;
struct Turn;
struct TurnResult;
bool turnPrize(const Listener& listener, const MemoryActor& actor, const Turn& e, const TurnResult& r);
void gearAuras(combatManager& battle);
bool prayedFor(int unit);
bool answersAll(const army* target);
bool extraBlow(const army* actor, const army* target);
void dragonheart(combatManager& battle, hero* who);
int dragonCount();
void offerGateKey(hero* who, town* city);
void gateDay();
bool gateLocked(const NewmapCell& cell);
}
#endif
