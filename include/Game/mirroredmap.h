// The game on a mirrored random map of HD+ (rmg_mirror.h): the underground
// is the surface once more, and everything the game draws for the surface
// it repeats below, so that the two players of a pair start and go on
// alike.
//
//     drawn for                          repeated for
//     an even colour's hero, his army,   the next colour's: another hero of
//       bonus, resources, recruits         his class with as many troops
//     a town, object or bank above       the one below it
//     a week's or month's change above   the same place below
#ifndef HOMM3_MIRROREDMAP_H
#define HOMM3_MIRROREDMAP_H

#include "fixed_ints.h"
#include "heroclass.h"
#include "heroid.h"
#include "playercount.h"
#include "rmg_mirror.h"
#include "town_type.h"

class hero;

// A portal's colour is the number that joins it to others of its type.
// Whirlpools are of one colour.
const i32 WHIRLPOOL_COLOUR = 0;

struct TMirroredMap {
    TMirroredMap();

    // The game being played, set up or loaded is on a mirrored map.
    bool active;
    TMirrorPortals portals;

    // The heroes chosen in the set-up window for the map just made, by
    // colour, the computer players' too.
    bool justMade;
    THeroID chosenHeroes[kNumPlayers];

    void Clear();
    // The surface colour's twin is the next one.
    static bool IsTwin(i32 player) { return (player & MIRROR_TWIN) != 0; }

    // Whether a portal of a type (LITH_ONEWAY_EXIT ...) and colour leads
    // from one level to the other. Off a mirrored map all do; on one only
    // those the template names.
    bool Reaches(i32 objectType, i32 colour, i32 fromLevel, i32 toLevel) const;

    // The hero a player starts with, eHeroNone to draw as on other maps.
    THeroID StartingHero(i32 player, TTownType town) const;
    // The hero the tavern offers a player in the week's draw; eHeroNone to
    // draw as on other maps.
    THeroID Recruit(i32 player, i32 excludedClass, bool firstOffer,
                    i32 preferredClass);

    // SetRandomHeroArmies asks for the two rolls that decide whether a hero
    // has a second and a third stack here.
    enum EArmyStack { SECOND_STACK, THIRD_STACK, ROLLED_STACKS };
    i32 ArmyRoll(EArmyStack stack);
    // Before a player's weekly draw.
    void BeginRecruits(i32 player);
    // After it: the twin's recruits get the troops of the first ones.
    void EndRecruits(i32 player);

    // Start of a game: the twins' resources and their heroes' armies, then
    // all objects and towns of the underground.
    void MirrorPlayers();
    void MirrorObjects();
    // Gives the town below an unowned one its growth and garrison.
    void MirrorNeutralTown(i32 townId);

private:
    // The rolls are free, noted for the twin, or the ones noted.
    enum EArmyRolls { ROLLS_FREE, ROLLS_NOTED, ROLLS_REPEATED };
    EArmyRolls m_rolls;
    // The tavern's offer whose rolls are asked for now. MirrorArmy notes its
    // hero's in the first offer's place.
    enum { NO_OFFER = -1, FIRST_OFFER, NOTED_OFFERS = 2 };
    i32 m_recruit;
    i32 m_noted[NOTED_OFFERS][ROLLED_STACKS];
    // What is noted for a hero whose army is there already: the lowest and
    // the highest number a roll can give.
    enum { ROLL_WITH_STACK = 1, ROLL_WITHOUT_STACK = 100 };

    void MirrorArmy(hero& first, hero& twin);
};

extern TMirroredMap gMirroredMap;

#endif
