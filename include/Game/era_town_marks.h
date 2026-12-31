#ifndef HOMM3_ERA_TOWN_MARKS_H
#define HOMM3_ERA_TOWN_MARKS_H

#include <vector>

class TAdventureMapWindow;
class TTownScreenWindow;
class heroWindow;
class widget;

// "Gameplay_GameplayEnhancementPlugin.era": a mark on the pictures of the player's
// towns in which nothing is left to build, or in which the resources do not suffice.
namespace Era {

// The list of towns beside the map; "which" is a row of it.
void markMapTown(TAdventureMapWindow& window, int which, bool draw, bool update);
void markMapTowns(TAdventureMapWindow& window, bool draw, bool update);
// The picture and the list of the town screen.
void markScreenTowns(TTownScreenWindow& window);
// The kingdom overview, from this town on; -1 while it shows heroes.
void markOverviewTowns(heroWindow& window, int top);
// A picture with this corner, among the widgets of a window that is being made.
void markPicture(std::vector<widget*>& widgets, int id, int x, int y, int town);

}

#endif
