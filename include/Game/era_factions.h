#ifndef HOMM3_ERA_FACTIONS_H
#define HOMM3_ERA_FACTIONS_H

class hero;
class armyGroup;
class NewmapCell;
class town;
struct type_point;

namespace Era {
// Pass -1 when no Tyrant has claimed a town.
void offerExtensionHeroes(int tyrant);
void foundKingdom();
void tyrantNotice(int player);
// A script moves a town to another player, which is no capture.
bool handover();
// A roaming leader exists only during this encounter, including rematches.
class WanderingLeader {
    const hero* m_previous;
    hero* m_guest;
    WanderingLeader(const WanderingLeader&);
    void operator=(const WanderingLeader&);
public:
    WanderingLeader();
    ~WanderingLeader();
    hero* choose(const armyGroup& troops);
    void release();
};
bool randomLeader();
void setTeams(const int* teams);
void saveTeams();
void restoreTeams();
// Whether the map's conditions allow these teams, one for each color.
bool playableTeams(const int* teams);
// Give a town with its troops and heroes to a player, or to nobody.
bool handTown(town& city, int recipient);
void invaders();
// WantedNotice stores hero + 1 or KingdomNotice minus the new kingdom's seat.
enum { KingdomNotice = -10 };
void bountyTurn(int player, bool announce);
bool rogueSite(type_point point);
struct BountyResult;
bool spawnRogue(int owner, int id, type_point point, int day, const BountyResult& rule);
bool canRecruitCaptive(const hero& who, type_point home);
void placeCaptive(hero& who, int owner, type_point home);
int vacantColor();
int freeTeam(bool hidden = false);
bool canReserveHero(int id);
int availableHero(int first, int last, int except = -1);
int freePrisoner();
int spareHero(int except, int player);
bool stageArmy(const town& site, type_point& destination);
bool assignHero(hero& who, int owner);
void placeUnownedHero(hero& who, int owner, type_point point);
void settleHero(hero& who, int owner, type_point point);
}

#endif
