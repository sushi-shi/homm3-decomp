// The map picture of the window against one made another way: every cell of the
// map by itself, each object on it drawn whole and cut off at the cell's edges.
// The window draws its cells pass by pass and an object cell by cell.
#include "map_window_test.h"

#include <cstdio>
#include <vector>

#include "csprite.h"
#include "Platform/File.h"
#include "Editor/GUIGameObject.h"
#include "Editor/Options.h"
#include "Editor/resource.h"
#include "Editor/Tile.h"

namespace {

using map_test::check;
using map_test::fail;
using map_window::Session;

const u16 kWindow = 0x7fff;

T16bppBitmap drawCell(const TGameMap::TLayer& layer, i32 x, i32 y, TZoom zoom)
{
    const TZoomTraits& traits = akZoomTraits[zoom];
    const i32 tile = traits.m_tileSize;
    T16bppBitmap picture(tile, tile);
    const TPixelExtent whole(TPixelExtent::TPosition(0, 0), TPixelExtent::TSize(tile, tile));
    const auto draw = [&](const CSprite* sprite, u32 number, i32 top, bool flipX, bool flipY) {
        traits.m_pDrawTile(sprite, number, 0, top, picture.getPixels(), tile, tile, picture.getPitch(), flipX, flipY);
    };
    const TGameMap::TLayer::TCell& cell = layer.getCell(x, y);
    draw(akGroundTilesetTraits[cell.getTerrainType()].m_pSprite, cell.getTileNum(), 0, cell.getBHFlipped(), cell.getBVFlipped());
    if (cell.getRiverType() != eRiverNone)
        draw(akRiverTilesetTraits[cell.getRiverType() - 1].m_pSprite, cell.getRiverTileNum(), 0, cell.getBRiverHFlipped(),
             cell.getBRiverVFlipped());
    // The road of the cell above ends in this one.
    for (i32 above = 1; above >= 0; --above) {
        if (y - above < 0)
            continue;
        const TGameMap::TLayer::TCell& road = layer.getCell(x, y - above);
        if (road.getRoadType() != eRoadNone)
            draw(akRoadTilesetTraits[road.getRoadType() - 1].m_pSprite, road.getRoadTileNum(), tile / 2 - above * tile,
                 road.getBRoadHFlipped(), road.getBRoadVFlipped());
    }
    const auto drawObject = [&](TMapLayerObjectID id, bool shadow) {
        const TGUIGameObject& object = dynamic_cast<const TGUIGameObject&>(layer.getObject(id));
        const TTilePoint place = layer.getObjectLoc(id);
        const i32 right = (static_cast<i32>(place.x()) - x + 1) * tile - 1;
        const i32 bottom = (static_cast<i32>(place.y()) - y + 1) * tile - 1;
        if (shadow)
            object.drawShadow(0, whole, &picture, right, bottom, zoom);
        else
            object.draw(0, whole, &picture, right, bottom, zoom);
    };
    const u32 objects = layer.getNumObjectIDsAtCell(x, y);
    for (u32 i = 0; i < objects; ++i)
        if (layer.getObject(layer.getObjectIDAtCell(x, y, i)).getBUnderlay())
            drawObject(layer.getObjectIDAtCell(x, y, i), false);
    for (u32 i = 0; i < layer.getNumShadowIDsAtCell(x, y); ++i)
        drawObject(layer.getShadowIDAtCell(x, y, i), true);
    for (u32 i = 0; i < objects; ++i)
        if (!layer.getObject(layer.getObjectIDAtCell(x, y, i)).getBUnderlay())
            drawObject(layer.getObjectIDAtCell(x, y, i), false);
    return picture;
}

// The whole layer.
T16bppBitmap drawLayer(const TGameMap::TLayer& layer, TZoom zoom)
{
    const i32 tile = akZoomTraits[zoom].m_tileSize;
    T16bppBitmap picture(layer.getWidth() * tile, layer.getHeight() * tile);
    for (u32 y = 0; y < layer.getHeight(); ++y)
        for (u32 x = 0; x < layer.getWidth(); ++x)
            picture.copy(x * tile, y * tile, drawCell(layer, x, y, zoom), 0, 0, tile, tile, 0);
    return picture;
}

// Walks over the layer screen by screen, with the last screens at its edges.
// Returns the number of screens.
i32 walk(Session& session, const T16bppBitmap& expected, const std::string& name)
{
    TMapEditWnd& window = session.edit();
    const i32 tile = akZoomTraits[SOptions::kZoom].m_tileSize;
    const auto& across = window.scrollBar(dialogs::Axis::Across);
    const auto& down = window.scrollBar(dialogs::Axis::Down);
    i32 screens = 0;
    for (i32 y = 0;; y += down.page) {
        window.scroll(dialogs::Axis::Down, dialogs::ScrollStep::To, y);
        for (i32 x = 0;; x += across.page) {
            window.scroll(dialogs::Axis::Across, dialogs::ScrollStep::To, x);
            const T16bppBitmap& shown = window.getPicture();
            const i32 left = across.position * tile;
            const i32 top = down.position * tile;
            for (i32 row = 0; row < static_cast<i32>(shown.getHeight()); ++row)
                for (i32 column = 0; column < static_cast<i32>(shown.getWidth()); ++column) {
                    const bool inside = left + column < static_cast<i32>(expected.getWidth())
                                        && top + row < static_cast<i32>(expected.getHeight());
                    const u16 pixel = inside ? expected.getLine(top + row)[left + column] : kWindow;
                    if (shown.getLine(row)[column] != pixel) {
                        fail("%s: the pixel at %d,%d of the screen at cell %d,%d", name.c_str(), column, row,
                             across.position, down.position);
                        return screens;
                    }
                }
            ++screens;
            if (across.position + across.page >= across.range)
                break;
        }
        if (down.position + down.page >= down.range)
            break;
    }
    return screens;
}

// What is on SDL's screen is the window's picture, dot for dot.
void checkScreen(Session& session, dialogs::WindowPainter& painter)
{
    const std::string path = platform::newPathForSystem("screen.png");
    check(painter.savePicture(path), "a picture of the screen");
    SDL_Surface* loaded = SDL_LoadPNG(path.c_str());
    SDL_Surface* screen = SDL_ConvertSurface(loaded, SDL_PIXELFORMAT_ABGR8888);
    const T16bppBitmap& expected = session.edit().getPicture();
    const dialogs::Rect place = painter.placeOf(session.edit());
    const dialogs::Rect client = session.edit().client();
    i32 wrong = 0;
    for (i32 y = 0; y < client.height; ++y) {
        const u32* row = reinterpret_cast<const u32*>(static_cast<const u8*>(screen->pixels)
                                                      + (place.y + client.y + y) * screen->pitch);
        for (i32 x = 0; x < client.width; ++x) {
            const u32 pixel = row[place.x + client.x + x];
            const u16 color = (pixel >> 3 & 31) << 10 | (pixel >> 11 & 31) << 5 | (pixel >> 19 & 31);
            wrong += color != (expected.getLine(y)[x] & 0x7fff);
        }
    }
    check(wrong == 0, std::to_string(wrong) + " pixels of the map differ on the screen");
    SDL_DestroySurface(screen);
    SDL_DestroySurface(loaded);
}

// The overlays over a picture that is right without them.
void checkOverlays(Session& session)
{
    TMapEditWnd& window = session.edit();
    const TGameMap::TLayer& layer = session.map().getLayer(0u);
    const i32 tile = akZoomTraits[SOptions::kZoom].m_tileSize;
    const T16bppBitmap plain(window.getPicture());
    const TCell corner = session.corner();
    const auto border = [tile](i32 x, i32 y) {
        return x % tile == 0 || x % tile == tile - 1 || y % tile == 0 || y % tile == tile - 1;
    };
    window.showGrid(true);
    const T16bppBitmap grid(window.getPicture());
    window.showGrid(false);
    window.showPassability(true);
    const T16bppBitmap passability(window.getPicture());
    window.showPassability(false);
    i32 wrong = 0;
    i32 marked = 0;
    for (i32 y = 0; y < static_cast<i32>(plain.getHeight()); ++y)
        for (i32 x = 0; x < static_cast<i32>(plain.getWidth()); ++x) {
            const u32 cellX = corner.x() + x / tile;
            const u32 cellY = corner.y() + y / tile;
            if (cellX >= layer.getWidth() || cellY >= layer.getHeight()) {
                wrong += grid.getLine(y)[x] != kWindow || passability.getLine(y)[x] != kWindow;
                continue;
            }
            wrong += grid.getLine(y)[x] != (border(x, y) ? 0 : plain.getLine(y)[x]);
            bool blocked = false;
            bool entered = false;
            for (u32 i = 0; i < layer.getNumObjectIDsAtCell(cellX, cellY); ++i) {
                const TMapLayerObjectID id = layer.getObjectIDAtCell(cellX, cellY, i);
                const TTilePoint place = layer.getObjectLoc(id);
                const bool trigger = layer.getObject(id).getBCellTrigger(place.x() - cellX, place.y() - cellY);
                entered = entered || (trigger && !blocked);
                blocked = blocked || (!entered && !layer.getObject(id).getBCellPassable(place.x() - cellX, place.y() - cellY));
            }
            const u16 color = passability.getLine(y)[x];
            if (!blocked && !entered)
                wrong += color != plain.getLine(y)[x];
            else if (border(x, y))
                wrong += color != (entered ? 0x7fe0 : 0x7c00);
            marked += blocked || entered;
        }
    check(wrong == 0 && marked > 0, std::to_string(wrong) + " pixels of the grid or of the passability are wrong");
}

}

