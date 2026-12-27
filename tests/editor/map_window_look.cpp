// Pictures of the program for a person to look at.
#include "map_window_test.h"

#include "Dialogs/StandardIds.h"
#include "Editor/resource.h"

namespace map_window {

void look(dialogs::WindowPainter& window, const std::string& folder)
{
    {
        Session session(window, map_test::mapPath("Arrogance.h3m"), folder);
        session.then([&] { session.point(10, 8); });
        session.then([&] { session.hand().save("arrogance_100"); });
        session.command(ID_VIEW_ZOOM_OUT);
        session.then([&] { session.hand().save("arrogance_50"); });
        session.command(ID_VIEW_ZOOM_OUT);
        session.then([&] { session.hand().save("arrogance_25"); });
        session.command(ID_VIEW_ZOOM_IN).command(ID_VIEW_ZOOM_IN).command(ID_VIEW_UNDERGROUND);
        session.then([&] { session.hand().save("arrogance_underground"); });
        session.command(ID_VIEW_UNDERGROUND).command(ID_TOOLS_OBJECTS_TOWNS);
        session.then([&] { session.press(12, 11); }).then([&] { session.release(); });
        session.then([&] { session.hand().save("arrogance_selection"); });
        session.command(ID_PLAYERS_PLAYER2).command(ID_TOOLS_OBJECTS_HEROES).command(ID_VIEW_GRID);
        session.command(ID_VIEW_PASSABILITY);
        session.then([&] { session.hand().save("arrogance_heroes_grid"); });
        session.command(ID_VIEW_GRID).command(ID_VIEW_PASSABILITY).command(ID_TOOLS_OBSTACLES);
        session.drag({ TCell(6, 9), TCell(8, 10), TCell(12, 9) });
        session.then([&] { session.hand().save("arrogance_obstacles"); });
        session.command(ID_TOOLS_ERASE).then([&] { session.hand().save("arrogance_eraser"); });
        session.command(ID_TOOLS_RIVERS).then([&] { session.hand().save("arrogance_rivers"); });
        session.play();
    }
}

}
