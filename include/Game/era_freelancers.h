#ifndef HOMM3_ERA_FREELANCERS_H
#define HOMM3_ERA_FREELANCERS_H
class hero;
class NewmapCell;
struct type_point;

namespace Era {
bool freelancers(hero* h, const type_point& point, bool human);
// Puts a paid company on the map. "id" is the hunted hero or player.
bool sendBand(hero* employer, const type_point& guild, int unit, int count, bool oneHero, int id,
              const char* message);
bool dismissBand(hero* h, NewmapCell* cell, const type_point& point, bool human);
// The six companies of a week are drawn on its first day, before anybody asks for them.
void drawCompanies();
// What the wandering monsters do today, and what they do in the turn of a player.
void planBands();
void pursueBands(int player);
}
#endif
