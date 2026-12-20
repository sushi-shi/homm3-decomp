#ifndef HOMM3_ERA_BALANCE_H
#define HOMM3_ERA_BALANCE_H

struct THeroTraits;
class hero;
class generator;
namespace Era {
struct FactionPolicy;
const FactionPolicy& factionPolicy();
void configureBalance();
void restoreBalance();
void startHeroes();
void blessings(hero* who);
void mature(int stage);
void recruitTable(int id, THeroTraits& traits);
bool freePromotion(int type);
bool convertSettlement(generator& home, int id);
}
#endif
