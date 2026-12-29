#ifndef HOMM3_ERA_MIXED_H
#define HOMM3_ERA_MIXED_H
class NewmapCell;
class armyGroup;
struct type_point;
namespace Era {
void removeMix(const type_point& point, const type_point* movedTo);
void mixDisposition(NewmapCell* cell, const type_point& point);
bool mixedArmy(const armyGroup* army);
bool bandRoster(const NewmapCell& cell,const type_point& point,armyGroup& group);
int rememberBand(const NewmapCell& cell,const type_point& point,const armyGroup& group);
int bandSize(const NewmapCell& cell,const type_point& point);
void setBandSize(NewmapCell& cell,const type_point& point,int count);
int bandValue(const armyGroup& group,bool gold);
void reinforceBand(NewmapCell& cell,const type_point& point,int weeklyCount);

class MixedBattle {
    const armyGroup* previous;
public:
    MixedBattle();
    ~MixedBattle();
    bool begin(const NewmapCell* cell,const type_point& point,armyGroup& group);
    int finish(const NewmapCell* cell,const type_point& point,const armyGroup& group);
};
}
#endif
