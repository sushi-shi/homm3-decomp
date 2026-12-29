#ifndef ERA_MODES_H
#define ERA_MODES_H
class army;
class combatManager;
class hero;
namespace Era {
void setupModes(combatManager& battle);
int selectedUnit(const combatManager& battle);
bool switchMode(combatManager& battle, int key);
void restoreMode(combatManager& battle);
bool keepBlind(const army& shooter, const army& target);
// An attacker's army before the fight. A rematch starts from this same army.
class SkeletonLimit {
    int m_attacker, m_owner;
    int m_start[7];
public:
    SkeletonLimit() : m_attacker(-1), m_owner(-1) {}
    void begin(const hero* attacker);
    void apply(hero* attacker);
};
}
#endif
