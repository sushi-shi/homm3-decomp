#ifndef HOMM3_FINDPATH_H
#define HOMM3_FINDPATH_H

#include "va.h"

#include <vector>
#include "platform.h"

#include "struct.h"
#include "herospec.h"
#include "terrain_type.h"

class army;
class hero;
class NewmapCell;

// Dreamcast CodeView supplies the complete domain and names; SeedTo's retail
// call proves const_normal_search == 0 on x86.
enum type_search_type {
    const_normal_search = 0,
    const_AI_treasure_search,
    const_AI_allied_search,
    const_AI_enemy_search,
    const_AI_search,
    const_AI_alternate_search
};

// A missing map point is constructed with 0xff for each coordinate.
// The packed result is (255, 255, -1). Gate and path searches test x.
enum EMapCoordinate { NO_MAP_COORDINATE = 0xff };

// A movement allowance no path exhausts: build_path's limit and
// SeedPosition's mobility when a route must not be cut short
// (the route shown for a hero, the AI's treasure scan, a walking hero's
// path in DoAdvCommand). No native name survives.
enum EPathMobilityLimit {
    PATH_UNLIMITED_MOBILITY = 59999
};

// The path grid record. Field names and offsets are the Dreamcast
// fieldlist, with the PC-only flag described below; the STRIDE is retail-proven at THIRTY bytes by
// searchArray::get_travel_time (0x4b3f20 indexes cellData with
// `lea eax,[eax+eax*2]; lea eax,[eax+eax*4]; lea esi,[ecx+eax*2]`),
// which the default packing cannot produce - the two longs at 16/20
// would round sizeof up to 32. Hence pack(1), the same tool hero.h
// and mapcell.h already use.

// Complete adds a starting-trigger flag at bit 9, shifting can_stop and
// last_can_stop to bits 10 and 11, direction to 12..15, and flight_cost to 26..31.
// Path reconstruction uses last_can_stop to select the flying or ground predecessor.
// The trigger flag lets AI movement process an event at the starting tile.
// The cell's own map point is its public type_point base (DC LF_BCLASS at
// +0), not a member.
#pragma pack(push, 1)
struct pathCell : public type_point {
public:
    unsigned int visited : 1;
    unsigned int bIsTrigger : 1;
    unsigned int in_boat : 1;
    unsigned int magic_forbidden : 1;
    unsigned int flying : 1;
    unsigned int water_walking : 1;
    unsigned int town_portal : 1;
    unsigned int dimension_door : 1;
    unsigned int castle_gate : 1;
    // PC-only starting-trigger flag.
    unsigned int m_startAtTrigger : 1;
    unsigned int can_stop : 1;
    unsigned int last_can_stop : 1;
    unsigned int direction : 4;
    int delta_x : 5;
    int delta_y : 5;
    unsigned int flight_cost : 6;
    type_point last_point;
    type_point monster;
    long barrier_value;
    long danger_value;
    unsigned short cost;
    unsigned short adjusted_cost;
    unsigned short move_left;

    // CodeView dc 0xa115c explicitly marks the default constructor generated
    // (compgenx). Its type_point base and members already make construction nontrivial;
    // searchArray::Init's array preamble does not prove a user-written body.
};
#pragma pack(pop)
SIZE(pathCell, 30);

// Retail .data 0x6783c8 / 0x6783cc - the world's x- and y-extents. Every
// cell index in the engine is ((z * MAP_HEIGHT + y) * MAP_WIDTH + x);
// get_danger_cell below is the smallest reader, game::get_cell the
// nearest relative (it reads the map record's own square Size instead).
// DECLARATIONS ONLY - game.h owns the DATA claims on the pair, and a second
// claim on one RVA is a fatal duplicate at delink time.
extern int MAP_WIDTH;
extern int MAP_HEIGHT;

// Dreamcast roster with the STLport->VC6 vector shift; the retail ctor
// 0x4b1370 stores every named field and the dtor 0x4b13e0 frees
// cellData and bIsMoatSlowed (a heap map, not a flag) before the
// implicit vector teardowns. valid_rectangle (0x28..0x37) stays
// uninitialized by the ctor - Init fills it.
class searchArray {
public:
    searchArray();
    ~searchArray();
    void Close();

