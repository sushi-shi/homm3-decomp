#ifndef ERA_MODES_H
#define ERA_MODES_H
class army;
class combatManager;
namespace Era {
void setupModes(combatManager& battle);
int selectedUnit(const combatManager& battle);
bool switchMode(combatManager& battle, int key);
void restoreMode(combatManager& battle);
int stackSpell(const army& caster);
int stackSpellDamage(const army& caster, int spell, int damage);
bool keepBlind(const army& shooter, const army& target);
void limitRaised(combatManager& battle, int side);
}
#endif
