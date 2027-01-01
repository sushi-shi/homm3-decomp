#ifndef HOMM3_ERA_ROAMERS_H
#define HOMM3_ERA_ROAMERS_H

class NewmapCell;
struct type_point;

namespace Era {
// Bands that wander over the map, see letRoam in era_calendar.h. One goes
// after a single hero, after all heroes of a player, or with -1 for both
// after whoever is nearest. It looks for them within `sight` squares.
bool sendRoamer(const NewmapCell& band, int hero, int player, int sight);
// March to open land or stop next to a map entrance. One step on each turn of player.
bool sendRoamerTo(const NewmapCell& band, const type_point& destination, int player);
// The place of a band among those that wander, -1 for one that stays.
int roamerOf(const NewmapCell& band);
// Where the band of a place is. False for an empty place.
bool roamerAt(int place, type_point& at);
// Before the day: where every band goes.
void planBands();
// In the turn of the player whom they go after.
void pursueBands(int player);
}
#endif
