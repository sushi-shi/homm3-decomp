// Random-map request and result shared by the lobby and the generator.
#ifndef HOMM3_RMG_REQUEST_H
#define HOMM3_RMG_REQUEST_H

#include <string>

#include "fixed_ints.h"
#include "heroid.h"
#include "playercount.h"
#include "rmg_mirror.h"
#include "town_type.h"
class TAbstractFile;
class type_progress_bar;

// Generation result; the lobby shows a general-text message for each failure.
enum type_map_generator_error {
    RANDOM_MAP_OK = 0,
    RANDOM_MAP_OPEN_FAILED = 1,
    RANDOM_MAP_WRITE_FAILED = 2,
    RANDOM_MAP_GENERATION_FAILED = 3
};

// In place of a seed. A request without one takes the time.
const i32 RMG_NO_SEED = 0;

// The seed of the last random map generated, for a report of a failure.
extern i32 g_lastRandomMapSeed;

// The player a neutral town belongs to: the town placers' player argument
// (place_first_town, place_town).
enum ERmgTownOwner {
    RMG_NEUTRAL_PLAYER = -1
};

// Both the lobby and the editor resolve these choices before generation.
// Random applies to player and team counts. No teams gives each player
// a team of their own.
const i32 RMG_RANDOM_COUNT = -1;
const i32 RMG_NO_TEAMS = 0;

// In place of a road type: the generator draws one.
const i32 RMG_RANDOM_ROAD_TYPE = -1;

// Weak, normal and strong adjust the generator's strength by -1, 0 and +1.
const i32 RMG_MONSTER_STRENGTH_COUNT = 3;

// The lobby and editor can request random water. The generator draws the
// actual level after seeding the map.
enum type_map_water {
    RMG_WATER_NONE = 0,
    RMG_WATER_NORMAL = 1,
    RMG_WATER_ISLANDS = 2,
    RMG_WATER_RANDOM = 3
};

// The map format the generator writes.
enum type_release_version {
    RMG_MAP_RESTORATION_OF_ERATHIA = 0,
    RMG_MAP_ARMAGEDDONS_BLADE = 1,
    RMG_MAP_SHADOW_OF_DEATH = 2
};

// Objects a request can keep off the map (m_leftOutObjects).
enum ERmgLeftOutObjects {
    RMG_LEAVE_OUT_OBELISKS = 1,
    RMG_LEAVE_OUT_CARTOGRAPHERS = 2,
    RMG_LEAVE_OUT_HILL_FORTS = 4,
    // The keymaster's tents given as treasures, each with a border guard
    // in front of another treasure. The guards of the template's own
    // connections keep their tents.
    RMG_LEAVE_OUT_TREASURE_TENTS = 8,
    RMG_LEAVE_OUT_TRADING_POSTS = 16
};

// Random-map settings chosen in the lobby and passed to the generator.
//
// The lobby sets the number of human and computer positions separately.
// Each count travels with the number of teams in that group.
class type_map_generator {
public:
    // Lobby human seats are 1; computer seats remain zero.
    u8 m_isHumanSeat[kNumPlayers];
    // eTownNeutral (-1) selects a random town.
    TTownType m_townChoices[kNumPlayers];
    // The starting hero each player chose in the lobby; eHeroNone for a
    // random hero. Used with m_reservesStartingHeroes only.
    THeroID m_heroChoices[kNumPlayers];
    // Map size in tiles; the lobby passes its map dimension for both.
    i32 m_width;
    i32 m_height;
    // Map levels; the second is underground.
    i32 m_levels;
    // A team count of 0 gives each player its own team.
    i32 m_humanPlayerCount;
    i32 m_humanTeamCount;
    i32 m_computerPlayerCount;
    i32 m_computerTeamCount;
    // RMG_WATER_RANDOM by default. A request can be reused for another draw.
    type_map_water m_waterContent;
    // Signed adjustment around average. The generator adds this to 3
    // and limits the resulting map strength to [1, 5].
    i32 m_monsterStrength;
    // Map format 0/1/2, using the EGameVersion ordinals.
    type_release_version m_mapVersion;

    // The HD edition's choices; the constructor leaves the game's.
    //
    // Keep the chosen starting heroes out of prisons. The draw then counts
    // the other way, so a seed gives other prisoners.
    bool m_reservesStartingHeroes;
    // The water zones the generator adds, and the zone it tries their
    // places with, draw a town that nothing uses, each a number more from
    // the sequence, as the original most often did. A seed gives another
    // map with it.
    bool m_addedZonesDrawTowns;
    // An rmg.txt to read instead of the game's own; empty for the game's.
    std::string m_templateFile;
    // The map's one road type (a TRoadType, eRoadNone for no roads);
    // RMG_RANDOM_ROAD_TYPE draws one as the game does.
    i32 m_roadType;
    // The map's name; empty for "Random Map".
    std::string m_mapName;
    // Every colour's team, written as eight teams in place of the teams
    // the counts give.
    bool m_teamsByColour;
    u8 m_teamOfColour[kNumPlayers];
    // HD+'s generator: a zone without a town type takes its creatures from
    // a town of its terrain, or none one time in ten; witch huts may teach
    // every skill but Navigation, Leadership and Necromancy; the seed holds
    // the time of generation, and the description shows another seed
    // with the real one hidden after its end.
    bool m_hdPlusRules;
    // A sum of ERmgLeftOutObjects, for HD+'s generator.
    u32 m_leftOutObjects;
    // Make a mirrored map (rmg_mirror.h): the players counted here are
    // those of both levels, and m_levels does not matter.
    bool m_mirrored;
    // After make_map, the portals of a mirrored map that lead across.
    TMirrorPortals m_mirrorPortals;
    // The seed to generate from; RMG_NO_SEED takes the time.
    i32 m_seed;

    type_map_generator(i32 width, i32 height, i32 levels);
    // The requested numbers of computer and human players and of their
    // teams.
    void set_computer_positions(i32 players, i32 teams)
    {
        m_computerPlayerCount = players;
        m_computerTeamCount = teams;
    }
    void set_release_version(type_release_version version) { m_mapVersion = version; }
    void set_human_positions(i32 players, i32 teams)
    {
        m_humanPlayerCount = players;
        m_humanTeamCount = teams;
    }
    void set_monster_level(i32 strength) { m_monsterStrength = strength; }
    void set_human(i32 seat) { m_isHumanSeat[seat] = 1; }
    void set_town(i32 seat, TTownType town) { m_townChoices[seat] = town; }
    void set_hero(i32 seat, THeroID hero) { m_heroChoices[seat] = hero; }
    void set_water_level(type_map_water water) { m_waterContent = water; }

    // The file overload sets both player counts to one when their sum is
    // below two, even on later failure. Both borrow the progress sink.
    type_map_generator_error make_map(const char* fileName, type_progress_bar* progress);
    type_map_generator_error make_map(TAbstractFile* outfile, type_progress_bar* progress);
};

// The generator with the changes of ERA's plugins.
extern bool g_rmgOfPlugins;
// The names H3.RMGDescription.dll writes into the description, NULL without it.
struct TRmgNames {
    const char* const* players;
    // The first one is the random town.
    const char* const* towns;
    const char* (*text)(const char* key);
};
extern const TRmgNames* g_rmgNames;

#endif
