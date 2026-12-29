#ifndef HOMM3_ERA_RULE_BATTLE_H
#define HOMM3_ERA_RULE_BATTLE_H

class army;
class armyGroup;
class combatManager;
class hero;
namespace Era {
namespace Rules {

enum { Slots = 21, BothSides = 2 * Slots };
struct Attempt;
class Battle {
    Attempt *m_previous, *m_attempt;
    Battle(const Battle&);
    void operator=(const Battle&);
public:
    Battle();
    ~Battle();
    void retry();
    void settle();
};

// A snapshot is local to one accepted order. Failed moves, cancelled
// casts and generated attacks never receive a completion.
class Order {
    Attempt* m_attempt;
    army* m_actor;
    int m_source, m_spawn, m_side, m_start, m_target, m_mark;
    int m_heads[Slots], m_enemies[Slots];
    Order(const Order&);
    void operator=(const Order&);
public:
    explicit Order(combatManager& board);
    void finish();
};

// The single estimate used for AI scoring is the mean. Presentation
// callers can capture the range of possible hits from the same calculation.
class Prediction {
    Prediction* m_previous;
    Prediction(const Prediction&);
    void operator=(const Prediction&);
public:
    int low, high;
    double mean;
    Prediction();
    ~Prediction();
    int least(int fallback) const { return low < 0 ? fallback : low; }
    int most(int fallback) const { return high < 0 ? fallback : high; }
};

int physical(const army& from, const army& target, int base, bool simulated);
int openingRank(const army& source);
int spell(const combatManager& board, const hero* caster, const army* from, const army& target,
          int base, bool simulated);
bool forecastSpell(const combatManager& board, int spell, const army* target, char* text, int limit);
void born(const army& occupant);
void startRound(int number);
void field(combatManager& battle, bool deploy);
bool tactical(const hero* leader, const armyGroup* army);
void contact(army& from, army& target, int lost, bool ranged, bool indirect);
bool silenced(const army& stack);

}
}
#endif
