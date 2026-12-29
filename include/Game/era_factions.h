#ifndef HOMM3_ERA_FACTIONS_H
#define HOMM3_ERA_FACTIONS_H

class hero;
class armyGroup;
class NewmapCell;
class town;
struct type_point;

namespace Era {
// Heroes of the extensions that the map neither places nor names. With the
// option for them every tavern may offer them.
bool unplacedExtensionHero(int id);
void offerExtensionHeroes();
// Leaves one of them to the taverns of a single player.
bool offerHero(int id, int player);
// Whether the taverns of a player may offer this hero now.
bool canRecruit(int id, int player);
// Nobody plays this color and nothing on the map is theirs.
bool vacant(int color);
// A vacant color joins the game, on the team of an ally or on its own with
// -1. It may last some days without a town, -1 for any time.
bool enterPlayer(int color, int days, int ally);
// Whether nobody has had a hero yet. Puts one who serves nobody on clear land.
bool idleHero(int id);
bool enlistHero(hero& who, int player, const type_point& at);
// Dry land with nothing on it.
bool clearLand(const NewmapCell& cell);
// Takes a town as in a conquest.
bool captureTown(town& site, int player);
// Puts a free hero at the gate, in the service of the town's owner.
bool stationHero(town& site, hero& who);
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
// WantedNotice stores hero + 1 or KingdomNotice minus the new kingdom's seat.
enum { KingdomNotice = -10 };
void bountyTurn(int player, bool announce);
bool rogueSite(type_point point);
struct BountyResult;
bool spawnRogue(int owner, int id, type_point point, int day, const BountyResult& rule);
bool canRecruitCaptive(const hero& who, type_point home);
void placeCaptive(hero& who, int owner, type_point home);
int vacantColor();
int freeTeam();
bool canReserveHero(int id);
int freePrisoner();
int spareHero(int except, int player);
bool assignHero(hero& who, int owner);
void placeUnownedHero(hero& who, int owner, type_point point);
void settleHero(hero& who, int owner, type_point point);
}

#endif
