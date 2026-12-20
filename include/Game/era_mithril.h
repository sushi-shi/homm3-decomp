#ifndef HOMM3_ERA_MITHRIL_H
#define HOMM3_ERA_MITHRIL_H

class hero;
class NewmapCell;
struct type_point;
namespace Era {
void seedMithril();
void refreshMill(NewmapCell* cell);
void mithrilMorning(int player);
int mineYield(int id, int resource, int amount);
void ageMines();
bool mithrilInfo(int player);
void enhancedHint(const NewmapCell* cell);
bool enhance(NewmapCell* cell, const type_point& point, int player, bool ask, int choice = -1);
void advancedStudy(NewmapCell* cell, hero* student, bool human);
int siegeTerrain(int town, int original);
}

#endif
