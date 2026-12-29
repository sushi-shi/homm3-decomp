#ifndef HOMM3_ERA_INVENTORY_H
#define HOMM3_ERA_INVENTORY_H

class hero;
namespace Era {
bool sacrifice(hero* who, int index, bool pack, bool ask);
bool controlItem(hero* who, int index, bool pack);
void useSupplies(hero* who, const hero* enemy);
void dailyItems(hero* who);
}

#endif
