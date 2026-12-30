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
    if (words.size() < 2)
        return false;
    for (size_t i = 2; i < words.size(); ++i) {
        if (words[i] != "pack" && words[i].find_first_not_of("0123456789")
                != std::string::npos)
            return false;
    }
    const std::string& what = words[1];
    const size_t arguments = words.size() - 2;
    return (what == "town" && arguments == 1)
        || (what == "artifact" && arguments >= 2 && arguments <= 3)
        || ((what == "army" || what == "garrison") && arguments == 3)
        || (what == "class" && arguments == 1)
        || (what == "place" && arguments >= 1 && arguments <= 2)
        || (what == "skill" && arguments >= 2 && arguments <= 3)
        || (what == "offer" && arguments == 2)
        || ((what == "mana" || what == "claim" || what == "see")
            && arguments == 1)
        || (what == "move" && arguments == 3)
        || (what == "foe" && arguments == 4);
}

bool TestSetup(const std::vector<std::string>& words)
{
    i32 value[4] = {0, 0, 0, 0};
    for (size_t i = 2; i < words.size(); ++i)
        value[i - 2] = atoi(words[i].c_str());
    if (!gpGame)
        return false;
    const std::string& what = words[1];
    if (what == "town") {
        // Every town of the player becomes this type; opening one then
        // builds all of it.
        playerData* player = gpGame->GetLocalPlayer();
        for (i32 i = 0; i < player->numTowns; ++i)
            gpGame->GetTown(player->towns[i])->townType =
                static_cast<i8>(value[0]);
        townCheat = true;
        return true;
    }
    if (what == "claim") {
        // A town no computer player's hero stands in, for Town Portal.
        if (value[0] < 0 || value[0] >= static_cast<i32>(gpGame->townPool.size())
            || gpGame->GetTown(value[0])->occupyingHero != eHeroNone)
            return false;
        gpGame->ClaimTown(value[0], giCurPlayer, false, false);
        return true;
    }
    if (what == "offer") {
        // A free hero in this place of the tavern, with an army of their own.
        if (value[0] < 0 || value[0] >= playerData::TAVERN_RECRUIT_COUNT
            || value[1] < 0 || value[1] >= kNumHeroes
            || gpGame->heroAllocInfo[value[1]] != hero::HERO_AVAILABILITY_FREE)
            return false;
        THeroID& offered = gpGame->GetLocalPlayer()->recruits[value[0]];
        if (offered != eHeroNone)
            gpGame->heroAllocInfo[offered] = hero::HERO_AVAILABILITY_FREE;
        offered = THeroID(value[1]);
        gpGame->heroAllocInfo[offered] = hero::HERO_AVAILABILITY_RESERVED;
        gpGame->SetRandomHeroArmies(offered, false, false);
        return true;
    }
    if (what == "see") {
        // One level of the map, all of it.
        if (value[0] < 0 || value[0] >= gpGame->GetNumMapLevels())
            return false;
        gpGame->SetVisibility(MAP_WIDTH / 2, MAP_HEIGHT / 2, value[0],
                              giCurPlayer, MAP_WIDTH, false);
        return true;
    }
    if (what == "foe") {
        // Another player's hero to another place on the map.
        type_point point(static_cast<i16>(value[1]), static_cast<i16>(value[2]),
                         static_cast<i16>(value[3]));
        if (value[0] < 0 || value[0] >= kNumHeroes || !point.is_valid()
            || gpGame->get_cell(point)->type == HERO)
            return false;
        hero& foe = gpGame->heroPool[value[0]];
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
        SetStack(gpTownManager->currTown->get_army(), value[0], value[1], value[2]);
        return true;
    }
    hero* who = SetupHero();
    if (what == "skill" && words.size() > 4)
        who = value[2] >= 0 && value[2] < kNumHeroes ? &gpGame->heroPool[value[2]]
                                                     : NULL;
    if (!who)
        return false;
    if (what == "artifact") {
        type_artifact artifact;
        artifact.type = TArtifact(value[0]);
        // The third number is the spell of a scroll.
        if (words.size() > 4)
            artifact.spell = SpellID(value[2]);
        if (words[3] == "pack")
            return who->add_to_backpack(artifact, -1);
        // Worn there already, as a hero's spell book may be: nothing to do.
        if (value[1] >= 0 && value[1] < kNumArtifactSlots
            && who->get_artifact(TArtifactSlot(value[1])).type == artifact.type)
            return true;
        return who->equip_artifact(artifact, TArtifactSlot(value[1]));
    }
    if (what == "army") {
        SetStack(who->heroArmy, value[0], value[1], value[2]);
        return true;
    }
    if (what == "class") {
        // An evil hero offers creatures at the altar, a good one
        // artifacts.
        who->hero_class = THeroClass(value[0]);
        return true;
    }
    if (what == "skill") {
        // A secondary skill to this level, from the one the hero has.
        if (value[0] < 0 || value[0] >= kNumSecSkills
            || value[1] < who->SSLevel[value[0]] || value[1] > eMasteryExpert)
            return false;
        who->GiveSS(value[0], value[1] - who->SSLevel[value[0]]);
        return true;
    }
    if (what == "mana") {
        who->mana = static_cast<i16>(value[0]);
        return true;
    }
    if (what == "move") {
        // The selected hero to another place, as a spell takes them there.
        type_point point(static_cast<i16>(value[0]), static_cast<i16>(value[1]),
                         static_cast<i16>(value[2]));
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
    cell->type = TAdventureObjectType(value[0]);
    cell->is_trigger = 1;
    cell->objectIndex = 0;
    cell->extraInfo = value[1];
    return true;
}
