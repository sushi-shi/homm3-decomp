#ifndef HOMM3_ERA_ENGINEERING_H
#define HOMM3_ERA_ENGINEERING_H
class hero;
namespace Era {
struct Engineering;
void engineering(const hero* who,Engineering& plan);
int upgradeRank(const hero* who,int id);
// Good morale is certain for whoever has any.
bool machineMorale();
void clearCare();
}
#endif
