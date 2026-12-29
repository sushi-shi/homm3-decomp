// Random maps with WoG: templates, the table of objects and the treasures. Included by
// integration.cpp. The numbers come from the files of WoG and of the other mods.
#include "era_abyss.h"
#include "era_creature_bank.h"
#include "era_generation.h"
#include "era_generation_settings.h"
#include "button.h"
#include "slider.h"
#include "era_profile.h"
#include "creaturegenerator.h"
#include "rmg.h"
#include "singleselectionwindow.h"
#include <algorithm>

extern int g_rmgMapCountLimits[ADVENTURE_OBJECT_TRAIT_COUNT];
extern int g_rmgZoneCountLimits[ADVENTURE_OBJECT_TRAIT_COUNT];

namespace Generation {
// Use the turn slider's real range and geometry without loading its sprites.
struct DurationChoice : public slider {
    bool pending() const { return oldState != currentState; }
    DurationChoice()
    {
        sliderBitmap = NULL;
        id = TSingleSelectionWindow::SLIDER_DURATION_ID;
        x = 58;
        y = 557;
        width = 194;
        height = SLIDER_FRAME_SIZE;
        knob_start = SLIDER_FRAME_SIZE;
        knobRange = width - 3 * SLIDER_FRAME_SIZE;
        currentState = 0;
        numStates = TURN_DURATION_COUNT;
        SetState(0);
    }
};

static void checkSelectionWheel()
{
    typedef TSingleSelectionWindow Window;
    heroWindow menu(0, 0, 800, 600, 0);
    button townArrow, heroArrow, bonusArrow;
    townArrow.id = Window::TOWN_LEFT1_ID;
    heroArrow.id = Window::HERO_RITE1_ID + 7;
    bonusArrow.id = Window::RES_LEFT1_ID + 2;
    menu.AddWidget(&townArrow, APPEND_PRIORITY);
    menu.AddWidget(&heroArrow, APPEND_PRIORITY);
    menu.AddWidget(&bonusArrow, APPEND_PRIORITY);
    townArrow.hide();
    check(Era::selectionWheel(menu, Window::TOWN_ID_1, true, true) == NO_WIDGET_ID,
          "a fixed town with hidden arrows cannot reset the player's chosen hero");
    townArrow.show();
    townArrow.enable(false);
    check(Era::selectionWheel(menu, Window::TOWN_ID_1, true, true) == NO_WIDGET_ID,
          "a disabled town arrow ignores the wheel");
    townArrow.enable(true);
    check(Era::selectionWheel(menu, Window::TOWN_ID_1, true, false) == NO_WIDGET_ID &&
          Era::selectionWheel(menu, Window::FACE_ID_8, false, false) == NO_WIDGET_ID &&
          Era::selectionWheel(menu, Window::BONUS_ID_1 + 2, true, false) == NO_WIDGET_ID,
          "a saved selection keeps its town, hero and bonus");
    check(Era::selectionWheel(menu, Window::TOWN_ID_1, true, true) == townArrow.id &&
          Era::selectionWheel(menu, Window::FACE_ID_8, false, true) == heroArrow.id &&
          Era::selectionWheel(menu, Window::BONUS_ID_1 + 2, true, true) == bonusArrow.id &&
          Era::selectionWheel(menu, Window::TOWN_ID_1, false, true) == NO_WIDGET_ID,
          "wheel steps choose only the requested seat and direction with an available arrow");

    DurationChoice timer;
    menu.AddWidget(&timer, APPEND_PRIORITY);
    menu.Widgets.push_back(&timer);
    const int over = menu.findWidget(60, 560);
    const int beside = menu.findWidget(57, 560);
    check(over == timer.id && Era::selectionWheel(menu, beside, false, true) == NO_WIDGET_ID &&
          Era::selectionWheel(menu, over, false, false) == NO_WIDGET_ID &&
          Era::selectionWheel(menu, over, true, true) == NO_WIDGET_ID && timer.currentState == 0,
          "an adjacent wheel event, a guest or the lower stop leaves the turn timer untouched");
    check(Era::selectionWheel(menu, over, false, true) == timer.id && timer.currentState == 1 &&
          Era::selectionWheel(menu, over, true, true) == timer.id && timer.currentState == 0 && !timer.pending(),
          "the host advances or shortens the timer one step over slider 338");
    timer.SetState(timer.get_maximum());
    check(Era::selectionWheel(menu, over, false, true) == NO_WIDGET_ID &&
          timer.currentState == timer.get_maximum(), "the wheel cannot pass unlimited time");
    timer.enable(false);
    check(Era::selectionWheel(menu, over, true, true) == NO_WIDGET_ID &&
          timer.currentState == timer.get_maximum(), "a disabled timer ignores the wheel");
}

static void checkSelection()
{
    CNetPlayerHandler players;
    players.m_humanPlayers[0].m_playerPos = 0;
    Era::MapSelection selection(players);
    int saved[kNumPlayers], i;
    for (i = 0; i < kNumPlayers; ++i) {
        saved[i] = gpGame->sSetup.playerPos[i];
        gpGame->sSetup.playerPos[i] = static_cast<signed char>(i < 2 ? i : -1);
    }

    // On a custom map more than sixteen heroes may belong to one town.
    for (i = 0; i < 18; ++i) {
        selection.add(0, THeroID(i));
        selection.add(1, THeroID(i));
    }
    check(&selection.seat(0) == &players.m_humanPlayers[0] &&
          &selection.seat(1) == &players.m_computerPlayers[1],
          "each seat has its own choices, including the computer");
    selection.advance(1, -1);
    check(selection.selected(1) == THeroID(17) && selection.seat(1).m_availableHeroesCount == 16 &&
          selection.seat(1).m_heroIndex == 15 && !selection.select(0, THeroID(17)),
          "the computer may choose the last hero and keeps that hero to itself");
    selection.advance(0, -1);
    check(selection.selected(0) == THeroID(16), "the human skips the computer's hero");
    selection.advance(1, -1);
    check(selection.selected(1) == THeroID(15), "the computer skips the human's hero");
    selection.advance(1, 1);
    selection.advance(1, 1);
    check(selection.selected(1) == eHeroNone, "the next choice after the last is random");
    gpGame->sSetup.playerPos[0] = -1;
    check(selection.select(1, THeroID(16)), "an empty seat cannot reserve a hero");
    selection.clear(1);
    check(selection.selected(1) == eHeroNone && !selection.select(1, THeroID(16)),
          "changing towns removes the old list");
    gpGame->sSetup.playerPos[0] = 0;
    for (i = 0; i < 25; ++i)
        selection.add(1, THeroID(i));
    THeroID shown[Era::MapSelection::PageSize];
    check(selection.page(1, -1, shown) == 0 && shown[15] == THeroID(15) &&
          shown[16] == THeroID(17) && shown[19] == THeroID(20),
          "the chooser skips a taken hero before dividing the list into pages");
    check(selection.page(1, 2, shown) == 1 && shown[0] == THeroID(21) &&
          shown[3] == THeroID(24) && shown[4] == eHeroNone && shown[19] == eHeroNone,
          "the final page clears portraits from a longer page");
    for (i = 0; i < kNumPlayers; ++i)
        gpGame->sSetup.playerPos[i] = static_cast<signed char>(saved[i]);
}

static void checkRememberedChoices()
{
    const std::string path = std::string(Era::profileDirectory() ? Era::profileDirectory() : ".")
        + "\\MapSelection.ini";
    std::string previous;
    const bool existed = Era::readFile(path.c_str(), previous);
    CNetPlayerHandler players;
    players.m_humanPlayers[0].m_playerPos = 0;
    Era::MapSelection selection(players);
    const int pos = gpGame->sSetup.playerPos[1];
    CMapHeaderData::TPlayerSlotAttributes& blue = gpGame->sMapHeader.PlayerSlotAttributes[1];
    const unsigned short legal = blue.legal_alignments;
    gpGame->sSetup.playerPos[1] = 1;
    blue.legal_alignments = ALL_TOWN_TYPES_MASK;
    selection.seat(1).m_townType = eTownConflux;
    selection.seat(1).m_startBonusIndex = NEW_MAP_BONUS_GOLD;
    selection.add(1, THeroID(128));
    selection.select(1, THeroID(128));
    check(selection.save(), "the random map choices of each color are written");
    check(Era::MapSelection::setRemember(false) && !Era::MapSelection::remember(),
          "unchecking the box immediately disables the choices");
    CNetPlayerHandler next;
    Era::MapSelection other(next);
    THeroID heroes[kNumPlayers];
    check(!other.restore(true, heroes), "the choices stay off when a new window opens");
    check(Era::MapSelection::setRemember(true) && Era::MapSelection::remember(),
          "checking the box keeps the previously saved colors");
    Era::MapSelection restored(next);
    check(restored.restore(true, heroes) && restored.seat(1).m_townType == eTownConflux &&
          restored.seat(1).m_startBonusIndex == NEW_MAP_BONUS_GOLD && heroes[1] == THeroID(128),
          "a computer keeps its town, bonus and hero ID across windows");
    restored.seat(1).m_townType = eTownNeutral;
    check(!restored.restore(true, heroes) && restored.seat(1).m_townType == eTownNeutral,
          "returning to the random map pane leaves a new choice alone");
    Era::MapSelection roe(next);
    check(roe.restore(false, heroes) && roe.seat(1).m_townType == eTownNeutral && heroes[1] == eHeroNone,
          "a saved Conflux and its hero are ignored in the original game");
    blue.legal_alignments = 1 << eTownTower;
    Era::MapSelection restricted(next);
    check(restricted.restore(true, heroes) && restricted.seat(1).m_townType == eTownNeutral,
          "a saved town must be available to that color");
    blue.legal_alignments = legal;
    gpGame->sSetup.playerPos[1] = static_cast<signed char>(pos);
    if (existed)
        check(Era::replaceFile(path.c_str(), previous), "the previous test profile is restored");
    else
        DeleteFileA(path.c_str());
}

// A row of the table of objects: the picture without ".def", and the grounds it is chosen for.
struct Row {
    const char* picture;
    u32 grounds;
};

// The rows of a kind stand in this order, and there are no others.
static bool hasRows(int type, int subtype, const Row* rows, int count)
{
    int found = 0;
    for (int i = 0; i < g_rmgExtension->m_prototypes.size(); ++i) {
        const TObjectType& object = g_rmgExtension->m_prototypes[i];
        if (object.getType() != type || object.getExtra() != subtype)
            continue;
        if (found == count ||
            strnicmp(object.getImageName().c_str(), rows[found].picture, strlen(rows[found].picture)) ||
            object.getRecommendedTerrainMask().to_ulong() != rows[found].grounds)
            return false;
        ++found;
    }
    return found == count;
}

static void checkPlacedWindmills()
{
    NewfullMap map;
    std::vector<CObjectType>& mills = map.m_objectTypeTemplates[WINDMILL];
    mills = gpGame->worldMap.m_objectTypeTemplates[WINDMILL];
    if (mills.size() != 3) {
        check(false, "two land templates and a snow template for placed windmills");
        return;
    }
    // Both land pictures occur on the generated map. A hive converted on
    // either level uses the last of those IDs. Snow has a separate picture.
    map.ObjectTypes.push_back(mills[0]);
    map.ObjectTypes.push_back(mills[2]);
    map.ObjectTypes.push_back(mills[1]);
    map.set_base_type_ids();
    CObject mill;
    check(map.setObjectType(&mill, WINDMILL, 0, eTerrainGrass) && mill.TypeID == 1 &&
          map.setObjectType(&mill, WINDMILL, 0, eTerrainSubterranean) && mill.TypeID == 1 &&
          map.setObjectType(&mill, WINDMILL, 0, eTerrainSnow) && mill.TypeID == 2 &&
          map.ObjectTypes.size() == 3, "placed windmills reuse the map's land and snow pictures");
}

static void checkTable()
{
    Era::extendGenerator();
    check(g_rmgExtension != NULL, "WoG's table of objects is there");
    if (!g_rmgExtension)
        return;
    type_creature_bank_traits tower;
    check(Era::generationBank(27, tower, false) && tower.m_name == "Black Tower" &&
          tower.m_levels[0].m_guards.armies[0] == eCreatureNone &&
          tower.m_levels[0].m_guards.armies[1] == TCreatureType(26) &&
          tower.m_levels[3].m_resources[GOLD] == 3750,
          "the Black Tower keeps its sparse guard slots and all four reward states");
    tower.m_levels[2].m_resources[GOLD] = 1234;
    check(Era::generationBank(27, tower, true) && tower.m_levels[2].m_resources[GOLD] == 1234,
          "a configured bank keeps its replacement prize");
    // 1469 rows of zaobjts.txt. The mods add 57: 44 are new, 13 replace a row of WoG.
    check(g_rmgExtension->m_prototypes.size() == 1469 + 44, "the mods add 44 rows to WoG's table");
    // Water 100, lava 080, cave 040, rough 020, swamp 010, snow 008, grass 004, sand 002, dirt 001.
    static const Row utopias[] = { { "AVSutop0", 0x0f7 }, { "UtopiaSN", 0x008 }, { "UtopiaWt", 0x100 } };
    check(hasRows(DRAGON_CITY, 0, utopias, 3), "a Dragon Utopia has pictures for snow and water");
    // Both rows of WoG with this picture are replaced.
    static const Row windmills[] = { { "AVMwndd0", 0x0f7 }, { "AVMwmsn0", 0x008 }, { "AVMwndd0", 0x0f7 } };
    check(hasRows(WINDMILL, 0, windmills, 3), "a row of a mod takes the place of each row with its picture");
    checkPlacedWindmills();
    const std::vector<CObjectType>& trees = gpGame->worldMap.m_objectTypeTemplates[TREE_OF_KNOWLEDGE];
    check(trees.size() == 2 && !stricmp(trees.front().ImageName.c_str(), "Z358O6.def") &&
          trees.front().m_recommendedTerrainMask[eTerrainSnow] &&
          !stricmp(trees.back().ImageName.c_str(), "AVXtrek0.def"),
          "the snow Tree of Knowledge precedes the ordinary template on a loaded map");
    static const Row towers[] = { { "avblktwr", 0x0e3 }, { "avblktgr", 0x014 }, { "avblktsn", 0x008 } };
    check(hasRows(CREATURE_BANK, 27, towers, 3), "a Black Tower has three pictures");
    static const Row mirror[] = { { "sfzerk", 0x0ff } };
    check(hasRows(PYRAMID, 66, mirror, 1), "a mod replaces the Mirror of the Home-Way");
    static const Row portal[] = { { "ztport08", 0x0ff } };
    check(hasRows(LITH_TWOWAY, 15, portal, 1), "there are sixteen kinds of two-way monoliths");
}

// Give the first Castle dwelling the creature of WoG's last dwelling.
// The released town rosters alone do not reach slots 80 through 100,
// and zaobjts.txt ends at 94. Give slot 100 a picture from the map.
static void checkRandomDwelling()
{
    const int last = ERA_CREATURE_GENERATOR_1_TYPE_COUNT - 1;
    NewfullMap& map = gpGame->worldMap;
    std::vector<CObjectType>& homes = map.m_objectTypeTemplates[CREATURE_GENERATOR_1];
    unsigned int row = 0;
    while (row < g_rmgExtension->m_prototypes.size()) {
        const TObjectType& entry = g_rmgExtension->m_prototypes[row];
        if (entry.getType() == CREATURE_GENERATOR_1 && entry.getExtra() == 94)
            break;
        ++row;
    }
    if (row == g_rmgExtension->m_prototypes.size()) {
        check(false, "the table has the dwelling used as a template");
        return;
    }
    CObjectType home(g_rmgExtension->m_prototypes[row]);
    home.Extra = last;
    home.m_mapTypeId = static_cast<short>(map.ObjectTypes.size());
    map.ObjectTypes.push_back(home);
    homes.push_back(home);
    const TCreatureType old = gDwellingType[eTownCastle][0];
    gDwellingType[eTownCastle][0] = gCreatureGenerator1Types[last];
    std::vector<type_random_generator> saved;
    saved.swap(map.m_randomDwellings);
    const unsigned int count = gpGame->generatorPool.size();
    CObject place(10, 10, 0, 0xffff, 0xffffffff);
    type_random_generator choice = { 0, 1 << eTownCastle, NO_PLAYER, 0, 0, &place };
    map.m_randomDwellings.push_back(choice);
    CObject unlinked;
    choice.m_linkedTownIdentifier = 0x7fffffff;
    choice.m_object = &unlinked;
    map.m_randomDwellings.push_back(choice);
    map.update_random_generators();
    check(gpGame->generatorPool.size() == count + 1 && place.TypeID == home.m_mapTypeId &&
          gpGame->generatorPool.back().genType == last && gpGame->generatorPool.back().type[0] ==
          gCreatureGenerator1Types[last], "a random dwelling can use the 101st subtype");
    check(unlinked.TypeID == 0xffff, "a missing linked town leaves the random dwelling alone");
    gpGame->generatorPool.resize(count);
    saved.swap(map.m_randomDwellings);
    gDwellingType[eTownCastle][0] = old;
    homes.pop_back();
    map.ObjectTypes.pop_back();
}

static void checkConfiguredRows()
{
    const unsigned int size = g_rmgExtension->m_prototypes.size();
    {
        Maps::PlaceTexts texts(
            "{\"RMG.objectGeneration.16.27.properties\":["
            "\"avblktwr.def 101111111111111111111111111111111111111111111111 "
            "010000000000000000000000000000000000000000000000 111111111 000000011 16 27 0 0\"],"
            "\"RMG.extra.properties\":["
            "\"AVMwndd0.def 001111111111111111111111111111111111111111111111 "
            "100000000000000000000000000000000000000000000000 111111111 000000000 112 0 0 0\","
            "\"avblktgr.def 101111111111111111111111111111111111111111111111 "
            "010000000000000000000000000000000000000000000000 111111111 000000000101 112 0 0 0\","
            "\"broken row\","
            "\"avblktgr.def 101111111111111111111111111111111111111111111111 "
            "010000000000000000000000000000000000000000000000 111111111 011111111 16 32 0 0\"]}");
        Era::extendGenerator();
        static const Row towers[] = { { "avblktwr", 3 }, { "avblktgr", 0x014 }, { "avblktsn", 0x008 } };
        check(hasRows(CREATURE_BANK, 27, towers, 3), "replacing a picture keeps the other rows of the bank");
        static const Row mills[] = { { "AVMwndd0", 0 }, { "AVMwmsn0", 8 }, { "AVMwndd0", 0 }, { "avblktgr", 5 } };
        check(hasRows(WINDMILL, 0, mills, 4), "a mod can disable both matching rows and add another picture");
        check(g_rmgExtension->m_prototypes.size() == size + 1,
              "incomplete properties and banks beyond the data tables are ignored");
    }
    Era::extendGenerator();
}

static void checkFiles()
{
    TSpreadsheetResource* templates = ResourceManager::GetSpreadsheet("rmg.txt");
    bool large = false;
    int i;
    for (i = 0; templates && i < templates->GetNumberOfRows(); ++i)
        large = large || (templates->GetNumberOfColumns(i) && !strcmp(templates->GetRow(i)[0], "XXL Tesseract"));
    check(large, "random maps use WoG's templates");
    ResourceManager::Dispose(templates);
    TSpreadsheetResource* obstacles = ResourceManager::GetSpreadsheet("rand_trn.txt");
    // The oak on dirt: 10 for dirt in the game, 0 in WoG.
    check(obstacles && !atoi(obstacles->GetRow(3)[7]) && atoi(obstacles->GetRow(3)[8]) == -4000,
          "and WoG's places of obstacles");
    ResourceManager::Dispose(obstacles);
}

static type_map_generator request(int size, int levels, type_map_water water)
{
    type_map_generator request(size, size, levels);
    request.set_human_positions(1, 1);
    request.set_computer_positions(1, 1);
    request.set_water_level(water);
    request.set_monster_level(0);
    request.set_release_version(RMG_MAP_SHADOW_OF_DEATH);
    request.set_human(0);
    return request;
}

}

