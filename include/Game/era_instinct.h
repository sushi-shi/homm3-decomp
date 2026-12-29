#ifndef HOMM3_ERA_INSTINCT_H
#define HOMM3_ERA_INSTINCT_H

class army;
class combatManager;
namespace Era {
void resetPerks();
void configurePerks();
void monsterMorning(int player);
int monsterCounters(int unit);
int monsterArmor(int unit, int defense);
bool ignoresSlow(int unit);
int exposure(int unit, int spell, int damage);
void wards(combatManager& battle);
void activeMonster(army* who);
int battleRange(const army* who, int speed);
void monsterAttack(army* who);
bool monsterHit(army* who, army* target, bool ranged);
void recoverMonster(army* who);
}
#endif
