#ifndef HOMM3_ERA_FOREST_H
#define HOMM3_ERA_FOREST_H
struct type_point;
namespace Era {
// The tree of WoG's map editor, object 207/1: it burns down near a town in ruins and grows again.
bool validFire(int value);
void plantTrees();
void burnTrees();
void setFire(const type_point& ruin);
}
#endif
