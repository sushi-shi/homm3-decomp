#ifndef HOMM3_ERA_TOWN_H
#define HOMM3_ERA_TOWN_H
class town;
namespace Era {
int investment(const town& site, int tier);
bool expand(town& site, int tier, bool ask, int aiRoll = 0);
bool expansionMenu(town& site, bool hall);
void computerInvestments();
}
#endif
