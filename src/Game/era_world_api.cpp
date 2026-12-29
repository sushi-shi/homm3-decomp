#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "town.h"
#include "mapcell.h"
#include "advmgr.h"
#include "cmbtmgr.h"
#include "creaturetype.h"
#include "findpath.h"
#include "adventureobjecttype.h"
#include "kb.h"
#include "winmgr.h"
#include "misc.h"
#include "era.h"
#include "era_changes.h"
#include "era_dialog.h"
#include "era_store.h"
#include "era_creatures.h"
#include "era_rule_orders.h"
#include "era_world_api.h"
#include "bridge.h"
#include "module_memory.h"
#include "state.h"

#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

// The game's side of the gate in era/world.py. Each function below is one
// member of that table. It checks its arguments against the live game and
// either answers, refuses or reports a fault. Nothing here knows which rule
// is asking or why.
namespace Era {
namespace World {
namespace {

// A fault is a mistake of the script and ends its handler.
int fault(Call& c, const char* why)
{
    strncpy(c.reply, why, sizeof(c.reply) - 1);
    return Fault;
}

// A refusal is an ordinary answer: not enough gold, no room, nobody to ask.
int refuse(Call& c, const char* why)
{
    strncpy(c.reply, why, sizeof(c.reply) - 1);
    return Refused;
}

int gone(Call& c, const char* kind)
{
    sprintf(c.reply, "this %s is not in the game", kind);
    return Fault;
}

int number(Call& c, int value)
{
    c.out[0] = value;
    c.outc = 1;
    return Done;
}

int words(Call& c, const char* text)
{
    strncpy(c.reply, text ? text : "", sizeof(c.reply) - 1);
    return Done;
}

void append(Call& c, int value)
{
    if (c.outc < int(sizeof(c.out) / sizeof(c.out[0])))
        c.out[c.outc++] = value;
}

playerData* findPlayer(int color)
{
    return gpGame && unsigned(color) < kNumPlayers ? &gpGame->player[color] : NULL;
}

hero* findHero(int id)
{
    return gpGame && unsigned(id) < kNumHeroes ? &gpGame->heroPool[id] : NULL;
}

town* findTown(int id)
{
    return gpGame && unsigned(id) < gpGame->townPool.size() ? &gpGame->townPool[id] : NULL;
}

// A map object is named by its square: x + y * 256 + z * 65536.
type_point squarePoint(int id)
{
    return type_point(id & 255, (id >> 8) & 255, (id >> 16) & 1);
}

int squareOf(int x, int y, int z)
{
    if (!gpGame || unsigned(x) >= unsigned(MAP_WIDTH) || unsigned(y) >= unsigned(MAP_HEIGHT) ||
        unsigned(z) >= unsigned(gpGame->GetNumMapLevels()) || x > 255 || y > 255)
        return -1;
    return x | (y << 8) | (z << 16);
}

NewmapCell* findObject(int id)
{
    if (id < 0 || id > 0x1ffff)
        return NULL;
    const type_point at = squarePoint(id);
    return squareOf(at.x, at.y, at.z) == id ? gpGame->get_cell(at) : NULL;
}

int colorOf(const playerData& self)
{
    return int(&self - gpGame->player);
}

int owner(int color)
{
    return unsigned(color) < kNumPlayers ? color : -1;
}

// Dialogs belong to the person at this computer during their own turn.
bool watching()
{
    return !gbInNewGameSetup && unsigned(giCurPlayer) < kNumPlayers && gpGame->IsLocalHuman(giCurPlayer);
}

#include "world_dispatch.inc"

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

int adjust(playerData& self, Call& c, int resource, int change)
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

// ------------------------------------------------------------------ Town

int townId(town& self, Call& c) { return number(c, self.id); }
int townName(town& self, Call& c) { return words(c, self.cName.c_str()); }
int townFaction(town& self, Call& c) { return number(c, self.townType); }
int townOwner(town& self, Call& c) { return number(c, owner(self.playerOwner)); }
int townVisitor(town& self, Call& c) { return number(c, findHero(self.occupyingHero) ? self.occupyingHero : -1); }
int townGarrison(town& self, Call& c) { return number(c, findHero(self.garrisonHero) ? self.garrisonHero : -1); }

int townHall(town& self, Call& c)
{
    return number(c, self.HasBuilding(HALL_CAPITOL_ID, false) ? 4 : self.HasBuilding(HALL_CITY_ID, false) ? 3
                     : self.HasBuilding(HALL_TOWN_ID, false) ? 2 : 1);
}

int townFort(town& self, Call& c)
{
    return number(c, self.HasBuilding(CASTLE_CASTLE_ID, false) ? 3 : self.HasBuilding(CASTLE_CITADEL_ID, false) ? 2
                     : self.HasBuilding(CASTLE_FORT_ID, false) ? 1 : 0);
}

int townBuilt(town& self, Call& c)
{
    if (unsigned(c.args[0]) > DWELLING_6_UPG_ID)
        return fault(c, "unknown building");
    return number(c, self.HasBuilding(c.args[0], false));
}

// ------------------------------------------------------------------ Hero

int heroId(hero& self, Call& c) { return number(c, self.id); }
int heroName(hero& self, Call& c) { return words(c, self.name); }
int heroOwner(hero& self, Call& c) { return number(c, owner(self.playerOwner)); }
int heroLevel(hero& self, Call& c) { return number(c, self.Level); }
int heroExperience(hero& self, Call& c) { return number(c, self.experience); }
int heroProfession(hero& self, Call& c) { return number(c, self.hero_class); }
int heroMana(hero& self, Call& c) { return number(c, self.mana); }
int heroMovement(hero& self, Call& c) { return number(c, self.currMobility); }

int heroManaSet(hero& self, Call& c)
{
    if (c.args[0] < 0 || c.args[0] > 9999)
        return refuse(c, "mana is 0 to 9999");
    self.mana = short(c.args[0]);
    return Done;
}

int heroMovementSet(hero& self, Call& c)
{
    if (c.args[0] < 0)
        return refuse(c, "movement cannot be negative");
    self.currMobility = c.args[0];
    return Done;
}

int heroPrimary(hero& self, Call& c)
{
    if (unsigned(c.args[0]) >= kNumPrimarySkills)
        return fault(c, "unknown primary skill");
    return number(c, self.GetPrimarySkill(c.args[0]));
}

int heroSkill(hero& self, Call& c)
{
    if (unsigned(c.args[0]) >= kNumSecSkills)
        return fault(c, "unknown secondary skill");
    return number(c, self.SSLevel[c.args[0]]);
}

int heroAddExperience(hero& self, Call& c)
{
    if (c.args[0] < 0)
        return fault(c, "experience cannot be taken away");
    if (unsigned(self.playerOwner) >= kNumPlayers)
        return refuse(c, "the hero serves nobody");
    self.GiveExperience(c.args[0]);
    return Done;
}

int heroX(hero& self, Call& c) { return number(c, self.mapX); }
int heroY(hero& self, Call& c) { return number(c, self.mapY); }
int heroZ(hero& self, Call& c) { return number(c, self.mapZ); }

// The band is split like monsters that wait on the map. The engine runs the
// whole battle, with its own hooks, before this returns.
int heroFight(hero& self, Call& c)
{
    const int player = self.playerOwner;
    if (!unitAvailable(c.args[0]) || c.args[1] <= 0)
        return fault(c, "a fight needs a creature of this map and a positive count");
    const int square = squareOf(self.mapX, self.mapY, self.mapZ);
    if (!gpAdvManager || unsigned(player) >= kNumPlayers || square < 0 || !self.heroArmy.HasCreatures())
        return refuse(c, "the hero cannot fight here");
    int count = c.args[1];
    const type_point at = squarePoint(square);
    const int winner = gpAdvManager->CombatMonsterEvent(&self, TCreatureType(c.args[0]), &count, gpGame->get_cell(at),
        at, eCreatureNone, 0, 0, eCreatureNone, 0, 0);
    return winner == COMBAT_WINNER_LEFT && self.playerOwner == player ? Done : refuse(c, "the hero did not win");
}

// ---------------------------------------------------------------- Object
// The call's id is the square. The cell alone does not know where it lies.

int objectKind(NewmapCell& self, Call& c) { return number(c, self.type); }
int objectSubtype(NewmapCell& self, Call& c) { return number(c, self.objectIndex); }
int objectX(NewmapCell&, Call& c) { return number(c, c.id & 255); }
int objectY(NewmapCell&, Call& c) { return number(c, (c.id >> 8) & 255); }
int objectZ(NewmapCell&, Call& c) { return number(c, (c.id >> 16) & 1); }
int objectSquare(NewmapCell&, Call& c) { return number(c, c.id); }

// -------------------------------------------------------------------- UI

// Pairs of a kind and a number. An odd list or an unknown kind is a fault.
bool pictures(Call& c, std::vector<type_dialog_resource>& out)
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

int show(Call& c, bool ask)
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

int __cdecl gate(Call* call)
{
    if (!call)
        return Fault;
    call->outc = 0;
    call->reply[0] = 0;
    call->reply[sizeof(call->reply) - 1] = 0;
    if (!gpGame || !running())
        return fault(*call, "no scenario is running");
    return dispatchMember(*call);
}

}
}