    // Null-checks the pathCell array, then indexes it. FindCombatPath's four
    // calls are the four expansions of DC mark_enemy's get_hex call.
    VA(0x004b3b90, 0x20)  // caller/get_hex correlation
    DC_ADDRESS(0x027fe8, 0x16)
    DC_LOC(194, 3)
    pathCell* get_hex(long x) const
    {
        if (cellData == NULL)
            return NULL;
        return &cellData[x];
    }

    VA(0x0042ecc0, 0x62)  // hd-crossbuild + exact body/callers x2
    DC_ADDRESS(0x020064, 0x84)
    DC_LOC(202, 7)
    pathCell* get_cell(type_point point, bool flying) const
    {
        if (!cellData)
            return NULL;
        // Operand order as the /Od SoD 3.1 body evaluates it (0x42a0e0).
        return cellData + point.x
            + MAP_WIDTH
                  * (point.y + MAP_HEIGHT * flying + MAP_HEIGHT * 2 * point.z);
    }
    long get_danger_value(type_point point) const;  // 0x42ed30 (ai_player.obj)

    long get_visited_count() const;
    pathCell* get_visited_cell(long index);
    void SeedPosition(hero* current_hero, type_point start,
                      type_point target, int maxMobility,
                      bool is_boat,
                      type_search_type search_type,
                      int iCurTempMobility,
                      bool bSeedContinuation);
    int BuildPath(const hero* current_hero, long limit);

    // vector::clear.
    DC_ADDRESS(0x0200e8, 0x20)
    DC_LOC(211, 3)
    void clear_path()
    {
        result.clear();
    }

    // Dreamcast FindPath.h:216/226. Both const header helpers retain public
    // SH4 copies; inlined in build_path.
    DC_ADDRESS(0x020108, 0x24)
    DC_LOC(216, 3)
    long get_path_steps() const
    {
        return result.size();
    }

    // DC FindPath.h:221-223, get_step: the route direction is a byte result
    // read from the indexed pathCell, distinct from get_step_cell's pointer.
    DC_ADDRESS(0x02012c, 0x38)
    DC_LOC(221, 3)
    unsigned char get_step(long i) const
    {
        return result[i]->direction;
    }

    DC_ADDRESS(0x028000, 0x18)
    DC_LOC(226, 2)
    const pathCell* get_step_cell(long i) const
    {
        return result[i];
    }
    long get_travel_time(const army* current_army, long hex) const;

    bool is_moat(short index) const;
    bool limit_was_reached() const;
    // 0x4b3f10. Clears the two drawbridge hexes in the moat map.
    void lower_door();
    bool FindCombatPath(const army* current_army, long current_group,
                                 long destination, bool in_placement_phase,
                                 long limit, long base_speed);  // 0x4b3400
    // 0x4b2ff0. Rebuilds the teleport-reachable combat cells, then keeps
    // enemy occupied cells marked when they border that reachable set.
    void mark_teleport(const army* current_army, long current_group);
    void SeedCombatPosition(const army* thisArmy, long current_group,
                            long limit, bool in_placement_phase,
                            long base_speed);

    void set_danger_zones(long* danger_zone_map);
    void set_rectangle(tagRECT& rect);

private:
    void board_boat(const hero* current_hero, pathCell& cell);

    bool build_combat_path(const army* current_army, int start_hex,
                         int end_hex, int destination);
    // DC findpath.cpp:1187. ValidHex belongs to the ordinary helper;
    // retail eliminates it at the first, already-checked caller site.
    bool check_enemy_armies(long hex, long cost, long current_group,
                          long destination);
    void check_town_portal(const hero* current_hero,
                           const pathCell& start_cell, long maxMobility);
    bool valid_move_adjacent(const army* current_army, int hex);
    bool valid_move_adjacent(const army* current_army, const army& enemy);
    unsigned int maxQueueCount;
    bool pay_transition_costs;
    long this_turns_movement;
    long land_movement;
    long sea_movement;
    bool can_summon_boat;
    bool can_cast_teleport;
    bool can_cast_flight;
    bool can_cast_water_walk;
    TSkillMastery water_walk_level;
    TSkillMastery flight_level;
    bool limit_reached;
    pathCell* cellData;

