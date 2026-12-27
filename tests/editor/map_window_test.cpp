#include "map_window_test.h"

#include <cstdio>
#include <cstdlib>
#include <exception>

#include "../../src/Platform/Host.h"
#include "Dialogs/StandardIds.h"
#include "Dialogs/WindowPainter.h"
#include "Platform/Random.h"
#include "Editor/ObjectSpecializations.h"
#include "Editor/Options.h"
#include "Editor/ProgramPictures.h"
#include "Editor/Resources.h"
#include "Editor/Tile.h"

namespace map_window {

Session::Session(dialogs::WindowPainter& window, const std::string& pathName, const std::string& folder)
    : m_window(window),
      m_hand(window, folder, 3),
      m_desktop(m_hand, kMapEditorResources)
{
    m_app.InitInstance(pathName);
}

Session::Session(dialogs::WindowPainter& window, const std::string& pathName, std::function<void(Session&)> before)
    : m_window(window),
      m_hand(window, "", 3),
      m_desktop(m_hand, kMapEditorResources)
{
    before(*this);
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
        note("command " + std::to_string(id));
        // As the menu does it: the command runs between two pictures.
        check(m_app.getMainFrame().command(id), m_last + " is enabled");
    });
}

Session& Session::home()
{
    return then([this] {
        edit().scroll(dialogs::Axis::Across, dialogs::ScrollStep::To, 0);
        edit().scroll(dialogs::Axis::Down, dialogs::ScrollStep::To, 0);
    });
}

void Session::play()
{
    then([this] { m_app.getMainFrame().close(); });
    try {
        m_app.Run();
    } catch (const std::exception& error) {
        fail("%s, after %s", error.what(), m_last.c_str());
    }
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

Edit::Edit(Session& session, const std::string& pathName) : m_session(session), m_doc("other.map")
{
    m_doc.OnOpenDocument(pathName);
}

// Both draw the same random numbers and hand out the same link ids. The change
// is taken back at the end, and the next one starts from the map's file again.
void Edit::compare(const std::string& name, std::function<void()> player, std::function<void(TMapDoc& doc)> model,
                   i32 changes)
{
    struct States {
        std::string before;
        std::string after;
        u32 linkID;
    };
    const auto states = std::make_shared<States>();
    const auto start = [states] {
        platform::msvcSrand(42);
        TLinkableObject::s_nextLinkID = states->linkID;
    };
    Session& session = m_session;
    session.then([&session, states, start, name] {
        session.note(name);
        states->before = session.bytes();
        states->linkID = TLinkableObject::s_nextLinkID;
        start();
    });
    player();
    session.then([this, &session, states, start, name, model = std::move(model), changes] {
        states->after = session.bytes();
        check(states->after != states->before, name + " changes the map");
        start();
        model(m_doc);
        checkSame(map_test::unpackedBytes(*m_doc.getPMap()), states->after, name);
        for (i32 change = 0; change < changes; ++change)
            m_doc.undo();
    });
    const auto repeat = [&session, changes](i32 command) {
        for (i32 change = 0; change < changes; ++change)
            session.command(command);
    };
    repeat(ID_EDIT_UNDO);
    session.then([&session, states, name] { checkSame(states->before, session.bytes(), name + " undone"); });
    repeat(ID_EDIT_REDO);
    session.then([&session, states, name] { checkSame(states->after, session.bytes(), name + " done again"); });
    repeat(ID_EDIT_UNDO);
}

namespace {

void run(const std::string& test, const std::string& folder)
{
    const std::unique_ptr<dialogs::WindowPainter> window = dialogs::openWindow("Map Editor", { 1200, 900 });
    TMapEditorApp::loadData();
    window->setIcon(getProgramIcon());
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
