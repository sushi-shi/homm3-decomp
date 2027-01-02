// Every page of the specifications played through on a shipped map: once with
// Cancel, after which the map must be the same, and once with OK, after which
// it must have what was entered and come back from its file.
#include "dialogs_specs.h"

#include <algorithm>
#include <map>
#include <sstream>

#include "armygrp.h"
#include "artifact.h"
#include "heroid.h"
#include "Editor/GameResource.h"
#include "Editor/Hero.h"
#include "Editor/MapFile.h"
#include "Editor/MapObjectName.h"
#include "Editor/Monster.h"
#include "Editor/Resources.h"
#include "Editor/TimedEvent.h"
#include "Editor/Town.h"
#include "Editor/VictoryCondition.h"
#include "Editor/resource.h"

using namespace dialogs;
using map_test::check;
using map_test::checkSame;
using map_test::kFixesBugs;
using map_test::unpackedBytes;

namespace specs_test {
namespace {

bool isUsable(const Dialog& dialog, i32 id)
{
    return dialog.control(id).isUsable();
}

std::string textOf(const Dialog& dialog, i32 id)
{
    return dialog.control(id).text().bytes();
}

bool isChecked(const Dialog& dialog, i32 id)
{
    return dialog.get<Button>(id).check() != 0;
}

void setChecked(Dialog& dialog, i32 id, bool checked)
{
    if (isChecked(dialog, id) != checked)
        press(dialog, id);
}

std::string chosenText(const Dialog& dialog, i32 id)
{
    const auto& items = dialog.get<ItemControl>(id);
    return items.itemText(items.selected()).bytes();
}

intptr_t chosen(const Dialog& dialog, i32 id)
{
    const auto& items = dialog.get<ItemControl>(id);
    return items.itemData(items.selected());
}

void chooseData(Dialog& dialog, i32 id, intptr_t data)
{
    choose(dialog, id, dialog.get<ItemControl>(id).itemWith(data));
}

bool cannotType(Dialog& dialog, i32 id, const std::string& text)
{
    try {
        type(dialog, id, utf8::Text::fromBytes(text));
    } catch (const std::logic_error&) {
        return true;
    }
    return false;
}

void leave(Dialog& dialog)
{
    dialog.root().setFocus(nullptr);
}

// The first scenario that has what is wanted.
class Subject {
public:
    using Wanted = std::function<bool(const TGameMap& map)>;

    Subject(Script& script, const std::string& name, const Wanted& wanted) : m_script(script), m_name(name)
    {
        for (const std::string& file : map_test::installedMaps()) {
            m_map = map_test::load(file);
            if (wanted(*m_map))
                return;
        }
        throw std::runtime_error("no shipped map is " + name);
    }

    const TGameMap& map() const { return *m_map; }

    // The step first with Cancel and then with OK.
    void change(const Step& step)
    {
        const std::string before = unpackedBytes(*m_map);
        const bool changed = edit(*m_map, m_script, [&step](Dialog& sheet) {
            step(sheet);
            press(sheet, IDCANCEL);
        });
        check(!changed, m_name + ": Cancel keeps the map");
        checkSame(before, unpackedBytes(*m_map), m_name + " after Cancel");
        check(confirm([&step](Dialog& sheet) {
                  step(sheet);
                  press(sheet, IDOK);
              }),
              m_name + ": OK changes the map");
        check(unpackedBytes(*m_map) != before, m_name + " is another in the file");
        checkFile();
    }

    // The step closes the sheet.
    bool confirm(const Step& step) { return edit(*m_map, m_script, step); }

