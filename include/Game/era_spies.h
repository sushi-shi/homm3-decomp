#ifndef HOMM3_ERA_SPIES_H
#define HOMM3_ERA_SPIES_H
class hero;
namespace Era {
void forgetSpy(int id);
void recruitSpy(hero* h);
bool sendSpy(hero* h, int city, bool guard);
bool manageSpy(hero* h);
enum Assignment { Report, StealResource, StealScroll, GarrisonRaid, DwellingRaid, Sabotage };
bool mission(hero* h, Assignment operation, int index, bool announce);
}
#endif
