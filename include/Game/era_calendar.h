#ifndef HOMM3_ERA_CALENDAR_H
#define HOMM3_ERA_CALENDAR_H
class town;
class hero;
class NewmapCell;
struct type_point;

namespace Era {
void startCalendar();
void clearWeek();
void loadWeek();
bool weekBonus(int unit);
bool weekly();
int advanceWeek();
void populateWeek();
int refugee(int fallback);
int production(int resource, int amount);
bool weekMessage(char* text);
void revealWeek(int player);
void moveWanderers();
void claimBanner(hero* who, NewmapCell* cell, bool victory);
void recoverMystics();
bool divineGuild(town& city);
bool divineHero(hero* who, int target);
}
#endif
