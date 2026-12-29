#ifndef HOMM3_ERA_RELICS_H
#define HOMM3_ERA_RELICS_H
class hero;
namespace Era {
void ensemble(hero* h,int slot,int item,bool equip);
bool showEnsemble(hero* h,int index,bool pack);
void relicReward(hero* h);
bool eagleSet(const hero* h);
}
#endif
