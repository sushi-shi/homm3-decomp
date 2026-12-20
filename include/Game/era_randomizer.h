#ifndef HOMM3_ERA_RANDOMIZER_H
#define HOMM3_ERA_RANDOMIZER_H
class hero;
class town;
class NewmapCell;
namespace Era {
void varyMap();
void startingSkills(hero* who);
void varyTown(town& site);
void restoreGrowth();
void morning(hero* who);
int reservedSlots(const hero* who, int group);
bool barred(const hero* who, const NewmapCell* cell, bool visible);
}
#endif
