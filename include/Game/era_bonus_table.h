#ifndef HOMM3_ERA_BONUS_TABLE_H
#define HOMM3_ERA_BONUS_TABLE_H
class hero;
class combatManager;
struct _SYSTEMTIME;
namespace Era {
// The Advanced Classes timer measures local civil time, independently of
// the game animation timer and the calendar on the adventure map.
typedef void (*TurnTime)(_SYSTEMTIME& time);
extern TurnTime readTurnTime;
// The table of all bonuses of a hero: a right click on the Knowledge icon of the
// hero window, or Ctrl and a click on a hero in battle.
bool bonusTable(hero* who);
bool bonusTable(combatManager& battle, int hex);
}
#endif
