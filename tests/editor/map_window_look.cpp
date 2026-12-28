// Pictures of the program for a person to look at.
#include "map_window_test.h"

#include "Dialogs/Script.h"
#include "Dialogs/StandardIds.h"
#include "Platform/Clock.h"
#include "Editor/resource.h"

namespace map_window {

using dialogs::press;

namespace {

Session& save(Session& session, const std::string& name)
{
    return session.then([] {}).then([&session, name] { session.hand().save(name.c_str()); });
}

void lookAtArrogance(Session& session)
{
    session.then([&] { session.point(10, 8); });
    save(session, "arrogance_100").command(ID_VIEW_ZOOM_OUT);
    save(session, "arrogance_50").command(ID_VIEW_ZOOM_OUT);
    save(session, "arrogance_25").command(ID_VIEW_ZOOM_IN).command(ID_VIEW_ZOOM_IN).command(ID_VIEW_UNDERGROUND);
    save(session, "arrogance_underground").command(ID_VIEW_UNDERGROUND).home();
    session.command(ID_TOOLS_OBJECTS_TOWNS).drag({ TCell(12, 19) });
    save(session, "selection");
    session.drag({ TCell(8, 4) }).command(ID_EDIT_PROPERTIES);
    save(session, "town_properties").answer([](dialogs::Dialog& dialog) { dialog.cancel(); });
    session.drag({ TCell(3, 3) }).command(ID_EDIT_PROPERTIES);
    save(session, "monster_properties").answer([](dialogs::Dialog& dialog) { dialog.cancel(); });
    session.command(ID_TOOLS_MAP_SPECIFICATIONS);
    save(session, "map_specifications").answer([](dialogs::Dialog& dialog) { dialog.cancel(); });
    session.then([&] { session.press(12, 19); }).then([&] { session.point(16, 11); });
    save(session, "floating_object").then([&] { session.release(); });
    session.then([&] {
        session.point(16, 11);
        session.hand().button(true, SDL_BUTTON_RIGHT);
        session.hand().button(false, SDL_BUTTON_RIGHT);
    });
    save(session, "context_menu").then([&] { session.desktop().chooseFromContextMenu(0); });
    session.command(ID_EDIT_UNDO).command(ID_PLAYERS_PLAYER2).command(ID_TOOLS_OBJECTS_HEROES);
    session.command(ID_VIEW_GRID).command(ID_VIEW_PASSABILITY);
    save(session, "heroes_grid_passability").command(ID_VIEW_GRID).command(ID_VIEW_PASSABILITY);
    session.command(ID_TOOLS_OBSTACLES).drag({ TCell(6, 9), TCell(8, 10), TCell(12, 9) });
    save(session, "obstacles").command(ID_TOOLS_ERASE);
    save(session, "eraser").command(ID_TOOLS_RIVERS);
    save(session, "rivers").command(ID_TOOLS_ROADS);
    save(session, "roads").then([&] {
        session.point(12, 10);
        session.hand().button(true, SDL_BUTTON_MIDDLE);
    });
    save(session, "panner").then([&] { session.hand().button(false, SDL_BUTTON_MIDDLE); });
    session.play();
}

void lookAtDialogs(Session& session)
{
    const auto look = [&session](i32 command, const char* name) {
        session.command(command);
        save(session, name).answer([](dialogs::Dialog& dialog) { dialog.cancel(); });
    };
    session.command(ID_FILE_NEW);
    save(session, "new_map").answer([](dialogs::Dialog& dialog) { press(dialog, IDC_GENERATE_RANDOM_MAP_CHECK); });
    save(session, "new_map_random").answer([](dialogs::Dialog& dialog) { dialog.cancel(); });
    look(ID_TOOLS_OPTIONS, "options");
    look(ID_TOOLS_VALIDATE_MAP, "validation");
    look(ID_APP_ABOUT, "about");
    look(ID_FILE_SAVE_AS, "path");
    session.command(ID_TOOLS_OBJECTS_MONSTERS);
    save(session, "monsters");
    look(ID_EDIT_FIND, "find");
    session.command(ID_TOOLS_REPAINT_MAP).then([] {
        SDL_Event event{};
        event.type = SDL_EVENT_QUIT;
        SDL_PushEvent(&event);
    });
    save(session, "save_changes").answer([](dialogs::Dialog& dialog) { press(dialog, IDCANCEL); });
    session.play();
}

}

void look(dialogs::WindowPainter& window, const std::string& folder)
{
    {
        Session session(window, map_test::mapPath("Arrogance.h3m"), folder);
        lookAtArrogance(session);
    }
    {
        Session session(window, map_test::mapPath("Brave New World(Allies).h3m"), folder);
        lookAtDialogs(session);
    }
    for (const char* name : { "Arrogance", "War of the Mighty", "Unholy Quest", "Carpe Diem" }) {
        Session session(window, map_test::mapPath(std::string(name) + ".h3m"), folder);
        // Away from the map.
        session.then([&] { session.hand().point({ 600, 8 }); });
        for (const char* level : { "", " below" }) {
            const std::string picture = std::string(name) + level;
            save(session, picture).command(ID_VIEW_GRID).command(ID_VIEW_PASSABILITY);
            save(session, picture + " grid").command(ID_VIEW_GRID).command(ID_VIEW_PASSABILITY).command(ID_VIEW_ZOOM_OUT);
            save(session, picture + " 50").command(ID_VIEW_ZOOM_OUT);
            save(session, picture + " 25").command(ID_VIEW_ZOOM_IN).command(ID_VIEW_ZOOM_IN).command(ID_VIEW_UNDERGROUND);
        }
        session.then([&] {
            for (const dialogs::Axis axis : { dialogs::Axis::Across, dialogs::Axis::Down })
                session.edit().scroll(axis, dialogs::ScrollStep::To, session.map().getWidth());
        });
        session.command(ID_TOOLS_OBJECTS_ALL_TERRAIN);
        save(session, std::string(name) + " corner");
        session.play();
    }
}

}