    // Dreamcast fieldlist: valid_rectangle at +0x28. Init fills the bounds;
    // the constructor leaves them uninitialized. Preserve the aggregate so
    // set_rectangle keeps its original one-statement assignment.
    tagRECT valid_rectangle;
    void enterStartTrigger(const hero* currentHero,
                           const pathCell* startCell, long maxMobility,
                           type_search_type searchType);
    // 0x4b1530. Empties the three vectors, then zeroes the cellData rows
    // inside the valid rectangle for every (z, fly-plane) combination.
    void Clear(long fly_level, long start_z, long stop_z);
    void enter_gate(const pathCell& cell, const NewmapCell* map_cell,
                    long limit);
    bool enter_hostile_trigger(const hero* current_hero,
                                     pathCell& cell);
    // search.obj 0x56a400 / 0x56a730, the lith-family and underground
    // gate seeders; both parameter lists are the DC roster's
    // (search.cpp:155 and :244).
    void enter_lith(const hero* current_hero,
                    const std::vector<type_point>& list, long cell_type,
                    long excluded, pathCell& entry_point, long limit,
                    type_search_type search_type);
    void enter_town(const hero* current_hero, long start_town,
                    const pathCell& path_cell, long limit,
                    type_search_type search_type);
    bool enter_trigger(const hero* current_hero, pathCell& cell,
                       long limit, type_search_type search_type);
    // 0x4b1460 / 0x4b1500. Init frees whatever Close would have freed
    // and then re-allocates both maps; SeedCombatPosition calls it
    // whenever cellData is still null.
    void Init();
    void mark_enemy(long hex, long cost);
    void PushCombatPoint(int index, int direction, int cost,
                         int flight_cost, int limit);  // 0x4b3bb0
    // DC findpath.cpp:271 proves both pathCell reference parameters.
    void PushPoint(const pathCell& old_cell, pathCell& point, int direction,
                   int move_cost, int limit, long barrier_value,
                   type_point monster, int isTrigger);
    // 0x4b3290. Rebuilds bIsMoatSlowed for one acting stack.
    void set_moat(const army* current_army);
    // DC findpath.cpp:461 proves these cv/ref and enum parameter layers.
    void TestPossibleDirections(const hero* current_hero, pathCell& source,
                                long turn_mobility, long maxMobility,
                                bool adjacent_monster,
                                type_point monster_location, TSkillMastery iPathfinding,
                                type_search_type search_type,
                                TTerrainType native_terrain);
    // Elements are pathCells BY VALUE: FindCombatPath (0x4b3400) pops
    // the back with `mov esi,[queue+8]; add esi,-0x1e; mov [queue+8],esi`
    // - a 30-byte stride on _Last, which only a by-value pathCell gives.
    std::vector<pathCell> queue;
    // Element type proven: move_toward (0x41f580) walks
    // this vector's extent with `sar 2` (4-byte elements) and then
    // dereferences `[_First + 4*i]` at +4 to read a pathCell bitfield -
    // so the elements are pathCell pointers. FindCombatPath (0x4b3400) corroborates: it loads
    // `[result._First]` and immediately reads `word [that + 8]`,
    // pathCell::last_point.
    std::vector<pathCell*> result;
    // Element type proven by PushPoint (0x4b1a70) - the one located body that
    // touches it. Its tail inserts into this vector with
    // the four-byte stride (`sub ecx,eax; sar ecx,2` for the capacity test,
    // `add ebx,4` / `add edx,4` in the copy loops) and the value it hands
    // the insert is `lea edx,[ebp+0x14]`, the frame slot holding the
    // get_cell() result - i.e. a pathCell*. The DC fieldlist prints all
    // three of these as std::vector<pathCell...> and the dump truncates the
    // argument list at the comma; queue is pinned by its 30-byte stride,
    // result and this one by their 4-byte strides plus what retail stores
    // through them.
    std::vector<pathCell*> visited_points;
    // One byte per combat hex, indexed by a SIGN-EXTENDED hex
    // (`movsx edx, si; cmp byte [edx + eax], 0` in move_toward
    // 0x41f580) - a map, as the dtor's `delete` already implied.
    bool* bIsMoatSlowed;
    // +0x6c. `long*` (not void*) from get_danger_value's `[ecx + edx*4]`
    // load - the danger map is one signed word per cell.
    long* danger_zones;
};

// Dreamcast FindPath.h:231/236/257. These source helpers are all inlined
// into ai_player.obj's destination chooser.
DC_ADDRESS(0x037e4c, 0x18)
DC_LOC(231, 2)
inline long searchArray::get_visited_count() const
{
    return visited_points.size();
}

