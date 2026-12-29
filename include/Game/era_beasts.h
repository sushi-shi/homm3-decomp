#ifndef HOMM3_ERA_BEASTS_H
#define HOMM3_ERA_BEASTS_H
class hero;
class town;
class combatManager;
class NewmapCell;
struct type_point;

// What the creatures and towers of the WoG engine do outside a battle, in
// every game with ERA's plugins.
namespace Era {
void beastDay();
void beastMorning(int player);
void darken(hero* who, int x, int y);
void changeMessengers(const NewmapCell& cell, const type_point& point);
bool uniteElves(hero* who, int slot);
bool leftBehind(const type_point& point);
void forgetTroops(const type_point& point);
void moveTroops(const type_point& from, const type_point& to);
bool leaveBehind(hero* who, const type_point& point, const char* hint);
bool recallTroops(const hero* who, NewmapCell& cell, const type_point& point);
bool scatterTroops(const hero* who, const NewmapCell& cell, const type_point& point);
void trainBesieged(const town* city);
void veteranTowers(combatManager& battle);
void towersBlocked(const combatManager& battle);
}
#endif
