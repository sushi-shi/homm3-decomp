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
void appendMagicWeek(int player, char* text, unsigned capacity);
void revealWeek(int player);
void inspectHero(hero* subject);
void moveWanderers();
bool hireBand(hero* h, const type_point& point, int offer, int owner, int target);
bool freelancers(hero* h, const type_point& point);
bool dismissBand(hero* h, NewmapCell* cell, const type_point& point, bool human);
void pursueBands(int player);
void claimBanner(hero* who, NewmapCell* cell, bool victory);
void recoverMystics();
struct DivinationResult;
bool prediction(hero* who, int kind, const char* name, int guild, int faction,
                int distance, DivinationResult& result);
bool divineGuild(town& city);
bool divineHero(hero* who, int target);
}
#endif
