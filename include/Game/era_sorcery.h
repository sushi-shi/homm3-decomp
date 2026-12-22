#ifndef HOMM3_ERA_SORCERY_H
#define HOMM3_ERA_SORCERY_H
class hero;
class NewmapCell;
struct type_point;
namespace Era {
int enrich(const hero* h,int type,int amount);
bool scry(hero* h,type_point point,bool ask);
}
#endif
