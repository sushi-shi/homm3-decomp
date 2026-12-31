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
// The places of a hero for war machines. A hero can have several of the first three.
enum Machine { BallistaMachine, CartMachine, TentMachine, StockedMachines, AllMachines };
void resetMachineHistory(int id);
void configureMachines();
void carryMachines(const hero& source);
void transferMachines(const hero& source, const hero& recipient, int retained);
bool collectExtraMachine(hero* h, int artifact);
int machineAmount(const hero* h, int index);
bool setMachines(hero* h, int index, int count);
bool machineEnabled(const hero& h, int type);
bool deployedMachine(const army& stack);
bool offerMachines(hero* h, hero* other, int slot);
bool countsMachines();
// All machines of the kind in this slot go to the other hero, as many as fit there.
// False for other slots and where nobody counts them.
bool giveMachines(hero* h, hero* other, int slot);
// Two heroes trade their machines, all of every kind.
void exchangeMachines(hero& left, hero& right);
textWidget* machineLabel(int x, int y, int side, int index);
void labelMachines(heroWindow* window, int side, const hero* h);
bool fieldCatapult(const army* a);
void machineStart(combatManager& battle);
}
#endif
