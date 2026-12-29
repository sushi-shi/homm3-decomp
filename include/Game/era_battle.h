#ifndef HOMM3_ERA_BATTLE_H
#define HOMM3_ERA_BATTLE_H

class army;
class combatManager;
class hero;
struct type_point;

namespace Era {
bool bitmapAvailable(const char* name);
const char* battlefield(combatManager& battle, const type_point& point, const char* standard);
int armor(const army* enemy, const army* target, int defense);
// WOG_CheckIfHexIsFree of script 9000: no stack, obstacle, wall or moat.
bool openHex(combatManager& battle, int hex);
int shotDefense(const army& shooter, const army& target, int defense);
army* piercingTarget(combatManager& battle, const army& shooter, const army& target, int& percent);
army* interceptSpell(combatManager& battle, army& target, int spell, int caster, int& reflection);
}
#endif
