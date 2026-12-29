#ifndef HOMM3_ERA_BALANCE_H
#define HOMM3_ERA_BALANCE_H

struct THeroTraits;
class hero;
namespace Era {
struct FactionPolicy;
const FactionPolicy& factionPolicy();
void configureBalance(bool loading);
void restoreBalance();
void adoptSkillSpecialty(int id, int skill);
void presetHeroes();
void prepareHeroes(bool loading);
void startHeroes();
int championPicture(int id);
int heroUpgrade(int unit, int upgrade);
const char* biography(int id, const char* original);
bool balancedHint(int id, bool control);
void recruitTable(int id, THeroTraits& traits);
bool freePromotion(int type);
void setupSettlements();
}
#endif
