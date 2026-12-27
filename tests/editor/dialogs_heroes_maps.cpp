// The dialogs of every hero and placeholder of the installed maps opened and
// closed with OK: the map must stay what it was. The scenarios have no
// placeholder, the maps in the campaigns do. The artifacts and creatures of
// boxes, events and quests go through the dialogs that pick one.
#include "dialogs_heroes.h"

#include <cstdio>
#include <map>

#include "Dialogs/Script.h"
#include "Editor/BlackBox.h"
#include "Editor/EditCreatureStackDlg.h"
#include "Editor/HeroPlaceholderPropsDlg.h"
#include "Editor/HeroPropsSheet.h"
#include "Editor/HeroPrototypePropsSheet.h"
#include "Editor/Quest.h"
#include "Editor/QuestLocation.h"
#include "Editor/Resources.h"
#include "Editor/SelectArtifactDlg.h"
#include "Editor/Town.h"
#include "map_test.h"

namespace {

using map_test::check;

std::map<std::string, i32> g_opened;

// Runs a dialog to its end, and names it if that changed something.
template <class DialogClass>
void run(dialogs::Script& script, DialogClass& dialog, const std::string& name, const char* kind)
{
    const i32 answer = dialog.run();
    check(answer == IDOK && script.isDone(), name + ": OK closes the dialog");
    check(!dialog.wasModified(), name + ": OK changes nothing");
    ++g_opened[kind];
}

void pressOK(dialogs::Dialog& front)
{
    press(front, IDOK);
}

// Opens the editor of each artifact in the list of a sheet's page. OK leaves
// it as it is, or the editor offers no OK, as for a spell scroll.
void editArtifacts(dialogs::Script& script, dialogs::Dialog& panel)
{
    const dialogs::Table& list = panel.get<dialogs::Table>(IDC_ARTIFACTS_LIST);
    if (!list.isUsable())
        return;
    for (i32 row = 0; row < list.count(); ++row) {
        const std::string name = list.cell(row, 0);
        const std::string location = list.cell(row, 1);
        choose(panel, IDC_ARTIFACTS_LIST, row);
        script.then([](dialogs::Dialog& front) {
            const bool allowed = front.control(IDOK).isEnabled();
            ++g_opened[allowed ? "artifact" : "artifact that is not offered"];
            press(front, allowed ? IDOK : IDCANCEL);
        });
        press(panel, IDC_ARTIFACTS_EDIT_BUTTON);
        check(list.selected() == row && list.cell(row, 0) == name && list.cell(row, 1) == location,
              name + " is not in its place after its editor");
    }
}

// Runs a sheet: every page, every artifact, and OK.
template <class SheetClass>
void runSheet(dialogs::Script& script, SheetClass& sheet, const std::string& name, const char* kind)
{
    script.then([&](dialogs::Dialog& front) {
        for (dialogs::Page* page : sheet.pages()) {
            check(sheet.activePage() == page, "Ctrl+Tab goes to the next page");
            if (dialogs::Control* panel = page->find(IDD_ARTIFACTS))
                editArtifacts(script, static_cast<dialogs::Dialog&>(*panel));
            front.pressKey({ dialogs::Key::Tab, dialogs::kControl });
        }
        pressOK(front);
    });
    run(script, sheet, name, kind);
}

std::string nameOf(const std::string& map, const char* kind, const heroes_test::Place& place)
{
    return map + ", " + kind + " " + std::to_string(place.id) + (place.secondLayer ? " underground" : "");
}

// What the map window opens for an object: TMapView::onEditProperties.
void openObject(dialogs::Script& script, const std::string& mapName, TGameMap& map, const heroes_test::Place& place)
{
    const TGameObject* object = map.getPObject(place.secondLayer, place.id);
    const auto openSheet = [&](auto& sheet, const char* kind) {
        runSheet(script, sheet, nameOf(mapName, kind, place), kind);
    };
    if (dynamic_cast<const THeroPlaceholder*>(object)) {
        THeroPlaceholderPropsDlg dialog(&map, place.secondLayer, place.id);
        script.then(pressOK);
        run(script, dialog, nameOf(mapName, "placeholder", place), "placeholder");
    } else if (dynamic_cast<const TPrison*>(object)) {
        TPrisonPropsSheet sheet(&map, place.secondLayer, place.id);
        openSheet(sheet, "prison");
    } else if (const THero* hero = heroes_test::heroAt(map, place)) {
        // A town's page opens the visiting hero's sheet without the other
        // owners.
        const bool visits = dynamic_cast<const TTown*>(object) != NULL;
        if (dynamic_cast<const TNonRandomHero*>(hero)) {
            TNonRandomHeroPropsSheet sheet(&map, place.secondLayer, place.id, !visits);
            openSheet(sheet, visits ? "visiting hero" : "hero");
        } else {
            TRandomHeroPropsSheet sheet(&map, place.secondLayer, place.id, !visits);
            openSheet(sheet, visits ? "visiting random hero" : "random hero");
        }
    }
}

// What the lists of a box, an event or a quest open to change an item.
void pickArtifact(dialogs::Script& script, const std::string& name, EGameVersion version, TArtifact artifact)
{
    script.then(pressOK);
    TSelectArtifactDlg dialog(version, artifact);
    dialog.run();
    check(dialog.getArtifact() == artifact, name + ": artifact " + std::to_string(artifact));
    ++g_opened["picked artifact"];
}

void pickStack(dialogs::Script& script, const std::string& name, EGameVersion version, const TCreatureStack& stack)
{
    script.then(pressOK);
    TEditCreatureStackDlg dialog(stack, version, ~std::bitset<kNumCreatureTypes>());
    dialog.run();
    check(dialog.getStack() == stack, name + ": creature " + std::to_string(stack.getCreatureType()));
    ++g_opened["creature stack"];
}

void pickItems(dialogs::Script& script, const std::string& mapName, const TGameMap& map, const heroes_test::Place& place)
{
    const EGameVersion version = map.getVersion();
    const std::string name = nameOf(mapName, "object", place);
    const TGameObject* object = map.getPObject(place.secondLayer, place.id);
    if (const TBlackBox* box = dynamic_cast<const TBlackBox*>(object)) {
        for (TArtifact artifact : box->getContents().getArtifacts())
            pickArtifact(script, name, version, artifact);
        for (const TCreatureStack& stack : box->getContents().getCreatureStacks())
            pickStack(script, name, version, stack);
    }
    if (const TQuestLocation* location = dynamic_cast<const TQuestLocation*>(object)) {
        const TQuest* quest = location->getPQuest();
        if (const auto* artifacts = dynamic_cast<const TQuestBringArtifacts*>(quest))
            for (TArtifact artifact : artifacts->getArtifacts())
                pickArtifact(script, name, version, artifact);
        if (const auto* creatures = dynamic_cast<const TQuestBringCreatures*>(quest))
            for (const auto& [creature, quantity] : creatures->getCreatures())
                pickStack(script, name, version, TCreatureStack(creature, quantity));
    }
}

void openAll(const std::string& mapName, TGameMap& map)
{
    dialogs::Script script;
    dialogs::Desktop desktop(script, kMapEditorResources);
    const std::string before = map_test::unpackedBytes(map);
    for (const heroes_test::Place& place : heroes_test::objectsOf(map)) {
        openObject(script, mapName, map, place);
        pickItems(script, mapName, map, place);
    }
    // The available heroes of the map's specifications.
    for (THeroID hero : heroes_test::customizedHeroes(map)) {
        THeroPrototypePropsSheet sheet(map, hero);
        runSheet(script, sheet, mapName + ", the definition of hero " + std::to_string(hero), "definition");
    }
    map_test::checkSame(before, map_test::unpackedBytes(map), mapName);
}

}

void heroes_test::maps()
{
    for (const std::string& name : map_test::installedMaps())
        openAll(name, *map_test::load(name));
    const std::vector<map_test::CampaignMap> campaignMaps = map_test::campaignMaps();
    for (const map_test::CampaignMap& packed : campaignMaps)
        openAll(packed.name, *map_test::load(packed));
    check(g_opened["placeholder"] > 0, "the campaigns have placeholders");
    std::printf("%zu maps and %zu of campaigns\n", map_test::installedMaps().size(), campaignMaps.size());
    for (const auto& [kind, count] : g_opened)
        std::printf("%6d %s\n", count, kind.c_str());
}
