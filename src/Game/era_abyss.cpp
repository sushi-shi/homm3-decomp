// The warehouses of Horn of the Abyss.
#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "mapcell.h"
#include "era.h"
#include "era_abyss.h"
#include "state.h"

#include <limits.h>

namespace Era {
// The square of a warehouse:
//
//     31      22        13 12        5 4    0
//     +--------+-----------+----------+------+
//     |        |  amount   | visitors | kind |
//     +--------+-----------+----------+------+
//
// Gold is counted in units of 500.
enum { Bars = NUM_RESOURCES, KindMask = 0x1f, AmountShift = 13, AmountMask = 0x3ff, GoldUnit = 500 };

static int unitSize(int kind) { return kind == GOLD ? GoldUnit : 1; }

bool isWarehouse(const NewmapCell* cell) { return cell && cell->is_trigger && cell->type == Warehouse; }

int warehouseKind(const NewmapCell* cell) { return cell->extraInfo & KindMask; }

int warehouseStock(const NewmapCell* cell)
{
    return (cell->extraInfo >> AmountShift & AmountMask) * unitSize(warehouseKind(cell));
}

bool fillWarehouse(NewmapCell* cell, int kind, int amount)
{
    const int units = amount / unitSize(kind);
    if (!isWarehouse(cell) || unsigned(kind) > Bars || amount < 0 || units > AmountMask)
        return false;
    cell->extraInfo = kind | units << AmountShift;
    return true;
}

int emptyWarehouse(NewmapCell* cell, int player)
{
    if (!isWarehouse(cell) || unsigned(player) >= kNumPlayers)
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
}
