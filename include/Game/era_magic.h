#ifndef HOMM3_ERA_MAGIC_H
#define HOMM3_ERA_MAGIC_H

class hero;
struct type_point;

namespace Era {
bool reMagic();
void foundSpellbook(hero* who, const type_point& point, bool human);
void prepareRunes();
void obelisk(hero* who, int id, bool human);
void runeHint(char* text, int id);
bool adventureSummon(int spell);
bool summon(hero* who, int spell, bool human);
int bookCost(const hero& who, int spell, int cost, bool adventure, int terrain);
void autoSummon(int player);
void setupHeroes();
void configureSpells();
void restoreSpells();
int castQuantity(int spell, int power, int level, int ordinary);
int elemental(const hero* who, int spell, int power, int level, int& creature);
}
#endif
