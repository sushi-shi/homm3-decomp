#ifndef HOMM3_ERA_FACTIONS_H
#define HOMM3_ERA_FACTIONS_H

#include "heroid.h"

class hero;
class armyGroup;
class NewmapCell;
class town;
struct type_point;

namespace Era {
// Not one of the heroes that only campaigns have.
inline bool ordinaryHero(int id) { return unsigned(id) < eHeroSirMullich; }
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
// -1. It may last some days without a town, or with -1 the game's own week.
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
// Hires a hero from the owner's tavern. False without the gold, a tavern, an
// empty gate or room for one more hero.
bool hireHero(town& site, hero& who, int gold);
// Whether a player could get the hero, who is neither on the map nor in the
// tavern of anybody.
bool freeHero(const hero& who, int color);
// A script moves a town to another player, which is no capture.
bool handover();
// A roaming leader exists only during this encounter, including rematches.
class WanderingLeader {
    const hero* m_previous;
    WanderingLeader* m_outer;
    hero* m_guest;
    WanderingLeader(const WanderingLeader&);
    void operator=(const WanderingLeader&);
public:
    // "band" tells that the fight is against a band of the map, which a rule
    // may give a leader until take() is called.
    explicit WanderingLeader(bool band);
    ~WanderingLeader();
    static WanderingLeader* ahead();
    bool propose(const hero& likeness, int level, int boost, const int* spells, int count);
    // The leader with these troops, or none.
    hero* take(const armyGroup& troops);
    void release();
};
bool randomLeader();
// Nothing on the body and in the pack but a spell book without spells, and no
// morale or luck from events.
void emptyHanded(hero& who);
void setTeams(const int* teams);
void saveTeams();
void restoreTeams();
// Whether the map's conditions allow these teams, one for each color.
bool playableTeams(const int* teams);
// Give a town with its troops and heroes to a player, or to nobody.
bool handTown(town& city, int recipient);
int vacantColor();
int freeTeam();
bool canReserveHero(int id);
int freePrisoner();
bool assignHero(hero& who, int owner);
void placeUnownedHero(hero& who, int owner, type_point point);
void settleHero(hero& who, int owner, type_point point);
}

#endif
