#ifndef HOMM3_ERA_MITHRIL_H
#define HOMM3_ERA_MITHRIL_H

#include <vector>

class hero;
class NewmapCell;
struct type_point;
struct type_dialog_resource;
namespace Era {
void seedMithril(NewmapCell* cell, const type_point& point, int interval[2]);
void mithrilWeek();
void cheatResources(int player);
int mineYield(int id, int resource, int amount);
void ageMines();
bool mithrilInfo(int player);
bool showMithril(const char* text, int bars, std::vector<type_dialog_resource> pictures, bool ask);
void enhancedHint(const NewmapCell* cell, bool popup);
bool offerImprovement(NewmapCell* cell, type_point point, int player, bool right, bool control);
bool enhance(NewmapCell* cell, const type_point& point, int player, bool ask, int choice = -1);
void advancedStudy(NewmapCell* cell, hero* student, bool human);
}

#endif
