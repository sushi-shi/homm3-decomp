// The brushes, by the mouse: terrain, rivers, roads, the eraser and the
// obstacles, on both levels and at two zooms.
#include "map_window_test.h"

#include "Editor/GameMapMask.h"
#include "Editor/resource.h"

namespace {

using map_test::check;
using map_window::Edit;
using map_window::Session;

// The pointer is in the middle of a cell. So a brush of 2 by 2 cells has that
// cell at its top left, and one of 4 by 4 begins one cell further left and up.
struct Brush {
    i32 command;
    i32 size;
    i32 offset;
};

void strokes(Session& session, Edit& edit, bool underground)
{
    const std::string where = underground ? " below" : "";
    const std::vector<TCell> path = { TCell(6, 6), TCell(9, 7), TCell(9, 11), TCell(14, 12) };
    const Brush brushes[] = { { ID_TOOLS_BRUSH_1X1, 1, 0 }, { ID_TOOLS_BRUSH_2X2, 2, 0 }, { ID_TOOLS_BRUSH_4X4, 4, 1 } };

    for (const Brush& brush : brushes) {
        edit.compare("a terrain brush of " + std::to_string(brush.size) + where,
                     [&] { session.command(ID_TOOLS_TERRAIN_SNOW).command(brush.command).drag(path); },
                     [path, brush, underground](TMapDoc& doc) {
                         doc.startTerrainPlacementOp(underground, eTerrainSnow);
                         for (const TCell& cell : path)
                             doc.terrainFill(cell.x() - brush.offset, cell.y() - brush.offset, brush.size, brush.size);
                         doc.endTerrainPlacementOp();
                     });
        edit.compare("an eraser of " + std::to_string(brush.size) + where,
                     [&] { session.command(ID_TOOLS_ERASE).command(brush.command).drag(path); },
                     [path, brush, underground](TMapDoc& doc) {
                         doc.startEraseOp(underground);
                         for (const TCell& cell : path)
                             doc.erase(cell.x() - brush.offset, cell.y() - brush.offset, brush.size, brush.size);
                         doc.endEraseOp();
                     });
    }
    // The rectangle has both corners in it, whichever came first.
    edit.compare("a terrain fill" + where,
                 [&] { session.command(ID_TOOLS_TERRAIN_LAVA).command(ID_TOOLS_BRUSH_FILL).drag({ TCell(15, 12), TCell(5, 6) }); },
                 [underground](TMapDoc& doc) {
                     doc.startTerrainPlacementOp(underground, eTerrainLava);
                     doc.terrainFill(5, 6, 11, 7);
                     doc.endTerrainPlacementOp();
                 });
    edit.compare("an erased rectangle" + where,
                 [&] { session.command(ID_TOOLS_ERASE_FILL).drag({ TCell(5, 6), TCell(15, 12) }); },
                 [underground](TMapDoc& doc) {
                     doc.startEraseOp(underground);
                     doc.erase(5, 6, 11, 7);
                     doc.endEraseOp();
                 });
}

// On land that is open once the first stroke has made it so.
void lines(Session& session, Edit& edit)
{
    const std::vector<TCell> path = { TCell(14, 13), TCell(17, 13), TCell(17, 16) };
    const auto land = [](TMapDoc& doc) {
        doc.startTerrainPlacementOp(false, eTerrainGrass);
        doc.terrainFill(12, 11, 9, 9);
        doc.endTerrainPlacementOp();
    };
    edit.compare("a river",
                 [&] {
                     session.command(ID_TOOLS_TERRAIN_GRASS).command(ID_TOOLS_BRUSH_FILL).drag({ TCell(12, 11), TCell(20, 19) });
                     session.command(ID_TOOLS_RIVERS_MUDDY).drag(path);
                 },
                 [path, land](TMapDoc& doc) {
                     land(doc);
                     doc.startRiverPlacementOp(false, eRiverMuddy, path[0].x(), path[0].y());
                     for (const TCell& cell : path)
                         doc.placeRiver(cell.x(), cell.y());
                     doc.endRiverPlacementOp();
                 },
                 2);
    edit.compare("a road", [&] { session.command(ID_TOOLS_ROADS_COBBLESTONE).drag(path); },
                 [path](TMapDoc& doc) {
                     doc.startRoadPlacementOp(false, eRoadCobblestone, path[0].x(), path[0].y());
                     for (const TCell& cell : path)
                         doc.placeRoad(cell.x(), cell.y());
                     doc.endRoadPlacementOp();
                 });
    edit.compare("a road and its eraser",
                 [&] {
                     session.command(ID_TOOLS_ROADS_GRAVEL).drag(path);
                     session.command(ID_TOOLS_ROADS_ERASE).drag({ TCell(16, 13), TCell(17, 13) });
                 },
                 [path](TMapDoc& doc) {
                     doc.startRoadPlacementOp(false, eRoadGravel, path[0].x(), path[0].y());
                     for (const TCell& cell : path)
                         doc.placeRoad(cell.x(), cell.y());
                     doc.endRoadPlacementOp();
                     doc.startRoadEraseOp(false);
                     doc.eraseRoad(16, 13);
                     doc.eraseRoad(17, 13);
                     doc.endRoadEraseOp();
                 },
                 2);
}

void obstacles(Session& session, Edit& edit)
{
    const auto fill = [](TMapDoc& doc) {
        const TGameMap& map = *doc.getPMap();
        TGameMapMask mask(map.getWidth(), map.getHeight(), map.isTwoLayer());
        mask.paintBorderedObstacleArea(TTileExtent(TTilePoint(8, 5), TTilePoint(12, 11)), false);
        mask.eraseObstacleArea(TTileExtent(TTilePoint(12, 9), TTilePoint(2, 2)), false);
        doc.placeObstacles(mask);
    };
    edit.compare("obstacles in a rectangle with a hole",
                 [&] {
                     session.command(ID_TOOLS_OBSTACLES_BORDERED_AREA_FILL).drag({ TCell(8, 5), TCell(19, 15) });
                     session.command(ID_TOOLS_OBSTACLES_ERASE_2X2).drag({ TCell(12, 9) });
                     // The strokes have an undo of their own.
                     session.command(ID_TOOLS_OBSTACLES_AREA_4X4).drag({ TCell(15, 9) }).command(ID_EDIT_UNDO);
                     session.command(ID_EDIT_UNDO).command(ID_EDIT_UNDO).command(ID_EDIT_REDO).command(ID_EDIT_REDO);
                     session.command(ID_TOOLS_OBSTACLES_PLACE).then([&session] {
                         check(session.doc().IsModified() == map_test::kFixesBugs, "whether obstacles count as a change");
                     });
                 },
                 fill);
    // Outside the tool there is nothing to place.
    session.command(ID_TOOLS_TERRAIN).then([&] {
        check(!session.app().getMainFrame().state(ID_TOOLS_OBSTACLES_PLACE).enabled, "only the obstacle tool places obstacles");
    });
}

}

void map_window::tools(dialogs::WindowPainter& window)
{
    for (const char* name : { "Arrogance.h3m", "All for One.h3m", "Jihad.h3m" }) {
        Session session(window, map_test::mapPath(name));
        Edit edit(session, map_test::mapPath(name));
        strokes(session, edit, false);
        lines(session, edit);
        session.command(ID_VIEW_UNDERGROUND).command(ID_VIEW_ZOOM_OUT);
        strokes(session, edit, true);
        session.command(ID_VIEW_ZOOM_IN).command(ID_VIEW_UNDERGROUND).home();
        // In the original placing obstacles does not count as a change
        // (MapDoc.cpp), so afterwards undo takes the map for a changed one.
        session.then([&] { check(!session.doc().IsModified(), "all undone, the map is as it was saved"); });
        obstacles(session, edit);
        session.play();
    }
}
