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
#include "era_skills.h"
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
enum { Bars = NUM_RESOURCES, Kinds = NUM_RESOURCES + 1 };

// The square of a warehouse:
//
//     31      22        13 12        5 4    0
//     +--------+-----------+----------+------+
//     |        |  amount   | visitors | kind |
//     +--------+-----------+----------+------+
enum { KindMask = 0x1f, AmountShift = 13, AmountMask = 0x3ff };
const unsigned int Kept = 0xff80001f;

static LandmarkResult s_depots[Kinds];
static LandmarkResult s_arena, s_gazebo;

void describePlace(LandmarkResult& place, int object, int subtype)
{
    memset(&place,0,sizeof place);
    if (!handles(onLandmark))
        return;
    Landmark e = {0, object, subtype, hasMithril()};
    if (!emit(e,place))
        memset(&place,0,sizeof place);
}

const LandmarkResult* depot(const NewmapCell* cell)
{
    if (!cell || cell->type != Warehouse || unsigned(cell->objectIndex) >= Kinds)
        return NULL;
    const LandmarkResult& place = s_depots[cell->objectIndex];
    return place.supply.size ? &place : NULL;
}
}

void configureAbyss()
{
    for (int i = 0; i < Kinds; ++i)
        describePlace(s_depots[i],Warehouse,i);
    describePlace(s_arena,AbyssPlace,Colosseum);
    describePlace(s_gazebo,AbyssPlace,Gazebo);
}

// Spell Markets have a separate field. The other two kinds share an
// array, with Colosseums at even place numbers and Gazebos at odd ones.
int abyssVisitKey(const NewmapCell& entrance, int heroId)
{
    const int place = entrance.objectIndex == SpellMarket ? entrance.extraInfo :
        entrance.extraInfo * 2 + (entrance.objectIndex == Gazebo);
    return place * 256 + heroId;
}

void visitWarehouse(hero* who, NewmapCell* cell, bool human)
{
    const LandmarkResult* place = depot(cell);
    if (!plugins() || !place || !who)
        return;
    const int kind = warehouseKind(cell), amount = emptyWarehouse(cell,who->playerOwner);
    if (!human)
        return;
    const char* text = amount ? place->supply.stocked : place->supply.empty;
    if (!text[0])
        return;
    const std::string notice = std::string("{") + place->name + "}" + text;
    if (!amount)
        NormalDialog(notice.c_str(),NORMAL_DIALOG_DEFAULT);
    else if (kind == Bars)
        showMithril(notice.c_str(),amount,std::vector<type_dialog_resource>(),false);
    else
        NormalDialog(notice.c_str(),NORMAL_DIALOG_DEFAULT,-1,-1,kind,amount);
}

const char* abyssName(int type, int kind)
{
    const LandmarkResult* place = NULL;
    if (type == Warehouse && unsigned(kind) < Kinds)
        place = &s_depots[kind];
    else if (type == AbyssPlace && kind == Colosseum)
        place = &s_arena;
    else if (type == AbyssPlace && kind == Gazebo)
        place = &s_gazebo;
    return place && place->name[0] ? place->name : NULL;
}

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
    const LandmarkResult* place = depot(cell);
    if (place)
        cell->extraInfo = place->supply.resource | (place->supply.bundles << AmountShift);
}

// The player mask and stock share the visit lifetime. A refill clears
// those bits without touching the entrance's other map flags.
void refillAbyss(NewmapCell* cell)
{
    if (!plugins() || !cell->is_trigger)
        return;
    if (cell->type == AbyssPlace && cell->objectIndex == SpellMarket)
        stockMarket(cell);
    const LandmarkResult* place = depot(cell);
    if (place && (place->weekly || (place->monthly && gpGame->week == 1)))
        cell->extraInfo = (cell->extraInfo & Kept) | (place->supply.bundles << AmountShift);
}

int warehouseKind(const NewmapCell* cell) { return cell->extraInfo & KindMask; }

int warehouseStock(const NewmapCell* cell)
{
    const LandmarkResult* place = depot(cell);
    const int amount = cell->extraInfo >> AmountShift & AmountMask;
    return place && warehouseKind(cell) == place->supply.resource ? amount * place->supply.size : 0;
}

int emptyWarehouse(NewmapCell* cell, int player)
{
    if (!depot(cell) || unsigned(player) >= kNumPlayers)
        return 0;
    const int kind = warehouseKind(cell), amount = warehouseStock(cell);
    cell->SetCellVisited(player);
    cell->extraInfo &= ~(AmountMask << AmountShift);
    if (!amount)
        return 0;
    if (kind == Bars) {
        const int now = read(Mithril,player);
        store(Mithril,player,now > INT_MAX - amount ? INT_MAX : now + amount);
    } else if (kind < NUM_RESOURCES) {
        const int now = gpGame->player[player].resources[kind];
        gpGame->player[player].resources[kind] = now > INT_MAX - amount ? INT_MAX : now + amount;
    }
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

i32 abyssValue(const hero* who, const NewmapCell* cell)
{
    const LandmarkResult* place = depot(cell);
    if (plugins() && place) {
        const int amount = warehouseStock(cell);
        const SiteSupply& supply = place->supply;
        const double value = amount * supply.worth * gpCurPlayer->ai.resource_value[supply.currency];
        return value > INT_MAX ? INT_MAX : i32(value);
    }
    return 0;
}
}
