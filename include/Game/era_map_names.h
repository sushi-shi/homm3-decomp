#ifndef ERA_MAP_NAMES_H
#define ERA_MAP_NAMES_H
#include <string>

class advManager;
class NewmapCell;
struct message;
struct type_point;

namespace Era {
// The names of objects over the map while Alt is held. "left" and "top" are where the
// square stands on the screen, without the margin above the map.
void beginNames();
// One label per object, or per occupied square for roaming heroes and boats.
bool reserveMapName(const NewmapCell& cell, int object, int x, int y, int z);
// The viewer's general knowledge while composing a map label.
void mapNameInfo(unsigned char* flags, int player);
int mapInfoPlayer();
void drawNames(int x, int y, int z, int left, int top);
// The Alt status line, independent of the key chosen for object names.
bool changePathHint(const message& msg, bool typing, const type_point& where);
bool pathHint(advManager& map);
// The exact local balance when hovering over an icon or amount.
bool resourceHint(int widget);
// Whether the text of the line below the map is being made for such a name.
bool namingMap();
// GEM uses separate Alt labels for monsters and the two visit states.
enum MapHint { MonsterHint, VisitedHint, UnvisitedHint };
std::string mapHint(MapHint hint, const char* text, const char* other = "");
// Adds the movement points of a hero of the player at this computer.
void addSteps(char* text, int size, int id);
}
#endif
