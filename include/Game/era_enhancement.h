#ifndef ERA_ENHANCEMENT_H
#define ERA_ENHANCEMENT_H

class combatManager;
struct type_point;
namespace Era {
int enhancements();
bool enhancementMenu();
void travelShroud(int owner);
bool portalTour(const type_point& point);
bool orderAll(combatManager& battle,bool wait);
void nextOrder(combatManager& battle);
void clearOrder();
}
#endif
