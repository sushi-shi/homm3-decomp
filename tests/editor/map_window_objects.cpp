// Objects by the mouse, the keys and the menu: selecting, moving, copying,
// deleting, placing from the palette, and the clipboard.
#include "map_window_test.h"

#include "retailobjecttype.h"
#include "Dialogs/Script.h"
#include "Dialogs/StandardIds.h"
#include "Platform/Clock.h"
#include "Editor/MapEditorText.h"
#include "Editor/ProgramPictures.h"
#include "Editor/resource.h"

#include <sstream>

namespace {

using map_test::check;
using map_window::Edit;
using map_window::Session;
using dialogs::press;

const TMapLayerObjectID kNone = TGameMap::TLayer::s_kInvalidObjID;

const TGameMap::TLayer& surface(TMapDoc& doc)
{
    const TGameMap* map = doc.getPMap();
    return map->getLayer(0u);
}

// The object whose location is a cell.
TMapLayerObjectID objectAt(TMapDoc& doc, TCell place)
{
    const TGameMap::TLayer& layer = surface(doc);
    for (u32 i = 0; i < layer.getNumObjectIDsAtCell(place.x(), place.y()); ++i) {
        const TMapLayerObjectID id = layer.getObjectIDAtCell(place.x(), place.y(), i);
        if (layer.getObjectLoc(id) == place)
            return id;
    }
    throw std::runtime_error("no object at " + std::to_string(place.x()) + "," + std::to_string(place.y()));
}

// Where an object is put when the pointer is in the middle of a cell, which has
// the object's middle.
TCell placeUnder(TCell cell, const TGameObject& object)
{
    return TCell((cell.x() * 32 + 16 + (static_cast<i32>(object.getWidth()) - 1) * 16) / 32,
                 (cell.y() * 32 + 16 + (static_cast<i32>(object.getHeight()) - 1) * 16) / 32);
}

// In Arrogance a Star Axis of 2 by 2 cells stands here, on open ground.
const TCell kAxis(12, 19);
// Open ground, and a random town.
const TCell kOpen(16, 11);
const TCell kTown(8, 4);

void selection(Session& session, Edit& edit)
{
    session.command(ID_TOOLS_OBJECTS_TREASURES).drag({ kAxis }).then([&] {
        check(session.edit().getSelectedObjectID() == objectAt(session.doc(), kAxis),
              "a click selects the object under the pointer");
        const std::string name = session.app().getMainFrame().statusBar().panes()[1].text;
        check(name == "Star Axis", "the status bar names it: " + name);
        check(session.edit().tip() == name, "and so does the tip");
        check(!session.doc().canUndo(), "a click changes nothing");
    });
    edit.compare("an object deleted", [&] { session.then([&] { session.hand().key(SDLK_DELETE); }); },
                 [](TMapDoc& doc) {
                     doc.backupMap();
                     doc.removeObject(false, objectAt(doc, kAxis));
                 });
    session.then([&] {
        check(session.edit().getSelectedObjectID() == kNone, "undo drops the selection");
        check(!session.app().getMainFrame().state(ID_EDIT_DELETE).enabled, "without one nothing can be deleted");
    });
}

void moving(Session& session, Edit& edit)
{
    const auto move = [](TMapDoc& doc) {
        const TMapLayerObjectID id = objectAt(doc, kAxis);
        const TCell to = placeUnder(kOpen, surface(doc).getObject(id));
        doc.backupMap();
        doc.floatObject(false, id);
        doc.unfloatObject(false, to.x(), to.y());
    };
    edit.compare("an object moved", [&] { session.drag({ kAxis, TCell(14, 15), kOpen }); }, move);
    // The press alone takes the object after half a second.
    edit.compare("an object held and moved",
                 [&] {
                     session.then([&] { session.press(kAxis.x(), kAxis.y()); });
                     session.then([&] {
                         check(session.edit().hasCapture(), "a press waits for what comes");
                         platform::sleep(600);
                     });
                     session.then([&] {
                         check(session.doc().canUndo(), "a long press takes the object");
                         session.point(kTown.x(), kTown.y());
                     });
                     session.then([&] {
                         check(session.edit().cursor().shape == dialogs::Cursor::Shape::NoEntry, "which cannot stand on a town");
                         session.point(kOpen.x(), kOpen.y());
                     });
                     session.then([&] {
                         check(&session.edit().cursor() == &getProgramCursor(IDC_CLOSED_HAND), "the hand holds it");
                         session.release();
                     });
                 },
                 move);
    // Nothing fits on a town, so the object goes back, and is the last in the
    // map's file from then on.
    edit.compare("an object that does not fit", [&] { session.drag({ kAxis, kTown }); },
                 [](TMapDoc& doc) {
                     doc.backupMap();
                     doc.floatObject(false, objectAt(doc, kAxis));
                     doc.unfloatObject(false, kAxis.x(), kAxis.y());
                 });
    // Outside the map window it is thrown away.
    edit.compare("an object thrown away",
                 [&] {
                     session.then([&] { session.press(kAxis.x(), kAxis.y()); });
                     session.then([&] { session.point(kOpen.x(), kOpen.y()); });
                     session.then([&] { session.hand().point({ 600, 50 }); });
                     session.then([&] { session.release(); });
                 },
                 [](TMapDoc& doc) {
                     doc.backupMap();
                     doc.floatObject(false, objectAt(doc, kAxis));
                     doc.getPMap()->removeFloatingObject(false);
                 });
}

void copying(Session& session, Edit& edit)
{
    const auto copyTo = [](TMapDoc& doc, TCell place) {
        std::auto_ptr<TGameObject> object = surface(doc).getObject(objectAt(doc, kAxis)).clone();
        doc.backupMap();
        doc.placeObject(false, object, place);
    };
    edit.compare("a copy by the Ctrl key",
                 [&] {
                     session.then([&] { session.hand().hold(SDLK_LCTRL, true, SDL_KMOD_LCTRL); });
                     session.drag({ kAxis, kOpen });
                     session.then([&] { session.hand().hold(SDLK_LCTRL, false); });
                 },
                 [copyTo](TMapDoc& doc) {
                     copyTo(doc, placeUnder(kOpen, surface(doc).getObject(objectAt(doc, kAxis))));
                 });

    session.then([&] {
        session.desktop().painter().setClipboard("something else");
        check(!session.app().getMainFrame().state(ID_EDIT_PASTE).enabled, "a text of another program cannot be pasted");
    });
    session.drag({ kAxis }).then([&] { session.hand().key(SDLK_C, SDL_KMOD_LCTRL); });
    // The copy goes to the first place in the window that takes it.
    const auto pasted = std::make_shared<TCell>();
    edit.compare("a pasted copy",
                 [&, pasted] {
                     session.then([&] { session.hand().key(SDLK_V, SDL_KMOD_LCTRL); });
                     session.then([&, pasted] {
                         const TMapLayerObjectID id = session.edit().getSelectedObjectID();
                         check(id != kNone, "the pasted copy is selected");
                         *pasted = surface(session.doc()).getObjectLoc(id);
                     });
                 },
                 [copyTo, pasted](TMapDoc& doc) { copyTo(doc, *pasted); });
    // The text of an object that lost its end on the way.
    session.then([&] {
        dialogs::Painter& painter = session.desktop().painter();
        const std::string text = painter.clipboard();
        painter.setClipboard(text.substr(0, text.size() - 20));
    });
    session.command(ID_EDIT_PASTE).then([&] { check(!session.doc().canUndo(), "half an object cannot be pasted"); });
    session.drag({ kAxis });
    edit.compare("an object cut", [&] { session.command(ID_EDIT_CUT); },
                 [](TMapDoc& doc) {
                     doc.backupMap();
                     doc.removeObject(false, objectAt(doc, kAxis));
                 });
}

// From the palette onto the map.
void place(Session& session, dialogs::WindowPainter& window, i32 tool, TCell cell)
{
    session.then([&session, &window, tool] {
        const TObjectPaletteWnd& palette = session.view().getToolkitWnd().getPalette();
        const dialogs::Rect corner = window.placeOf(palette);
        const dialogs::Rect frame = palette.getFrame(tool);
        session.hand().point({ static_cast<float>(corner.x + frame.x + 30), static_cast<float>(corner.y + frame.y + 30) });
        session.hand().button(true);
    });
    session.then([&session, cell] { session.point(cell.x(), cell.y()); });
    session.then([&session] { session.release(); });
}

void palette(Session& session, Edit& edit, dialogs::WindowPainter& window)
{
    const auto placeByModel = [&session](TMapDoc& doc, i32 tool, TPlayer player) {
        const TGameMap* map = doc.getPMap();
        const TObjectType& type = *session.view().getToolkitWnd().getPalette().getObjectTypes()[tool];
        std::auto_ptr<TGameObject> object = map->createObject(type, player);
        const TCell to = placeUnder(kOpen, *object);
        doc.backupMap();
        doc.placeObject(false, object, to);
    };
    session.command(ID_TOOLS_OBJECTS_MONSTERS);
    edit.compare("a monster from the palette", [&] { place(session, window, 4, kOpen); },
                 [placeByModel](TMapDoc& doc) { placeByModel(doc, 4, ePlayerNone); });

    // A hero needs an owner.
    session.command(ID_PLAYERS_NONE).command(ID_TOOLS_OBJECTS_HEROES);
    place(session, window, 2, kOpen);
    session.answer([&](dialogs::Dialog& dialog) {
        check(!session.doc().canUndo(), "no hero without an owner");
        press(dialog, IDOK);
    });
    session.command(ID_PLAYERS_PLAYER1);
    edit.compare("a hero from the palette", [&] { place(session, window, 2, kOpen); },
                 [placeByModel](TMapDoc& doc) { placeByModel(doc, 2, ePlayerFirst); });
}

// The menu under the right button has what can be done now.
void contextMenu(Session& session, Edit& edit)
{
    edit.compare("an object deleted by the context menu",
                 [&] {
                     session.then([&] {
                         session.point(kAxis.x(), kAxis.y());
                         session.hand().button(true, SDL_BUTTON_RIGHT);
                         session.hand().button(false, SDL_BUTTON_RIGHT);
                     });
                     session.then([&] {}).then([&] {
                         dialogs::Menu* menu = session.desktop().contextMenu();
                         check(menu != nullptr, "the right button opens a menu");
                         if (!menu)
                             return;
                         std::string commands;
                         for (const dialogs::MenuItem& item : menu->items())
                             commands += item.kind == dialogs::MenuItemKind::Separator ? "-" : " " + item.text.substr(0, item.text.find('\t'));
                         check(commands.find("&Delete") != std::string::npos && commands.find("Undo") == std::string::npos,
                               "the menu has what can be done now:" + commands);
                         session.hand().save("context_menu");
                         session.desktop().chooseFromContextMenu(ID_EDIT_DELETE);
                     });
                 },
                 [](TMapDoc& doc) {
                     doc.backupMap();
                     doc.removeObject(false, objectAt(doc, kAxis));
                 });
}

// map_window_properties.cpp has the objects that have some.
void withoutProperties(Session& session)
{
    session.drag({ kAxis }).then([&] { session.hand().key(SDLK_RETURN); });
    session.answer([&](dialogs::Dialog& dialog) {
        check(dialog.id() == IDD_OBJECT_PROPS, "Enter opens the properties, which this object has none of");
        press(dialog, IDOK);
    });
    session.then([&] { check(!session.doc().IsModified(), "a dialog without a change changes nothing"); });
}

}

void map_window::objects(dialogs::WindowPainter& window)
{
    const std::string path = map_test::mapPath("Arrogance.h3m");
    Session session(window, path);
    Edit edit(session, path);
    selection(session, edit);
    moving(session, edit);
    copying(session, edit);
    palette(session, edit, window);
    contextMenu(session, edit);
    withoutProperties(session);
    session.play();
}
