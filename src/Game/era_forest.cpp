// The tree that burns, 0x7092B0 to 0x709E04 of WoG's h3era.exe.
#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "mapcell.h"
#include "era.h"
#include "era_forest.h"
#include "bridge.h"
#include "state.h"

namespace Era {
namespace {
// Its picture zzzz.def is a strip of six squares. The tree stands on the right one of its six cells and
// shows one square there. The other five cells show the empty one.
//
//     strip    empty   ash   embers  flames  spark   tree
//     square     5      4      3       2       1      0
//     cell       .      .      .       .       .     here
enum { TreeKind = 1, Columns = 6, EmptySquare = 5 };

// How many days after the stage before, which square, and whether a hero can pass.
// Dead in the original (never true, 0x709C9C): stage 2 would set fire to the trees that touch it after two
// days. It lasts only one.
struct Stage {
    int days;
    int square;
    bool open;
};
const Stage g_stages[] = {
    { 0, 0, false }, { 1, 1, false }, { 2, 2, false }, { 1, 3, false }, { 2, 4, true }, { 2, 0, false }
};
enum { StageCount = sizeof(g_stages) / sizeof(g_stages[0]), DaySpan = 16 };

bool isTree(const CObject& object)
{
    return object.get_type() == TERRAIN_DIRT_HILLS && object.get_object_type_ptr()->Extra == TreeKind;
}

NewmapCell::TObjectCell* pieceOf(NewmapCell& cell, int object)
{
    for (int i = 0; i < cell.ObjectCellList.size(); ++i)
        if (cell.ObjectCellList[i].ObjectIndex == object)
            return &cell.ObjectCellList[i];
    return NULL;
}

// 0x70952D
void show(int number, const Stage& stage)
{
    const CObject& tree = gpGame->worldMap.Objects[number];
    for (int column = 0; column < Columns && column <= tree.x; ++column) {
        NewmapCell::TObjectCell* piece = pieceOf(*gpGame->worldMap.cell(tree.x - column, tree.y, tree.z), number);
        if (!piece)
            continue;
        piece->CellX = column ? EmptySquare : stage.square;
        piece->CellY = 0;
        piece->Height = 1;
    }
    gpGame->worldMap.cell(tree.x, tree.y, tree.z)->IsBlocked = !stage.open;
}
}

// A saved countdown selects the next square. Zero is the absence of a fire.
bool validFire(int value)
{
    const int stage = value / DaySpan;
    return stage > 0 && stage < StageCount && value % DaySpan < g_stages[stage].days;
}

// 0x709A2E, when a map begins.
void plantTrees()
{
    if (!plugins())
        return;
    for (int i = 0; i < gpGame->worldMap.Objects.size(); ++i)
        if (isTree(gpGame->worldMap.Objects[i]))
            show(i, g_stages[0]);
}

// 0x709C2D, before the first turn of each day. The state holds the stage to come and the days until then.
void burnTrees()
{
    if (!plugins())
        return;
    for (int i = 0; i < gpGame->worldMap.Objects.size(); ++i) {
        const int fire = read(ForestFire, i);
        if (!fire)
            continue;
        const int stage = fire / DaySpan;
        if (fire % DaySpan) {
            store(ForestFire, i, fire - 1);
            continue;
        }
        show(i, g_stages[stage]);
        store(ForestFire, i, stage + 1 < StageCount ? (stage + 1) * DaySpan + g_stages[stage + 1].days - 1 : 0);
    }
}

// 0x709CBF, for a ruin each player's turn. Trees that burn already go on.
//
//     from 3 to the left to 3 to the right, from 3 above to 1 below:
//
//       # # # # # # #
//       # # # # # # #
//       # # # # # # #
//       # # # T # # #     T the gate of the ruin
//       # # # # # # #
void setFire(const type_point& ruin)
{
    for (int i = 0; i < gpGame->worldMap.Objects.size(); ++i) {
        const CObject& tree = gpGame->worldMap.Objects[i];
        if (!isTree(tree) || tree.z != ruin.z || read(ForestFire, i))
            continue;
        const int right = tree.x - ruin.x, down = tree.y - ruin.y;
        if (right >= -3 && right <= 3 && down >= -3 && down <= 1)
            store(ForestFire, i, DaySpan);
    }
}
}
