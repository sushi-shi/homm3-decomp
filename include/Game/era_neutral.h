#ifndef HOMM3_ERA_NEUTRAL_H
#define HOMM3_ERA_NEUTRAL_H
class NewmapCell;
class mine;
class army;
class combatManager;
struct type_point;

namespace Era {
bool wildStacks();
bool guardGrowth();
void wildStack(NewmapCell* cell);
void guardDay();
void guardMine(mine& shaft,bool computer);
void guardBattle(combatManager& battle,const type_point& p);
void guardRank(army& actor,int rank);
void guardOfficer(army& actor,int week,int flags);
void growBank(NewmapCell* cell,const type_point& point,int week,bool monday);
}
#endif