DC_ADDRESS(0x037e64, 0x18)
DC_LOC(236, 2)
inline pathCell* searchArray::get_visited_cell(long index)
{
    return visited_points[index];
}

// findpath.h:242 in the DC roster (ai.obj carries the only out-of-line
// copy). FindCombatPath does the neighbour's `+/- 1` on the short
// parameter in 16-bit arithmetic. Its raw-byte return and the 0/1 setters identify a bool map.
DC_ADDRESS(0x028018, 0xa)
DC_LOC(242, 2)
inline bool searchArray::is_moat(short index) const
{
    return bIsMoatSlowed[index];
}

// E:\\gamedcs\\findpath.h:247. Inlined in move_hero and
// AI_choose_destination. The flag it returns is bool as well
// (byte-flat).
DC_ADDRESS(0x037e7c, 0x8)
DC_LOC(247, 2)
inline bool searchArray::limit_was_reached() const
{
    return limit_reached;
}

// Dreamcast FindPath.h:252. MoveHero brackets its move_hero call with
// this setter; both calls inlined.
DC_ADDRESS(0x114be4, 0x6)
DC_LOC(252, 2)
inline void searchArray::set_danger_zones(long* danger_zone_map)
{
    danger_zones = danger_zone_map;
}

DC_ADDRESS(0x037e84, 0x12)
DC_LOC(257, 2)
inline void searchArray::set_rectangle(tagRECT& rect)
{
    valid_rectangle = rect;
}

// CodeView proves a long& result referring to the existing map element.
DC_ADDRESS(0x037e98, 0x54)
DC_LOC(265, 2)
inline long& get_danger_cell(long* danger_zones, type_point point)
{
    return danger_zones[point.x + MAP_WIDTH * (point.y + MAP_HEIGHT * point.z)];
}

// The SoD 3.1 /Od body (0x45fc20) indexes the map itself; it does not call
// get_danger_cell.
VA(0x0042ed30, 0x4E)
DC_ADDRESS(0x037eec, 0x64)
DC_LOC(270, 3)
inline long searchArray::get_danger_value(type_point point) const
{
    if (!danger_zones)
        return 0;
    return danger_zones[point.x + MAP_WIDTH * (point.y + MAP_HEIGHT * point.z)];
}

// Retail .bss 0x699284. The Mac AI view binds its zero-filled pointer
// storage through the loader pointer at TOC 1+0x720.
DATA(0x00699284) extern searchArray* gpSearchArray;

// One step on the map. The direction table uses signed x and y deltas.

// Dreamcast names tilePoint and normalDirTable. Each row ends in 10 00
// on Windows (0x678150), Dreamcast and Android, and in 00 01 on PowerPC
// (Mac data+0x430c4). Four zero bits followed by a twelve-bit one give
// both orders. No reader establishes what the final field means, or
// whether anything occupies the first four bits.
struct tilePoint {
public:
    signed char m_x;
    signed char m_y;
    unsigned short : 4;
    unsigned short m_unknown : 12;
};
SIZE(tilePoint, 4);

// Indexed by EMapDirection (struct.h).
extern tilePoint normalDirTable[MAP_DIRECTION_COUNT];

// 0x56a360, search.obj's canonical predicate. Declared here because
// TestPossibleDirections calls it as a free fastcall (const hero* in ECX,
// the pathCell referent's address in EDX, the search type on the stack).
// The pairing is the DC
// roster's search.cpp:113 row - the free three-argument predicate that
// immediately follows BuildPath in both link orders, 182 DC bytes against
// retail's 158.
bool check_adjacent_monster(const hero* current_hero,
                            pathCell& entry_point,
                            type_search_type search_type);
int CalcTerrainCost(const NewmapCell* cell, int dir, int points_left,
                    TSkillMastery iPathfinding, TRoadType end_road,
                    TSkillMastery flying, TSkillMastery water_walking,
                    TTerrainType native_terrain, bool hasNomad);
int MinimumTerrainCost(const NewmapCell* cell, int points_left,
                       TSkillMastery iPathfinding, TSkillMastery flying,
                       TSkillMastery water_walking, bool hasNomad);
int GetTerrainCost(hero* current_hero, type_point start, int direction,
                   int move_left);

#endif  /* HOMM3_FINDPATH_H */