void map_window::pictures(dialogs::WindowPainter& window)
{
    // The three versions in the four sizes.
    const char* const maps[] = {
        "Barbarian Breakout.h3m", "Emerald Isles.h3m", "All for One.h3m",   "Titans Winter.h3m",
        "Unholy Quest.h3m",       "Jihad.h3m",         "Dragon Pass.h3m",   "The Gauntlet.h3m",
        "War of the Mighty.h3m",  "Arrogance.h3m",     "Carpe Diem.h3m",    "Peaceful Ending.h3m",
        "Reclamation Allied.h3m",
    };
    i32 screens = 0;
    for (const char* name : maps) {
        Session session(window, map_test::mapPath(name));
        // One picture gives the window its size.
        session.then([&] {
            for (const bool underground : { false, true }) {
                if (underground && !session.map().isTwoLayer())
                    continue;
                for (i32 zoom = eZoom100; zoom < kNumZooms; ++zoom) {
                    const T16bppBitmap expected = drawLayer(session.map().getLayer(underground), TZoom(zoom));
                    screens += walk(session, expected, std::string(name) + (underground ? " below" : "") + " at zoom "
                                                           + std::to_string(zoom));
                    if (zoom + 1 < kNumZooms)
                        session.app().getMainFrame().command(ID_VIEW_ZOOM_OUT);
                }
                session.app().getMainFrame().command(ID_VIEW_ZOOM_IN);
                session.app().getMainFrame().command(ID_VIEW_ZOOM_IN);
                if (session.map().isTwoLayer())
                    session.app().getMainFrame().command(ID_VIEW_UNDERGROUND);
            }
            session.edit().scroll(dialogs::Axis::Across, dialogs::ScrollStep::PageOn);
            checkOverlays(session);
        });
        session.then([&] { checkScreen(session, window); });
        session.play();
    }
    std::printf("%d screens of %zu maps\n", screens, std::size(maps));
    check(screens > 500, "the walk went over the maps");
}
