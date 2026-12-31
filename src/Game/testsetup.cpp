// The test driver's "setup" command (testdriver.h, docs/hd-testing.md):
// puts the running game into a state a script could only reach by long
// play, such as a hero with artifacts or a town of another type. All of it
// is state a saved game keeps, except that a town's new buildings come when
// the town is opened: the scripts that make saved games for other tests
// use it, and both our game and the HD mod go on from what they saved.
#include "testdriver.h"

#include <stdlib.h>
#include <string.h>

#include "advmgr.h"
#include "game.h"
#include "hero.h"
#include "mapcell.h"
#include "town.h"
#include "townmgr.h"
#include "townmgr_globals.h"

namespace {

// A setup line and its numbers:
//
//   setup  foe  HERO  X  Y  LEVEL
//   0      1    2     3  4  5       the words
//               0     1  2  3       the numbers
const size_t kKindWord = 1;
const size_t kFirstNumberWord = 2;

// The place of each number, by the kind of setup, and how many numbers it
// takes. Where the last one may be left out, its place is also the least
// that must be given.
enum ESetupNumber {
    // town, claim, see, class and mana take one.
    SETUP_SINGLE_NUMBERS = 1,
    SETUP_TOWN_TYPE = 0,
    SETUP_CLAIM_TOWN = 0,
    SETUP_SEE_LEVEL = 0,
    SETUP_CLASS_ID = 0,
    SETUP_MANA_POINTS = 0,

    SETUP_ARTIFACT_ID = 0,
    SETUP_ARTIFACT_SLOT,
    SETUP_ARTIFACT_SPELL,
    SETUP_ARTIFACT_NUMBERS,

    // army and garrison
    SETUP_STACK_SLOT = 0,
    SETUP_STACK_CREATURE,
    SETUP_STACK_COUNT,
    SETUP_STACK_NUMBERS,

    SETUP_PLACE_TYPE = 0,
    SETUP_PLACE_DATA,
    SETUP_PLACE_NUMBERS,

    SETUP_SKILL_ID = 0,
    SETUP_SKILL_LEVEL,
    SETUP_SKILL_HERO,
    SETUP_SKILL_NUMBERS,

    SETUP_OFFER_PLACE = 0,
    SETUP_OFFER_HERO,
    SETUP_OFFER_NUMBERS,

    SETUP_MOVE_X = 0,
    SETUP_MOVE_Y,
    SETUP_MOVE_LEVEL,
    SETUP_MOVE_NUMBERS,

    SETUP_FOE_HERO = 0,
    SETUP_FOE_X,
    SETUP_FOE_Y,
    SETUP_FOE_LEVEL,
    SETUP_FOE_NUMBERS,

    SETUP_MOST_NUMBERS = SETUP_FOE_NUMBERS
};

// The hero the setup acts on: the one visiting the open town, else the
// hero selected on the map.
hero* SetupHero()
{
    if (gpTownManager && gpTownManager->currTown
        && gpTownManager->currTown->occupyingHero != eHeroNone)
        return gpGame->GetHero(gpTownManager->currTown->occupyingHero);
    return gpGame->GetCurrHero();
}

void SetStack(armyGroup& army, i32 slot, i32 creature, i32 count)
{
    army.armies[slot] = TCreatureType(creature);
    army.numTroops[slot] = count;
}

} // namespace

bool TestSetupIsKnown(const std::vector<std::string>& words)
{
    if (words.size() < kFirstNumberWord)
        return false;
    for (size_t i = kFirstNumberWord; i < words.size(); ++i) {
        if (words[i] != "pack" && words[i].find_first_not_of("0123456789")
                != std::string::npos)
            return false;
    }
    const std::string& what = words[kKindWord];
    const size_t arguments = words.size() - kFirstNumberWord;
    return (what == "town" && arguments == SETUP_SINGLE_NUMBERS)
        || (what == "artifact" && arguments >= SETUP_ARTIFACT_SPELL
            && arguments <= SETUP_ARTIFACT_NUMBERS)
        || ((what == "army" || what == "garrison")
            && arguments == SETUP_STACK_NUMBERS)
        || (what == "class" && arguments == SETUP_SINGLE_NUMBERS)
        || (what == "place" && arguments >= SETUP_PLACE_DATA
            && arguments <= SETUP_PLACE_NUMBERS)
        || (what == "skill" && arguments >= SETUP_SKILL_HERO
            && arguments <= SETUP_SKILL_NUMBERS)
        || (what == "offer" && arguments == SETUP_OFFER_NUMBERS)
        || ((what == "mana" || what == "claim" || what == "see")
            && arguments == SETUP_SINGLE_NUMBERS)
        || (what == "move" && arguments == SETUP_MOVE_NUMBERS)
        || (what == "foe" && arguments == SETUP_FOE_NUMBERS);
}