struct TRmgInspection {
    static type_random_map_generator* make(const type_map_generator& request)
    {
        return new type_random_map_generator(request, NULL);
    }

    static void routeRiver(type_random_map_generator& maker, type_3d_point source)
    {
        maker.routeRiverBedTowardExit(source);
    }

    static std::string description(const type_random_map_generator& maker, const TRmgNames& names)
    {
        return maker.describe(names);
    }

    static type_spell_scroll* scroll(type_random_map_generator& maker, const type_treasure_def& definition)
    {
        const std::vector<type_object_type_link*>& pictures = maker.m_objectPrototypes[SPELL_SCROLL];
        return pictures.empty() ? NULL :
            static_cast<type_spell_scroll*>(definition.create_object(pictures[0], maker, NULL));
    }
};

namespace Generation {

static type_treasure_def* findTreasure(const type_random_map_generator& maker, int type, int variant)
{
    for (int i = 0; i < maker.m_objectGenerators.size(); ++i) {
        const TRmgKind kind = maker.m_objectGenerators[i]->get_kind();
        if (kind.m_type == type && kind.m_variant == variant)
            return maker.m_objectGenerators[i];
    }
    return NULL;
}

struct Treasure {
    int type;
    int subtype;
    int value;
    int density;
};

// What stands behind the treasures of the game, wog_CreatureBanks.json, wog_scripts_rmg.json
// and wog_RMG_CustomizeObjectProperties.json in the order of 0x100292E0. The configuration
// has no Mirror of the Home-Way, and no Sphinxes.
static const Treasure g_added[] = {
    { 16, 11, 1500, 80 }, { 16, 12, 1000, 100 }, { 16, 17, 1500, 80 }, { 16, 18, 1500, 80 },
    { 16, 19, 1500, 80 }, { 16, 20, 1500, 80 }, { 16, 21, 2500, 100 }, { 16, 24, 5000, 50 },
    { 16, 26, 4000, 20 }, { 16, 27, 1500, 100 }, { 16, 29, 1500, 100 }, { 16, 30, 3500, 80 },
    { 16, 31, 9500, 70 }, { 20, 0, -1, 20 }, { 20, 1, -1, 20 },
    { 63, 2, 4000, 80 }, { 63, 3, 7000, 60 }, { 63, 8, 4000, 100 }, { 63, 9, 8000, 40 },
    { 63, 14, 9000, 30 }, { 63, 15, 10000, 20 }, { 63, 18, 9000, 30 }, { 63, 20, 10000, 20 },
    { 63, 21, 10000, 20 }, { 63, 22, 9000, 30 }, { 63, 23, 9000, 30 }, { 63, 24, 4000, 50 },
    { 63, 29, 9000, 30 }, { 63, 32, 8000, 30 }, { 63, 33, 8000, 30 }, { 63, 48, 3000, 100 },
    { 63, 50, 10000, 20 }, { 63, 51, 10000, 30 }, { 63, 52, 5000, 50 }, { 63, 57, 6000, 30 },
    { 63, 62, 10000, 30 }, { 63, 65, 10000, 30 },
    { 142, 0, 2250, 30 }, { 142, 1, 2500, 30 }, { 142, 2, 2250, 30 }, { 142, 3, 2500, 30 },
    { 142, 4, 2500, 30 }, { 142, 5, 2500, 30 }, { 142, 6, 6000, 30 }, { 142, 7, 6000, 30 },
    { 144, 2, 3000, 50 }, { 144, 6, 1500, 50 }, { 213, 0, 1000, 50 }, { 93, 0, 12500, 30 }
};

static void checkTreasures()
{
    type_random_map_generator* maker = TRmgInspection::make(request(36, 1, RMG_WATER_NONE));
    check(maker->m_disabledHeroes[eHeroLordHaart] && maker->m_disabledHeroes[eHeroAdrienne] &&
          !maker->m_disabledHeroes[eHeroSirMullich], "ordinary random maps keep the expansion roster");
    const std::vector<type_treasure_def*>& all = maker->m_objectGenerators;
    const int count = sizeof(g_added) / sizeof(g_added[0]);
    const int first = int(all.size()) - count;
    bool same = first > 0 && all[first - 1]->get_type() == WITCH_HUT;
    int i;
    for (i = 0; same && i < count; ++i) {
        const type_treasure_def& own = *all[first + i];
        same = own.get_type() == g_added[i].type && own.getSubtype() == g_added[i].subtype &&
            own.get_weight() == g_added[i].density &&
            (g_added[i].value < 0 || own.m_value == g_added[i].value);
        if (!same)
            printf("treasure %d is %d/%d\n", i, own.get_type(), own.getSubtype());
    }
    check(same, "the treasures of the mods stand behind the game's, by type and subtype");
    int subtype = ERA_CREATURE_GENERATOR_1_TYPE_COUNT;
    for (i = 0; i < all.size(); ++i)
        if (all[i]->get_type() == CREATURE_GENERATOR_1) {
            if (--subtype < 0 || all[i]->getSubtype() != subtype ||
                all[i]->m_value != akCreatureTypeTraits[gCreatureGenerator1Types[subtype]].AI_value)
                break;
        }
    check(!subtype && i == all.size(), "all 101 dwellings, from the Dracolich down to the Basilisk");
    type_treasure_def* golems = findTreasure(*maker, 20, 1);
    check(golems && golems->m_value == akCreatureTypeTraits[eCreatureStoneGolem].AI_value +
          akCreatureTypeTraits[eCreatureIronGolem].AI_value + akCreatureTypeTraits[eCreatureGoldGolem].AI_value +
          akCreatureTypeTraits[eCreatureDiamondGolem].AI_value, "the settings list the sum of the four AI values");
    // The original 36-1-dry-1 trace first skips the Golem Factory in
    // zone 0 at draw 5416. In zone 4 its Elemental Conflux costs 2882.
    type_zone_def slot;
    memset(slot.m_allowedTowns, 0, sizeof(slot.m_allowedTowns));
    slot.m_size = 1;
    type_map_zone zone(&slot);
    type_map_zone tower(&slot), castle(&slot), rampart(&slot);
    zone.m_alignment = eTownConflux;
    tower.m_alignment = eTownTower;
    castle.m_alignment = eTownCastle;
    rampart.m_alignment = eTownRampart;
    zone.m_hasPrimaryTown = tower.m_hasPrimaryTown = true;
    castle.m_hasPrimaryTown = rampart.m_hasPrimaryTown = true;
    maker->m_zones.push_back(&zone);
    maker->m_zones.push_back(&tower);
    maker->m_zones.push_back(&castle);
    maker->m_zones.push_back(&rampart);
    maker->count_castles();
    maker->m_zones.clear();
    type_treasure_def* elements = findTreasure(*maker, 20, 0);
    zone.m_creatureTownType = eTownConflux;
    check(elements && golems && elements->get_value(&zone, *maker) == 2882 &&
          golems->get_value(&zone, *maker) == -1, "the first unit selects a four-creature dwelling's zone");
    // At draw 19670, only Ice fits below the upper bound of 14517.
    // WoG corrects all three tiers before the scenario has started.
    type_treasure_def* ice = findTreasure(*maker, BLACK_BOX, RMG_BOX_CREATURES + eCreatureIceElemental);
    type_treasure_def* magma = findTreasure(*maker, BLACK_BOX, RMG_BOX_CREATURES + eCreatureMagmaElemental);
    type_treasure_def* energy = findTreasure(*maker, BLACK_BOX, RMG_BOX_CREATURES + eCreatureEnergyElemental);
    check(ice && magma && energy && ice->get_value(&zone, *maker) == 11875 &&
          magma->get_value(&zone, *maker) == 18375 && energy->get_value(&zone, *maker) == 14687,
          "the upgraded elementals use WoG's tiers in Pandora's Boxes");
    type_map_dwelling_def air(7);
    air.m_value = 400;
    air.preparePrices(*maker);
    check(air.get_value(&zone, *maker) == 3200 && akCreatureTypeTraits[eCreatureAirElemental].AI_value == 356,
          "the chosen value of one creature changes its dwelling only");
    zone.m_creatureTownType = eTownTower;
    check(elements && golems && elements->get_value(&zone, *maker) == -1 &&
          golems->get_value(&zone, *maker) > 0, "a Tower zone can receive the Golem Factory");
    maker->count_castles();
    zone.m_creatureTownType = eTownConflux;
    check(elements && elements->get_value(&zone, *maker) == -1,
          "a layout retry without main towns discards the previous dwelling prices");
    bool gone = true;
    for (i = 0; i < all.size(); ++i)
        gone = gone && all[i]->get_type() != PRISON && all[i]->get_type() != BORDER_TENT;
    check(gone, "prisons and Keymaster's Tents are no treasures");
    type_treasure_def* scroll = findTreasure(*maker, SPELL_SCROLL, 5);
    check(scroll && scroll->m_value == 8000, "a scroll of the fifth level is worth 8000");
    type_treasure_def* special = findTreasure(*maker, SPELL_SCROLL, 6);
    type_spell_scroll* travel = special ? TRmgInspection::scroll(*maker, *special) : NULL;
    check(travel && travel->get_kind().m_variant == 6 &&
          (travel->m_spell == eSpellFlight || travel->m_spell == eSpellDimensionWalk ||
           travel->m_spell == eSpellPortal),
          "the last treasure of the draw is a travel scroll that counts as level six");
    delete travel;

    // Five banks of one kind in a zone. Another kind has its own number.
    const TRmgKind crypt(CREATURE_BANK, 11), derelict(CREATURE_BANK, 17), pyramid(PYRAMID, 0),
        fountain(PYRAMID, 2), colosseum(Era::AbyssPlace, Era::Colosseum), level5(SPELL_SCROLL, 5), arena(ARENA, 0);
    maker->m_zoneKindCounts.resize(40);
    maker->countKind(TRmgKind(SPELL_SCROLL, 6), 3);
    check(maker->isKindExhausted(TRmgKind(SPELL_SCROLL, 6), 3) &&
          !maker->isKindExhausted(TRmgKind(SPELL_SCROLL, 6), 4) &&
          !maker->isKindExhausted(level5, 3), "one travel scroll in a zone");
    for (i = 0; i < 5; ++i)
        maker->countKind(crypt, 3);
    check(maker->isKindExhausted(crypt, 3) && !maker->isKindExhausted(crypt, 4) &&
          !maker->isKindExhausted(derelict, 3), "five banks of a kind are the most in a zone");
    maker->countKind(pyramid, 0);
    maker->countKind(fountain, 0);
    check(!maker->isKindExhausted(pyramid, 0) && maker->isKindExhausted(fountain, 0),
          "three Pyramids in a zone, one Fountain");
    for (i = 0; i < 24; ++i)
        maker->countKind(level5, i);
    check(maker->isKindExhausted(level5, 30), "24 scrolls of the fifth level are the most on a map");
    for (i = 0; i < 32; ++i)
        maker->countKind(colosseum, i);
    check(maker->isKindExhausted(colosseum, 35), "and 32 Colosseums");
    for (i = 0; i < 31; ++i)
        maker->countKind(arena, 1);
    check(!maker->isKindExhausted(arena, 1), "a kind without a limit of its own");
    maker->countKind(arena, 1);
    check(maker->isKindExhausted(arena, 1), "has the one of its type");
    check(g_rmgZoneCountLimits[CREATURE_BANK] == 32000 && g_rmgMapCountLimits[PYRAMID] == 256 &&
          g_rmgZoneCountLimits[PYRAMID] == 256 && g_rmgZoneCountLimits[STABLES] == 1,
          "the types of these kinds have no limit in a zone");
    check(maker->spellLevel(eSpellFlight) == 6 && maker->spellLevel(eSpellWaterWalk) == 7 &&
          maker->spellLevel(eSpellPortal) == 6 && maker->spellLevel(eSpellDimensionWalk) == 6 &&
          maker->spellLevel(eSpellSummonBoat) == 7 && maker->spellLevel(eSpellDecay) == 5,
          "travel spells stay out of boxes and ordinary scrolls");
    const TRmgExtension::SpellPool* dry = maker->spellPool();
    check(dry && dry->scrolls[6].size() == 3 && dry->scrolls[6][0] == eSpellFlight &&
          dry->scrolls[6][1] == eSpellDimensionWalk && dry->scrolls[6][2] == eSpellPortal &&
          !dry->boxes[eSpellFlight] && !dry->boxes[eSpellWaterWalk],
          "dry travel scrolls keep the original order of eligible spells");
    delete maker;
    maker = TRmgInspection::make(request(36, 1, RMG_WATER_NORMAL));
    check(maker->spellLevel(eSpellSummonBoat) == akSpellTraits[eSpellSummonBoat].m_level &&
          maker->spellLevel(eSpellSkuttleBoat) == akSpellTraits[eSpellSkuttleBoat].m_level &&
          maker->spellLevel(eSpellWaterWalk) == 6, "only water maps get the three water spells");
    const TRmgExtension::SpellPool* wet = maker->spellPool();
    check(dry && wet && wet->scrolls[6].size() == 4 && wet->scrolls[6][1] == eSpellWaterWalk &&
          dry != wet && dry->scrolls[6].size() == 3,
          "water maps add Water Walk without disturbing the dry pool");

    // A ~~ B can have more sea regions than directed links.
    // 0,1 are the islands. Zones 2,3,4 are water.
    maker->m_zones.resize(5, (type_map_zone*)NULL);
    maker->prepareKindCounts();
    const TRmgKind flotsam(FLOTSAM, 0);
    check(maker->m_zoneKindCounts.size() == 5 && !maker->isKindExhausted(flotsam, 4),
          "the last water zone may receive flotsam");
    maker->countKind(flotsam, 4);
    maker->countKind(flotsam, 5);
    maker->countKind(flotsam, -1);
    check(maker->m_kindCounts[flotsam] == 1 && maker->m_zoneKindCounts[4][flotsam] == 1 &&
          !maker->isKindExhausted(flotsam, 3) && maker->isKindExhausted(flotsam, 5),
          "water zones contribute to the map total and unknown zones do not");
    delete maker;
}

static Era::GenerationEntry* entryOf(int type, int variant)
{
    std::vector<Era::GenerationEntry>& entries = Era::GenerationSettings::get().entries;
    for (int i = 0; i < entries.size(); ++i)
        if (entries[i].kind.m_type == type && entries[i].kind.m_variant == variant)
            return &entries[i];
    return NULL;
}

static bool isRule(const TRmgKindRule& rule, bool enabled, int map, int zone, int value, int density)
{
    return rule.m_enabled == enabled && rule.m_mapLimit == map && rule.m_zoneLimit == zone &&
        rule.m_value == value && rule.m_weight == density;
}

static void checkConfiguredRules()
{
    {
        Maps::PlaceTexts texts(
            "{\"RMG\":{\"objectGeneration\":{"
            "\"4\":{\"map\":12,\"zone\":3,\"value\":4321,\"density\":23},"
            "\"16\":{\"zone\":7,\"13\":{\"enabled\":true,\"density\":37},\"11\":{\"enabled\":false}},"
            "\"20\":{\"density\":44,\"1\":{\"value\":1}},"
            "\"63\":{\"2\":{\"zone\":2},\"3\":{\"optionId\":141},"
            "\"4\":{\"optionId\":17,\"value\":4321,\"density\":37,\"zone\":2,\"map\":8},"
            "\"5\":{\"optionId\":0,\"value\":4321,\"density\":37},"
            "\"10\":{\"optionId\":141,\"enabled\":true,\"value\":9000},\"11\":{\"optionId\":17}},"
            "\"83\":{\"enabled\":false}}}}");
        TRmgExtension all;
        check(Era::readGeneration(all, true), "load generation settings from the map's texts");
        const TRmgKindRule* bank = all.findRule(TRmgKind(CREATURE_BANK, 13));
        const TRmgKindRule* fountain = all.findRule(TRmgKind(PYRAMID, 2));
        check(bank && isRule(*bank, true, -1, 7, 15000, 37) && fountain &&
              isRule(*fountain, true, 256, 2, 4000, 80),
              "settings inherit fields of the type and retain values of other mods");
        check(!all.findRule(TRmgKind(SEER, 0)), "Seer Huts ignore the settings for their type");

        Era::extendGenerator();
        type_random_map_generator* maker = TRmgInspection::make(request(36, 1, RMG_WATER_NONE));
        const type_treasure_def* arena = findTreasure(*maker, ARENA, 0);
        const type_treasure_def* golems = findTreasure(*maker, CREATURE_GENERATOR_4, 1);
        check(arena && arena->m_value == 4321 && arena->get_weight() == 23 &&
              g_rmgMapCountLimits[ARENA] == 12 && g_rmgZoneCountLimits[ARENA] == 12,
              "a type the mods do not change can have limits and a value of its own");
        check(findTreasure(*maker, CREATURE_BANK, 13) && !findTreasure(*maker, CREATURE_BANK, 11),
              "changing the available banks changes the draw");
        check(all.findRule(TRmgKind(PYRAMID, 10)) && !findTreasure(*maker, PYRAMID, 10),
              "settings for a Sphinx cannot enable it while option 141 is off");
        check(findTreasure(*maker, PYRAMID, 11) && !findTreasure(*maker, PYRAMID, 3),
              "the subtype's optionId can move a Sphinx or a dwelling to a different option");
        const type_treasure_def* extra = findTreasure(*maker, PYRAMID, 4);
        const TRmgKindRule* added = all.findRule(TRmgKind(PYRAMID, 4));
        check(extra && extra->m_value == 4321 && extra->get_weight() == 37 && added &&
              isRule(*added, true, 8, 2, 4321, 37) && !findTreasure(*maker, PYRAMID, 5),
              "a new WoG treasure needs both generation settings and an active option");
        bool listed = false;
        for (unsigned int i = 0; i < all.m_treasures.size(); ++i)
            if (all.m_treasures[i].m_type == PYRAMID && all.m_treasures[i].m_variant == 5)
                listed = true;
        check(listed, "the settings list also includes the new kind whose option is off");
        check(golems && golems->get_weight() == 44 && golems->m_value == 1,
              "the factory's configured value replaces the displayed sum");
        delete maker;
    }
    {
        Maps::PlaceTexts texts("{\"RMG.objectGeneration.map\":12,\"RMG.objectGeneration.zone\":5,"
                               "\"RMG.objectGeneration.4.map\":3}");
        Era::extendGenerator();
        type_random_map_generator* maker = TRmgInspection::make(request(36, 1, RMG_WATER_NONE));
        check(g_rmgMapCountLimits[ARENA] == 3 && g_rmgZoneCountLimits[ARENA] == 3 &&
              g_rmgMapCountLimits[WITCH_HUT] == 12 && g_rmgZoneCountLimits[WITCH_HUT] == 5 &&
              g_rmgMapCountLimits[PYRAMID] == 256 && g_rmgZoneCountLimits[PYRAMID] == 256,
              "a common zone limit counts all kinds unless a type sets its own");
        delete maker;
    }
    Era::extendGenerator();
}

static bool limits(const Era::GenerationEntry& entry, int map, int zone, int value, int density,
                   bool enabled, int newMap, int newZone, int newValue, int newDensity)
{
    const TRmgKindRule rule = { true, map, zone, value, density };
    return isRule(entry.limited(rule), enabled, newMap, newZone, newValue, newDensity);
}

static std::string settingsPath()
{
    return std::string(Era::profileDirectory() ? Era::profileDirectory() : ".") + "\\RMG_CustomizeObjectsProperties.ini";
}

static std::string settingsText()
{
    std::string text;
    if (FILE* file = fopen(settingsPath().c_str(), "r")) {
        for (int letter = fgetc(file); letter != EOF; letter = fgetc(file))
            text += char(letter);
        fclose(file);
    }
    return text;
}

static int pageOf(int kind, int subtype)
{
    const Era::GenerationEdit request = { Era::GenerationModeEdit, kind, subtype, subtype, 0,
                                         { true, 0, 0, -1, -1 }, {0} };
    Era::GenerationEditResult result = {0};
    return Era::queryMenu(request, result) ? result.page : -2;
}

// The list behind the window "Generation Settings" (0x1003E2B0) and its rules.
static void checkEntries()
{
    // 0x1003C100
    check(pageOf(PYRAMID, 0) == Era::LearningPage && pageOf(PYRAMID, 2) == Era::WogPage &&
          pageOf(Era::AbyssPlace, Era::Colosseum) == Era::LearningPage &&
          pageOf(Era::AbyssPlace, Era::Gazebo) == Era::LearningPage &&
          pageOf(Era::Warehouse, 3) == Era::IncomePage && pageOf(BLACK_BOX, 0) == Era::BoxPage &&
          pageOf(SHIPWRECK, 0) == Era::BankPage && pageOf(FREELANCERS_GUILD, 0) == Era::PlacePage &&
          pageOf(SPELL_SCROLL, 5) == Era::NoPage && pageOf(BORDER_TENT, 0) == Era::NoPage,
          "each kind has its page in the generation settings");
    const Era::GenerationEntry* arena = entryOf(ARENA, 0);
    const Era::GenerationEntry* stables = entryOf(STABLES, 0);
    const Era::GenerationEntry* dwelling = entryOf(CREATURE_GENERATOR_1, 0);
    const Era::GenerationEntry* creatures = entryOf(BLACK_BOX, RMG_BOX_CREATURES + gCreatureGenerator1Types[0]);
    const Era::GenerationEntry* prison = entryOf(PRISON, 5000);
    check(arena && arena->page == Era::LearningPage && isRule(arena->standard, true, 32, 32, 3000, 50) && stables && stables->standard.m_zoneLimit == 1,
          "the standard is what the generator does");
    check(dwelling && dwelling->standard.m_value == akCreatureTypeTraits[gCreatureGenerator1Types[0]].AI_value &&
          dwelling->standard.m_weight == 40 && creatures && creatures->standard.m_value == -1 &&
          creatures->standard.m_weight == 3, "a dwelling shows the value of its creature");
    check(prison && prison->page == Era::PrisonPage && prison->standard.m_value == 5000,
          "the legacy prison records remain addressable by old presets");
    const Era::GenerationEntry* post = entryOf(TRADING_POST, 0);
    check(post && post->pictures.size() == 3 && post->pictures[0].getType() == TRADING_POST &&
          post->pictures[1].getType() == TRADING_POST && post->pictures[2].getType() == TRADING_POST_2,
          "the Trading Post shows its snow picture last");
    check(entryOf(CREATURE_BANK, 13) && !entryOf(CREATURE_BANK, 13)->standard.m_enabled && !entryOf(SEER, 0),
          "a bank that is switched off is in the list, a Seer's Hut is not");
    type_random_map_generator* maker = TRmgInspection::make(request(36, 1, RMG_WATER_NONE));
    bool listed = true, hidden = true;
    for (int sphinx = 10; sphinx < 14; ++sphinx) {
        listed = listed && entryOf(PYRAMID, sphinx);
        hidden = hidden && !findTreasure(*maker, PYRAMID, sphinx);
    }
    delete maker;
    check(listed && hidden, "a place of WoG is in the list also when its option is off");
    const Era::GenerationEntry* cave = entryOf(PYRAMID, 57);
    const Era::GenerationEntry* school = entryOf(PYRAMID, 62);
    const Era::GenerationEntry* mirror = entryOf(PYRAMID, 66);
    check(cave && isRule(cave->standard, true, 256, 2, 6000, 30) &&
          school && isRule(school->standard, true, 256, 3, 10000, 30) &&
          mirror && isRule(mirror->standard, true, 256, 1, 9000, 40),
          "WoG objects share the map limit but have separate zone limits, values and weights");
    if (!arena)
        return;
    // 0x100339D0
    check(limits(*arena, 50, 99, -7, 20, true, 32, 32, -1, 20) && limits(*arena, 5, 9, 100, 20, true, 5, 5, 100, 20) &&
          limits(*arena, -3, 5, 100, 20, false, 0, 0, 100, 20) && limits(*arena, 5, 0, 100, 20, false, 5, 0, 100, 20),
          "the limits stay between 0 and those of the type");
    check(limits(*arena, 5, 5, 100, -1, true, 5, 5, 100, -1) && limits(*arena, 5, 5, 100, -2, false, 5, 5, 100, -1) &&
          limits(*arena, 5, 5, 100, 0, false, 5, 5, 100, 0) &&
          limits(*arena, 0, 5, 100, 100000, true, 0, 0, 100, 99999), "and the density up to 99999");
    // 0x10033AC0: below the standard for the limits, up to 14 times for the amounts.
    Era::g_generationRandom.seed(1);
    check(isRule(arena->random(), true, 3, 3, 1875, 25) && Era::g_generationRandom.next() == 29358,
          "the first seven private RMG draws set an Arena's limits, value and density");
    bool good = true, on = false, off = false;
    for (int i = 0; i < 400; ++i) {
        const TRmgKindRule rule = arena->random();
        on = on || rule.m_enabled;
        off = off || !rule.m_enabled;
        good = good && rule.m_mapLimit >= 0 && rule.m_mapLimit < 32 && rule.m_zoneLimit >= 0 &&
            rule.m_zoneLimit <= rule.m_mapLimit && rule.m_value >= 3000 >> 4 && rule.m_value <= 3000 * 14 &&
            rule.m_weight >= 50 >> 4 && rule.m_weight <= 50 * 14;
    }
    check(good && on && off, "the dice stay within their bounds");
}

static void checkDescription()
{
    Maps::PlaceTexts texts(
        "{\"RMGDescription\":{\"map_creation\":\"%s %% %i %i %i %i %i %s %i\",\"separator\":\" / \","
        "\"water_islands\":\"Sea\",\"original_map\":\"Original\",\"first_expansion\":\"Blade\","
        "\"second_expansion\":\"Shadows\",\"third_expansion\":\"Realm\","
        "\"is_human\":\" played\",\"town_choice\":\" chose \"}}");
    Era::extendGenerator();
    check(g_rmgNames && g_rmgOfPlugins, "the game installs the generator's description with the rules");
    if (!g_rmgNames)
        return;
    static const char* const players[kNumPlayers] = { "Red", "Blue" };
    static const char* const towns[kNumTownTypes + 1] = { "Random", "Castle" };
    TRmgNames names = *g_rmgNames;
    names.players = players;
    names.towns = towns;
    type_map_generator setup = request(36, 1, RMG_WATER_ISLANDS);
    setup.set_human_positions(2, 2);
    setup.set_town(1, eTownCastle);
    type_random_map_generator* maker = TRmgInspection::make(setup);
    maker->m_randomSeed = -91;
    maker->m_templateName = std::string(560, 'X');
    check(TRmgInspection::description(*maker, names) ==
          maker->m_templateName + " % -91 36 1 1 1 Sea 3 / Realm / Red played / Blue chose Castle",
          "a WoG header uses the third expansion key with the chosen language, seats and towns");
    const TRmgExtension* extension = g_rmgExtension;
    g_rmgExtension = NULL;
    check(TRmgInspection::description(*maker,names) ==
          maker->m_templateName + " % -91 36 1 1 1 Sea 3 / Shadows / Red played / Blue chose Castle",
          "the same request without a WoG extension writes a Shadow of Death description");
    delete maker;
    g_rmgExtension = extension;
    setup.set_release_version(RMG_MAP_RESTORATION_OF_ERATHIA);
    maker = TRmgInspection::make(setup);
    check(TRmgInspection::description(*maker,names).find(" / Original / ")!=std::string::npos,
          "a Restoration header keeps the original edition label");
    delete maker;
    setup.set_release_version(RMG_MAP_ARMAGEDDONS_BLADE);
    maker = TRmgInspection::make(setup);
    check(TRmgInspection::description(*maker,names).find(" / Blade / ")!=std::string::npos,
          "an Armageddon header keeps the first expansion label");
    delete maker;
}

static void checkBoxCategory()
{
    Maps::PlaceTexts texts(
        "{\"RMG.text.dlg.pandora.category\":{\"expanded\":{\"hint\":\"Collapse this group\"},"
        "\"collapsed\":{\"hint\":\"Expand this group\"}}}");
    button category;
    for (int i = 0; i < 3; ++i) {
        const bool open = i != 1;
        Era::updateBoxCategory(category,open);
        // The widget getter aliases the rollover when no separate right-click
        // text exists. The generation window suppresses that fallback for categories.
        const char* hint = category.get_help_text();
        check(hint && !strcmp(hint, open ? "Collapse this group" : "Expand this group") &&
              category.get_rclick_text() == hint,
              "a Pandora category updates its rollover on both toggles without assigning separate right-click text");
    }
}

static void checkNames()
{
    Maps::PlaceTexts texts(
        "{\"RMG\": {\"objectGeneration\": {\"6\": {\"0\": {\"name\": \"Box\"}}, \"62\": {\"0\": {\"name\": \"Prison\"}}},"
        " \"text\": {\"dlg\": {\"prison\": {\"display\": \"%s: %d XP\"}, \"pandora\": {"
        "\"display\": {\"monsters\": \"%s: %s\", \"gold\": \"%s: %d %s\", \"experience\": \"%s: %d XP\","
        " \"magicSingle\": \"%s: spells L%d (%s)\", \"magicRange\": \"%s: spells L%d-%d (%s)\"},"
        "\"school\": {\"air\": \"A\", \"fire\": \"F\", \"water\": \"W\", \"earth\": \"E\", \"separator\": \", \"}}}}}}");
    const Era::GenerationEntry* gold = entryOf(BLACK_BOX, RMG_BOX_GOLD + 5000);
    const Era::GenerationEntry* experience = entryOf(BLACK_BOX, RMG_BOX_EXPERIENCE + 10000);
    const Era::GenerationEntry* level = entryOf(BLACK_BOX, RMG_BOX_SPELLS + 3 * 256 + 3 * 16 + 15);
    const Era::GenerationEntry* school = entryOf(BLACK_BOX, RMG_BOX_SPELLS + 256 + 5 * 16 + eSchoolEarth);
    const Era::GenerationEntry* prison = entryOf(PRISON, 90000);
    check(gold && gold->name() == std::string("Box: 5000 ") + gResourceNames[GOLD] &&
          experience && experience->name() == "Box: 10000 XP" && prison && prison->name() == "Prison: 90000 XP",
          "the names of boxes and prisons tell what is in them");
    check(gold && gold->objectName() == "Box" && prison && prison->objectName() == "Prison",
          "the right-click panel names boxes and prisons without the row's amount");
    check(level && level->name() == "Box: spells L3 (A, F, W, E)" && school && school->name() == "Box: spells L1-5 (E)",
          "also the levels and schools of the spells");
    check(school && school->section() == "6_0_magic.1.5.8_0" && gold->section() == "6_0_gold.5000_0" &&
          prison->section() == "62_0_prison.90000_0" && entryOf(PYRAMID, 2)->section() == "63_2_0",
          "each kind has a section in the file, with the name of the original");
}

static void checkSettings()
{
    Era::GenerationSettings& settings = Era::GenerationSettings::get();
    Era::GenerationEntry* arena = entryOf(ARENA, 0);
    Era::GenerationEntry* box = entryOf(BLACK_BOX, RMG_BOX_SPELLS + 256 + 5 * 16 + eSchoolEarth);
    Era::GenerationEntry* prison = entryOf(PRISON, 0);
    Era::GenerationEntry* bank = entryOf(CREATURE_BANK, 13);
    if (!arena || !box || !prison || !bank)
        return;
    arena->chosen.m_zoneLimit = 3;
    arena->chosen.m_value = 7000;
    box->chosen.m_enabled = false;
    prison->chosen.m_weight = 500;
    bank->chosen.m_enabled = true;
    settings.page = Era::BoxPage;
    check(settings.save(), "the generation settings are written");
    const std::string text = settingsText();
    check(!text.find("[DlgSettings]\nlastPageId=8\nalwaysRandom=0\n[") &&
          text.find("[4_0_0]\nzone=3\nvalue=7000\n") != std::string::npos &&
          text.find("[6_0_magic.1.5.8_0]\nenabled=0\n") != std::string::npos &&
          text.find("[62_0_prison.0_0]\ndensity=500\n") != std::string::npos &&
          text.find("[16_13_0]\nenabled=1\n") != std::string::npos && std::count(text.begin(), text.end(), '[') == 5,
          "only with what differs from the standard");
    settings.page = Era::PlacePage;
    arena->chosen = arena->standard;
    settings.read();
    check(settings.page == Era::BoxPage && isRule(arena->chosen, true, 32, 3, 7000, 50) && !box->chosen.m_enabled &&
          bank->chosen.m_enabled && prison->chosen.m_weight == 500, "and are read again");
    settings.page = Era::PrisonPage;
    check(settings.savePage(), "save an older preset pointing at prison settings");
    settings.read();
    check(!settings.editable(settings.page) && settings.openingPage() == Era::PlacePage &&
          prison->chosen.m_weight == 500,
          "a disabled prison tab keeps old settings but opens an editable page instead");
    settings.page = Era::WogPage;
    check(settings.savePage() && settingsText().find("lastPageId=6") != std::string::npos &&
          settingsText().find("[4_0_0]") != std::string::npos, "leaving the window keeps its page only");

    Era::extendGenerator();
    type_random_map_generator* maker = TRmgInspection::make(request(36, 1, RMG_WATER_NONE));
    maker->m_zoneKindCounts.resize(2);
    int i;
    for (i = 0; i < 3; ++i)
        maker->countKind(TRmgKind(ARENA, 0), 1);
    const type_treasure_def* made = findTreasure(*maker, ARENA, 0);
    check(made && made->m_value == 7000 && made->get_weight() == 50 &&
          maker->isKindExhausted(TRmgKind(ARENA, 0), 1) && !maker->isKindExhausted(TRmgKind(ARENA, 0), 0) &&
          !findTreasure(*maker, BLACK_BOX, box->kind.m_variant) && findTreasure(*maker, CREATURE_BANK, 13),
          "random maps follow them");
    check(!findTreasure(*maker, PRISON, 0), "a legacy setting cannot insert an unassigned captive");
    delete maker;

    settings.alwaysRandom = true;
    Era::g_generationRandom.seed(1);
    Era::extendGenerator();
    const TRmgKindRule* blackMarket = g_rmgExtension->findRule(TRmgKind(BLACK_MARKET, 0));
    check(blackMarket && isRule(*blackMarket, true, 3, 3, 5000, 10),
          "the first private RMG rolls go to the Black Market, first on the Places page");
    const TRmgKindRule first = *g_rmgExtension->findRule(TRmgKind(WINDMILL, 0));
    bool changes = false;
    for (i = 0; i < 8 && !changes; ++i) {
        Era::extendGenerator();
        const TRmgKindRule next = *g_rmgExtension->findRule(TRmgKind(WINDMILL, 0));
        changes = !isRule(next, first.m_enabled, first.m_mapLimit, first.m_zoneLimit, first.m_value, first.m_weight);
    }
    check(changes && isRule(arena->chosen, true, 32, 3, 7000, 50),
          "each map can have settings of its own, the chosen ones stay");

    Era::closeMenu();
    check(!g_rmgExtension && !g_rmgOfPlugins && settings.entries.empty(),
          "closing the profile releases both the generator and its dialog entries");
    arena = entryOf(ARENA, 0);
    check(arena && !settings.alwaysRandom && settings.page == Era::WogPage &&
          isRule(arena->chosen, true, 32, 3, 7000, 50),
          "the next map rereads the saved page and choices without unsaved dice settings");
    DeleteFileA(settingsPath().c_str());
    settings.read();
    check(arena && !settings.alwaysRandom && settings.page == Era::PlacePage && isRule(arena->chosen, true, 32, 32, 3000, 50),
          "without the file everything is standard");
}

// What stands on a finished map.
static void checkPlaces(const type_random_map_generator& maker, bool& prisons, bool& gates, bool& quests)
{
    for (int i = 0; i < maker.m_objects.size(); ++i) {
        type_object* object = maker.m_objects[i];
        const TObjectType* prototype = object->get_link()->m_prototype;
        const type_map_square* square = maker.m_map.get_square(object->get_location());
        switch (prototype->getType()) {
        case PRISON:
            prisons = true;
            break;
        case UNDERGROUND_GATE:
            if (!prototype->getRecommendedTerrainMask()[maker.m_zones[square->get_zone_number()]->get_terrain()])
                gates = false;
            break;
        case SEER: {
            const int wanted = static_cast<type_seer_hut*>(object)->m_artifact;
            if (wanted >= 0 && akArtifactTraits[wanted].m_targetCombo != NO_ARTIFACT_COMBINATION)
                quests = false;
            break;
        }
        }
    }
}

// A map from the first draw to the file, the same in every run.
static bool generate(const char* name, int size, int levels, int seed)
{
    type_random_map_generator* maker = TRmgInspection::make(request(size, levels, RMG_WATER_NONE));
    srand(seed);
    TGzFile file(name, "wb6");
    const bool made = maker->make_map() && maker->save(&file);
    delete maker;
    return made;
}

static void checkAdvancedHeroes()
{
    std::bitset<kNumHeroes> pool;
    // The generator runs before beginScenario. The profile alone must be enough.
    Era::endScenario();
    check(!akHeroTraits[eHeroLordHaart].m_availableInExpansion && akHeroTraits[eHeroAdrienne].m_special,
          "closing a scenario restores the ordinary hero table");
    const int seed = lastSeed();
    check(Era::preflightProfile() && Era::menuRevision() && !Era::running() && !Era::plugins() &&
          !Era::handles(Era::onGenerationProfile) && Era::moduleSetting("advanced_classes") == -1 &&
          Era::generationHeroes(false, pool) && pool[eHeroAdrienne] && pool[eHeroLordHaart] &&
          seed == lastSeed() && Era::chosenModule("advanced_classes") == 0 &&
          Era::nextSetting("advanced_classes", 7) == 0,
          "the preflight rules see setting zero without starting a game or drawing game rolls");
    const unsigned menu = Era::menuRevision();
    check(Era::extendGenerator() && menu == Era::menuRevision(),
          "generation uses the same profile that offered the starting heroes");
    type_map_generator setup = request(36, 1, RMG_WATER_NONE);
    for (int version = RMG_MAP_ARMAGEDDONS_BLADE; version <= RMG_MAP_SHADOW_OF_DEATH; ++version) {
        setup.set_release_version(type_release_version(version));
        type_random_map_generator* maker = TRmgInspection::make(setup);
        bool open = true;
        for (int id = 0; id < kNumHeroes; ++id)
            open = open && !maker->m_disabledHeroes[id];
        check(open, "the Advanced Classes profile opens every hero in the random map mask");
        delete maker;
    }
    std::string original;
    if (!Era::readFile(Era::profileConfig(), original)) {
        check(false, "read the profile used for generation");
        return;
    }
    {
        Era::GenerationLaunch launch(true);
        check(Era::replaceFile(Era::profileConfig(), "# menu only\n") &&
              Era::beginScenario(false) && !Era::menuRevision() && !g_rmgExtension &&
              Era::moduleSetting("advanced_classes") == 0,
              "a generated game starts with the captured profile even after a disk change");
    }
    const std::string saved = Era::presentChoice();
    Era::endScenario();
    check(Era::prepareMenu() && Era::menuRevision() != menu && Era::generationHeroes(false, pool) &&
          !pool[eHeroAdrienne] && !pool[eHeroLordHaart],
          "a comment-only profile gets the ordinary generation rules");
    check(Era::replaceFile(Era::profileConfig(), "advanced_classes\nwog_hidden_skills\n") &&
          Era::prepareMenu() && Era::chosenModule("advanced_classes") == 0 &&
          Era::nextSetting("wog_hidden_skills") < 0 && Era::chosenModule("wog_hidden_skills") < 0,
          "pregame queries respect the module default and Advanced Classes exclusions");
    check(Era::replaceFile(Era::profileConfig(), "# menu only\n"), "clear the menu selection again");
    gbRemoteOn = 1;
    check(!Era::menuRevision() && !Era::generationHeroes(false, pool), "network setup does not run generation scripts");
    gbRemoteOn = 0;
    check(Era::beginScenario(true, saved) && Era::moduleSetting("advanced_classes") == 0,
          "loading a map ignores the next launcher's selection");
    Era::endScenario();
    check(Era::beginScenario(false) && Era::moduleSetting("advanced_classes") < 0,
          "a later authored game rereads the launcher profile");
    Era::endScenario();
    check(Era::replaceFile(Era::profileConfig(), original), "restore the generation test profile");
}

static void checkRivers()
{
    type_random_map_generator* maker = TRmgInspection::make(request(36, 1, RMG_WATER_NONE));
    type_random_map& map = maker->m_map;
    map.clear();
    // Both searches inspect north last. The snow at X rejects a clear river.
    // The first search starts at J, the second from all three S cells.
    //
    //      X S S
    //      J S ~       ~ water elsewhere
    type_map_square* end = map.get_square(11, 11);
    type_map_square* join = map.get_square(11, 12);
    end->set_terrain(eTerrainSnow, 0, false, false);
    end->set_water_source(true);
    join->set_terrain(eTerrainGrass, 0, false, false);
    maker->createRiverToJoin(type_3d_point(11, 12, 0));
    check(end->get_distance_to_center() == RMG_UNREACHED_COST && end->get_river_type() == eRiverClear &&
          join->get_river_type() == eRiverNone, "an isolated join receives its first tile only");
    for (int snow = 1; snow >= 0; --snow) {
        map.clear();
        end->set_terrain(snow ? eTerrainSnow : eTerrainGrass, 0, false, false);
        end->set_water_sink(true);
        join->set_terrain(eTerrainGrass, 0, false, false);
        map.get_square(12, 12)->set_terrain(eTerrainGrass, 0, false, false);
        map.get_square(12, 11)->set_terrain(eTerrainGrass, 0, false, false);
        map.get_square(13, 11)->set_terrain(eTerrainGrass, 0, false, false);
        TRmgInspection::routeRiver(*maker, type_3d_point(12, 12, 0));
        if (snow)
            check(end->get_distance_to_center() == RMG_UNREACHED_COST && end->get_river_type() == eRiverClear &&
                  join->get_distance_to_center() < RMG_UNREACHED_COST && join->get_river_type() == eRiverNone,
                  "the outlet receives a tile before the missing predecessor ends the river");
        else
            check(end->get_distance_to_center() < RMG_UNREACHED_COST && end->get_river_type() == eRiverClear &&
                  map.get_square(12, 11)->get_river_type() == eRiverClear,
                  "reachable outlets connect back to the source");
    }
    delete maker;
}

static void checkWaterTowns()
{
    bool water = false, neutral = true;
    for (int seed = 40; seed < 43 && !water; ++seed) {
        type_random_map_generator* maker = TRmgInspection::make(request(72, 1, RMG_WATER_ISLANDS));
        srand(seed);
        if (maker->make_map())
            for (unsigned i = 0; i < maker->m_zones.size(); ++i) {
                const type_map_zone& zone = *maker->m_zones[i];
                if (zone.get_terrain() != eTerrainWater)
                    continue;
                water = true;
                neutral = neutral && zone.get_town() == eTownNeutral;
                for (int faction = 0; faction < kNumTownTypes; ++faction)
                    neutral = neutral && !zone.get_definition()->m_allowedTowns[faction];
            }
        delete maker;
    }
    check(water && neutral,"added water zones never draw a town from uninitialized flags");
}

static void checkMap()
{
    Era::extendGenerator();
    checkRivers();
    checkWaterTowns();
    bool made = true;
    int i;
    for (i = 0; i < 8; ++i)
        made = made && generate("random-test.h3m", 36, 1 + i % 2, 1 + i);
    check(made, "random maps with WoG's table are made to the end");
    if (made) {
        TGzFile file("random-test.h3m", "rb");
        NewSMapHeader header;
        check(header.Read(&file, 0) >= 0 && header.iVersion == MAP_FORMAT_WAKE_OF_GODS &&
              header.IsPlayable && header.Size == 36 && header.HasTwoLayers,
              "the last generated map reopens with the WoG format and both levels");
    }
    remove("random-test.h3m");
    bool prisons = false, gates = true, quests = true, whole = true;
    for (i = 0; i < 6; ++i) {
        type_random_map_generator* maker = TRmgInspection::make(request(72, 2, RMG_WATER_NONE));
        srand(100 + i);
        if (maker->make_map())
            checkPlaces(*maker, prisons, gates, quests);
        else
            whole = false;
        delete maker;
    }
    check(whole && !prisons, "no prison stands on a random map");
    check(gates, "each gate has a picture for its ground");
    check(quests, "no quest asks for a part of a combination");
    g_rmgExtension = NULL;
}
}

static void checkGeneration()
{
    check(akAdvObjectTypeTraits[TOWN].m_baseType == TOWN &&
          akAdvObjectTypeTraits[MONSTER].m_baseType == MONSTER &&
          akAdvObjectTypeTraits[TERRAIN_BRUSH_2].m_baseType == TERRAIN_BRUSH,
          "terrain variants share prototypes while towns and monsters have their own");
    Generation::checkSelection();
    Generation::checkSelectionWheel();
    Generation::checkRememberedChoices();
    Generation::checkTable();
    Generation::checkRandomDwelling();
    Generation::checkConfiguredRows();
    Generation::checkFiles();
    Generation::checkTreasures();
    Generation::checkEntries();
    Generation::checkNames();
    Generation::checkDescription();
    Generation::checkBoxCategory();
    Generation::checkConfiguredRules();
    Generation::checkSettings();
    Generation::checkMap();
}
