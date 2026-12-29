#ifndef HOMM3_ERA_SPECIALIST_H
#define HOMM3_ERA_SPECIALIST_H

class hero;
class combatManager;
struct TCreatureTypeTraits;

namespace Era {
void troopSpecialist(const hero& h, TCreatureTypeTraits& t);
int commandAbility(const hero& h);
void startSpecialties(combatManager& battle);
void endSpecialties();
void automaticSpell(combatManager& battle, int side);
int castInterval(const hero* h);
bool freeSpell(int spell);
const char* specialtyNote(const hero* h);
bool showSpecialty(const combatManager& battle, int side);
}
#endif
