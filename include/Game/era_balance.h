#ifndef HOMM3_ERA_BALANCE_H
#define HOMM3_ERA_BALANCE_H

struct THeroTraits;
class hero;
namespace Era {
// Advanced Classes' HeroSpec.txt: the first row behind the headings, and the columns.
enum { FirstTalent = 2 };
enum TalentColumn { ShortText, MediumText, LongText, TalentColumns };
void configureBalance(bool loading);
void restoreBalance();
// Another specialty for this scenario, see `rules:specialty` in era/world.py.
// False if this game has no such thing or the hero got one for good.
bool changeSpecialty(int id, int kind, int subject, int other, int into, int attack, int defense, int damage);
// Its title and its explanation. An empty text keeps the old one.
bool writeSpecialty(int id, const char* title, const char* text);
// Its frame in un32.def and un44.def, -1 for that of the hero.
void drawSpecialty(int id, int frame);
void startHeroes();
int championPicture(int id);
int heroUpgrade(int unit, int upgrade);
const char* biography(int id, const char* original);
// The story of a hero for this game, from a rule on Configuring.
void changeBiography(int id, const char* text);
void recruitTable(int id, THeroTraits& traits);
bool freePromotion(int type);
}
#endif