    void checkFile() const
    {
        const std::string saved = unpackedBytes(*m_map);
        checkSame(saved, unpackedBytes(*map_test::load({ m_name, packMap(*m_map) })), m_name + " from its file");
    }

private:
    Script& m_script;
    std::string m_name;
    std::auto_ptr<TGameMap> m_map;
};

i32 playersOn(const TGameMap& map)
{
    return static_cast<i32>(map.getNumPlayableSlots());
}

bool isExpansion2(const TGameMap& map)
{
    return map.getVersion() == GAME_VERSION_SOD;
}

// --- The general page -------------------------------------------------------------

void general(Script& script)
{
    Subject subject(script, "a map of one level", [](const TGameMap& map) {
        return isExpansion2(map) && !map.isTwoLayer() && map.getMaxHeroLevel() == MAP_NO_HERO_LEVEL_LIMIT;
    });
    subject.change([](Dialog& sheet) {
        Page& page = turnTo(sheet, IDD_MAP_SPECS_GENERAL);
        check(!isUsable(page, IDC_VERSION_ROE_RADIO) && !isUsable(page, IDC_VERSION_AB_RADIO)
                  && isUsable(page, IDC_VERSION_SOD_RADIO),
              "a map has no way back to an older version");
        check(cannotType(page, IDC_MAP_NAME_EDIT, std::string(31, 'x')), "a name has 30 letters");
        type(page, IDC_MAP_NAME_EDIT, "The Long Way");
        check(cannotType(page, IDC_MAP_DESCRIPTION_EDIT, std::string(301, 'x')), "a description has 300 letters");
        type(page, IDC_MAP_DESCRIPTION_EDIT, "Up the hill\r\n\r\nand down");
        press(page, IDC_DIFFICULTY_EASY_RADIO);
        press(page, IDC_DIFFICULTY_IMPOSSIBLE_RADIO);
        check(!isUsable(page, IDC_HERO_LEVEL_EDIT), "there is no limit to a hero's level");
        press(page, IDC_LIMIT_HERO_LEVEL_CHECK);
        check(textOf(page, IDC_HERO_LEVEL_EDIT) == "1", "the lowest limit is offered");
        type(page, IDC_HERO_LEVEL_EDIT, "0");
        leave(page);
        check(textOf(page, IDC_HERO_LEVEL_EDIT) == "1", "a limit is at least 1");
        type(page, IDC_HERO_LEVEL_EDIT, "98");
        step(page, IDC_HERO_LEVEL_SPIN, 1);
        step(page, IDC_HERO_LEVEL_SPIN, 1);
        press(page, IDC_TWO_LEVEL_MAP_CHECK);
    });
    const TGameMap& map = subject.map();
    check(map.getName() == "The Long Way" && map.getDesc() == "Up the hill\n\nand down", "the map's name and description");
    check(map.getDifficulty() == 4 && map.getMaxHeroLevel() == 99, "the map's difficulty and limit");
    check(map.isTwoLayer(), "the map has an underground");
    for (u32 y = 0; y < map.getHeight(); ++y)
        for (u32 x = 0; x < map.getWidth(); ++x)
            if (map.getLayer(true).getCell(x, y).getTerrainType() != eTerrainRock)
                throw std::runtime_error("the new underground is not all rock");

    // The question comes whichever page is in front, and No goes back to it.
    subject.confirm([&script](Dialog& sheet) {
        Page& page = turnTo(sheet, IDD_MAP_SPECS_GENERAL);
        press(page, IDC_TWO_LEVEL_MAP_CHECK);
        press(page, IDC_LIMIT_HERO_LEVEL_CHECK);
        check(textOf(page, IDC_HERO_LEVEL_EDIT).empty(), "a limit that is off shows no number");
        Page& front = turnTo(sheet, IDD_MAP_SPECS_RUMORS);
        script.then([](Dialog& question) { press(question, IDNO); });
        press(sheet, IDOK);
        check(isUsable(front, IDC_RUMORS_ADD_BUTTON), "the sheet stays open");
        script.then([](Dialog& question) { press(question, IDYES); });
        press(sheet, IDOK);
    });
    check(!map.isTwoLayer() && map.getMaxHeroLevel() == MAP_NO_HERO_LEVEL_LIMIT, "the underground and the limit are gone");
    subject.checkFile();
}

void version(Script& script)
{
    Subject subject(script, "a map of the first game", [](const TGameMap& map) {
        return map.getVersion() == GAME_VERSION_ROE;
    });
    subject.change([](Dialog& sheet) {
        Page& page = turnTo(sheet, IDD_MAP_SPECS_GENERAL);
        check(!isUsable(page, IDC_LIMIT_HERO_LEVEL_CHECK), "the first game has no limit to a hero's level");
        press(page, IDC_VERSION_AB_RADIO);
    });
    check(subject.map().getVersion() == GAME_VERSION_AB, "the map is one of Armageddon's Blade");
    subject.change([](Dialog& sheet) {
        Page& page = turnTo(sheet, IDD_MAP_SPECS_GENERAL);
        check(!isUsable(page, IDC_VERSION_ROE_RADIO) && isUsable(page, IDC_LIMIT_HERO_LEVEL_CHECK), "what it can be now");
        press(page, IDC_VERSION_SOD_RADIO);
    });
    check(isExpansion2(subject.map()), "the map is one of Shadow of Death");
}

// --- The underground and what was in it ------------------------------------------------

bool isBelow(const TMapObjectRef& ref)
{
    return ref.getBSecondLayer();
}

// The item of a town of the underground, whose place ends with its level.
i32 itemBelow(const Dialog& dialog, i32 id)
{
    const auto& items = dialog.get<ItemControl>(id);
    for (i32 index = 0; index < items.count(); ++index) {
        const std::string& text = items.itemText(index).bytes();
        if (text.compare(text.size() - 4, 4, ", 1)") == 0)
            return index;
    }
    throw std::logic_error("no town of the underground is listed");
}

// The players who have something on the map when the underground is gone.
i32 playersAbove(const TGameMap& map)
{
    TGameMap above(map);
    if (above.isTwoLayer())
        above.removeSecondLayer();
    return playersOn(above);
}

// The first player with a town in the underground, or kNumPlayers.
i32 ownerBelow(const TGameMap& map)
{
    i32 player = 0;
    for (; player < kNumPlayers; ++player) {
        const std::set<TMapObjectRef>& towns = map.getPlayerTownRefs(TPlayer(player));
        if (std::any_of(towns.begin(), towns.end(), isBelow))
            break;
    }
    return player;
}

// A main town and two conditions in the underground that the same OK deletes.
void undergroundDeleted(Script& script)
{
    Subject subject(script, "a map with a player's town in the underground", [](const TGameMap& map) {
        return map.getVersion() >= GAME_VERSION_AB && ownerBelow(map) < kNumPlayers && playersAbove(map) == playersOn(map);
    });
    const i32 owner = ownerBelow(subject.map());
    subject.confirm([&script, owner](Dialog& sheet) {
        Page& players = turnTo(sheet, IDD_MAP_SPECS_PLAYER_SPECS);
        chooseData(players, IDC_PLAYER_COMBO, owner);
        setChecked(players, IDC_HAS_MAIN_TOWN_CHECK, true);
        choose(players, IDC_MAIN_TOWN_COMBO, itemBelow(players, IDC_MAIN_TOWN_COMBO));
        Page& victory = turnTo(sheet, IDD_MAP_SPECS_VICTORY_COND);
        press(victory, IDC_CAPTURE_TOWN_RADIO);
        Dialog& capture = panel(victory);
        choose(capture, IDC_TOWN_COMBO, itemBelow(capture, IDC_TOWN_COMBO));
        Page& loss = turnTo(sheet, IDD_MAP_SPECS_LOSS_COND);
        press(loss, IDC_LOSE_TOWN_RADIO);
        Dialog& lose = panel(loss);
        choose(lose, IDC_TOWN_COMBO, itemBelow(lose, IDC_TOWN_COMBO));
        press(turnTo(sheet, IDD_MAP_SPECS_GENERAL), IDC_TWO_LEVEL_MAP_CHECK);
        script.then([](Dialog& question) { press(question, IDYES); });
        press(sheet, IDOK);
    });
    const TGameMap& map = subject.map();
    check(!map.isTwoLayer(), "the underground is deleted");
    check(!map.getPlayers()[owner].getBHasMainTown(), "the main town went with it");
    check(!map.getPVictoryCondition() && !map.getPLossCondition(), "the conditions went with it");
    subject.checkFile();

    // In the original a player who has nothing any more stays, if the players'
    // page was in front.
    for (const bool looksAtPlayers : { false, true }) {
        Subject lost(script, "a map with a player who is only in the underground", [](const TGameMap& other) {
            return playersAbove(other) < playersOn(other);
        });
        const i32 all = playersOn(lost.map());
        const i32 left = playersAbove(lost.map());
        lost.confirm([&script, looksAtPlayers](Dialog& sheet) {
            if (looksAtPlayers)
                turnTo(sheet, IDD_MAP_SPECS_PLAYER_SPECS);
            press(turnTo(sheet, IDD_MAP_SPECS_GENERAL), IDC_TWO_LEVEL_MAP_CHECK);
            script.then([](Dialog& question) { press(question, IDYES); });
            press(sheet, IDOK);
        });
        i32 present = 0;
        for (i32 player = 0; player < kNumPlayers; ++player)
            present += lost.map().getPlayers()[player].getBPresent();
        check(present == (looksAtPlayers && !kFixesBugs ? all : left), "the players after the underground");
    }
}

// --- Players --------------------------------------------------------------------------

const i32 kTownTypeChecks[] = { IDC_CASTLE_CHECK, IDC_RAMPART_CHECK, IDC_TOWER_CHECK, IDC_INFERNO_CHECK,
                                IDC_NECROPOLIS_CHECK, IDC_DUNGEON_CHECK, IDC_STRONGHOLD_CHECK, IDC_FORTRESS_CHECK,
                                IDC_CONFLUX_CHECK };

void players(Script& script)
{
    Subject subject(script, "a map of Shadow of Death for several players", [](const TGameMap& map) {
        const TArray<TPlayerInfo, kNumPlayers>& all = map.getPlayers();
        return isExpansion2(map) && playersOn(map) > 2 && !all[1].getBCustomTownTypes() && all[1].getBHumanPlayable()
            && all[0].getBPresent();
    });
    subject.change([](Dialog& sheet) {
        Page& page = turnTo(sheet, IDD_MAP_SPECS_PLAYER_SPECS);
        chooseData(page, IDC_PLAYER_COMBO, 1);
        check(!isUsable(page, IDC_CASTLE_CHECK) && !isUsable(page, IDC_RANDOM_TOWN_CHECK), "the town types follow the map");
        press(page, IDC_CUSTOMIZE_CHECK);
        setChecked(page, IDC_RANDOM_TOWN_CHECK, true);
        for (const i32 id : kTownTypeChecks)
            check(isChecked(page, id) && !isUsable(page, id), "a random town can be of any type");
        press(page, IDC_RANDOM_TOWN_CHECK);
        for (const i32 id : kTownTypeChecks)
            press(page, id);
        check(!isUsable(sheet, IDOK), "a player needs a town type");
        press(page, IDC_CUSTOMIZE_CHECK);
        check(isUsable(sheet, IDOK), "or those of the map");
        press(page, IDC_CUSTOMIZE_CHECK);
        for (const i32 id : kTownTypeChecks)
            setChecked(page, id, false);
        press(page, IDC_RANDOM_TOWN_CHECK);
        check(isUsable(sheet, IDOK), "or a random one");
        press(page, IDC_RANDOM_TOWN_CHECK);
        for (const i32 id : kTownTypeChecks)
            setChecked(page, id, id == IDC_TOWER_CHECK || id == IDC_CONFLUX_CHECK);
        choose(page, IDC_BEHAVIOR_COMBO, 2);
        press(page, IDC_HUMAN_PLAYABLE_CHECK);
        chooseData(page, IDC_PLAYER_COMBO, 0);
        choose(page, IDC_BEHAVIOR_COMBO, 3);
        chooseData(page, IDC_PLAYER_COMBO, 1);
        check(chosen(page, IDC_BEHAVIOR_COMBO) == 2 && isChecked(page, IDC_TOWER_CHECK) && !isChecked(page, IDC_CASTLE_CHECK),
              "a player who comes back is as before");
    });
    // A copy, because an edit replaces what the map refers to.
    TArray<TPlayerInfo, kNumPlayers> all = subject.map().getPlayers();
    check(all[0].getBehaviorType() == 3 && all[1].getBehaviorType() == 2 && !all[1].getBHumanPlayable(),
          "how the players play");
    check(all[1].getBCustomTownTypes() && !all[1].getTownTypes().m_bRandom && all[1].getTownTypes().m_mask.count() == 2
              && all[1].getTownTypes().m_mask[eTownTower] && all[1].getTownTypes().m_mask[eTownConflux],
          "the player's town types");

    // Someone must be able to play.
    subject.confirm([](Dialog& sheet) {
        Page& page = turnTo(sheet, IDD_MAP_SPECS_PLAYER_SPECS);
        const i32 count = page.get<Combo>(IDC_PLAYER_COMBO).count();
        for (i32 player = 0; player < count; ++player) {
            choose(page, IDC_PLAYER_COMBO, player);
            setChecked(page, IDC_HUMAN_PLAYABLE_CHECK, false);
        }
        choose(page, IDC_PLAYER_COMBO, 0);
        check(isChecked(page, IDC_HUMAN_PLAYABLE_CHECK), "the first player takes the place of the last human");
        press(page, IDC_HUMAN_PLAYABLE_CHECK);
        check(isChecked(page, IDC_HUMAN_PLAYABLE_CHECK), "and stays one");
        // In the original the gray box resets the behaviour.
        choose(page, IDC_BEHAVIOR_COMBO, 2);
        const intptr_t behaviour = chosen(page, IDC_BEHAVIOR_COMBO);
        check(behaviour != 0, "a behaviour that is not random");
        press(page, IDC_COMPUTER_PLAYABLE_CHECK);
        check(page.get<Button>(IDC_COMPUTER_PLAYABLE_CHECK).check() == 2
                  && chosen(page, IDC_BEHAVIOR_COMBO) == (kFixesBugs ? behaviour : 0),
              "a click on the gray box");
        press(sheet, IDOK);
    });
    all = subject.map().getPlayers();
    for (i32 player = 0; player < kNumPlayers; ++player)
        check(all[player].getBHumanPlayable() == (player == 0), "the first player is the only human");
}

void mainTowns(Script& script)
{
    i32 owner = 0;
    Subject subject(script, "a map with a hero at a main town", [&owner](const TGameMap& map) {
        for (owner = 0; owner < kNumPlayers; ++owner)
            if (map.getVersion() >= GAME_VERSION_AB && map.getPlayers()[owner].getBGenerateHero())
                return true;
        return false;
    });
    subject.change([owner](Dialog& sheet) {
        Page& page = turnTo(sheet, IDD_MAP_SPECS_PLAYER_SPECS);
        chooseData(page, IDC_PLAYER_COMBO, owner);
        check(isChecked(page, IDC_HAS_MAIN_TOWN_CHECK) && isChecked(page, IDC_GENERATE_HERO_CHECK), "the main town and hero");
        press(page, IDC_HAS_MAIN_TOWN_CHECK);
        check(!isUsable(page, IDC_MAIN_TOWN_COMBO) && !isUsable(page, IDC_GENERATE_HERO_CHECK)
                  && !isChecked(page, IDC_GENERATE_HERO_CHECK),
              "no main town, no hero");
    });
    TPlayerInfo player = subject.map().getPlayers()[owner];
    check(!player.getBHasMainTown() && !player.getBGenerateHero(), "the player has no main town");
    std::string town;
    subject.change([owner, &town](Dialog& sheet) {
        Page& page = turnTo(sheet, IDD_MAP_SPECS_PLAYER_SPECS);
        chooseData(page, IDC_PLAYER_COMBO, owner);
        press(page, IDC_HAS_MAIN_TOWN_CHECK);
        town = chosenText(page, IDC_MAIN_TOWN_COMBO);
        press(page, IDC_GENERATE_HERO_CHECK);
    });
    player = subject.map().getPlayers()[owner];
    check(player.getBGenerateHero() && createTownStr(subject.map(), player.getMainTownRef()).bytes() == town,
          "the player has a main town again");

    Subject old(script, "a map of the first game with a player's town", [&owner](const TGameMap& map) {
        for (owner = 0; owner < kNumPlayers; ++owner)
            for (const TMapObjectRef& ref : map.getPlayerTownRefs(TPlayer(owner)))
                if (map.getVersion() == GAME_VERSION_ROE && !map.getPlayers()[owner].getBHasMainTown()
                    && !dynamic_cast<const TTown&>(*map.getPObject(ref)).getPVisitingHero())
                    return true;
        return false;
    });
    old.change([owner](Dialog& sheet) {
        Page& page = turnTo(sheet, IDD_MAP_SPECS_PLAYER_SPECS);
        chooseData(page, IDC_PLAYER_COMBO, owner);
        press(page, IDC_HAS_MAIN_TOWN_CHECK);
        check(isChecked(page, IDC_GENERATE_HERO_CHECK) && !isUsable(page, IDC_GENERATE_HERO_CHECK)
                  && !isUsable(page, IDC_CUSTOMIZE_CHECK),
              "the first game has a hero at every main town");
    });
    check(old.map().getPlayers()[owner].getBGenerateHero(), "the main town of the first game");
}

// --- Teams ----------------------------------------------------------------------------

void teams(Script& script)
{
    std::vector<i32> all;
    Subject subject(script, "a map for four players without teams", [&all](const TGameMap& map) {
        all.clear();
        for (i32 player = 0; player < kNumPlayers; ++player)
            if (map.isPlayerPresent(TPlayer(player)))
                all.push_back(player);
        return !map.getTeamInfo().getBHasTeams() && all.size() == 4;
    });
    const auto radio = [](i32 player, i32 team) {
        // The numbers of the radios go through the teams and then the players.
        return IDC_PLAYER1_TEAM1_RADIO + (IDC_PLAYER2_TEAM1_RADIO - IDC_PLAYER1_TEAM1_RADIO) * player
            + (IDC_PLAYER1_TEAM2_RADIO - IDC_PLAYER1_TEAM1_RADIO) * team;
    };
    subject.change([&](Dialog& sheet) {
        Page& page = turnTo(sheet, IDD_MAP_SPECS_TEAMS);
        const auto teamOf = [&](i32 which) { return page.radio(radio(all[static_cast<size_t>(which)], 0)); };
        check(!isUsable(page, IDC_NUM_TEAMS2_RADIO) && !isUsable(page, radio(all[0], 0)), "without teams all is gray");
        press(page, IDC_ENABLE_TEAMS_CHECK);
        check(page.radio(IDC_NUM_TEAMS2_RADIO) == 0 && isUsable(page, IDC_NUM_TEAMS3_RADIO)
                  && !isUsable(page, IDC_NUM_TEAMS4_RADIO),
              "there are fewer teams than players");
        check(teamOf(0) == 0 && teamOf(1) == 0 && teamOf(2) == 1 && teamOf(3) == 1, "two teams of two");
        press(page, IDC_NUM_TEAMS3_RADIO);
        check(teamOf(0) == 0 && teamOf(1) == 0 && teamOf(2) == 1 && teamOf(3) == 2, "three teams");
        check(isUsable(page, radio(all[0], 2)) && !isUsable(page, radio(all[0], 3)), "of three teams one can be chosen");
        // The last one leaves the third team, and the first goes there.
        press(page, radio(all[3], 0));
        check(teamOf(0) == 2 && teamOf(1) == 0 && teamOf(2) == 1 && teamOf(3) == 0, "no team stays empty");
        // The label of a row leads to its radio, and marks the row.
        const i32 label = IDC_PLAYER1_STATIC + (IDC_PLAYER2_STATIC - IDC_PLAYER1_STATIC) * all[1];
        page.get<Text>(label).click();
        check(page.control(radio(all[1], 0)).hasFocus() && page.get<Text>(label).isFocusShown(), "the row in use");
        leave(page);
        check(!page.get<Text>(label).isFocusShown(), "and no longer");
    });
    const TTeamInfo& info = subject.map().getTeamInfo();
    check(info.getBHasTeams() && info.getNumTeams() == 3, "the map has three teams");
    const u32 expected[] = { 2, 0, 1, 0 };
    for (size_t which = 0; which < all.size(); ++which)
        check(info.getPlayerTeam(TPlayer(all[which])) == expected[which], "a player's team");
    subject.change([](Dialog& sheet) {
        Page& page = turnTo(sheet, IDD_MAP_SPECS_TEAMS);
        press(page, IDC_ENABLE_TEAMS_CHECK);
        check(page.radio(IDC_NUM_TEAMS2_RADIO) == -1 && !isUsable(page, IDC_NUM_TEAMS2_RADIO), "the teams are gone");
    });
    check(!subject.map().getTeamInfo().getBHasTeams(), "the map has no teams");

    Subject duel(script, "a map for two", [](const TGameMap& map) { return playersOn(map) == 2; });
    duel.confirm([](Dialog& sheet) {
        check(!isUsable(turnTo(sheet, IDD_MAP_SPECS_TEAMS), IDC_ENABLE_TEAMS_CHECK), "two players make no teams");
        press(sheet, IDCANCEL);
    });
}

// --- Rumors and timed events --------------------------------------------------------------

void pressDelete(Dialog& sheet)
{
    sheet.pressKey({ Key::Delete });
}

void addRumor(Script& script, Page& page, const std::string& name)
{
    script.then([name](Dialog& front) {
        check(!isUsable(front, IDOK), "a rumor needs a name and a text");
        type(front, IDC_RUMOR_NAME_EDIT, utf8::Text::fromBytes(name));
        check(!isUsable(front, IDOK), "a rumor needs a text");
        type(front, IDC_RUMOR_TEXT_EDIT, " \r\n");
        check(!isUsable(front, IDOK), "a blank text is none");
        check(cannotType(front, IDC_RUMOR_TEXT_EDIT, std::string(301, 'x')), "a rumor has 300 letters");
        type(front, IDC_RUMOR_TEXT_EDIT, utf8::Text::fromBytes(name + "\r\nis near"));
        press(front, IDOK);
    });
    press(page, IDC_RUMORS_ADD_BUTTON);
}

void rumors(Script& script)
{
    Subject subject(script, "a map with some rumors", [](const TGameMap& map) {
        return map.getRumors().size() > 2 && map.getRumors().size() < 10;
    });
    const std::vector<TRumor> before = subject.map().getRumors();
    subject.change([&script](Dialog& sheet) {
        Page& page = turnTo(sheet, IDD_MAP_SPECS_RUMORS);
        const auto& list = page.get<List>(IDC_RUMORS_LIST);
        check(!isUsable(page, IDC_RUMORS_EDIT_BUTTON) && !isUsable(page, IDC_RUMORS_REMOVE_BUTTON), "no rumor is selected");
        addRumor(script, page, "!Aardvark");
        check(list.selected() == 0 && list.itemText(0) == "!Aardvark", "the list is in the order of the alphabet");
        // In the original it cannot be edited or removed yet.
        check(isUsable(page, IDC_RUMORS_EDIT_BUTTON) == kFixesBugs && isUsable(page, IDC_RUMORS_REMOVE_BUTTON) == kFixesBugs,
              "the buttons for the new rumor");
        choose(page, IDC_RUMORS_LIST, 0);
        script.then([](Dialog& front) {
            check(textOf(front, IDC_RUMOR_TEXT_EDIT) == "!Aardvark\r\nis near", "the text of the new rumor");
            type(front, IDC_RUMOR_NAME_EDIT, "zz Top");
            press(front, IDOK);
        });
        page.get<List>(IDC_RUMORS_LIST).doubleClick();
        check(list.itemText(list.count() - 1) == "zz Top" && list.selected() == list.count() - 1, "the rumor has a new place");
        script.then([](Dialog& front) {
            type(front, IDC_RUMOR_NAME_EDIT, "Another");
            press(front, IDCANCEL);
        });
        press(page, IDC_RUMORS_EDIT_BUTTON);
        check(chosenText(page, IDC_RUMORS_LIST) == "zz Top", "Cancel keeps the rumor");
        chooseData(page, IDC_RUMORS_LIST, 1);
        pressDelete(sheet);
        check(list.selected() != -1, "the next rumor is selected");
    });
    std::vector<TRumor> expected = before;
    expected.erase(expected.begin() + 1);
    TRumor added;
    added.setNameAndText("zz Top", "!Aardvark\nis near");
    expected.push_back(added);
    check(subject.map().getRumors() == expected, "one rumor went and one came");

    subject.change([&script](Dialog& sheet) {
        Page& page = turnTo(sheet, IDD_MAP_SPECS_RUMORS);
        const auto& list = page.get<List>(IDC_RUMORS_LIST);
        while (list.count() < 30) {
            check(isUsable(page, IDC_RUMORS_ADD_BUTTON), "there is room for a rumor");
            addRumor(script, page, "Rumor " + std::to_string(list.count()));
        }
        check(!isUsable(page, IDC_RUMORS_ADD_BUTTON), "a map has at most 30 rumors");
        press(page, IDC_RUMORS_REMOVE_ALL_BUTTON);
        check(list.count() == 0 && !isUsable(page, IDC_RUMORS_REMOVE_ALL_BUTTON) && !isUsable(page, IDC_RUMORS_EDIT_BUTTON)
                  && page.control(IDC_RUMORS_ADD_BUTTON).hasFocus(),
              "all rumors are gone");
    });
    check(subject.map().getRumors().empty(), "the map has no rumors");
}

void addEvent(Script& script, Page& page, const std::string& name, const std::string& day)
{
    script.then([name, day](Dialog& front) {
        check(!isUsable(front, IDOK), "an event needs a name");
        Page& general = turnTo(front, IDD_EDIT_TIMED_EVENT_GENERAL);
        type(general, IDC_EVENT_NAME_EDIT, utf8::Text::fromBytes(name));
        type(general, IDC_EVENT_FIRST_OCCURENCE_EDIT, utf8::Text::fromBytes(day));
        press(front, IDOK);
    });
    press(page, IDC_EVENTS_ADD_BUTTON);
}

void timedEvents(Script& script)
{
    Subject subject(script, "a map without timed events", [](const TGameMap& map) {
        return map.getTimedEvents().empty();
    });
    subject.change([&script](Dialog& sheet) {
        Page& page = turnTo(sheet, IDD_MAP_SPECS_TIMED_EVENTS);
        const auto& list = page.get<List>(IDC_EVENTS_LIST);
        check(!isUsable(page, IDC_EVENTS_EDIT_BUTTON) && !isUsable(page, IDC_EVENTS_REMOVE_ALL_BUTTON), "there is no event");
        addEvent(script, page, "Second", "5");
        addEvent(script, page, "Third", "5");
        addEvent(script, page, "First", "2");
        check(list.selected() == 0 && list.itemText(1).find("Second") != std::string::npos, "the events are in their order");
        check(!isUsable(page, IDC_EVENTS_MOVE_DOWN_BUTTON), "an event cannot leave its day");
        choose(page, IDC_EVENTS_LIST, 2);
        check(isUsable(page, IDC_EVENTS_MOVE_UP_BUTTON) && !isUsable(page, IDC_EVENTS_MOVE_DOWN_BUTTON), "the last event");
        press(page, IDC_EVENTS_MOVE_UP_BUTTON);
        check(list.selected() == 1 && list.itemText(1).find("Third") != std::string::npos, "the event moved up");
        press(page, IDC_EVENTS_MOVE_DOWN_BUTTON);
        press(page, IDC_EVENTS_MOVE_UP_BUTTON);
        // Of the two of one day the first in the file is the first in the list.
        script.then([](Dialog& front) {
            type(turnTo(front, IDD_EDIT_TIMED_EVENT_GENERAL), IDC_MESSAGE_EDIT, "Two\r\nlines");
            type(panel(turnTo(front, IDD_EDIT_TIMED_EVENT_RESOURCES)), IDC_RESOURCE7_EDIT, "500");
            press(front, IDOK);
        });
        press(page, IDC_EVENTS_EDIT_BUTTON);
        addEvent(script, page, "Never", "9");
        choose(page, IDC_EVENTS_LIST, 3);
        pressDelete(sheet);
        check(list.count() == 3 && list.selected() == 2, "the event before the last is selected");
        addEvent(script, page, "Never", "1");
        choose(page, IDC_EVENTS_LIST, 0);
        press(page, IDC_EVENTS_REMOVE_BUTTON);
    });
    const std::vector<TTimedEvent> events = subject.map().getTimedEvents();
    check(events.size() == 3, "the map has three events");
    check(events[0].getName() == "Third" && events[1].getName() == "Second" && events[2].getName() == "First",
          "the events in the file");
    check(events[0].getMessage() == "Two\nlines" && events[0].getResourceQuantities().get(eResourceGold) == 500
              && events[0].getFirstOccurence() == 4 && events[2].getFirstOccurence() == 1,
          "what is in the events");
    subject.change([](Dialog& sheet) {
        Page& page = turnTo(sheet, IDD_MAP_SPECS_TIMED_EVENTS);
        press(page, IDC_EVENTS_REMOVE_ALL_BUTTON);
        check(page.control(IDC_EVENTS_ADD_BUTTON).hasFocus(), "only Add is left");
    });
    check(subject.map().getTimedEvents().empty(), "the map has no event");
}

// --- Conditions -------------------------------------------------------------------------

struct ConditionSubject : Subject {
    explicit ConditionSubject(Script& script)
        : Subject(script, "a map with towns, heroes and monsters", [](const TGameMap& map) {
              i32 towns = 0;
              i32 heroes = 0;
              i32 monsters = 0;
              const TGameMap::TLayer& layer = map.getLayer(false);
              for (TGameMap::TLayer::TObjectIDIter id = layer.objectIDBegin(); id != layer.objectIDEnd(); ++id) {
                  towns += dynamic_cast<const TTown*>(layer.getPObject(*id)) != nullptr;
                  heroes += dynamic_cast<const TBasicHero*>(layer.getPObject(*id)) != nullptr;
                  monsters += dynamic_cast<const TMonster*>(layer.getPObject(*id)) != nullptr;
              }
              return isExpansion2(map) && towns > 2 && heroes > 1 && monsters > 2 && !map.getPVictoryCondition()
                  && !map.getPLossCondition();
          })
    {
    }

