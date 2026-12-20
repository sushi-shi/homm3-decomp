#ifndef HOMM3_ERA_MAGIC_H
#define HOMM3_ERA_MAGIC_H

class hero;

namespace Era {
bool reMagic();
void setupHeroes();
void configureSpells();
void restoreSpells();
int castQuantity(int spell, int power, int level, int ordinary);
int elemental(const hero* who, int spell, int power, int level, int& creature);
}
#endif
