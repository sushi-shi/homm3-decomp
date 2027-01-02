// Every object of the palette drawn into a picture in memory: whole, cut by
// a clip rectangle and cell by cell, at each zoom, and what the hit test
// says against what was drawn.
#include "map_test.h"

#include <cstdio>
#include <set>

#include "Editor/GUIGameObject.h"
#include "Editor/MapDoc.h"
#include "Editor/ObjectTypeTable.h"
#include "Editor/T16bppBitmap.h"
#include "Editor/Town.h"

namespace {

using map_test::check;
using map_test::fail;

// An object takes 8 by 6 tiles of 32 pixels at most, and stands with its last
// pixel at (kX, kY).
const i32 kWidth = 300;
const i32 kHeight = 230;
const i32 kX = 280;
const i32 kY = 215;

const TPixelExtent kWhole(TPixelExtent::TPosition(0, 0), TPixelExtent::TSize(kWidth, kHeight));
const TPixelExtent kPart(TPixelExtent::TPosition(213, 131), TPixelExtent::TSize(50, 70));

T16bppBitmap filled(u16 color)
{
    T16bppBitmap picture(kWidth, kHeight);
    picture.fillRect(0, 0, kWidth, kHeight, color);
    return picture;
}

bool inside(const TPixelExtent& extent, i32 x, i32 y)
{
    return x >= extent.left() && x < extent.right() && y >= extent.top() && y < extent.bottom();
}

// Whether the picture has the first one's pixels in the rectangle and the
// second one's around it.
bool isCut(const T16bppBitmap& picture, const TPixelExtent& extent, const T16bppBitmap& within,
           const T16bppBitmap& around)
{
    for (i32 y = 0; y < kHeight; ++y)
        for (i32 x = 0; x < kWidth; ++x)
            if (picture.getLine(y)[x] != (inside(extent, x, y) ? within : around).getLine(y)[x])
                return false;
    return true;
}

// A check mark: a frame of the transparent colour around a square.
T16bppBitmap checkMark(i32 size)
{
    T16bppBitmap mark(size, size);
    mark.fillRect(0, 0, size, size, 0x7c1f);
    mark.fillRect(1, 1, size - 2, size - 2, 0x03e0);
    return mark;
}

// The sprites with a flag whose objects have no owner: the flag is not drawn
// but can be hit, here as in the original.
std::set<std::string> g_hiddenFlags;

void drawObject(const TGUIGameObject& object, const std::string& name, TZoom zoom)
{
    const T16bppBitmap ground = filled(0x1234);
    const TColor other = 0x4a52;

    T16bppBitmap whole = ground;
    object.drawShadow(0, kWhole, &whole, kX, kY, zoom);
    object.draw(0, kWhole, &whole, kX, kY, zoom);
    T16bppBitmap part = ground;
    object.drawShadow(0, kPart, &part, kX, kY, zoom);
    object.draw(0, kPart, &part, kX, kY, zoom);
    check(isCut(part, kPart, whole, ground), name + " is cut at the clip rectangle");

    T16bppBitmap cells = ground;
    const i32 tile = akZoomTraits[zoom].m_tileSize;
    for (u32 y = 0; y < object.getHeight(); ++y)
        for (u32 x = 0; x < object.getWidth(); ++x)
            object.drawCellShadow(0, x, y, kWhole, &cells, kX - x * tile, kY - y * tile, zoom);
    // The cell with the check mark comes last.
    for (i32 y = object.getHeight() - 1; y >= 0; --y)
        for (i32 x = object.getWidth() - 1; x >= 0; --x)
            object.drawCell(0, x, y, kWhole, &cells, kX - x * tile, kY - y * tile, zoom);
    check(isCut(cells, kWhole, whole, whole), name + " cell by cell");

    T16bppBitmap nothing = ground;
    const TPixelExtent empty(TPixelExtent::TPosition(10, 10), TPixelExtent::TSize(0, 5));
    object.draw(0, empty, &nothing, kX, kY, zoom);
    check(isCut(nothing, kWhole, ground, ground), name + " is not drawn into an empty rectangle");

    // A pixel is the object's own if it is the same over two grounds. The
    // original tests a town against another frame than it draws, so a town
    // that is animated is left out.
    const bool town = dynamic_cast<const TTown*>(&object) != nullptr;
    if (zoom != eZoom100 || (town && object.isAnimated()))
        return;
    T16bppBitmap first = ground;
    T16bppBitmap second = filled(other);
    object.draw(0, kWhole, &first, kX, kY, zoom);
    object.draw(0, kWhole, &second, kX, kY, zoom);
    for (i32 y = 0; y < static_cast<i32>(object.getHeight()) * tile; ++y) {
        for (i32 x = 0; x < static_cast<i32>(object.getWidth()) * tile; ++x) {
            const bool own = first.getLine(kY - y)[kX - x] == second.getLine(kY - y)[kX - x];
            const bool hit = object.hitTest(0, x, y, zoom);
            if (own && !hit)
                fail("%s: the hit test at %d,%d", name.c_str(), x, y);
            if (hit && !own)
                g_hiddenFlags.insert(name);
        }
    }
}

}

