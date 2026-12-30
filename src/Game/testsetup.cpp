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
        || (what == "place" && arguments == 1);
}

bool TestSetup(const std::vector<std::string>& words)
{
    i32 value[3] = {0, 0, 0};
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
    if (what == "garrison") {
        if (!gpTownManager || !gpTownManager->currTown)
            return false;
        SetStack(gpTownManager->currTown->get_army(), value[0], value[1], value[2]);
        return true;
    }
    hero* who = SetupHero();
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
    // The ground under the hero becomes a place of this class, the first of
    // its kind, which the space bar visits. On the map it still looks like
    // the ground. The hero must be the selected one: the others stand on
    // the map as objects themselves.
    if (who != gpGame->GetCurrHero())
        return false;
    gpAdvManager->MobilizeCurrHero();
    NewmapCell* cell = gpGame->get_cell(who->get_location());
    if (cell->is_trigger)
        return false;
    cell->type = TAdventureObjectType(value[0]);
    cell->is_trigger = 1;
    cell->objectIndex = 0;
    cell->extraInfo = 0;
    return true;
}
