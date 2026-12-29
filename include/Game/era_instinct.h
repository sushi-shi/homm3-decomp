#ifndef HOMM3_ERA_INSTINCT_H
#define HOMM3_ERA_INSTINCT_H

namespace Era {
struct MonsterPerkResult;
void resetPerks();
void configurePerks();
const MonsterPerkResult& perks(int unit);
}
#endif
