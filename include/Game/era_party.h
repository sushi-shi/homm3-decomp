#ifndef HOMM3_ERA_PARTY_H
#define HOMM3_ERA_PARTY_H

class hero;
namespace Era {
void relationsMorning(int owner);

// The battlefield borrows a leader. The adventure hero remains in the
// roster, on the same tile or boat, and owns the army throughout combat.
class HourglassBattle {
    hero* m_lord;
    int m_power, m_growth, m_stat, m_slot;
    HourglassBattle(const HourglassBattle&);
    HourglassBattle& operator=(const HourglassBattle&);
public:
    HourglassBattle() : m_lord(0) {}
    ~HourglassBattle();
    hero* summon(hero* who, int rival);
    void settle(hero* who, bool victory, bool escaped);
};
}
#endif
