#ifndef HOMM3_ERA_BALANCE_H
#define HOMM3_ERA_BALANCE_H

struct THeroTraits;
class hero;
namespace Era {
void configureBalance(bool loading);
void restoreBalance();
void adoptSkillSpecialty(int id, int skill);
void startHeroes();
int championPicture(int id);
int heroUpgrade(int unit, int upgrade);
const char* biography(int id, const char* original);
// The story of a hero for this game, from a rule on Configuring.
void changeBiography(int id, const char* text);
void recruitTable(int id, THeroTraits& traits);
bool freePromotion(int type);
void setupSettlements();
}
#endif
