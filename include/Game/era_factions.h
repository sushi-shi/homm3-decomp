#ifndef HOMM3_ERA_FACTIONS_H
#define HOMM3_ERA_FACTIONS_H

class hero;
class armyGroup;
class NewmapCell;
class town;
struct type_point;

namespace Era {
void foundKingdom(bool announce);
hero* neutralLeader(const armyGroup& defenders, bool human, bool wandering);
bool setTeams(const int* teams, int count);
void chooseTeams();
bool offerTransfer(NewmapCell* cell);
bool transferOwner(NewmapCell* cell, int player, int recipient);
void invaders();
void bountyTurn(int player, bool announce);
bool rogueSite(type_point point);
struct BountyResult;
bool spawnRogue(int owner, int id, type_point point, int day, const BountyResult& rule);
bool claimBounty(hero* victor, hero* enemy, type_point home, bool interactive);
int vacantColor();
int freeTeam();
int availableHero(int first, int last);
bool stageArmy(const town& site, type_point& destination);
void placeHero(hero* who, int owner, type_point point);
}

#endif
