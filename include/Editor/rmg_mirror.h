// The mirrored random maps of HD+: what the generator and the game share.
#ifndef HOMM3_RMG_MIRROR_H
#define HOMM3_RMG_MIRROR_H

#include "fixed_ints.h"
#include "heroclass.h"
#include "heroid.h"
#include "mapformat.h"
#include "town_type.h"

// A template whose folder and own name both start with one of these words
// gives a mirrored map: _mir, mir, mt, or an h and a digit in a name of at
// least three letters.
//
// The generator makes such a map on one level for half the players and
// writes it twice, the second time as the underground, which so is no cave
// but the same land again. Each colour of an even number has the next one
// below it:
//
//        surface                    underground
//     +-------------+            +-------------+
//     | R     t     |            | B     t     |     R red, B blue: towns of
//     |    1        |            |    2        |       one type at one place
//     |          2  |            |          1  |     t a neutral town, twice
//     |  T     3    |            |  G     4    |     1..4 portals: the ways
//     |      4      |            |      3      |       across join the zone
//     +-------------+            +-------------+       of 1 to that of 1
//
// Only the objects that have an owner, a prisoner or a way across differ.
// A connection of the template to no zone (-1) is a way across: its border
// guard column names what stands above and what stands below.
bool IsMirrorTemplateName(const char* name);

// How often a mirrored map has its level, each object and each player the
// generator makes. A player's twin is the next colour, always an odd one.
const i32 MIRROR_COPIES = 2;
const i32 MIRROR_TWIN = 1;

// One-way portals and two-way ones have eight colours each.
const i32 kNumMirrorPortalColours = 8;

// The colours of the portals that lead across, one bit each. The other
// portals and the whirlpools of a mirrored map keep to their level.
struct TMirrorPortals {
    u32 entrances;
    u32 exits;
    u32 twoWay;

    TMirrorPortals() : entrances(0), exits(0), twoWay(0) {}
    // A colour without a bit counts as one that leads across.
    enum { COLOUR_BITS = 32 };
    static bool Has(u32 colours, i32 colour)
    {
        return colour >= COLOUR_BITS || ((colours >> colour) & 1) != 0;
    }
    // The entrances of a colour without exits lead to each other. The
    // templates of HD use the one-way portals this way, as eight more kinds
    // of two-way ones.
    bool JoinsEntrances(i32 colour) const
    {
        return Has(entrances, colour) && !Has(exits, colour);
    }
};

// The heroes HD+ keeps out of a mirrored map's draws, in the four lists it
// falls back on in this order when no other hero is left. (Its lists also
// name heroes of Horn of the Abyss.)
const i32 MIRROR_BARRED_LISTS = 4;
struct TMirrorBarredHeroes {
    const THeroID* heroes;
    i32 count;
};
extern const TMirrorBarredHeroes g_mirrorBarredHeroes[MIRROR_BARRED_LISTS];

// The heroes free for a draw, and how many each class has.
class TMirrorHeroPool {
public:
    TMirrorHeroPool() { Clear(); }
    void Clear();
    void Offer(THeroID hero);
    // Takes a hero out, when it is still in.
    void Take(THeroID hero);
    // Takes out a hero a player starts with. It counts off its class even
    // when it was out already.
    void Reserve(THeroID hero);
    void BarHeroes();
    bool IsFree(i32 hero) const { return m_free[hero]; }
    i32 CountOf(i32 heroClass) const { return m_counts[heroClass]; }

private:
    bool m_free[kNumHeroes];
    u8 m_counts[kNumHeroClasses];
};

// The prisoners of a mirrored map. Every prison above gets a hero, and its
// twin below another one of the same class.
class TMirrorPrisoners {
public:
    TMirrorPrisoners();
    // The heroes the players chose are not for prisons.
    void Reserve(THeroID hero) { m_pool.Reserve(hero); }
    // A player's zone has a town of this type.
    void AddPlayerTown(TTownType town);
    // Two draws; eHeroNone when no class has heroes enough. A class keeps
    // three heroes and one more for each player's town of its type.
    THeroID Draw();
    // The hero in the prison below this one's; eHeroNone when there was no
    // second one, which makes it a prison with a random hero.
    THeroID TwinOf(THeroID hero) const;

private:
    // What a class keeps of its heroes, before the hero above is drawn and
    // before his twin is.
    enum { HEROES_KEPT = 3, HEROES_KEPT_FROM_TWIN = HEROES_KEPT - 1 };
    THeroID Draw(i32 heroClass);

    TMirrorHeroPool m_pool;
    u8 m_playerTowns[kNumTownTypes];
    THeroID m_twins[kNumHeroes];
};

#endif