    // Chooses a kind of condition and fills its panel.
    void set(i32 pageId, i32 radioId, const std::function<void(Dialog& condition)>& fill)
    {
        change([&](Dialog& sheet) {
            Page& page = turnTo(sheet, pageId);
            press(page, radioId);
            fill(panel(page));
        });
    }
    template <class T>
    const T& victory() const
    {
        return dynamic_cast<const T&>(*map().getPVictoryCondition());
    }
    template <class T>
    const T& loss() const
    {
        return dynamic_cast<const T&>(*map().getPLossCondition());
    }
};

// The two checks that many panels share.
void setGeneral(Dialog& condition, bool allowsNormal, bool countsForComputer)
{
    auto& general = condition.get<Dialog>(IDD_VICTORY_CONDITION_GENERAL);
    setChecked(general, IDC_ALLOW_NORMAL_VICTORY_CHECK, allowsNormal);
    setChecked(general, IDC_APPLIES_TO_COMPUTER_CHECK, countsForComputer);
}

void onlyCheck(Dialog& condition, i32 id, bool checked)
{
    auto& general = condition.get<Dialog>(IDD_VICTORY_CONDITION_GENERAL);
    check(general.children().size() == 1, "the condition has one of the two checks");
    setChecked(general, id, checked);
}

void victoryConditions(Script& script)
{
    ConditionSubject subject(script);
    const auto set = [&subject](i32 radioId, const std::function<void(Dialog&)>& fill) {
        subject.set(IDD_MAP_SPECS_VICTORY_COND, radioId, fill);
    };
    std::string object;

    set(IDC_AQUIRE_ARTIFACT_RADIO, [](Dialog& condition) {
        check(chosen(condition, IDC_ARTIFACT_COMBO) == eArtifactHolyGrail, "the grail is offered");
        onlyCheck(condition, IDC_APPLIES_TO_COMPUTER_CHECK, true);
        chooseData(condition, IDC_ARTIFACT_COMBO, eArtifactCentaursAxe);
    });
    const auto& acquire = subject.victory<TVCAquireArtifact>();
    check(acquire.getArtifact() == eArtifactCentaursAxe && acquire.getBAppliesToComputer() && acquire.getBAllowNormalVictory(),
          "the artifact to acquire");

    set(IDC_ACCUMULATE_CREATURES_RADIO, [](Dialog& condition) {
        setGeneral(condition, true, false);
        check(chosen(condition, IDC_CREATURE_COMBO) == 0 && textOf(condition, IDC_QUANTITY_EDIT) == "1", "one pikeman");
        chooseData(condition, IDC_CREATURE_COMBO, 5);
        check(cannotType(condition, IDC_QUANTITY_EDIT, "100000"), "a number of creatures has five digits");
        type(condition, IDC_QUANTITY_EDIT, "0");
        leave(condition);
        check(textOf(condition, IDC_QUANTITY_EDIT) == "1", "there is at least one creature");
        type(condition, IDC_QUANTITY_EDIT, "99998");
    });
    const auto& creatures = subject.victory<TVCAccumulateCreature>();
    check(creatures.getCreatureType() == 5 && creatures.getQuantity() == 99998 && creatures.getBAllowNormalVictory()
              && !creatures.getBAppliesToComputer(),
          "the creatures to accumulate");

    set(IDC_ACCUMULATE_RESOURCES_RADIO, [](Dialog& condition) {
        setGeneral(condition, false, true);
        check(chosen(condition, IDC_RESOURCE_COMBO) == eResourceGold, "gold is offered");
        chooseData(condition, IDC_RESOURCE_COMBO, eResourceGems);
        type(condition, IDC_QUANTITY_EDIT, "many");
        leave(condition);
        check(textOf(condition, IDC_QUANTITY_EDIT) == "1", "there is at least one gem");
        type(condition, IDC_QUANTITY_EDIT, "9999998");
    });
    const auto& resource = subject.victory<TVCAccumulateResource>();
    check(resource.getResourceType() == eResourceGems && resource.getQuantity() == 9999998
              && !resource.getBAllowNormalVictory() && resource.getBAppliesToComputer(),
          "the resource to accumulate");

    set(IDC_UPGRADE_TOWN_RADIO, [&object](Dialog& condition) {
        onlyCheck(condition, IDC_ALLOW_NORMAL_VICTORY_CHECK, true);
        choose(condition, IDC_TOWN_COMBO, 1);
        object = chosenText(condition, IDC_TOWN_COMBO);
        check(isChecked(condition, IDC_TOWN_HALL_RADIO) && isChecked(condition, IDC_FORT_RADIO), "the lowest levels");
        press(condition, IDC_CAPITOL_RADIO);
        press(condition, IDC_CITADEL_RADIO);
    });
    const auto& upgrade = subject.victory<TVCUpgradeTown>();
    check(createTownStr(subject.map(), upgrade.getTownRef()).bytes() == object && upgrade.getHallLevel() == VICTORY_HALL_CAPITOL
              && upgrade.getCastleLevel() == VICTORY_CASTLE_CITADEL && upgrade.getBAllowNormalVictory(),
          "the town to upgrade");

    set(IDC_BUILD_GRAIL_RADIO, [&object](Dialog& condition) {
        check(condition.get<Combo>(IDC_TOWN_COMBO).selected() == 0, "any town is offered");
        choose(condition, IDC_TOWN_COMBO, 2);
        object = chosenText(condition, IDC_TOWN_COMBO);
    });
    check(createTownStr(subject.map(), subject.victory<TVCBuildHolyGrailStruct>().getTownRef()).bytes() == object,
          "the town of the grail");
    set(IDC_BUILD_GRAIL_RADIO, [&object](Dialog& condition) {
        check(chosenText(condition, IDC_TOWN_COMBO) == object, "the town of the grail is shown");
        choose(condition, IDC_TOWN_COMBO, 0);
    });
    check(subject.victory<TVCBuildHolyGrailStruct>().getTownRef() == TMapObjectRef(), "the grail can be in any town");

    set(IDC_DEFEAT_HERO_RADIO, [&object](Dialog& condition) {
        choose(condition, IDC_HERO_COMBO, 1);
        object = chosenText(condition, IDC_HERO_COMBO);
    });
    check(createHeroStr(subject.map(), subject.victory<TVCDefeatHero>().getHeroRef()).bytes() == object, "the hero to defeat");

    set(IDC_CAPTURE_TOWN_RADIO, [&object](Dialog& condition) {
        setGeneral(condition, true, true);
        choose(condition, IDC_TOWN_COMBO, 2);
        object = chosenText(condition, IDC_TOWN_COMBO);
    });
    const auto& capture = subject.victory<TVCCaptureTown>();
    check(createTownStr(subject.map(), capture.getTownRef()).bytes() == object && capture.getBAllowNormalVictory()
              && capture.getBAppliesToComputer(),
          "the town to capture");

    set(IDC_DEFEAT_MONSTER_RADIO, [&object](Dialog& condition) {
        onlyCheck(condition, IDC_ALLOW_NORMAL_VICTORY_CHECK, false);
        choose(condition, IDC_MONSTER_COMBO, 2);
        object = chosenText(condition, IDC_MONSTER_COMBO);
    });
    const auto& monster = subject.victory<TVCDefeatMonster>();
    check(createMonsterStr(subject.map(), monster.getMonsterRef()).bytes() == object && !monster.getBAllowNormalVictory(),
          "the monster to defeat");

    set(IDC_FLAG_GENERATORS_RADIO, [](Dialog& condition) { setGeneral(condition, true, false); });
    const auto& dwellings = subject.victory<TVCFlagAllCreatureGenerators>();
    check(dwellings.getBAllowNormalVictory() && !dwellings.getBAppliesToComputer(), "the dwellings to flag");

    set(IDC_FLAG_MINES_RADIO, [](Dialog& condition) { setGeneral(condition, false, true); });
    const auto& mines = subject.victory<TVCFlagAllMines>();
    check(!mines.getBAllowNormalVictory() && mines.getBAppliesToComputer(), "the mines to flag");

    set(IDC_TRANSPORT_ARTIFACT_RADIO, [&object](Dialog& condition) {
        onlyCheck(condition, IDC_APPLIES_TO_COMPUTER_CHECK, true);
        chooseData(condition, IDC_ARTIFACT_COMBO, eArtifactCentaursAxe);
        choose(condition, IDC_TOWN_COMBO, 1);
        object = chosenText(condition, IDC_TOWN_COMBO);
    });
    const auto& transport = subject.victory<TVCTransportArtifact>();
    check(transport.getArtifact() == eArtifactCentaursAxe && createTownStr(subject.map(), transport.getTownRef()).bytes() == object
              && transport.getBAppliesToComputer(),
          "the artifact to transport");

    set(IDC_NONE_RADIO, [](Dialog&) {});
    check(!subject.map().getPVictoryCondition(), "no special victory");
}

void lossConditions(Script& script)
{
    ConditionSubject subject(script);
    std::string object;
    subject.set(IDD_MAP_SPECS_LOSS_COND, IDC_LOSE_TOWN_RADIO, [&object](Dialog& condition) {
        choose(condition, IDC_TOWN_COMBO, 1);
        object = chosenText(condition, IDC_TOWN_COMBO);
    });
    check(createTownStr(subject.map(), subject.loss<TLCLoseTown>().getTownRef()).bytes() == object, "the town to keep");
    subject.set(IDD_MAP_SPECS_LOSS_COND, IDC_LOSE_HERO_RADIO, [&object](Dialog& condition) {
        choose(condition, IDC_HERO_COMBO, 1);
        object = chosenText(condition, IDC_HERO_COMBO);
    });
    check(createHeroStr(subject.map(), subject.loss<TLCLoseHero>().getHeroRef()).bytes() == object, "the hero to keep");
    subject.set(IDD_MAP_SPECS_LOSS_COND, IDC_TIME_EXPIRES_RADIO, [](Dialog& condition) {
        check(condition.get<Combo>(IDC_TIME_LIMIT_COMBO).count() == 23, "from two days to twelve months");
        choose(condition, IDC_TIME_LIMIT_COMBO, 22);
    });
    check(subject.loss<TLCTimeExpires>().getNumDays() == kNumDaysPerYear, "a year's time");
    subject.set(IDD_MAP_SPECS_LOSS_COND, IDC_NONE_RADIO, [](Dialog&) {});
    check(!subject.map().getPLossCondition(), "no special loss");
}

// A map of another program can have a condition that the lists do not offer.
void foreignConditions(Script& script)
{
    ConditionSubject subject(script);
    // Opens the page, which shows none for the condition, and returns whether
    // OK changes it.
    const auto changes = [&script](TGameMap& map, i32 pageId, i32 comboId) {
        return edit(map, script, [pageId, comboId](Dialog& sheet) {
            check(panel(turnTo(sheet, pageId)).get<Combo>(comboId).selected() == -1, "the condition is not in the list");
            press(sheet, IDOK);
        });
    };
    TGameMap map(subject.map());
    map.setVictoryCondition(std::auto_ptr<TVictoryCondition>(new TVCAquireArtifact(true, eArtifactSpellbook)));
    map.setLossCondition(std::auto_ptr<TLossCondition>(new TLCTimeExpires(100)));
    check(!changes(map, IDD_MAP_SPECS_VICTORY_COND, IDC_ARTIFACT_COMBO)
              && !changes(map, IDD_MAP_SPECS_LOSS_COND, IDC_TIME_LIMIT_COMBO),
          "OK keeps such a condition");

    // A town that is not there: the only bytes that tell two maps with the
    // loss of different towns apart are those of its place.
    std::vector<TMapObjectRef> towns;
    const TGameMap::TLayer& layer = map.getLayer(false);
    for (TGameMap::TLayer::TObjectIDIter id = layer.objectIDBegin(); id != layer.objectIDEnd(); ++id)
        if (dynamic_cast<const TTown*>(layer.getPObject(*id)))
            towns.push_back(TMapObjectRef(false, *id));
    std::string bytes[2];
    for (size_t which = 0; which < 2; ++which) {
        map.setLossCondition(std::auto_ptr<TLossCondition>(new TLCLoseTown(towns[which])));
        bytes[which] = unpackedBytes(map);
    }
    for (size_t at = 0; at < bytes[0].size(); ++at)
        if (bytes[0][at] != bytes[1][at])
            bytes[0][at] = 0;
    struct : TGameMap::TClient {
        void onMapObjectRemoved(bool, TMapLayerObjectID) override {}
    } client;
    std::stringbuf source(bytes[0], std::ios_base::in);
    const std::auto_ptr<TGameMap> foreign = readMap(&client, &source, {});
    check(dynamic_cast<const TLCLoseTown&>(*foreign->getPLossCondition()).getTownRef() == TMapObjectRef(),
          "the condition names no town");
    check(changes(*foreign, IDD_MAP_SPECS_LOSS_COND, IDC_TOWN_COMBO) && !foreign->getPLossCondition(),
          "OK removes the condition without a town");
}

// The same for the players and the timed events.
void foreignValues(Script& script)
{
    i32 owner = 0;
    TMapObjectRef town;
    // A town with a hero in it is no main town in the first game's lists.
    Subject subject(script, "a map of the first game with a hero in a town", [&](const TGameMap& map) {
        for (owner = 0; owner < kNumPlayers; ++owner)
            for (const TMapObjectRef& ref : map.getPlayerTownRefs(TPlayer(owner)))
                if (map.getVersion() == GAME_VERSION_ROE && map.getPlayers()[owner].getBComputerPlayable()
                    && dynamic_cast<const TTown&>(*map.getPObject(ref)).getPVisitingHero()) {
                    town = ref;
                    return true;
                }
        return false;
    });
    TGameMap map(subject.map());
    TArray<TPlayerInfo, kNumPlayers> all = map.getPlayers();
    all[owner].setMainTown(town);
    all[owner].setBehaviorType(TPlayerInfo::TBehaviorType(5));
    map.setPlayers(all);
    TTimedEvent event;
    event.setName("Every ten days");
    event.setSubsequentInterval(10);
    map.setTimedEvents({ event });
    const std::string before = unpackedBytes(map);
    check(!edit(map, script, [&script, owner](Dialog& sheet) {
              Page& players = turnTo(sheet, IDD_MAP_SPECS_PLAYER_SPECS);
              chooseData(players, IDC_PLAYER_COMBO, owner);
              check(players.get<Combo>(IDC_MAIN_TOWN_COMBO).selected() == -1
                        && players.get<Combo>(IDC_BEHAVIOR_COMBO).selected() == -1,
                    "the main town and the behaviour are not in the lists");
              Page& events = turnTo(sheet, IDD_MAP_SPECS_TIMED_EVENTS);
              choose(events, IDC_EVENTS_LIST, 0);
              script.then([](Dialog& front) {
                  check(turnTo(front, IDD_EDIT_TIMED_EVENT_GENERAL).get<Combo>(IDC_EVENT_SUBSEQUENT_COMBO).selected() == -1,
                        "nor are ten days");
                  press(front, IDOK);
              });
              press(events, IDC_EVENTS_EDIT_BUTTON);
              press(sheet, IDOK);
          }),
          "OK keeps such values");
    checkSame(before, unpackedBytes(map), "a map with values that the lists do not offer");
}

// --- What a map allows ---------------------------------------------------------------------

i32 checkedItems(const CheckList& items)
{
    i32 count = 0;
    for (i32 index = 0; index < items.count(); ++index)
        count += items.check(index) != 0;
    return count;
}

void clearAll(Dialog& page, i32 id)
{
    const auto& items = page.get<CheckList>(id);
    for (i32 index = 0; index < items.count(); ++index)
        if (items.check(index))
            toggle(page, id, index);
}

void heroes(Script& script)
{
    // A hero of the map and one who is free.
    THeroID onMap = eHeroNone;
    THeroID free = eHeroNone;
    Subject subject(script, "a map of Shadow of Death with a hero", [&](const TGameMap& map) {
        onMap = free = eHeroNone;
        for (THeroID hero = THeroID(0); hero < kNumHeroes; hero = THeroID(hero + 1)) {
            if (map.getHeroesOnMap()[hero])
                onMap = hero;
            else if (!map.getDisabledHeroes()[hero])
                free = hero;
        }
        return isExpansion2(map) && onMap != eHeroNone && free != eHeroNone;
    });
    const TGameMap& map = subject.map();
    const std::string before = unpackedBytes(map);
    const auto rename = [&](Dialog& sheet) {
        Page& page = turnTo(sheet, IDD_MAP_SPECS_AVAILABLE_HEROES);
        const auto& list = page.get<CheckList>(IDC_HERO_LIST);
        const i32 place = list.itemWith(free);
        check(!isUsable(page, IDC_PROPERTIES_BUTTON), "no hero is selected");
        toggle(page, IDC_HERO_LIST, list.itemWith(onMap));
        check(list.check(list.itemWith(onMap)) != 0, "a hero of the map stays available");
        toggle(page, IDC_HERO_LIST, place);
        script.then([](Dialog& front) {
            type(turnTo(front, IDD_HERO_PROTOTYPE_PROPS_GENERAL), IDC_NAME_EDIT, "Roald");
            press(front, IDOK);
        });
        press(page, IDC_PROPERTIES_BUTTON);
        check(list.itemText(place) == "Roald" && list.itemData(place) == free && list.selected() == place && !list.check(place),
              "the hero keeps the place under the new name");
        script.then([](Dialog& front) { press(front, IDCANCEL); });
        page.get<CheckList>(IDC_HERO_LIST).doubleClick();
    };
    // The original does the same. Its window hears of a change, and the map has none
    // (map_window_properties.cpp).
    check(subject.confirm([&rename](Dialog& sheet) {
              rename(sheet);
              press(sheet, IDCANCEL);
          }),
          "Cancel after a hero's properties counts as a change");
    checkSame(before, unpackedBytes(map), "the heroes after Cancel");
    subject.confirm([&rename](Dialog& sheet) {
        rename(sheet);
        press(sheet, IDOK);
    });
    check(map.getHeroPrototype(free).getName() == "Roald" && map.getDisabledHeroes()[free] && !map.getDisabledHeroes()[onMap],
          "the hero has another name and is not available");

    // In the original the page makes the heroes available whom the version of the
    // map does not have.
    for (const bool looksAtHeroes : { false, true }) {
        Subject old(script, "a map of the first game", [](const TGameMap& oldMap) {
            return oldMap.getVersion() == GAME_VERSION_ROE;
        });
        old.confirm([looksAtHeroes](Dialog& sheet) {
            if (looksAtHeroes) {
                Page& page = turnTo(sheet, IDD_MAP_SPECS_AVAILABLE_HEROES);
                check(!page.get<CheckList>(IDC_HERO_LIST).isItemEnabled(0), "the first game has all its heroes");
                choose(page, IDC_HERO_LIST, 0);
                check(!isUsable(page, IDC_PROPERTIES_BUTTON), "and none with properties");
            }
            press(turnTo(sheet, IDD_MAP_SPECS_GENERAL), IDC_VERSION_AB_RADIO);
            press(sheet, IDOK);
        });
        const bool stayDisabled = !looksAtHeroes || kFixesBugs;
        check(old.map().getDisabledHeroes()[eHeroLordHaart] == stayDisabled
                  && old.map().getDisabledHeroes()[eHeroCatherine] == stayDisabled,
              "Lord Haart and the heroes of the campaigns");
    }
}

void artifactsSpellsAndSkills(Script& script)
{
    const Subject::Wanted expansion2 = isExpansion2;
    Subject subject(script, "a map of Shadow of Death", expansion2);
    subject.change([](Dialog& sheet) {
        Page& artifacts = turnTo(sheet, IDD_MAP_SPECS_ARTIFACTS);
        clearAll(artifacts, IDC_ENABLED_ARTIFACTS_LIST);
        check(checkedItems(artifacts.get<CheckList>(IDC_ENABLED_ARTIFACTS_LIST)) == 1, "one artifact stays");
        Page& spells = turnTo(sheet, IDD_MAP_SPECS_SPELLS);
        clearAll(spells, IDC_AVAILABLE_SPELLS_LIST);
        Page& skills = turnTo(sheet, IDD_MAP_SPECS_SEC_SKILLS);
        clearAll(skills, IDC_AVAILABLE_SEC_SKILLS_LIST);
        check(checkedItems(skills.get<CheckList>(IDC_AVAILABLE_SEC_SKILLS_LIST)) == 4, "four skills stay");
    });
    const TGameMap& map = subject.map();
    i32 artifacts = 0;
    for (i32 artifact = 0; artifact < kNumArtifacts; ++artifact)
        artifacts += !map.getDisabledArtifacts()[artifact] && !akArtifactTraits[artifact].m_disabled
            && !(akArtifactTraits[artifact].m_class & ArtifactClassSpecial);
    check(artifacts == 1, "the map allows one artifact");
    std::map<i32, i32> spellsOfLevel;
    for (i32 spell = 0; spell < kNumSpells; ++spell)
        if (!map.getDisabledSpells()[spell] && !(akSpellTraits[spell].m_flags & SPELL_FLAG_DISABLED_BY_DEFAULT)
            && akSpellTraits[spell].m_school != const_invalid_school)
            ++spellsOfLevel[akSpellTraits[spell].m_level];
    check(spellsOfLevel == std::map<i32, i32>({ { 1, 1 }, { 2, 1 }, { 3, 1 }, { 4, 1 }, { 5, 1 } }),
          "the map allows one spell of each level");
    check((~map.getDisabledSkills()).count() == 4, "the map allows four skills");
    subject.change([](Dialog& sheet) {
        toggle(turnTo(sheet, IDD_MAP_SPECS_ARTIFACTS), IDC_ENABLED_ARTIFACTS_LIST, 3);
        toggle(turnTo(sheet, IDD_MAP_SPECS_SPELLS), IDC_AVAILABLE_SPELLS_LIST, 5);
        toggle(turnTo(sheet, IDD_MAP_SPECS_SEC_SKILLS), IDC_AVAILABLE_SEC_SKILLS_LIST, 6);
    });
    check((~map.getDisabledSkills()).count() == 5, "the map allows five skills");

    Subject old(script, "a map of the first game", [](const TGameMap& oldMap) {
        return oldMap.getVersion() == GAME_VERSION_ROE;
    });
    old.confirm([](Dialog& sheet) {
        check(!turnTo(sheet, IDD_MAP_SPECS_ARTIFACTS).get<CheckList>(IDC_ENABLED_ARTIFACTS_LIST).isItemEnabled(0)
                  && !turnTo(sheet, IDD_MAP_SPECS_SPELLS).get<CheckList>(IDC_AVAILABLE_SPELLS_LIST).isItemEnabled(0)
                  && !turnTo(sheet, IDD_MAP_SPECS_SEC_SKILLS).get<CheckList>(IDC_AVAILABLE_SEC_SKILLS_LIST).isItemEnabled(0),
              "the first game has no such choice");
        press(sheet, IDCANCEL);
    });
}

}

void edits()
{
    Script script;
    Desktop desktop(script, kMapEditorResources);
    general(script);
    version(script);
    undergroundDeleted(script);
    players(script);
    mainTowns(script);
    teams(script);
    rumors(script);
    timedEvents(script);
    victoryConditions(script);
    lossConditions(script);
    foreignConditions(script);
    foreignValues(script);
    heroes(script);
    artifactsSpellsAndSkills(script);
}

}
