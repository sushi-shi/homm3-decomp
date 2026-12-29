#include "era_world_impl.h"
#include "adventureobjecttype.h"
#include "era_changes.h"
#include "era_store.h"
#include "bridge.h"
#include "module_memory.h"
#include "state.h"

#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

namespace Era {
namespace World {

// ------------------------------------------------------------------ Game

int gameDay(Call& c) { return number(c, gpGame->get_current_turn()); }
int gameWeekday(Call& c) { return number(c, gpGame->day); }
int gameWeek(Call& c) { return number(c, gpGame->week); }
int gameMonth(Call& c) { return number(c, gpGame->month); }
int gameDifficulty(Call& c) { return number(c, gpGame->sSetup.difficulty); }
int gameCurrent(Call& c) { return number(c, owner(giCurPlayer)); }
int gamePlayer(Call& c) { return number(c, owner(c.args[0])); }
int gameHero(Call& c) { return number(c, findHero(c.args[0]) ? c.args[0] : -1); }
int gameTown(Call& c) { return number(c, findTown(c.args[0]) ? c.args[0] : -1); }

int gameObject(Call& c)
{
    const int id = squareOf(c.args[0], c.args[1], c.args[2]);
    const NewmapCell* cell = findObject(id);
    return number(c, cell && cell->type != NOTHING ? id : -1);
}

int gameRoll(Call& c)
{
    const int low = c.args[0], high = c.args[1];
    if (c.preview)
        return fault(c, "a hint or an estimate cannot draw from the random stream");
    if (high < low || __int64(high) - low >= INT_MAX)
        return fault(c, "invalid random range");
    return number(c, high == low ? low : Random(low, high));
}

int gameStored(Call& c)
{
    if (!Store::validName(c.text) || !Store::validOwner(c.args[1], c.args[2]))
        return fault(c, "unknown saved field or owner");
    return number(c, Store::get(c.text, c.args[1], c.args[2]));
}

int gameStore(Call& c)
{
    if (!Store::validName(c.text) || !Store::validOwner(c.args[1], c.args[2]))
        return fault(c, "unknown saved field or owner");
    return Store::set(c.text, c.args[1], c.args[2], c.args[3]) ? Done : refuse(c, "the saved game is full");
}


// ---------------------------------------------------------------- Player

int playerColor(playerData& self, Call& c) { return number(c, colorOf(self)); }
int playerHuman(playerData& self, Call& c) { return number(c, gpGame->IsHuman(colorOf(self))); }
int playerAlive(playerData& self, Call& c) { return number(c, !gpGame->playerDead[colorOf(self)]); }
int playerTeam(playerData& self, Call& c) { return number(c, gpGame->sMapHeader.teamInfo[colorOf(self)]); }

int playerTowns(playerData& self, Call& c)
{
    const int color = colorOf(self);
    for (int i = 0; i < self.numTowns; ++i) {
        const town* site = findTown(self.towns[i]);
        if (site && site->playerOwner == color)
            append(c, site->id);
    }
    return Done;
}

int playerHeroes(playerData& self, Call& c)
{
    const int color = colorOf(self);
    for (int i = 0; i < self.numHeroes; ++i) {
        const hero* who = findHero(self.heroes[i]);
        if (who && who->playerOwner == color)
            append(c, who->id);
    }
    return Done;
}

int playerResource(playerData& self, Call& c)
{
    Wallet wallet;
    if (unsigned(c.args[0]) > NUM_RESOURCES)
        return fault(c, "unknown resource");
    if (!snapshotWallet(wallet, colorOf(self)))
        return number(c, 0);
    return number(c, wallet.resources[c.args[0]]);
}

int playerAllied(playerData& self, Call& c)
{
    return number(c, findPlayer(c.args[0]) && gpGame->OnSameTeam(colorOf(self), c.args[0]));
}

static int adjust(playerData& self, Call& c, int resource, int change)
{
    Wallet wallet;
    ResourceDelta delta = {{0}};
    if (unsigned(resource) > NUM_RESOURCES)
        return fault(c, "unknown resource");
    if (!snapshotWallet(wallet, colorOf(self)))
        return refuse(c, "the player has left the game");
    delta.change[resource] = change;
    if (!canAdjust(wallet, delta) || !fitsState(walletRows(wallet, delta)))
        return refuse(c, change < 0 ? "the player has less" : "the stock would pass the limit");
    applyChange(wallet, delta);
    return Done;
}

int playerGive(playerData& self, Call& c)
{
    if (c.args[1] < 0)
        return fault(c, "give a positive amount, or use take");
    return adjust(self, c, c.args[0], c.args[1]);
}

int playerTake(playerData& self, Call& c)
{
    if (c.args[1] < 0)
        return fault(c, "take a positive amount, or use give");
    return adjust(self, c, c.args[0], -c.args[1]);
}

}
}
