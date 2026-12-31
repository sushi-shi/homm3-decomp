#ifndef HOMM3_HDSCENARIO_H
#define HOMM3_HDSCENARIO_H

#include <string>
#include <vector>

#include "fixed_ints.h"
#include "playercount.h"

// The HD edition's additions to the new game window: the choices it
// remembers, the random map templates, the road types and teams of a
// random map, and the names random maps get. All of it needs the HD data
// folder (HDScenarioExtensions).

// The scenario window's extensions: folders, remembered choices, the
// random map's template, roads and teams, names on a right click.
bool HDScenarioExtensions();

// The places of the list below that are written as 0 and never read.
const i32 SCENARIO_UNUSED_SETTINGS = 3;

// The choices of the new game window kept in the settings file,
// UI.Ext.ScenarioMgr.Settings, as a list of numbers in this order. The
// difficulty is written whenever a game starts, the random map's
// choices when a random map starts, the template and the roads with
// either.
enum EScenarioSetting {
    SCENARIO_SETTING_DIFFICULTY,
    SCENARIO_SETTING_MAP_SIZE,
    SCENARIO_SETTING_MAP_LEVELS,
    SCENARIO_SETTING_HUMAN_PLAYERS,
    SCENARIO_SETTING_COMPUTER_PLAYERS,
    SCENARIO_SETTING_WATER,
    SCENARIO_SETTING_MONSTERS,
    SCENARIO_SETTING_TEMPLATE,
    SCENARIO_SETTING_UNUSED,
    SCENARIO_SETTING_DIRT_ROADS = SCENARIO_SETTING_UNUSED + SCENARIO_UNUSED_SETTINGS,
    SCENARIO_SETTING_GRAVEL_ROADS,
    SCENARIO_SETTING_COBBLESTONE_ROADS,
    SCENARIO_SETTING_COUNT
};

// The value of a fresh installation: Expert difficulty; a medium map
// with an underground level, two human players, no computer players, no
// water and strong monsters; the first template; every road type.
i32 ScenarioSettingDefault(EScenarioSetting setting);
// The settings file's value, else the fresh installation's.
i32 ScenarioSetting(EScenarioSetting setting);
// The difficulty chosen last; one outside the game's five counts as the
// default.
i32 RememberedDifficulty();

// The random map templates: the game's own rmg.txt first ("Default"),
// then each folder of _HD3_Data\Templates that holds an rmg.txt, by name
// without regard to case, those named "{[HotA]} ..." right after the
// game's own. A folder may hold several templates; the generator draws
// among those that fit, as from the game's file. Read once, the first
// time they are needed.
struct TRandomMapTemplate {
    std::string name;
    // The rmg.txt; empty for the game's own.
    std::string file;
};
const std::vector<TRandomMapTemplate>& RandomMapTemplates();
// The place of the game's own rmg.txt in that list.
const i32 GAME_TEMPLATE_INDEX = 0;

// The size of a random map in units of a level as large as a small map: the
// square of its side in small maps, times its levels. These are the maps the
// window offers, S to XL, each also with an underground (U); with the mods'
// pictures of the sizes also H, XH and G (OfferLargerRandomMaps).
enum ERandomMapSizeUnits {
    RANDOM_MAP_UNITS_S = 1,
    RANDOM_MAP_UNITS_S_U = 2 * RANDOM_MAP_UNITS_S,
    RANDOM_MAP_UNITS_M = 2 * 2,
    RANDOM_MAP_UNITS_M_U = 2 * RANDOM_MAP_UNITS_M,
    RANDOM_MAP_UNITS_L = 3 * 3,
    RANDOM_MAP_UNITS_L_U = 2 * RANDOM_MAP_UNITS_L,
    RANDOM_MAP_UNITS_XL = 4 * 4,
    RANDOM_MAP_UNITS_XL_U = 2 * RANDOM_MAP_UNITS_XL,
    RANDOM_MAP_UNITS_H = 5 * 5,
    RANDOM_MAP_UNITS_H_U = 2 * RANDOM_MAP_UNITS_H,
    RANDOM_MAP_UNITS_XH = 6 * 6,
    RANDOM_MAP_UNITS_XH_U = 2 * RANDOM_MAP_UNITS_XH,
    RANDOM_MAP_UNITS_G = 7 * 7,
    RANDOM_MAP_UNITS_G_U = 2 * RANDOM_MAP_UNITS_G
};
// Whether the window has the buttons of the maps larger than XL.
void OfferLargerRandomMaps(bool offered);

