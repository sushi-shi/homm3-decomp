#ifndef HOMM3_ERA_BATTLE_H
#define HOMM3_ERA_BATTLE_H

class army;
class combatManager;
class hero;
struct type_point;

namespace Era {
bool bitmapAvailable(const char* name);
const char* battlefield(combatManager& battle, const type_point& point, const char* standard);
int armor(const army* who, const army* enemy, int defense, bool ranged);
void shootThrough(army* who, int aim);
void beginKarma(hero* who, bool human);
void summonKarma(combatManager& battle);
void endKarma(hero* who, bool won, bool escaped);
}
#endif
