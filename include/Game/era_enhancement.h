#ifndef ERA_ENHANCEMENT_H
#define ERA_ENHANCEMENT_H

class combatManager;
class CSprite;
class hero;
class town;
class NewmapCell;
struct type_point;
namespace Era {
int enhancements();
bool enhancementMenu();
void travelShroud(int owner);
bool portalTour(const type_point& point);
bool orderAll(combatManager& battle,bool wait);
void nextOrder(combatManager& battle);
void clearOrder();
CSprite* combatPortrait(const hero& h);
bool automaticVortex(const town& city,const hero& h);
bool manaVortex(town& city,bool right);
void rememberSite(const hero& h,NewmapCell* cell,const type_point& point);
bool preview(NewmapCell* cell,const type_point& point,int player,bool popup);
}
#endif
