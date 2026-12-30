#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "town.h"
#include "creaturetype.h"
#include "army.h"
#include "cmbtmgr.h"
#include "era_creature_bank.h"
#include "era_none.h"
#include "era_deploy.h"

namespace Era {

namespace {
enum { SidePlaces = OpeningFormation::SidePlaces, AllPlaces = OpeningFormation::Places };

// One of the seven places of a side.
struct Place {
    int ordinal, hex;   // -1 for an empty place
    bool wide;
};

bool take(bool* occupied, int hex)
{
    if (!combatManager::ValidHex(hex) || occupied[hex])
        return false;
    occupied[hex] = true;
    return true;
}

// The principal cell of a wide stack is its rear. The second cell
// points in the direction of the enemy.
//
//    attacker  [0][+]  --->       <---  [-][0]  defender
bool fits(const combatManager& battle, const Place* places)
{
    bool occupied[COMBAT_GRID_CELLS];
    int i;
    for (i = 0; i < COMBAT_GRID_CELLS; ++i)
        occupied[i] = combatManager::InInvisibleColumn(i) || battle.cell[i].HasArmy() ||
                      battle.cell[i].obstacleIndex >= 0 || battle.HexIsBlocked(i);
    for (i = 0; i < AllPlaces; ++i)
        if (places[i].ordinal >= 0 && (!take(occupied, places[i].hex) ||
                                       (places[i].wide && !take(occupied, places[i].hex + (i < SidePlaces ? 1 : -1)))))
            return false;
    return true;
}
}

OpeningFormation::OpeningFormation(const combatManager& battle, bool surrounded)
{
    // A formation maps the occupied slots to starting rows.
    // A surrounded army uses fixed hexes instead. With seven stacks,
    // the attackers A start inside the defenders D.
    //
    //          row   normal      surrounded (15 visible columns)
    //           0    A0  D0       .D.....D......D
    //           1                ...............
    //           2    A1  D1       ...............
    //           3                .....A...A.....
    //           4    A2  D2       ...............
    //           5    A3  D3      .D..A..A..A...D
    //           6    A4  D4       ...............
    //           7                .....A...A.....
    //           8    A5  D5       ...............
    //           9                ...............
    //          10    A6  D6       .D............D
    static const int initial_positions[combatManager::NUM_SIDES][armyGroup::ARMY_GROUP_SLOT_COUNT] = {
        { 1, 35, 69, 86, 103, 137, 171 },
        { 15, 49, 83, 100, 117, 151, 185 }
    };
    static const int spread_rows[armyGroup::ARMY_GROUP_SLOT_COUNT][armyGroup::ARMY_GROUP_SLOT_COUNT] = {
        { 3, 0, 0, 0, 0, 0, 0 },
        { 1, 5, 0, 0, 0, 0, 0 },
        { 1, 3, 5, 0, 0, 0, 0 },
        { 0, 2, 4, 6, 0, 0, 0 },
        { 0, 1, 3, 5, 6, 0, 0 },
        { 0, 1, 2, 4, 5, 6, 0 },
        { 0, 1, 2, 3, 4, 5, 6 }
    };
    static const int grouped_rows[armyGroup::ARMY_GROUP_SLOT_COUNT][armyGroup::ARMY_GROUP_SLOT_COUNT] = {
        { 3, 0, 0, 0, 0, 0, 0 },
        { 2, 4, 0, 0, 0, 0, 0 },
        { 2, 3, 4, 0, 0, 0, 0 },
        { 1, 2, 4, 5, 0, 0, 0 },
        { 1, 2, 3, 4, 5, 0, 0 },
        { 0, 1, 2, 4, 5, 6, 0 },
        { 0, 1, 2, 3, 4, 5, 6 }
    };
    Place places[AllPlaces];
    int side, j;
    for (side = 0; side < combatManager::NUM_SIDES; ++side) {
        const hero* leader = battle.Heroes[side];
        const armyGroup& group = *battle.ArmyGroups[side];
        const bool grouped = leader && (leader->formation & hero::GroupedFormation) && battle.IsHuman[side];
        const int layout = group.GetNumArmies() - 1;
        int placed = 0;
        for (int i = 0; i < SidePlaces; ++i) {
            Place& place = places[side * SidePlaces + i];
            place.ordinal = NoSlot;
            place.hex = 0;
            place.wide = false;
            if (group.armies[i] == eCreatureNone)
                continue;
            place.ordinal = placed;
            place.wide = (akCreatureTypeTraits[group.armies[i]].attributes & creatureDoubleWide) != 0;
            place.hex = surrounded ? bankHex(side, placed) :
                initial_positions[side][grouped ? grouped_rows[layout][placed] : spread_rows[layout][placed]];
            ++placed;
        }
    }
    // Bank configuration validates distinct anchors before the troop
    // types are known. Check their footprints once the two armies meet.
    if (surrounded && !fits(battle, places))
        for (j = 0; j < AllPlaces; ++j)
            if (places[j].ordinal >= 0)
                places[j].hex = bankHex(j / SidePlaces, places[j].ordinal, true);
    for (j = 0; j < AllPlaces; ++j)
        hex[j] = places[j].hex;
}

} // namespace Era
