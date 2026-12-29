#ifndef HOMM3_ERA_MITHRIL_H
#define HOMM3_ERA_MITHRIL_H

#include <vector>

class hero;
class NewmapCell;
struct type_point;
struct type_dialog_resource;
namespace Era {
void cheatResources(int player);
// New goods in a mill or a garden take the place of bars nobody fetched.
void dropBars(const NewmapCell& cell);
int mineYield(int id, int resource, int amount);
bool showMithril(const char* text, int bars, std::vector<type_dialog_resource> pictures, bool ask);
}

#endif
