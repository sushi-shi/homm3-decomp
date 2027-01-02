// The dialogs of the program itself: a new map, a random one, the options,
// Find, the validation, the about box and the recovery of an autosaved map.
#include "map_window_test.h"

#include "Dialogs/Layout.h"
#include "Dialogs/Script.h"
#include "Dialogs/StandardIds.h"
#include "Platform/Clock.h"
#include "Platform/Folder.h"
#include "Editor/FindDlg.h"
#include "Editor/MapFile.h"
#include "Editor/MapValidation.h"
#include "Editor/NewMapDlg.h"
#include "Editor/Options.h"
#include "Editor/resource.h"

#include <algorithm>
#include <cstdio>

namespace {

using dialogs::choose;
using dialogs::press;
using dialogs::type;
using map_test::check;
using map_test::checkSame;
using map_window::Session;

const char kMap[] = "Arrogance.h3m";

void newMap(Session& session)
{
    session.command(ID_FILE_NEW).answer([&](dialogs::Dialog& dialog) {
        check(dialog.id() == IDD_NEW_MAP, "File, New asks for the map's kind");
        const i32 height = dialog.rect().height;
        press(dialog, IDC_GENERATE_RANDOM_MAP_CHECK);
        check(dialog.rect().height > height && dialog.control(IDC_WATER_NONE_RADIO).isUsable(),
              "the settings of a random map show");
        session.hand().save("new_map_random");
        // Two humans leave six players for the computer and one team.
        choose(dialog, IDC_HUMAN_PLAYERS_COMBO, 2);
        check(dialog.get<dialogs::Combo>(IDC_COMPUTER_PLAYERS_COMBO).count() == 8
                  && dialog.get<dialogs::Combo>(IDC_HUMAN_TEAMS_COMBO).count() == 3
                  && dialog.get<dialogs::Combo>(IDC_COMPUTER_TEAMS_COMBO).count() == 7,
              "the other counts follow");
        press(dialog, IDC_GENERATE_RANDOM_MAP_CHECK);
        check(!dialog.control(IDC_WATER_NONE_RADIO).isUsable(), "and hide again");
        press(dialog, IDC_VERSION_AB_RADIO);
        press(dialog, IDC_SIZE_36X36_RADIO);
        press(dialog, IDC_TWO_LEVEL_MAP_CHECK);
        press(dialog, IDOK);
    });
    session.then([&] {
        check(session.map().getVersion() == GAME_VERSION_AB && session.map().getWidth() == 36 && !session.map().isTwoLayer(),
              "the new map is as asked");
        check(!session.app().getMainFrame().state(ID_VIEW_UNDERGROUND).enabled, "without an underground level");
        check(session.app().getMainFrame().statusBar().panes()[3].text == "36x36x1", "which the status bar shows");
    });
    // A stroke on it, and Cancel in both questions.
    session.command(ID_TOOLS_TERRAIN_GRASS).drag({ TCell(5, 5), TCell(9, 9) });
    session.command(ID_FILE_NEW).answer([&](dialogs::Dialog& dialog) { press(dialog, IDCANCEL); });
    session.command(ID_FILE_NEW).answer([&](dialogs::Dialog& dialog) { press(dialog, IDNO); });
    session.answer([&](dialogs::Dialog& dialog) { press(dialog, IDCANCEL); });
    session.then([&] { check(session.map().getWidth() == 36 && session.doc().IsModified(), "the map stays"); });
}

void randomMap(Session& session)
{
    session.command(ID_FILE_NEW).answer([&](dialogs::Dialog& dialog) { press(dialog, IDNO); });
    session.answer([&](dialogs::Dialog& dialog) {
        press(dialog, IDC_GENERATE_RANDOM_MAP_CHECK);
        press(dialog, IDC_VERSION_ROE_RADIO);
        press(dialog, IDC_SIZE_72X72_RADIO);
        choose(dialog, IDC_HUMAN_PLAYERS_COMBO, 2);
        choose(dialog, IDC_COMPUTER_PLAYERS_COMBO, 2);
        press(dialog, IDC_WATER_NONE_RADIO);
        press(dialog, IDOK);
    });
    session.then([&] {
        const TGameMap& map = session.map();
        check(map.getVersion() == GAME_VERSION_ROE && map.getWidth() == 72 && map.isTwoLayer()
                  && map.getNumPlayableSlots() == 3 && map.getNumTownsOnMap() >= 3,
              "a random map for two humans and the computer");
        check(session.desktop().dialogs().empty() && session.doc().IsModified(), "the progress is gone, and the map not saved");
        session.hand().save("random_map");
    });
    session.command(ID_VIEW_ZOOM_OUT).command(ID_VIEW_ZOOM_OUT).then([&] { session.hand().save("random_map_25"); });
    session.command(ID_VIEW_ZOOM_IN).command(ID_VIEW_ZOOM_IN);
}

void options(Session& session)
{
    session.command(ID_TOOLS_OPTIONS).answer([&](dialogs::Dialog& dialog) {
        check(!dialog.control(IDC_AUTOSAVE_MINUTES_EDIT).isUsable(), "autosave is off");
        press(dialog, IDC_AUTOSAVE_CHECK);
        check(dialog.control(IDC_AUTOSAVE_MINUTES_EDIT).text() == "5", "it offers five minutes");
        type(dialog, IDC_AUTOSAVE_MINUTES_EDIT, "99");
        dialog.get<dialogs::Gauge>(IDC_TILE_FREQUENCY_SLIDER).slide(8);
        press(dialog, IDC_REPAINT_CHECK);
        session.hand().save("options");
        press(dialog, IDOK);
    });
    session.then([&] {
        check(SOptions::kAutosaveMinutes == 60 && SOptions::kSpecialTileFrequency == 8, "the options are taken, within their limits");
        check(session.doc().canUndo(), "and the map repainted");
    });
    session.command(ID_TOOLS_OPTIONS).answer([&](dialogs::Dialog& dialog) {
        press(dialog, IDC_AUTOSAVE_CHECK);
        dialog.get<dialogs::Gauge>(IDC_TILE_FREQUENCY_SLIDER).slide(4);
        press(dialog, IDOK);
    });
    session.then([&] { check(SOptions::kAutosaveMinutes == 0, "autosave is off again"); });
}

// The rows of the list are in the order of their names.
i32 rowOf(dialogs::Dialog& dialog, const std::string& name)
{
    const dialogs::List& list = dialog.get<dialogs::List>(IDC_FIND_WHAT_LIST);
    for (i32 row = 0; row < list.count(); ++row)
        if (list.itemText(row).bytes() == name)
            return row;
    throw std::runtime_error("the list has no " + name);
}

void find(Session& session)
{
    const auto type = [&session] {
        const TGameMap& map = session.map();
        const bool underground = session.app().getMainFrame().state(ID_VIEW_UNDERGROUND).checked;
        const TMapLayerObjectID id = session.edit().getSelectedObjectID();
        return id == TGameMap::TLayer::s_kInvalidObjID ? utf8::Text("nothing")
                                                       : map.getLayer(underground).getObject(id).getTypeName();
    };
    session.then([&] { check(!session.app().getMainFrame().command(ID_EDIT_FIND), "Find belongs to the object tools"); });
    session.command(ID_TOOLS_OBJECTS_TREASURES).command(ID_EDIT_FIND).answer([&](dialogs::Dialog& dialog) {
        check(!dialog.control(IDC_FIND_NEXT_BUTTON).isUsable(), "nothing is chosen yet");
        choose(dialog, IDC_FIND_WHAT_LIST, rowOf(dialog, "Windmill"));
        session.hand().save("find");
        press(dialog, IDC_FIND_NEXT_BUTTON);
    });
    // Every windmill of both levels in turn, and then the first again.
    const auto found = std::make_shared<std::vector<std::pair<bool, TMapLayerObjectID>>>();
    const auto note = [&session, found, type] {
        check(type() == "Windmill", "Find finds a windmill, not " + type().bytes());
        found->push_back({ session.app().getMainFrame().state(ID_VIEW_UNDERGROUND).checked, session.edit().getSelectedObjectID() });
    };
    session.then(note);
    for (i32 i = 0; i < 6; ++i)
        session.command(ID_EDIT_FIND_NEXT).then(note);
    session.then([&, found] {
        i32 mills = 0;
        const TGameMap& map = session.map();
        for (const bool underground : { false, true }) {
            const TGameMap::TLayer& layer = map.getLayer(underground);
            for (TGameMap::TLayer::TObjectIDIter id = layer.objectIDBegin(); id != layer.objectIDEnd(); ++id)
                mills += layer.getObject(*id).getTypeName() == "Windmill";
        }
        std::vector<std::pair<bool, TMapLayerObjectID>> different(*found);
        std::sort(different.begin(), different.end());
        different.erase(std::unique(different.begin(), different.end()), different.end());
        check(mills > 1 && static_cast<i32>(different.size()) == mills, std::to_string(different.size()) + " of "
              + std::to_string(mills) + " windmills found");
    });
    session.command(ID_EDIT_FIND_PREV).then([&, found, note] {
        note();
        check(found->back() == (*found)[found->size() - 3], "Find Previous goes back");
    });
    session.command(ID_EDIT_FIND).answer([&](dialogs::Dialog& dialog) {
        const dialogs::List& list = dialog.get<dialogs::List>(IDC_FIND_WHAT_LIST);
        check(list.itemText(list.selected()) == "Windmill", "the dialog begins with the selected object");
        choose(dialog, IDC_FIND_WHAT_LIST, rowOf(dialog, "Angel"));
        press(dialog, IDC_FIND_PREV_BUTTON);
    });
    session.answer([&](dialogs::Dialog& dialog) { press(dialog, IDOK); });
    session.then([type] { check(type() == "Windmill", "what is not there leaves the selection"); });
}

void others(Session& session)
{
    session.command(ID_TOOLS_VALIDATE_MAP).answer([&](dialogs::Dialog& dialog) {
        TMapValidationFunc validate(session.map());
        std::string notes = dialog.control(IDC_PROBLEMS_EDIT).text().bytes();
        notes.erase(std::remove(notes.begin(), notes.end(), '\r'), notes.end());
        std::string expected = validate().bytes();
        expected.erase(std::remove(expected.begin(), expected.end(), '\r'), expected.end());
        check(notes == expected, "the notes of the validation: " + notes);
        session.hand().save("validation");
        press(dialog, IDOK);
    });
    session.command(ID_APP_ABOUT).answer([&](dialogs::Dialog& dialog) {
        check(dialog.control(IDC_ABOUT_VERSION_STATIC).text() == "Version 4.0", "the about box");
        session.hand().save("about");
        press(dialog, IDOK);
    });
    session.command(ID_TOOLS_MAP_SPECIFICATIONS).answer([&](dialogs::Dialog& dialog) { press(dialog, IDOK); });
    // The bars of the window come and go.
    session.command(ID_VIEW_TOOLBAR).command(ID_VIEW_REBAR).command(ID_VIEW_STATUS_BAR);
    const auto height = std::make_shared<i32>();
    session.then([&, height] { *height = session.edit().rect().height; });
    session.command(ID_VIEW_TOOLBAR).command(ID_VIEW_REBAR).command(ID_VIEW_STATUS_BAR).then([] {});
    session.then([&, height] { check(session.edit().rect().height < *height, "the map has the room of a hidden bar"); });
    // The animations go on by themselves.
    const auto before = std::make_shared<T16bppBitmap>();
    session.command(ID_VIEW_OBJECT_ANIMATION).command(ID_VIEW_TERRAIN_ANIMATION);
    session.then([&, before] {
        *before = session.edit().getPicture();
        platform::sleep(400);
    });
    session.then([] {}).then([&, before] {
        const T16bppBitmap& now = session.edit().getPicture();
        i32 changed = 0;
        for (u32 y = 0; y < now.getHeight(); ++y)
            for (u32 x = 0; x < now.getWidth(); ++x)
                changed += now.getLine(y)[x] != before->getLine(y)[x];
        check(changed > 1000, "the water and the objects move");
    });
    session.command(ID_VIEW_OBJECT_ANIMATION).command(ID_VIEW_TERRAIN_ANIMATION);
}

// The first editor of the computer owns the autosave file. It offers the map
// that an editor left in it, and takes the file away when it ends in good order.
void autosave(dialogs::WindowPainter& window)
{
    const char kAutosave[] = "autosave.h3m";
    writeFile(kAutosave, readFile(map_test::mapPath(kMap)));
    {
        Session session(window, "", [](Session& before) {
            before.answer([](dialogs::Dialog& dialog) { press(dialog, IDYES); });
        });
        session.then([&] {
            checkSame(map_test::unpackedBytes(*map_test::load(kMap)), session.bytes(), "the recovered map");
            check(session.doc().getPathName().empty(), "has no name");
            check(session.doc().IsModified() == (HOMM3_FIX_BUGS != 0), "counts as changed only with the fix");
            platform::deleteFile(kAutosave);
            TMapDoc::setAutosaveInterval(1);
            platform::sleep(61000);
        });
        session.then([] {}).then([&] {
            check(platform::fileExists(kAutosave), "the map is saved after a minute");
            checkSame(session.bytes(), map_test::unpack(readFile(kAutosave)), "as it is");
            TMapDoc::setAutosaveInterval(0);
        });
        session.play();
    }
    check(!platform::fileExists(kAutosave), "the file is gone with the editor");
}

// The old map imports as UTF-8. Editing and reopening it preserves every script.
void russian(dialogs::WindowPainter& window)
{
    const char kRussian[] = "russian.h3m";
    {
        auto map = map_test::load(kMap);
        map->setName("Ostrov");
        map->setDesc("NashDom");
        // Put the Windows-1251 bytes in the file, with the same byte counts.
        auto bytes = map_test::unpackedBytes(*map);
        bytes.replace(bytes.find("Ostrov"), 6, "\xCE\xF1\xF2\xF0\xEE\xE2");
        bytes.replace(bytes.find("NashDom"), 7, "\xCD\xE0\xF8 \xE4\xEE\xEC");
        writeFile(kRussian, bytes);
    }
    Session session(window, kRussian);
    const auto nameEdit = [](dialogs::Dialog& dialog) -> dialogs::Edit& {
        return dynamic_cast<dialogs::Sheet&>(dialog).activePage()->get<dialogs::Edit>(IDC_MAP_NAME_EDIT);
    };
    session.command(ID_TOOLS_MAP_SPECIFICATIONS).answer([&, nameEdit](dialogs::Dialog& dialog) {
        check(nameEdit(dialog).text() == "Остров", "the Russian name is UTF-8");
        const dialogs::Rect room = dialogs::roomForDialogs(session.desktop().resources());
        check(dialog.rect().width <= room.width && dialog.rect().height <= room.height, "the largest sheet has room");
        session.hand().click(nameEdit(dialog));
    });
    session.then([&] { session.hand().key(SDLK_END); });
    session.then([&] { session.hand().text(" Мир 日"); });
    session.answer([&, nameEdit](dialogs::Dialog& dialog) {
        check(nameEdit(dialog).text() == "Остров Мир 日", "the letters that are typed: " + nameEdit(dialog).text().bytes());
        session.hand().save("russian");
        press(dialog, IDOK);
    });
    session.command(ID_FILE_SAVE).then([&] {
        const std::string saved = map_test::unpack(readFile(kRussian));
        check(saved.find("Остров Мир 日") != std::string::npos && saved.find("Наш дом") != std::string::npos,
              "the file has both fields in UTF-8");
        TMapDoc reopened("other.map");
        reopened.OnOpenDocument(kRussian);
        check(reopened.getPMap()->getName() == "Остров Мир 日", "UTF-8 survives a second import");
    });
    session.play();
}

}

void map_window::dialogBoxes(dialogs::WindowPainter& window)
{
    autosave(window);
    russian(window);
    {
        Session session(window, map_test::mapPath(kMap));
        newMap(session);
        randomMap(session);
        session.play();
    }
    {
        Session session(window, map_test::mapPath(kMap));
        find(session);
        options(session);
        others(session);
        session.play();
    }
}
