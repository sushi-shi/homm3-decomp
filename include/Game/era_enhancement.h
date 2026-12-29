#ifndef ERA_ENHANCEMENT_H
#define ERA_ENHANCEMENT_H
#include "resrce.h"

class combatManager;
class CSprite;
class hero;
class town;
class NewmapCell;
struct type_point;
namespace Era {
// The numbers that rules and windows keep in the player's profile.
int enhancementSetting(const char* name,int missing);
bool keepEnhancementSetting(const char* name,int value);
bool orderAll(combatManager& battle,bool wait);
void nextOrder(combatManager& battle);
void clearOrder();
CSprite* combatPortrait(const hero& h);
// A sprite named by a GEM option must fit its renderer. The caller owns a reference.
CSprite* gemSprite(const char* name, EResourceType type, int width, int height);
// The hero on the map: a personal sprite takes priority over class and sex.
CSprite* mapHero(const hero& h, CSprite* man);
void releaseMapHeroes();
// The picture of a town on the map with a fort or a citadel.
const char* mapTown(const town& city, const char* castle);
int automaticVortexMana(const town& city,const hero& h);
bool manaVortex(town& city,bool right);
void rememberSite(const hero& h,NewmapCell* cell,const type_point& point);
bool preview(NewmapCell* cell,const type_point& point,int player,bool popup);
}
#endif
