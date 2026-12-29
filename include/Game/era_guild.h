#ifndef HOMM3_ERA_GUILD_H
#define HOMM3_ERA_GUILD_H
class town;
namespace Era {
// A rule keeps this scroll of the mage guild from everybody for now. Rows and
// columns count from 0.
bool withheldScroll(const town& city, int row, int column);
}
#endif
