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
void charterMorning(int player);
void charterPrices(int player);
bool showCharter();
bool changingMines();
bool veteranStart();
bool meleeOnly(int id);
bool manyCapitols();
bool magicPlains();
int travelAllowance(int value);
void conceal(const hero* who);
void duplicatePickup(hero* who,const type_point& p,int id,bool human);
void charterGift(hero* who);
bool charterAmbush(hero* who,NewmapCell* cell,const type_point& p,bool human);
}
#endif
