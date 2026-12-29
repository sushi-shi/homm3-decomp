#ifndef HOMM3_ERA_WORLD_IMPL_H
#define HOMM3_ERA_WORLD_IMPL_H

// Shared by the files that implement the members of era/world.py:
// era_world_game.cpp, era_world_hero.cpp, era_world_town.cpp,
// era_world_map.cpp and era_world_ui.cpp. A member checks its arguments against the live game
// and answers, refuses or reports a fault. It knows no rule.
#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "town.h"
#include "mapcell.h"
#include "era.h"
#include "era_world_api.h"

namespace Era {
namespace World {

// A fault is a mistake of the script and ends its handler.
int fault(Call& c, const char* why);
// A refusal is an ordinary answer: not enough gold, no room, nobody to ask.
int refuse(Call& c, const char* why);
int gone(Call& c, const char* kind);
// Results.
int number(Call& c, int value);
int words(Call& c, const char* text);
void append(Call& c, int value);

playerData* findPlayer(int color);
hero* findHero(int id);
town* findTown(int id);
// A map object is named by its square: x + y * 256 + z * 65536.
NewmapCell* findObject(int id);
class ScriptWindow;
struct WindowItem;
ScriptWindow* findWindow(int id);
WindowItem* findItem(int id);
type_point squarePoint(int id);
int squareOf(int x, int y, int z);
int colorOf(const playerData& self);
// The color, or -1 for nobody.
int owner(int color);
// Dialogs belong to the person at this computer during their own turn.
bool watching();

#include "world_prototypes.inc"

}
}

#endif
