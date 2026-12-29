#ifndef HOMM3_ERA_CALENDAR_H
#define HOMM3_ERA_CALENDAR_H
class town;
class hero;
class NewmapCell;
class heroWindow;
struct message;
struct ExtraInfoUnion;
struct type_point;

namespace Era {
// Drops what the week added. The rules' saved amounts come back with loadWeek().
void clearWeek();
void loadWeek();
// Adds to attack, defense, least and most damage, health, speed or growth
// (0 to 6) of a creature until the week ends. False if there is no room.
bool boostCreature(int unit, int stat, int amount);
bool weekBonus(int unit);
// Takes the week's bonus from the tables of creatures, and gives it back with false.
void liftWeek(bool lift);
// What the current week adds to the growth and to the health of a unit.
int weekGrowth(int unit);
int weekHealth(int unit);
// The old week ends and the rules choose the creature that breeds more in
// the new one, -1 for none.
int drawWeek(int creature);
// Whether the rules keep a month without a creature or a plague.
bool plainMonth();
// Tells the person at the screen about the new week.
void announceWeek(const char* text);
// The bands among the first 48 that wander over the map.
int roamers();
// Lets a band wander. False if there is no place left for it.
bool letRoam(const NewmapCell& band);
// How high the text of a message may be before it scrolls.
int messageHeight();
// Makes room for more of a text in the messages until it goes.
class TallMessage {
    int m_before;

public:
    explicit TallMessage(int height);
    ~TallMessage();
};
// Expert Mysticism opens an enemy's hero screen for inspection.
void viewHero(hero* subject);
void hideEnemyHeroControls(heroWindow& screen);
bool blockEnemyHeroClick(const message& msg);
// The original engine has room for 1000 wandering monsters. Its scripts count 48 of them.
enum { KnownWanderers = 48, Wanderers = 1000 };
// The first of these places of wandering monsters that is free, or -1.
int wanderSlot(int places);
void releaseBand(int i);
// Where the numbers of a hired company begin in HiredBand. The first is 0 for all others.
int bandKey(int band);
// Renews the marks of guarded cells around a monster that came or went.
void updateGuarded(const type_point& point);
// The widths of MonsterInfo.index and the pickup and bank indices.
enum { MonsterSetupCount = 256, SiteSetupCount = 4096 };
bool canPlaceBand();
bool setUpBand(ExtraInfoUnion& info, const char* message, int artifact);
// The same for an object of this kind that a script puts on the map: artifacts, scrolls,
// resources and monsters count as customized from then on. A creature bank
// keeps the spare bits from the empty square.
// Failure leaves the existing setup and map intact.
bool setUpPlaced(int kind, ExtraInfoUnion& info);
void fillPlacedBank(NewmapCell& entrance, int row);
// False for an artifact, a scroll or a pile with a message or with guards.
bool plainPickup(const ExtraInfoUnion& info);
bool inspectGuild(town& city);
bool inspectEnemy(hero* who, int target);
}
#endif
