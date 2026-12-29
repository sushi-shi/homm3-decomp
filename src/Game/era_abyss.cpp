// The warehouses, the Colosseum of the Magi and the Gazebo.
#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "town.h"
#include "mapcell.h"
#include "textresource.h"
#include "kb.h"
#include "winmgr.h"
#include "era.h"
#include "era_abyss.h"
#include "era_cells.h"
#include "era_mithril.h"
#include "era_spell_market.h"
#include "bridge.h"
#include "state.h"

#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

namespace Era {
namespace {
enum { Bars = 7, Kinds = 8, GoldUnit = 500 };

// The square of a warehouse:
//
//     31      22        13 12        5 4    0
//     +--------+-----------+----------+------+
//     |        |  amount   | visitors | kind |
//     +--------+-----------+----------+------+
enum { KindMask = 0x1f, AmountShift = 13, AmountMask = 0x3ff };
const unsigned int Kept = 0xff80001f;

// wog_RMG_CustomizeObjectProperties.json, "142" and "144".
const char* const g_warehouses[Kinds] = {
    "Warehouse of Wood", "Warehouse of Mercury", "Warehouse of Ore", "Warehouse of Sulfur",
    "Warehouse of Crystal", "Warehouse of Gem", "Warehouse of Gold", "Warehouse of Mithril"
};
const char g_stock[] = "\n\nThe warehouse keeper announces: \"My lord, I have worked hard to provide you with these "
    "resources, and come back for the next batch next week\".";
const char g_noStock[] = "\n\nThe warehouse owner apologizes: \"Unfortunately, Milord, there are no resources at the "
    "moment, come back next week\".";
const char g_arena[] = "\n\nThere are exhibition performances at the Colosseum today. You enter the arena and delight "
    "the audience with a demonstration of your magical talents. As a prize, you are offered one of the newest teaching "
    "aids - a true magician must keep up with the achievements of science.";
const char g_arenaSeen[] = "\n\nThe manager of the Colosseum, recognizing you, bows, but is in no hurry to let you into "
    "the arena. \"Your place is not among the candidates, but in the judges' box!\"";
const char g_knight[] = "\n\nAn elderly knight emerges from the gazebo. \"I will teach you everything I know, it will "
    "help you in your travels. However, I will note that a small donation to the League of Knights in Retirement will "
    "be required. A thousand coins will be enough.\"";
const char g_knightPoor[] = "\n\nAn elderly knight emerges from the gazebo. \"I will teach you everything I know, it "
    "will help you in your travels. However, I will note that a small donation to the League of Knights in Retirement "
    "will be required. If you scrape together a thousand coins, come.\"";
const char g_knightSeen[] = "\n\nA mighty snore can be heard from the gazebo. Apparently, the League has already put "
    "your donation to good use.";

int contents(int kind)
{
    switch (kind) {
    case WOOD:
    case ORE:
        return 10;
    case MERCURY:
    case SULFUR:
    case CRYSTAL:
    case GEMS:
        return 6;
    case GOLD:
        return 4;
    case Bars:
        return 2;
    }
    return 0;
}

std::string titled(const NewmapCell* cell, const char* text)
{
    const char* name = abyssName(cell->type, cell->objectIndex);
    return std::string("{") + (name ? name : "") + "}" + text;
}

void tell(const NewmapCell* cell, const char* text)
{
    NormalDialog(titled(cell, text).c_str(), NORMAL_DIALOG_DEFAULT);
}

}

// Spell Markets have a separate field. The other two kinds share an
// array, with Colosseums at even place numbers and Gazebos at odd ones.
int abyssVisitKey(const NewmapCell& entrance, int heroId)
{
    const int place = entrance.objectIndex == SpellMarket ? entrance.extraInfo :
        entrance.extraInfo * 2 + (entrance.objectIndex == Gazebo);
    return place * 256 + heroId;
}

const char* abyssMessage(int kind, int index)
{
    if (kind == Colosseum)
        return index == 0 ? g_arena : g_arenaSeen;
    return index == 0 ? g_knight : index == 1 ? g_knightSeen : g_knightPoor;
}

// 0x10004110
void visitWarehouse(hero* who, NewmapCell* cell, bool human)
{
    if (!plugins() || cell->type != Warehouse)
        return;
    const int kind = warehouseKind(cell), amount = emptyWarehouse(cell, who->playerOwner);
    if (!human)
        return;
    if (!amount)
        tell(cell, g_noStock);
    else if (kind == Bars)
        showMithril(titled(cell, g_stock).c_str(), amount, std::vector<type_dialog_resource>(), false);
    else
        NormalDialog(titled(cell, g_stock).c_str(), NORMAL_DIALOG_DEFAULT, -1, -1, kind, amount);
}

const char* abyssName(int type, int kind)
{
    if (type == Warehouse && unsigned(kind) < Kinds)
        return g_warehouses[kind];
    if (type == AbyssPlace && kind == Colosseum)
        return "Colosseum of the Magi";
    if (type == AbyssPlace && kind == Gazebo)
        return "Gazebo";
    return NULL;
}

// 0x10003FF0. Without Mithril in the game its warehouse holds gold.
void prepareAbyss(NewmapCell* cell, int number)
{
    if (!plugins())
        return;
    if (cell->type != Warehouse) {
        cell->extraInfo = number;
        if (cell->objectIndex == SpellMarket)
            stockMarket(cell);
        return;
    }
    const int kind = cell->objectIndex == Bars && !handles(onMithrilFind) ? int(GOLD) : cell->objectIndex & KindMask;
    cell->extraInfo = kind | contents(kind) << AmountShift;
}

// 0x10004090, 0x1002C1D0. The visitors are forgotten too.
void refillAbyss(NewmapCell* cell)
{
    if (!plugins() || !cell->is_trigger)
        return;
    if (cell->type == AbyssPlace && cell->objectIndex == SpellMarket)
        stockMarket(cell);
    else if (cell->type == Warehouse)
        cell->extraInfo = (cell->extraInfo & Kept) | contents(warehouseKind(cell)) << AmountShift;
}

int warehouseKind(const NewmapCell* cell) { return cell->extraInfo & KindMask; }

int warehouseStock(const NewmapCell* cell)
{
    const int amount = cell->extraInfo >> AmountShift & AmountMask;
    return warehouseKind(cell) == GOLD ? amount * GoldUnit : amount;
}

int emptyWarehouse(NewmapCell* cell, int player)
{
    const int kind = warehouseKind(cell), amount = warehouseStock(cell);
    cell->SetCellVisited(player);
    cell->extraInfo &= ~(AmountMask << AmountShift);
    if (!amount || unsigned(player) >= kNumPlayers)
        return 0;
    if (kind == Bars) {
        const int now = read(Mithril, player);
        store(Mithril, player, now > INT_MAX - amount ? INT_MAX : now + amount);
    } else if (kind < NUM_RESOURCES)
        gpGame->player[player].resources[kind] += amount;
    return amount;
}

// Blocked squares identify the same object but only its entrance stores
// the number of the place or the warehouse's stock and visitor flags.
static const NewmapCell* abyssEntrance(const NewmapCell* cell)
{
    if (cell->is_trigger)
        return cell;
    const NewfullMap& map = gpGame->worldMap;
    if (unsigned(cell->object_type_index) >= map.Objects.size())
        return NULL;
    const CObject& object = map.Objects[cell->object_type_index];
    if (object.TypeID >= map.ObjectTypes.size() || object.z >= gpGame->GetNumMapLevels())
        return NULL;
    const type_point at = object.get_trigger();
    if (at.x < 0 || at.y < 0)
        return NULL;
    const NewmapCell* entrance = gpGame->get_cell(at);
    if (entrance->object_type_index != cell->object_type_index || !canUncover(entrance) ||
        entrance->get_map_object() != cell->type || entrance->objectIndex != cell->objectIndex ||
        !entrance->cell_is_trigger())
        return NULL;
    return entrance;
}

bool abyssHint(char* buffer, const NewmapCell* cell, const hero* who, int player, bool popup)
{
    const bool market = cell->type == AbyssPlace && cell->objectIndex == SpellMarket;
    const char* name = !plugins() ? NULL : market ? marketName(cell) : abyssName(cell->type, cell->objectIndex);
    if (!name)
        return false;
    strcpy(buffer, name);
    if (market) {
        strcat(buffer, popup ? "\n" : " ");
        strcat(buffer, marketHint(cell));
    }
    const NewmapCell* entrance = abyssEntrance(cell);
    if (!entrance)
        return true;
    // A visitor may stand on the entrance. Leave its map cell untouched.
    NewmapCell place;
    place.type = cell->type;
    place.objectIndex = cell->objectIndex;
    place.extraInfo = entrance->get_map_extraInfo();
    cell = &place;
    int seen = -1;
    if (cell->type == Warehouse) {
        if (cell->PlayerKnowsCell(player))
            seen = 1;
    } else if (who)
        seen = market ? visitedMarket(cell, who) : read(AbyssVisit, abyssVisitKey(*cell, who->id)) != 0;
    if (seen >= 0) {
        strcat(buffer, popup ? "\n\n" : " ");
        strcat(buffer, (*GameText)[seen ? GENERAL_TEXT_VISITED_OBJECT : GENERAL_TEXT_UNVISITED_OBJECT]);
    }
    return true;
}

// 0x10003000, 0x100035B0, 0x100041E0. Mithril counts like gold, 500 a bar.
i32 abyssValue(const hero* who, const NewmapCell* cell)
{
    if (!plugins())
        return 0;
    const double* worth = gpCurPlayer->ai.resource_value;
    if (cell->type == Warehouse) {
        const int kind = warehouseKind(cell), amount = warehouseStock(cell);
        if (!amount && cell->PlayerKnowsCell(giCurPlayer))
            return 0;
        return kind < Bars ? i32(amount * worth[kind]) : i32(amount * GoldUnit * worth[GOLD]);
    }
    return 0;
}
}
