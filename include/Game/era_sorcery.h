#ifndef HOMM3_ERA_SORCERY_H
#define HOMM3_ERA_SORCERY_H
class hero;
class NewmapCell;
struct type_point;
namespace Era {
// The amount in a pile or fire, in map units (hundreds for gold).
int pileSize(const NewmapCell* c);
void setPile(NewmapCell* c, int amount);
bool inspectAdventure(hero* h,type_point point,bool human);
}
#endif