void map_test::drawing()
{
    TMapDoc doc("autosave.map");
    check(doc.OnNewDocument(nullptr), "a new map");
    const TGameMap& map = *doc.getPMap();

    std::auto_ptr<TGameObject> customized;
    std::size_t drawn = 0;
    std::size_t marked = 0;
    setCheckMarks(checkMark(9), checkMark(5));
    for (const TObjectType& type : kObjectTypeTable.m_objectTypes) {
        std::auto_ptr<TGameObject> object;
        try {
            object = map.createObject(type, ePlayerFirst);
        } catch (const TCreateObjectFailure&) {
            continue;
        }
        const TGUIGameObject& shown = dynamic_cast<const TGUIGameObject&>(*object);
        for (const TZoom zoom : { eZoom100, eZoom50, eZoom25 })
            drawObject(shown, type.getImageName().bytes(), zoom);
        shown.miniMapColor(eTerrainGrass);
        ++drawn;
        marked += object->isCustomized();
    }
    check(g_hiddenFlags == std::set<std::string> { "AVXabnd0.def", "AvMAbMG.def", "default.def" },
          "the sprites with a hidden flag");
    std::printf("%zu of %zu objects drawn, %zu with a check mark\n", drawn, kObjectTypeTable.m_objectTypes.size(),
                marked);

    // The objects of a map, which has customized ones.
    const std::auto_ptr<TGameMap> scenario = load("Arrogance.h3m");
    const TGameMap::TLayer& layer = static_cast<const TGameMap&>(*scenario).getLayer(0u);
    marked = 0;
    for (TGameMap::TLayer::TObjectIDIter id = layer.objectIDBegin(); id != layer.objectIDEnd(); ++id) {
        const TGameObject& object = layer.getObject(*id);
        if (!object.isCustomized())
            continue;
        for (const TZoom zoom : { eZoom100, eZoom50, eZoom25 })
            drawObject(dynamic_cast<const TGUIGameObject&>(object), object.getTypeName().bytes(), zoom);
        ++marked;
    }
    check(marked > 0, "the map has customized objects");
    std::printf("%zu customized objects of a map drawn\n", marked);

    setCheckMarks(T16bppBitmap(), T16bppBitmap());
    for (TGameMap::TLayer::TObjectIDIter id = layer.objectIDBegin(); id != layer.objectIDEnd(); ++id) {
        const TGameObject& object = layer.getObject(*id);
        if (!object.isCustomized())
            continue;
        T16bppBitmap picture = filled(0);
        try {
            dynamic_cast<const TGUIGameObject&>(object).draw(0, kWhole, &picture, kX, kY, eZoom100);
            fail("a missing check mark is not reported");
        } catch (const TRuntimeError&) {
        }
        break;
    }
}
