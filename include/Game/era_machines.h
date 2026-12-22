#ifndef HOMM3_ERA_MACHINES_H
#define HOMM3_ERA_MACHINES_H

class hero;
class army;
class town;
class combatManager;
struct type_point;

namespace Era {
void resetMachines();
void configureMachines();
bool collectExtraMachine(hero* h, int artifact);
int machineAmount(const hero* h, int index);
bool machineSlot(hero* h, int slot, bool right, hero* other);
bool splitMachine(hero* src, hero* dest, int index, int count);
void shareMachines(hero* left, hero* right, bool human);
bool blacksmith(town* site, hero* h, int creature, bool ai=false);
bool factory(hero* h, const type_point& point, bool human);
void machineDay(int owner);
int cartRefund(hero* h, int step);
int deployMachine(army& a, hero* h, int type, int base, int side, int index, int hex);
bool fieldCatapult(const army* a);
int machineArmor(const army* a, int defense);
bool longShot(const army* a);
int machineDamage(const army* a, int damage);
void machineShot(army* a, army* target);
void machineStart(combatManager& battle);
void machineRound(combatManager& battle);
void collectMachines(combatManager& battle);
int tentLoss(const army* target);
int healTroops(army* target, hero* healer, int count);
}
#endif