// What a template allows: the most human players (rows marked as a
// human start in one template of the file) and the map sizes, in the units
// above, rounded to the sizes the window offers. Islands double the
// template's sizes, as the generator halves the map for them.
struct TRandomMapTemplateRange {
    i32 players;
    i32 minimumSize;
    i32 maximumSize;
    bool Fits(i32 size) const
    {
        return size >= minimumSize && size <= maximumSize;
    }
};
TRandomMapTemplateRange RandomMapTemplateRange(i32 index, bool islands);
// The name as the window shows it: "Jebus Cross {{{(4p; M - XL+U)}}}".
std::string RandomMapTemplateCaption(i32 index, bool islands);
// The size unit of a map of that width with that many levels.
i32 RandomMapSizeUnits(i32 width, i32 levels);

// The random map choices kept for the session and in the settings file:
// the template, by its place in the list, and the road types allowed.
enum ERandomMapRoad {
    RANDOM_MAP_DIRT_ROADS,
    RANDOM_MAP_GRAVEL_ROADS,
    RANDOM_MAP_COBBLESTONE_ROADS,
    RANDOM_MAP_ROAD_KINDS
};
struct TRandomMapChoices {
    i32 templateIndex;
    bool roads[RANDOM_MAP_ROAD_KINDS];
};
// Read from the settings file the first time.
TRandomMapChoices& RandomMapChoices();
// Draw the one road type of a new random map among the kinds allowed:
// any of three, a coin between two, the only one, or eRoadNone for none.
// The HD edition draws at every Begin, also for a scenario or a saved
// game and also when nothing is left to choose. It always takes exactly
// one rand() of the game's sequence, and the computer players' towns are
// the next numbers: a game without this draw starts with other towns and
// heroes from the same seed.
void DrawRandomMapRoadType();
// The road type drawn last (a TRoadType); eRoadNone before any draw.
i32 RandomMapRoadType();

// The names of a new random map, from its human players (the local
// player alone outside multiplayer), the time (UTC) and the template:
//
//     file  "Anna,Boris 2026.12.22 18;05 Jebus Cross"
//     map   0x12 0x01 Anna 0x01 Boris 0x02 2026.12.22 18;05 0x02 Jebus Cross
//
// The map name's marker bytes are drawn as nothing; the save folders
// read them back (MapSaveName).
void MakeRandomMapNames(const std::vector<std::string>& players,
                        const std::string& templateName,
                        std::string& fileName, std::string& mapName);
// Whether a map name is such a random map's.
bool IsRandomMapName(const char* mapName);
// The name a map's saves go by: a folder of GAMES when nested, else the
// start of a file name in GAMES. An ordinary map's name made fit for a
// file name (at most 247 characters of it). A random map's from its
// parts, without the local player and with the time in local time:
//
//     nested   Random\<other players, joined by ','>\<date> <template>
//     flat      <other players> <date>
std::string MapSaveName(const char* mapName, bool nested);

// The list of templates that drops from the window's Template box, with
// its top-left corner at a screen point. Returns the template picked, or
// the current one when the player clicks elsewhere.
i32 ChooseRandomMapTemplate(i32 screenX, i32 screenY, i32 current, bool islands);
// The team of each colour of a random map: a dialog with a row per team
// and a column per colour in play; a click on a cell puts the column's
// colour in that row. Returns true and the teams, numbered from 0 in
// order, when the player confirms.
bool SetupRandomMapTeams(const bool inPlay[kNumPlayers],
                         u8 teamOfColour[kNumPlayers]);
// The teams of the colours in play numbered from 0, in the order of
// their numbers.
void NormalizeRandomMapTeams(const bool inPlay[kNumPlayers],
                             u8 teamOfColour[kNumPlayers]);

#endif
