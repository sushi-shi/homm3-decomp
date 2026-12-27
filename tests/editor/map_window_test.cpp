#include "map_window_test.h"

#include <cstdio>
#include <cstdlib>
#include <exception>

#include "../../src/Platform/Host.h"
#include "Dialogs/WindowPainter.h"
#include "Editor/ObjectSpecializations.h"
#include "Editor/Options.h"
#include "Editor/Resources.h"
#include "Editor/Tile.h"

namespace map_window {

Session::Session(dialogs::WindowPainter& window, const std::string& pathName, const std::string& folder)
    : m_window(window),
      m_hand(window, folder),
      m_desktop(m_hand, kMapEditorResources)
{
    m_app.InitInstance(pathName);
}

Session& Session::then(std::function<void()> step)
{
    m_hand.then(std::move(step));
    return *this;
}

Session& Session::answer(std::function<void(dialogs::Dialog& dialog)> step)
{
    return then([this, step = std::move(step)] {
        if (dialogs::Dialog* dialog = m_desktop.front())
            step(*dialog);
        else
            fail("no dialog is open");
    });
}

Session& Session::command(i32 id)
{
    return then([this, id] {
        // As the menu does it: the command runs between two pictures.
        check(m_app.getMainFrame().command(id), "command " + std::to_string(id) + " is enabled");
    });
}

void Session::play()
{
    then([this] { m_app.getMainFrame().close(); });
    m_app.Run();
    check(m_hand.isDone(), "every step was taken");
}

TCell Session::corner()
{
    return TCell(edit().scrollBar(dialogs::Axis::Across).position, edit().scrollBar(dialogs::Axis::Down).position);
}

void Session::point(i32 x, i32 y, i32 right, i32 down)
{
    const dialogs::Rect place = m_window.placeOf(edit());
    const dialogs::Rect client = edit().client();
    const i32 tile = akZoomTraits[SOptions::kZoom].m_tileSize;
    m_hand.point({ static_cast<float>(place.x + client.x + (x - corner().x()) * tile + tile / 2 + right),
                   static_cast<float>(place.y + client.y + (y - corner().y()) * tile + tile / 2 + down) });
}

void Session::press(i32 x, i32 y)
{
    point(x, y);
    m_hand.button(true);
}

void Session::release()
{
    m_hand.button(false);
}

Session& Session::drag(std::vector<TCell> cells)
{
    then([this, cell = cells.front()] { press(cell.x(), cell.y()); });
    for (const TCell& cell : cells)
        then([this, cell] { point(cell.x(), cell.y()); });
    return then([this] { release(); });
}

namespace {

void run(const std::string& test, const std::string& folder)
{
    const std::unique_ptr<dialogs::WindowPainter> window = dialogs::openWindow("Map Editor", 1200, 900);
    if (test == "basics") {
        basics(*window);
        return;
    }
    TMapEditorApp::loadData();
    // Every run hands out the same link ids.
    TLinkableObject::s_nextLinkID = 1;
    if (test == "pictures")
        pictures(*window);
    else if (test == "session")
        session(*window);
    else if (test == "tools")
        tools(*window);
    else if (test == "objects")
        objects(*window);
    else if (test == "dialogs")
        dialogBoxes(*window);
    else if (test == "look")
        look(*window, folder);
    else
        fail("no test %s", test.c_str());
}

}

}

i32 main(i32 argc, char** argv)
{
    const char* data = std::getenv("HOMM3_DATA");
    if (!data || !*data) {
        std::printf("skipped: no installed game (HOMM3_DATA)\n");
        return 77;
    }
    // Never on the screen of the person who starts it by hand.
    SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "dummy", SDL_HINT_OVERRIDE);
    if (argc < 2 || !platform::host::startup(platform::host::Program::Editor))
        return 2;
    try {
        map_window::run(argv[1], argc > 2 ? argv[2] : "");
    } catch (const std::exception& error) {
        map_test::fail("%s", error.what());
    }
    std::printf("%d failures\n", map_test::failures());
    platform::host::shutdown();
    return map_test::failures() ? 1 : 0;
}
