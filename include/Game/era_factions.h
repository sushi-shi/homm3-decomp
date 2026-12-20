#ifndef HOMM3_ERA_FACTIONS_H
#define HOMM3_ERA_FACTIONS_H

class hero;
class town;
struct type_point;

namespace Era {
void foundKingdom(bool announce);
void invaders();
int vacantColor();
int freeTeam();
int availableHero(int first, int last);
bool stageArmy(const town& site, type_point& destination);
void placeHero(hero* who, int owner, type_point point);
}

#endif
