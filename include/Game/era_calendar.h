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
void startCalendar();
void newWeek();
void playerDefeated(int player);
void clearWeek();
void loadWeek();
bool weekBonus(int unit);
// Takes the week's bonus from the tables of creatures, and gives it back with false.
void liftWeek(bool lift);
// What the current week adds to the growth of a unit.
int weekGrowth(int unit);
bool weekly();
// Returns only a creature bonus. A resource doubles production instead.
int advanceWeek();
int refugee(int fallback);
int production(int resource, int amount);
bool weekMessage(char* text);
// The new week's message with its picture.
bool showWeek(const char* text);
// How high the text of a message may be before it scrolls.
int messageHeight();
// Makes room for more of a text in the messages until it goes.
class TallMessage {
    int m_before;

public:
    explicit TallMessage(int height);
    ~TallMessage();
};
bool weekPopup();
void revealWeek(int player);
void inspectHero(hero* subject);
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
