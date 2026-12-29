#ifndef HOMM3_ERA_SPECIALIST_H
#define HOMM3_ERA_SPECIALIST_H

class hero;
class combatManager;

namespace Era {
int commandAbility(const hero& h);
// While it lives, this spell costs its hero nothing.
class FreeSpell {
    int m_outer;
    FreeSpell(const FreeSpell&);
    void operator=(const FreeSpell&);
public:
    explicit FreeSpell(int spell);
    ~FreeSpell();
};
bool freeSpell(int spell);
const char* specialtyNote(const hero* h);
bool showSpecialty(const combatManager& battle, int side);
}
#endif
