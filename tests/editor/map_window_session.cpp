// A player looks around in a map and saves it: scrolling in every way, the
// zooms, the levels, the mini map, the files.
#include "map_window_test.h"

#include "Dialogs/Script.h"
#include "Dialogs/StandardIds.h"
#include "Platform/Clock.h"
#include "Platform/File.h"
#include "Platform/Folder.h"
#include "Editor/MapEditorText.h"
#include "Editor/MapFile.h"
#include "Editor/Options.h"
#include "Editor/resource.h"
#include "Editor/Tile.h"

#include <filesystem>

namespace {

using dialogs::press;
using dialogs::typeFile;
using map_test::check;
using map_test::checkSame;
using map_window::Session;

const char kMap[] = "Carpe Diem.h3m";

void checkCorner(Session& session, i32 x, i32 y, const std::string& text)
{
    const TCell corner = session.corner();
    check(corner == TCell(x, y),
          text + ": " + std::to_string(corner.x()) + "," + std::to_string(corner.y()) + ", not " + std::to_string(x) + ","
              + std::to_string(y));
}

// A point of the map window, counted from its right end or lower edge if it is
// negative.
void clickWindow(Session& session, dialogs::WindowPainter& window, i32 x, i32 y)
{
    const dialogs::Rect place = window.placeOf(session.edit());
    session.hand().click({ static_cast<float>(x < 0 ? place.right() + x : place.x + x),
                           static_cast<float>(y < 0 ? place.bottom() + y : place.y + y) });
}

void clickTool(Session& session, dialogs::WindowPainter& window, i32 command)
{
    const dialogs::Toolbar& toolbar = *session.app().getMainFrame().toolbars()[0];
    const std::vector<dialogs::Rect> places = toolbar.places(1000);
    const dialogs::Rect corner = window.placeOf(toolbar);
    for (size_t place = 0; place < places.size(); ++place)
        if (toolbar.commands()[place] == command)
            session.hand().click({ static_cast<float>(corner.x + places[place].x + 10),
                                   static_cast<float>(corner.y + places[place].y + 10) });
}

void scrolling(Session& session, dialogs::WindowPainter& window)
{
    // The window has 29 by 23 whole cells of 32 pixels.
    session.then([&] {
        checkCorner(session, 0, 0, "a map opens at its corner");
        session.point(10, 10);
        session.hand().wheel(-1);
    });
    session.then([&] {
        checkCorner(session, 0, 3, "the wheel scrolls three cells");
        session.hand().key(SDLK_RIGHT);
    });
    session.then([&] {
        checkCorner(session, 1, 3, "an arrow key scrolls one");
        session.hand().key(SDLK_UP);
    });
    session.then([&] {
        checkCorner(session, 1, 2, "the other way too");
        // The arrow at the lower end of the bar at the right.
        clickWindow(session, window, -8, -22);
    });
    session.then([&] {
        checkCorner(session, 1, 3, "so does the arrow of a scroll bar");
        clickWindow(session, window, -30, -8);
    });
    session.then([&] {
        const i32 page = session.edit().scrollBar(dialogs::Axis::Across).page;
        checkCorner(session, 1 + page, 3, "a click beside the thumb scrolls a page");
        clickWindow(session, window, 20, -8);
    });
    // The thumb of the bar at the right, dragged to its end.
    session.then([&] {
        checkCorner(session, 1, 3, "and back");
        const dialogs::Rect place = window.placeOf(session.edit());
        session.hand().point({ static_cast<float>(place.right() - 8), static_cast<float>(place.y + 100) });
        session.hand().button(true);
    });
    session.then([&] {
        const dialogs::Rect place = window.placeOf(session.edit());
        session.hand().point({ static_cast<float>(place.right() - 8), static_cast<float>(place.bottom() + 100) });
    });
    session.then([&] {
        const auto& bar = session.edit().scrollBar(dialogs::Axis::Down);
        checkCorner(session, 1, bar.range - bar.page, "a dragged thumb scrolls to the end");
        session.hand().button(false);
    });
    session.home();
}

// Half the difference of the zooms' views goes to each side.
void zooming(Session& session, dialogs::WindowPainter& window)
{
    session.then([&] {
        session.edit().scroll(dialogs::Axis::Across, dialogs::ScrollStep::To, 20);
        session.edit().scroll(dialogs::Axis::Down, dialogs::ScrollStep::To, 30);
    });
    const auto middle = std::make_shared<TCell>();
    const auto sight = [&session] {
        return session.corner() + TCell(session.edit().scrollBar(dialogs::Axis::Across).page / 2,
                                        session.edit().scrollBar(dialogs::Axis::Down).page / 2);
    };
    session.then([&, middle, sight] {
        *middle = sight();
        clickTool(session, window, ID_VIEW_ZOOM_OUT);
    });
    session.then([&, middle, sight] {
        check(SOptions::kZoom == eZoom50, "a button of the toolbar zooms out");
        const TCell now = sight();
        check(abs(now.x() - middle->x()) <= 1 && abs(now.y() - middle->y()) <= 1, "the middle of the view stays");
        clickTool(session, window, ID_VIEW_ZOOM_IN);
    });
    session.then([&, middle, sight] {
        check(SOptions::kZoom == eZoom100, "and another in");
        const TCell now = sight();
        check(abs(now.x() - middle->x()) <= 1 && abs(now.y() - middle->y()) <= 1, "the middle of the view stays again");
        session.hand().key(SDLK_U, SDL_KMOD_LCTRL);
    });
    const auto corner = std::make_shared<TCell>();
    session.then([&, corner] {
        check(session.app().getMainFrame().state(ID_VIEW_UNDERGROUND).checked, "Ctrl+U goes underground");
        *corner = session.corner();
        session.hand().key(SDLK_U, SDL_KMOD_LCTRL);
    });
    session.then([&, corner] { check(session.corner() == *corner, "to the same place"); });
}

void miniMap(Session& session, dialogs::WindowPainter& window)
{
    // The pixel at 100,70 of 144 is tile 50,35 of 72, which comes to the
    // middle of the view.
    session.then([&] {
        const dialogs::Rect place = window.placeOf(session.view().getMiniMapWnd());
        session.hand().click({ static_cast<float>(place.x + 1 + 100), static_cast<float>(place.y + 1 + 70) });
    });
    session.then([&] {
        const i32 width = session.edit().scrollBar(dialogs::Axis::Across).page;
        const i32 height = session.edit().scrollBar(dialogs::Axis::Down).page;
        checkCorner(session, std::min(50 - width / 2, 72 - width), 35 - height / 2, "a click on the mini map goes there");
    });
    session.home();
}

// The panner scrolls while the pointer is away from it, and a drag scrolls at
// the window's edge.
void panning(Session& session)
{
    session.then([&] {
        session.point(12, 10);
        session.hand().button(true, SDL_BUTTON_MIDDLE);
    });
    session.then([&] { session.point(12, 14); });
    session.then([&] {
        check(session.edit().hasCapture() && !session.app().getMainFrame().state(ID_EDIT_UNDO).enabled, "the panner has the pointer");
        session.hand().save("panner");
        platform::sleep(500);
    });
    session.then([&] {
        const TCell corner = session.corner();
        check(corner.x() == 0 && corner.y() > 2, "it scrolls down");
        session.hand().button(false, SDL_BUTTON_MIDDLE);
    });
    session.then([&] { check(!session.edit().hasCapture(), "and lets go with the button"); });
    // A short click leaves it on until the next.
    session.home().then([&] {
        session.point(12, 10);
        session.hand().button(true, SDL_BUTTON_MIDDLE);
        session.hand().button(false, SDL_BUTTON_MIDDLE);
    });
    session.then([] {}).then([&] {
        check(session.edit().hasCapture(), "a short click leaves the panner on");
        session.point(16, 10);
    });
    session.then([] { platform::sleep(500); }).then([&] {
        check(session.corner().x() > 2, "it scrolls to the right");
        session.hand().button(true);
        session.hand().button(false);
    });
    session.then([] {}).then([&] { check(!session.edit().hasCapture() && !session.doc().canUndo(), "a click ends it and paints nothing"); });

    session.home().command(ID_TOOLS_TERRAIN_FILL).then([&] { session.press(20, 18); });
    session.then([&] {
        // Eight pixels from the lower edge.
        const i32 last = session.edit().client().height - 8;
        session.point(20, 0, 0, last - 16);
    });
    session.then([] { platform::sleep(3000); }).then([] { platform::sleep(3000); });
    session.then([&] {
        check(session.corner().y() > 2 && session.corner().x() == 0, "a drag scrolls at the edge");
        session.release();
    });
    session.command(ID_EDIT_UNDO).command(ID_TOOLS_TERRAIN_2X2).home();
}

utf8::Text userPath(utf8::View name)
{
    return platform::systemPathOf(name);
}

// Without a screen there is no dialog of the system's, and the editor asks for
// the path itself.
void files(Session& session)
{
    session.command(ID_TOOLS_OBJECTS_TOWNS).drag({ TCell(5, 5) });
    // A map of the installed game gets a file of the player's.
    session.command(ID_FILE_SAVE).answer([&](dialogs::Dialog& dialog) {
        const auto folder = dialog.children().front()->text();
        check(folder == platform::playersFolder("Maps"), "the player's folder is offered: " + folder.bytes());
        typeFile(dialog, userPath("session"));
    });
    session.then([&] {
        TMapDoc model("other.map");
        model.OnOpenDocument(map_test::mapPath(kMap));
        model.OnSaveDocument("model.map");
        checkSame(readFile("model.map"), readFile("session.h3m"), "the saved file");
        checkSame(map_test::unpackedBytes(*model.getPMap()), session.bytes(), "the map after a look around");
        const std::string title = session.app().getMainFrame().title().bytes();
        check(title.compare(0, 14, "session.h3m - ") == 0, "the title has the new name: " + title);
        check(!session.doc().IsModified(), "the map is saved");
    });
    // Save asks for another file instead of one that is read-only or gone.
    const auto file = [] { return std::filesystem::u8path(userPath("session.h3m").bytes()); };
    session.then([file] { std::filesystem::permissions(file(), std::filesystem::perms::owner_read); });
    session.command(ID_FILE_SAVE).answer([&](dialogs::Dialog& dialog) { press(dialog, IDCANCEL); });
    session.then([file] {
        std::filesystem::permissions(file(), std::filesystem::perms::owner_read | std::filesystem::perms::owner_write);
        std::filesystem::rename(file(), userPath("moved.h3m").bytes());
    });
    session.command(ID_FILE_SAVE).answer([&](dialogs::Dialog& dialog) { press(dialog, IDCANCEL); });
    session.then([file] {
        check(!platform::fileExists("session.h3m"), "no file is made without a question");
        std::filesystem::rename(userPath("moved.h3m").bytes(), file());
    });
    // A second time the player is asked before the file goes.
    session.command(ID_FILE_SAVE_AS).answer([&](dialogs::Dialog& dialog) { press(dialog, IDOK); });
    session.answer([&](dialogs::Dialog& dialog) { press(dialog, IDNO); });
    session.answer([&](dialogs::Dialog& dialog) { press(dialog, IDCANCEL); });

    writeFile("broken.h3m", "no map");
    session.then([&] { session.hand().drop(userPath("missing.h3m").bytes()); }).then([] {}).answer([&](dialogs::Dialog& dialog) {
        std::string text;
        for (const dialogs::Control* control : dialog.children())
            text += control->text().bytes();
        check(text.find(std::filesystem::u8path(userPath("missing.h3m").bytes()).generic_u8string() + ": No such file") != std::string::npos,
              "a missing file is named: " + text);
        press(dialog, IDOK);
    });
    // The original loses the map that is open.
    const auto afterFailure = [&](const std::string& file) {
        session.then([&, file] {
            const bool isNew = session.doc().getPathName().empty() && session.map().getWidth() == 72
                               && session.app().getMainFrame().title().startsWith("Untitled - ");
            const bool isOld = session.doc().getPathName() == platform::gamePathOf(userPath("session.h3m"));
            check(HOMM3_FIX_BUGS ? isOld : isNew, "what is open after " + file);
        });
    };
    afterFailure("a missing file");
    session.command(ID_FILE_MRU_FILE1);
    session.command(ID_FILE_OPEN).answer([&](dialogs::Dialog& dialog) { typeFile(dialog, userPath("broken.h3m")); });
    session.answer([&](dialogs::Dialog& dialog) { press(dialog, IDOK); });
    afterFailure("a broken one");
    // The menu has the last files, the newest first.
    session.command(ID_FILE_MRU_FILE1).then([&] {
        check(session.doc().getPathName() == platform::gamePathOf(userPath("session.h3m")), "the last file opens from the menu");
    });
    session.then([&] { session.hand().drop(userPath("model.map").bytes()); }).then([] {}).then([&] {
        check(session.doc().getPathName() == platform::gamePathOf(userPath("model.map")), "a dropped file opens");
    });
    session.command(ID_TOOLS_REPAINT_MAP).then([&] { session.hand().drop(userPath("model.map").bytes()); }).then([] {}).then([&] {
        check(!session.desktop().front() && session.doc().IsModified(), "the same file again leaves the map with its changes");
    });
    // Cancel at the question whether to save: the original asks a second time.
    const auto cancel = [](dialogs::Dialog& dialog) { press(dialog, IDCANCEL); };
    session.then([&] { session.hand().drop(userPath("session.h3m").bytes()); }).then([] {}).answer(cancel);
    if (!HOMM3_FIX_BUGS)
        session.answer(cancel);
    session.then([&] {
        check(!session.desktop().front() && session.doc().IsModified()
                  && session.doc().getPathName() == platform::gamePathOf(userPath("model.map")),
              "Cancel keeps the map");
    });
    if (!HOMM3_FIX_BUGS) {
        session.then([&] { session.hand().drop(userPath("session.h3m").bytes()); }).then([] {}).answer(cancel);
        session.answer([](dialogs::Dialog& dialog) { press(dialog, IDNO); });
        session.then([&] { check(session.doc().getPathName().empty(), "Cancel and No leave a new map"); });
        session.then([&] { session.hand().drop(userPath("model.map").bytes()); }).then([] {});
    } else {
        session.command(ID_EDIT_UNDO);
    }
}

// The map's words go out to a text file and come back.
void texts(Session& session)
{
    session.command(ID_FILE_EXPORT_TEXT).answer([&](dialogs::Dialog& dialog) { typeFile(dialog, userPath("words")); });
    session.then([&] {
        check(platform::fileExists("words.txt"), "the words are in a file");
    });
    session.command(ID_FILE_IMPORT_TEXT).answer([&](dialogs::Dialog& dialog) { typeFile(dialog, userPath("words.txt")); });
    session.answer([](dialogs::Dialog& dialog) { press(dialog, IDOK); });
    session.command(ID_FILE_IMPORT_TEXT).answer([&](dialogs::Dialog& dialog) { typeFile(dialog, userPath("model.map")); });
    session.answer([&](dialogs::Dialog& dialog) {
        press(dialog, IDOK);
        TMapDoc model("other.map");
        model.OnOpenDocument("model.map");
        checkSame(map_test::unpackedBytes(*model.getPMap()), session.bytes(), "the same words change nothing, nor does no text");
    });
}

// The window closes with a changed map only if the player says so.
void closing(Session& session)
{
    const auto quit = [&session] {
        session.then([] {
            SDL_Event event{};
            event.type = SDL_EVENT_QUIT;
            SDL_PushEvent(&event);
        });
    };
    session.command(ID_TOOLS_REPAINT_MAP);
    quit();
    session.then([] {}).answer([&](dialogs::Dialog& dialog) {
        session.hand().save("save_changes");
        press(dialog, IDCANCEL);
    });
    quit();
    session.then([] {}).answer([&](dialogs::Dialog& dialog) { press(dialog, IDYES); });
    session.then([] { map_test::fail("the window is still open"); });
}

}

void map_window::session(dialogs::WindowPainter& window)
{
    // On a screen to the left of the main one.
    TMainFrame::saveWindowSize({ 1000, 800, true, dialogs::Point{ -1500, 40 } });
    const dialogs::WindowSize size = TMainFrame::loadWindowSize();
    check(size.width == 1000 && size.height == 800 && size.maximized && size.place == dialogs::Point{ -1500, 40 },
          "the size and the place of the window are kept");
    TMainFrame::saveWindowSize(window.size());
    check(window.size().width == 1200 && window.size().height == 900, "a window tells its size");
    // What an earlier run left.
    constexpr utf8::View leftovers[] = { "session.h3m", "words.txt", "Maps\\Carpe Diem.h3m" };
    for (const auto name : leftovers)
        if (platform::fileExists(name) && !platform::fileIsInstalled(name))
            platform::deleteFile(name);
    Session session(window, map_test::mapPath(kMap));
    scrolling(session, window);
    zooming(session, window);
    miniMap(session, window);
    panning(session);
    files(session);
    texts(session);
    closing(session);
    session.app().Run();
    check(session.hand().stepsLeft() == 1 && !session.doc().IsModified(), "Yes saves the map and closes the window");
}
