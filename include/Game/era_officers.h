#ifndef HOMM3_ERA_OFFICERS_H
#define HOMM3_ERA_OFFICERS_H
class hero;
class army;
class combatManager;
namespace Era {
struct Officer;
void beginOfficers();
// After a rule has put the individual of a hero on the field.
void bindOfficers(combatManager& battle);
void finishOfficers(combatManager& battle);
// Talents that the class system resolves itself.
bool officerHeals(const army* a);
bool officerIntercepts(const army* a);
bool officerPoisons(const army* a);
// The commander's class, for officerIn only while it stands.
bool officerIn(int side, Officer& officer);
bool officerState(int side, Officer& officer);
bool officerOf(const hero* who, Officer& officer);
bool tentOfficer(int side, Officer& officer);
army* officerStack(int side);
// Reset temporary effects when the engine reuses a battlefield slot.
void clearOfficerSlot(const army& stack);
void castOfficer(int spell, int hex, int quantity, int mastery);
int officerQuantity(int spell,int raw);
// Heals a stack that had "count" creatures and "lost" hit points.
void nourish(army& a, int count, int lost, int amount);
}
#endif
