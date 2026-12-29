#ifndef HOMM3_ERA_MARKET_H
#define HOMM3_ERA_MARKET_H

class town;

namespace Era {
bool transfers();
bool overIncome(int x, int y);
bool financeProject(town& site, int building);

namespace Rules {
void marketplace(town& site);
}
}

#endif