bool TestSetup(const std::vector<std::string>& words)
{
    i32 value[SETUP_MOST_NUMBERS] = {0, 0, 0, 0};
    for (size_t i = kFirstNumberWord; i < words.size(); ++i)
        value[i - kFirstNumberWord] = atoi(words[i].c_str());
    if (!gpGame)
        return false;
    const std::string& what = words[kKindWord];
    if (what == "town") {
        // Every town of the player becomes this type; opening one then
        // builds all of it.
        playerData* player = gpGame->GetLocalPlayer();
        for (i32 i = 0; i < player->numTowns; ++i)
            gpGame->GetTown(player->towns[i])->townType =
                static_cast<i8>(value[SETUP_TOWN_TYPE]);
        townCheat = true;
        return true;
    }
    if (what == "claim") {
        // A town no computer player's hero stands in, for Town Portal.
        if (value[SETUP_CLAIM_TOWN] < 0
            || value[SETUP_CLAIM_TOWN] >= static_cast<i32>(gpGame->townPool.size())
            || gpGame->GetTown(value[SETUP_CLAIM_TOWN])->occupyingHero != eHeroNone)
            return false;
        gpGame->ClaimTown(value[SETUP_CLAIM_TOWN], giCurPlayer, false, false);
        return true;
    }
    if (what == "offer") {
        // A free hero in this place of the tavern, with an army of their own.
        if (value[SETUP_OFFER_PLACE] < 0
            || value[SETUP_OFFER_PLACE] >= playerData::TAVERN_RECRUIT_COUNT
            || value[SETUP_OFFER_HERO] < 0 || value[SETUP_OFFER_HERO] >= kNumHeroes
            || gpGame->heroAllocInfo[value[SETUP_OFFER_HERO]]
                != hero::HERO_AVAILABILITY_FREE)
            return false;
        THeroID& offered = gpGame->GetLocalPlayer()->recruits[value[SETUP_OFFER_PLACE]];
        if (offered != eHeroNone)
            gpGame->heroAllocInfo[offered] = hero::HERO_AVAILABILITY_FREE;
        offered = THeroID(value[SETUP_OFFER_HERO]);
        gpGame->heroAllocInfo[offered] = hero::HERO_AVAILABILITY_RESERVED;
        gpGame->SetRandomHeroArmies(offered, false, false);
        return true;
    }
    if (what == "see") {
        // One level of the map, all of it.
        if (value[SETUP_SEE_LEVEL] < 0
            || value[SETUP_SEE_LEVEL] >= gpGame->GetNumMapLevels())
            return false;
        gpGame->SetVisibility(MAP_WIDTH / 2, MAP_HEIGHT / 2, value[SETUP_SEE_LEVEL],
                              giCurPlayer, MAP_WIDTH, false);
        return true;
    }
    if (what == "foe") {
        // Another player's hero to another place on the map.
        type_point point(static_cast<i16>(value[SETUP_FOE_X]),
                         static_cast<i16>(value[SETUP_FOE_Y]),
                         static_cast<i16>(value[SETUP_FOE_LEVEL]));
        if (value[SETUP_FOE_HERO] < 0 || value[SETUP_FOE_HERO] >= kNumHeroes
            || !point.is_valid() || gpGame->get_cell(point)->type == HERO)
            return false;
        hero& foe = gpGame->heroPool[value[SETUP_FOE_HERO]];
        if (foe.playerOwner < 0 || foe.playerOwner == giCurPlayer)
            return false;
        foe.restore_cell();
        foe.mapX = point.x;
        foe.mapY = point.y;
        foe.mapZ = point.z;
        foe.obscure_cell();
        return true;
    }
    if (what == "garrison") {
        if (!gpTownManager || !gpTownManager->currTown)
            return false;
        SetStack(gpTownManager->currTown->get_army(), value[SETUP_STACK_SLOT],
                 value[SETUP_STACK_CREATURE], value[SETUP_STACK_COUNT]);
        return true;
    }
    hero* who = SetupHero();
    if (what == "skill" && words.size() > kFirstNumberWord + SETUP_SKILL_HERO)
        who = value[SETUP_SKILL_HERO] >= 0 && value[SETUP_SKILL_HERO] < kNumHeroes
            ? &gpGame->heroPool[value[SETUP_SKILL_HERO]]
            : NULL;
    if (!who)
        return false;
    if (what == "artifact") {
        type_artifact artifact;
        artifact.type = TArtifact(value[SETUP_ARTIFACT_ID]);
        // The third number is the spell of a scroll.
        if (words.size() > kFirstNumberWord + SETUP_ARTIFACT_SPELL)
            artifact.spell = SpellID(value[SETUP_ARTIFACT_SPELL]);
        if (words[kFirstNumberWord + SETUP_ARTIFACT_SLOT] == "pack")
            return who->add_to_backpack(artifact);
        // Worn there already, as a hero's spell book may be: nothing to do.
        if (value[SETUP_ARTIFACT_SLOT] >= 0 && value[SETUP_ARTIFACT_SLOT] < kNumArtifactSlots
            && who->get_artifact(TArtifactSlot(value[SETUP_ARTIFACT_SLOT])).type
                == artifact.type)
            return true;
        return who->equip_artifact(artifact, TArtifactSlot(value[SETUP_ARTIFACT_SLOT]));
    }
    if (what == "army") {
        SetStack(who->heroArmy, value[SETUP_STACK_SLOT], value[SETUP_STACK_CREATURE],
                 value[SETUP_STACK_COUNT]);
        return true;
    }
    if (what == "class") {
        // An evil hero offers creatures at the altar, a good one
        // artifacts.
        who->hero_class = THeroClass(value[SETUP_CLASS_ID]);
        return true;
    }
    if (what == "skill") {
        // A secondary skill to this level, from the one the hero has.
        if (value[SETUP_SKILL_ID] < 0 || value[SETUP_SKILL_ID] >= kNumSecSkills
            || value[SETUP_SKILL_LEVEL] < who->SSLevel[value[SETUP_SKILL_ID]]
            || value[SETUP_SKILL_LEVEL] > eMasteryExpert)
            return false;
        who->GiveSS(value[SETUP_SKILL_ID],
                    value[SETUP_SKILL_LEVEL] - who->SSLevel[value[SETUP_SKILL_ID]]);
        return true;
    }
    if (what == "mana") {
        who->mana = static_cast<i16>(value[SETUP_MANA_POINTS]);
        return true;
    }
    if (what == "move") {
        // The selected hero to another place, as a spell takes them there.
        type_point point(static_cast<i16>(value[SETUP_MOVE_X]),
                         static_cast<i16>(value[SETUP_MOVE_Y]),
                         static_cast<i16>(value[SETUP_MOVE_LEVEL]));
        if (who != gpGame->GetCurrHero() || !point.is_valid()
            || gpGame->get_cell(point)->type != NOTHING)
            return false;
        gpAdvManager->TeleportTo(who, point, "telptout.wav", false, true, false);
        return true;
    }
    // The ground under the hero becomes a place of this class, the first of
    // its kind, with the second number as its own data. The space bar
    // visits it; on the map it still looks like the ground. The hero must
    // be the selected one: the others stand on the map as objects
    // themselves.
    if (who != gpGame->GetCurrHero())
        return false;
    gpAdvManager->MobilizeCurrHero();
    NewmapCell* cell = gpGame->get_cell(who->get_location());
    if (cell->is_trigger)
        return false;
    const i16 firstOfItsKind = 0;
    cell->type = TAdventureObjectType(value[SETUP_PLACE_TYPE]);
    cell->is_trigger = true;
    cell->objectIndex = firstOfItsKind;
    cell->extraInfo = value[SETUP_PLACE_DATA];
    return true;
}
