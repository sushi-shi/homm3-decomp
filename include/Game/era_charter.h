#ifndef HOMM3_ERA_CHARTER_H
#define HOMM3_ERA_CHARTER_H
class hero;
class NewmapCell;
struct type_point;

namespace Era {
void startCharter(bool ask);
void resetCharter();
void loadCharter();
void charterDay();
bool everyGrail();
void charterMorning(int player);
void charterPrices(int player);
bool charterSale();
// The gold a creature costs without a sale of the day.
int regularPrice(int unit);
struct Listener;
struct TurnCreature;
void clearCreatureBonuses();
bool raiseCreature(const Listener& listener, const TurnCreature& target);
bool showCharter();
bool changingMines();
int activeMapRules();
bool meleeOnly(int id);
bool manyCapitols();
bool magicPlains();
int travelAllowance(int value);
void conceal(const hero* who);
enum PairPickup { SingleItem, PairCollected, PairOnGround };
PairPickup duplicatePickup(hero* who,const type_point& p,int id,bool human);
struct HeroLevel;
struct HeroLevelResult;
struct LevelPlan;
bool grantLevelGifts(hero* who, const LevelPlan& plan, const HeroLevel& level, const HeroLevelResult& result);
}
#endif
