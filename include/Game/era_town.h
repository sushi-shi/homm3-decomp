#ifndef HOMM3_ERA_TOWN_H
#define HOMM3_ERA_TOWN_H
class town;
namespace Era {
int investment(const town& site, int tier);
bool expansionMenu(town& site, bool hall);
// A failed query leaves the caller's existing label intact.
enum TownRemark { DwellingsRemark, HallRemark, GrowthRemark, CastleRemark, IncomeRemark, MarketplaceRemark };
bool townRemark(char* buffer, int capacity, TownRemark kind, int owner, int number=0);
void dailyTownProjects();
}
#endif
