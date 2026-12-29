#ifndef HOMM3_ERA_MACHINES_H
#define HOMM3_ERA_MACHINES_H

class hero;
class army;
class town;
class NewmapCell;
class combatManager;
class heroWindow;
class textWidget;
struct message;
struct type_point;

namespace Era {
void resetMachines();
void resetMachineHistory(int id);
void configureMachines();
void loadMachineStockpiles();
void carryMachines(const hero& source);
void transferMachines(const hero& source, const hero& recipient, int retained);
void dropMachine(hero* h, int index);
bool collectExtraMachine(hero* h, int artifact);
bool captureStock(hero* winner, hero* loser, int artifact);
int machineAmount(const hero* h, int index);
bool machineEnabled(const hero& h, int type);
bool deployedMachine(const army& stack);
bool machineSlot(hero* h, int slot, bool right, hero* other);
bool splitMachine(hero* src, hero* dest, int index, int count);
bool countsMachines();
textWidget* machineLabel(int x, int y, int side, int index);
void labelMachines(heroWindow* window, int side, const hero* h);
bool machineList(const hero* h);
bool factoryStock(const NewmapCell* cell);
void shareMachines(hero* left, hero* right, bool human);
bool blacksmith(town* site, hero* h, int creature);
bool factory(hero* h, const type_point& point, bool human);
void machineDay(int owner);
void machineEvening(int owner);
void mondayMachines();
void firstMachines(int townId);
void cartStep(hero* h);
int deployMachine(army& a, hero* h, int type, int base, int side, int index, int hex);
int extraMachineLimit();
int addMachines(combatManager& battle, hero* h, int side, int index, int type, int number, bool bank);
bool fieldCatapult(const army* a);
int machineArmor(const army* a, int defense);
bool longShot(const army* a);
int machineDamage(const army* a, const army* target, int damage, int base, bool simulated);
enum MachineMoment { ShotDone, VolleyDone };
void machineShot(army* a, army* target, MachineMoment moment);
void settleMachines(combatManager& battle, bool bank);
void machineHover(const combatManager& battle, int hex, int command, char* text);
void machineVisit(hero* h, town* site);
void machineStart(combatManager& battle);
void machineRound(combatManager& battle);
void collectMachines(combatManager& battle, int winner);
int tentLoss(const army* target);
struct BattleAid;
struct BattleTreatment;
struct BattleStack;
void clearTreatment();
void snapshotAid(const combatManager& battle, const army& stack, BattleAid& aid, BattleTreatment& current);
void prepareTreatment(const BattleStack& healer, const BattleTreatment& treatment);
bool tentRepairs();
int tentTarget(const combatManager& battle, int side);
// Return the HP restored, or -1 to use the ordinary First Aid roll.
int tentHeals(army* target);
}
#endif
