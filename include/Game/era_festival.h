#ifndef ERA_FESTIVAL_H
#define ERA_FESTIVAL_H
class army;
class combatManager;
namespace Era {
void endFestival();
bool mixFestival(int seed);
void festivalDay(bool loading,bool first);
int spellDiscount(int amount);
void festivalShot(combatManager& b,army* shooter,int& hex);
void festivalCast(bool casting);
void festivalDamage(const army& target,int damage);
int sacrificePower(int hitPoints);
int festivalPortrait(int unit);
}
#endif
