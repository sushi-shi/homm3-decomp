#ifndef HOMM3_ERA_DEMOLITION_H
#define HOMM3_ERA_DEMOLITION_H
class hero;
class town;
class NewmapCell;
struct type_point;
namespace Era {
// WoG's option 4: a hero pulls down buildings of the own town.
bool demolition();
// A higher hall replaces the Village Hall on the town screen.
bool hasHall(const town& city);
// The Yes button of a question. GEM gives those of the demolition a bursting castle.
const char* yesButton();
// A line of WoG's zmess00.txt.
const char* wogText(int row);
// A click on the town screen, before the game answers it. True ends the click.
// "info" is the game's description of the building.
bool townClick(town& city, int code, bool right, const char* info);
// Somebody builds in the town again: it is no ruin any more.
void townRepaired(town& city);
// The computer must pay for a new Village Hall before its original order.
bool needsRestoration(const town& city);
void restoreRuin(town& city);
// The picture of a ruin on the map. NULL keeps the game's own.
const char* ruinPicture(int townType);
// After a building the town gets its picture again. False leaves it to the game.
bool showTown(town& city);
// Ruins leave their owners, when a player closes the town screen and each morning.
void leaveTowns();
void ruinMorning(int player);
bool ruinClosed(const NewmapCell& cell);
bool refusedByRuin(const hero* who, const type_point& point, bool human);
// The battle against the inhabitants of a dwelling. It starts on the town
// screen. Release a defeated hero without leaving the town window.
bool homeFight();
}
#endif
