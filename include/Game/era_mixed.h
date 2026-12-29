#ifndef HOMM3_ERA_MIXED_H
#define HOMM3_ERA_MIXED_H
class NewmapCell;
class armyGroup;
struct type_point;
namespace Era {
void seedMix(NewmapCell* cell,const type_point& point);
void mixDisposition(NewmapCell* cell,const type_point& point);
bool showMix(const NewmapCell* cell,const type_point& point,bool popup);
bool mixedArmy(const armyGroup* army);

class MixedBattle {
    const armyGroup* previous;
    int unit[7], count[7], reserve;
public:
    MixedBattle();
    ~MixedBattle();
    bool begin(const NewmapCell* cell,const type_point& point,armyGroup& group);
    int finish(const NewmapCell* cell,const type_point& point,const armyGroup& group);
};
}
#endif
