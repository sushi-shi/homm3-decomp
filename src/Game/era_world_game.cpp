#include "era_world_impl.h"
#include "kb.h"
#include "winmgr.h"
#include "misc.h"
#include "adventureobjecttype.h"
#include "era_changes.h"
#include "era_dialog.h"
#include "era_store.h"
#include "era_rule_orders.h"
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


// -------------------------------------------------------------------- UI

// Pairs of a kind and a number. An odd list or an unknown kind is a fault.
static bool pictures(Call& c, std::vector<type_dialog_resource>& out)
{
    if (c.listc % 2 || c.listc > 16)
        return false;
    for (int i = 0; i < c.listc; i += 2) {
        if (c.list[i] < 0 || c.list[i] > 64)
            return false;
        addPicture(out, c.list[i], c.list[i + 1]);
    }
    return true;
}

static int show(Call& c, bool ask)
{
    std::vector<type_dialog_resource> shown;
    if (!pictures(c, shown))
        return fault(c, "pictures are up to eight pairs of a kind and a number");
    if (!watching())
        return refuse(c, "nobody is watching");
    const char* text = c.text ? c.text : "";
    if (!shown.empty())
        return showPictures(text, shown, ask, EightPictures) ? Done : Refused;
    NormalDialog(text, ask ? NORMAL_DIALOG_YESNO : NORMAL_DIALOG_DEFAULT);
    return !ask || gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT ? Done : Refused;
}

int uiMessage(Call& c)
{
    const int answer = show(c, false);
    return answer == Refused && watching() ? Done : answer;
}

int uiAsk(Call& c) { return show(c, true); }

int uiPick(Call& c)
{
    std::vector<Rules::Option> rows;
    std::string line;
    for (const char* p = c.more ? c.more : ""; ; ++p) {
        if (*p && *p != '\n') {
            line += *p;
            continue;
        }
        if (!line.empty())
            rows.push_back(Rules::Option(int(rows.size()), 0, 0, line.c_str()));
        line.erase();
        if (!*p)
            break;
    }
    if (rows.empty() || rows.size() > 64)
        return fault(c, "a list needs 1 to 64 rows");
    if (!watching())
        return refuse(c, "nobody can answer");
    const int row = Rules::selectOption(c.text ? c.text : "", rows);
    return row >= 0 ? number(c, row + 1) : refuse(c, "cancelled");
}

}
}
