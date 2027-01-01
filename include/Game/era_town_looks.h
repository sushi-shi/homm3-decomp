#ifndef HOMM3_ERA_TOWN_LOOKS_H
#define HOMM3_ERA_TOWN_LOOKS_H
class town;
class NewmapCell;
namespace Era {
struct TownPanorama;
// While a scenario is active the rule book owns the panorama and layers.
const TownPanorama* townScreen(int faction);
bool checkTownScreens();
// How damaged a rule has made a town look on the map: 0 not at all, 1 to 3
// more and more, 4 a haunted house.
int townLook(const town& city);
bool setTownLook(town& city, int look);
// The picture of a damaged town. NULL keeps the game's own.
const char* damagedTown(const town& city);
// After a building the town gets its picture again. False leaves it to the game.
bool showTown(town& city);
// Draws the town on the map anew, also while a hero stands at the gate.
void redrawTown(town& city);
// Nobody gets through the gate that a rule has shut.
bool townClosed(const town& city);
bool closeTown(town& city, bool closed);
bool gateClosed(const NewmapCell& cell);
// Such a town can build nothing but a new Village Hall.
bool lacksHall(const town& city);
}
#endif
