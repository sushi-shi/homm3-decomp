#ifndef HOMM3_ERA_HOOKS_H
#define HOMM3_ERA_HOOKS_H

#include "armygrp.h"
#include "era.h"
#include "era_choices.h"
#include "era_none.h"
#include "era_actor.h"

#include <limits.h>
#include <string>

class hero;
class mine;
class town;
class NewmapCell;
struct message;
struct type_point;
struct TCreatureTypeTraits;

namespace Era {
// The general hook points of the rules, see era/DESIGN.md. Each one tells
// the rules what happens and to whom. None of them knows a mechanic.

// Before a step to the next square is taken. False if the hero was lost
// or taken elsewhere, so that the step does not happen.
bool stepping(const hero& who, const type_point& ahead);
// Everybody is in place and the first day has not begun. The rules may ask
// questions here, although the map is not on the screen yet.
void setupReady();
// The lottery of the week chose this creature, -1 for none. The rules may
// choose another and keep the month plain.
int weekDrawn(int creature, bool& plainMonth);
// How a person is told about the week: the text and a picture above it.
struct WeekNews {
    std::string text;
    char art[16];
    int frame;
};
WeekNews weekAnnounced(int player, const char* text);
// What a mine brings in a day once the rules have had their say.
int yieldOf(const mine& source, int resource, int base);
// A new week, and with it a month if it is the first.
void weekStarted();
// A player is out of the game.
void playerLost(int player);
// The gold of a day, and what a dwelling 0 to 13 breeds in a week, once the
// rules have had their say.
int incomeOf(const town& site, int base);
int growthOf(const town& site, int dwelling, int base);
// What a town is worth to a computer's hero who could take it.
int conquestOf(const town& site, const hero& who, int base);
// The switches and limits of the engine are set. The rules may change them.
void configuring(bool loading);
// The place for a rule to change the game's tables, see Ready in era/schema.py.
void scenarioReady(bool loading);
bool beingConfigured();
// Since then the map is complete, but nobody has moved: MapPrepared and Ready.
bool beingPrepared();
// One of these moments, or Ready after a load.
bool tablesOpen();
// The name for the automatic save of this player, empty for the usual one.
std::string autosaving(int player);
// Before the game's own visit. True if a rule took the visit over.
bool visiting(const hero& who, const type_point& at, bool human);
// A hero picks up an artifact. True if a rule gave something in its place.
bool taking(const hero& who, const type_point& at, bool human);
// After the game's own visit, unless the hero was lost in it.
void visited(const hero& who, const type_point& at, bool human);
// Before a hero comes out at the other end of a gate, a monolith or a
// whirlpool. False if a rule keeps the hero here, or he was lost or taken
// elsewhere.
bool crossing(const hero& who, const type_point& gate, const type_point& exit, bool human);
// Whether a hero could go through one of these now, for the search for a way.
bool passes(const NewmapCell& gate, const type_point& at, const hero& who);
// Experience that the rules hear of with the next look at the levels.
void gained(const hero& who, int amount);
void learned(const hero& who);
// What a visit is worth to a computer's hero, from the game's own estimate.
int weighed(const hero& who, const type_point& at, int value);
// The experience of the hero who leads the winners.
int victoryExperience(const hero& who, const hero* foe, bool attacker, bool worked, int base);
// The size of a band after a week. `grown` may pass the 4,000 at which the
// game stops, and `size` is what it makes of that.
int bandGrowth(const type_point& at, int creature, int grown, int size);
// Whether a band never flees, and whether it may join this hero for nothing.
bool standsGround(const NewmapCell& band, const type_point& at);
bool joinsFree(const NewmapCell& band, const type_point& at, const hero* who);
// What the window of a band says that it would do, see TQuickCreatureWindow.
int bandStance(const NewmapCell& band, const type_point& at, const hero* who, int stance);
// The status bar or the right-click text of a map object, for the rules
// to extend. `text` is the game's own, with room for `size` bytes.
struct Glance {
    enum { Pictures = 4 };
    int kinds[Pictures], numbers[Pictures];   // the pictures of a popup, kind -1 for none
};
Glance looking(const NewmapCell* cell, const type_point& at, const hero* who, int player, bool popup,
               char* text, unsigned size);
// Whether a rule told that a fight waits on the square under the mouse.
bool fightAhead();
// Two armies from the moment they meet until all that their fight brings is
// settled, with a battle or the computer's estimate of one in between.
//
//   Encounter -- fights(0) -- fights(1) -- the fight -- fought(victor) -- fought(beaten)
//                                                    leave(side): its guest is gone
class Encounter {
    MemoryActor m_map;
    armyGroup* m_armies[COMBAT_DEFENDER + 1];
    armyGroup m_before[COMBAT_DEFENDER + 1];
    hero* m_standIns[COMBAT_DEFENDER + 1];
    int m_came[COMBAT_DEFENDER + 1], m_heroes[COMBAT_DEFENDER + 1], m_players[COMBAT_DEFENDER + 1], m_mana[COMBAT_DEFENDER + 1], m_object;
    bool m_human, m_bank, m_yields;
    hero* m_deputy;
    Encounter* m_outer;
    static Encounter* s_current;
    int handle(int side) const;
    Encounter(const Encounter&);
    void operator=(const Encounter&);
public:
    Encounter(const hero* left, const hero* right, armyGroup* attack, armyGroup* defense, int defender,
              const type_point& at);
    ~Encounter();
    // Let a stranger lead the attacker's army, who stays on the map and keeps
    // the troops and their records. Only before HeroFights, for a hero who
    // fights with the own army. NULL if that is not so.
    static hero* appoint(const hero& who, const hero& likeness, const char* name, int profession, int level, bool female);
    hero* deputy() const { return m_deputy; }
    // The hero for whom that stranger leads, NULL for any other guest.
    static hero* represented(int side);
    // Both armies are complete and `leader` goes into the fight for a side.
    void fights(int side, hero* leader);
    // A hero who led a side for this battle only is gone.
    void leave(int side);
    // Who led a side has come out of the fight. A beaten hero has `escaped`
    // to the tavern, or is off the map for good.
    void fought(int side, bool won, bool escaped);
    // An army of the encounter that is under way, none outside of one.
    static armyGroup* army(int side);
    // Its handle for the rules.
    static int troops(int side) { return s_current ? s_current->handle(side) : CatalogIdNone; }
    // A hero who exists for this battle only: who leads a band, or fights in
    // the place of another. Their handles follow those of the map's heroes.
    static hero* standIn(int side);
    static int sideOf(const hero* who);
    // One of the map's heroes who fight now, also around a fight within a fight.
    static bool fighting(int hero);
};
// Two heroes of one team meet, before the game trades spells and troops.
// False if one of them is gone afterwards.
bool heroesMeet(const hero& who, const hero& other, bool human);
// They have traded, or the person has closed the window.
void heroesMet(const hero& who, const hero& other, bool human);
// A hero has reached a level. Its primary skill and the choice of skills come
// next. `note` is a line for the level window and has room for `size` bytes.
// The caller checks that the hero still exists.
void experienceEarned(const hero& who, int amount, int kept);
// The same for an object whose right click opens a window, such as a band.
// True if a rule showed its text in place of the window.
bool described(const NewmapCell* cell, const type_point& at, const hero* who, int player);

// What the player clicked or pressed on a screen of the game. The places
// have the numbers of `screen` and `screenRole` in era/schema.py.
struct ScreenPlace {
    int screen, item, slot;
    int id, amount;       // a creature and how many, for "training"
    const char* button;   // of a rule, empty for the game's own
    const hero* who;
    const town* where;
    ScreenPlace(int screen, int item, int slot = NoRow)
        : screen(screen), item(item), slot(slot), id(CatalogIdNone), amount(0), button(""), who(NULL), where(NULL) {}
};
// The player leaves the town screen, which is still there.
void townScreenClosed(const town* site);
// A rule has started a fight behind the open town screen.
bool homeFight();
// Before the game acts on the click or the key. True if a rule took it.
// `at` is the square under the mouse for a click on the map.
bool clicked(const ScreenPlace& place, bool right, int modifiers, const type_point* at);
bool keyPressed(const ScreenPlace& place, int key, int modifiers);
// A number that depends on a hero, see `heroNumber` in era/schema.py.
int heroNumber(int what, const hero* who, int value, int base = 0, int id = CatalogIdNone, int amount = 1);
// What fights beside the troops of a hero is worth to the computer, 0 for
// nobody. Such a hero defends a town without any troops.
int companyWorth(int hero);
// The movement points of a step over a ground 0 to 9 or a road 10 to 12 with a
// rank 0 to 3 of Pathfinding, see "step" in era/schema.py. `who` may be NULL.
int stepCost(int surface, int rank, int ordinary, const hero* who);
enum { MostWorth = 20000000 };
// The worth of an army with the company of the hero who leads it.
int commandedValue(const armyGroup& group, int creatures);
// The line below a screen or, with `popup`, the box beside the mouse.
// True if a rule wrote into `text`, which holds the game's own.
bool describing(const ScreenPlace& place, bool popup, char* text, unsigned size);
// Numbers of a hero, as the rules leave them. See HeroNumber in era/schema.py.
int dailyMovement(const hero& who, bool sailing, int points);
int manaLimit(const hero& who, int points);
int nightMana(const hero& who, int points);
// As what a skill counts that the hero has learned up to Expert: 3, or 4 and 5.
int expertRank(const hero& who, int skill);
// What a Learning Stone teaches before Learning, 0 after the visit.
int adventureExperience(const hero& who, const NewmapCell& cell, const type_point& at);
// What a click on the specialty of a hero tells, and the name of a skill on
// the screens of this hero.
void specialtyNote(const hero& who, char* text, unsigned size);
void skillLabel(const hero& who, int skill, char* text, unsigned size);
// The box about a worn or packed artifact on the hero screen. True if a rule
// has added to its text.
bool artifactPopup(const hero& who, int artifact, std::string& text);
// A band that wanders over the map reaches a hero and attacks.
void bandStrikes(const type_point& at, const hero& prey, bool human);
// The words for a specialty that a rule gave to a hero. `title` holds the
// name of its subject.
void specialtyText(const hero& who, char* title, unsigned titleSize, char* text, unsigned textSize);
int castingRank(const hero& who, int school);
// The name of a hero's class by the rules, or an empty text.
void classTitle(const hero& who, char* text, unsigned size);
// A hero is offered in a tavern, or leaves a player.
void heroOffered(const hero& who, int player);
void heroLeft(const hero& who, int player, bool fled);
// Before the game's own adventure spell. True if a rule took it over.
bool spellCasting(const hero& who, int spell);
int spellCost(const hero& who, int spell, int points);
// Prices of the spell book hold while the hero reads it and in a battle.
void readBook(const hero* who);
bool pricesListed(const hero& who);
int spellPrice(const hero& who, int spell, int points);
int spellDamage(const hero& who, int spell, int damage);
// The damage before Sorcery, orbs and the hero's specialty, and what that adds.
int spellStrength(const hero& who, int spell, int damage);
int spellSpecialty(const hero& who, int spell, int bonus);
// What the hero pays for a spell in a battle, never more than there is.
int spellPayment(const hero& who, int spell, int points);
// How many things a spell makes, or which creature it calls. `who` is NULL for
// a creature's own spell. See SpellNumber in era/schema.py.
int spellExtent(int what, const hero* who, int spell, int value, int base, int power, int rank, bool ordered);
int spellMovement(const hero& who, int spell, int points);
// A hero has put on an artifact or taken it off. A copy of a hero tells nobody.
void equipped(const hero& who, int artifact, int slot, bool on);
// What a battle that begins now adds to the Power of a hero, 0 to 249.
int battlePower(const hero* who);
// A town is about to pay for a building. False if a rule has taken the town or
// its order for today away.
bool constructing(const town& site, int building);
// A town has paid for a building, whoever ordered it.
void constructed(const town& site, int building);
int diplomacy(const hero& who);
int renown(const hero& who, int strength);
// The troops of a hero, before the hero's own skills. True if a rule takes
// the place of the specialty that grows with the level.
bool troopStats(const hero& who, int creature, bool specialty, bool battle, TCreatureTypeTraits& stats);
int navigationBonus(const hero& who, int percent);
int boardingMovement(const hero& who);
}

#endif
