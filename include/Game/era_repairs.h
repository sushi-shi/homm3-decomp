#ifndef ERA_REPAIRS_H
#define ERA_REPAIRS_H
class hero;
namespace Era {
void classicRules(bool clear);
bool expandedEquipment();
bool checkOwner();
int levelCap();
void limitExperience(hero& h);
bool levelNotice(int id);
bool workArtifact(hero& h,int slot,bool backpack,bool ask);
}
#endif
