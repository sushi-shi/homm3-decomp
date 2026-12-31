#include "era.h"
#include "era_map_drag.h"
#include "dimensiondoorwindow.h"

#include "advmgr.h"
#include "adventuremapwindow.h"
#include "border.h"
#include "hdoptions.h"
#include "kb.h"
#include "kbwin.h"
#include "game.h"
#include "hero.h"
#include "mapcell.h"
#include "message.h"
#include "mousemgr.h"
#include "terrain.h"
#include "widget.h"
#include "winmgr.h"

// Whether the pointer was inside the spell's reach at the last message.
static bool g_pointerInSpellReach = false;

// In the HD edition Dimension Door and Scuttle Boat reach the cells the
// 800 x 600 view shows round the hero, 19 columns and 18 rows (the last
// row is the strip under the view's bottom edge), whatever a larger screen
// shows. Pointer moves and clicks outside are dropped; the pointer turns
// back into the arrow once when it leaves.
static bool OutsideSpellReach(const message& msg)
{
    if (!gHDOptions.active)
        return false;
    if (msg.id != MESSAGE_MOUSE_MOVE
        && (msg.id != MESSAGE_WIDGET || msg.codeX != widget::WIDGET_SELECT))
        return false;
    const i32 column = msg.mouseX / ADV_TILE_SIZE - gScreen.heroColumn;
    const i32 row = msg.mouseY / ADV_TILE_SIZE - gScreen.heroRow;
    if (column >= -advManager::DIMENSION_DOOR_REACH_X
        && column <= advManager::DIMENSION_DOOR_REACH_X
        && row >= -advManager::DIMENSION_DOOR_REACH_Y
        && row <= advManager::DIMENSION_DOOR_REACH_DOWN) {
        g_pointerInSpellReach = true;
        return false;
    }
    if (g_pointerInSpellReach) {
        gpMouseManager->SetPointer(ADV_ARROW_POINTER,
                                   mouseManager::ADVENTURE_SET);
        gpAdvManager->lastHoverX = 0;
        gpAdvManager->lastHoverY = 0;
        g_pointerInSpellReach = false;
    }
    return true;
}

// Keep the same view coordinates for the cursor and get_mouse_map_point()
// when the spell is cast. The map can stop between two whole tiles.
bool Era::aimMapSpell(i32 x, i32 y, bool boat)
{
    advManager& view = *gpAdvManager;
    view.lastHoverX = hoverColumn(x);
    view.lastHoverY = hoverRow(y);
    const type_point target = view.get_mouse_map_point();
    if (plugins() && !target.is_valid())
        return false;
    const NewmapCell* cell = view.GetCell(target);
    if (boat)
        return cell->type == BOAT && cell->is_trigger && (!plugins() || cell->extraInfo < gpGame->boatPool.size());
    if (plugins()) {
        const hero* caster = gpGame->GetCurrHero();
        if (!caster || !caster->get_location().is_valid())
            return false;
        const NewmapCell* own = view.GetCell(caster->get_location());
        if (cell == own || (own->GroundSet == eTerrainWater) != (cell->GroundSet == eTerrainWater))
            return false;
    }
    return !cell->is_trigger && !cell->IsBlocked;
}

static void pointSpell(i32 x, i32 y, bool boat)
{
    const bool inside = gpAdvManager->InMapArea(x, y) != 0;
    if (inside && !Era::plugins() && gpAdvManager->lastHoverX == x / ADV_TILE_SIZE &&
        gpAdvManager->lastHoverY == y / ADV_TILE_SIZE)
        return;
    const bool ready = inside && Era::aimMapSpell(x, y, boat);
    gpWindowManager->dialogReturn = ready ? MAP_SPELL_TARGET_READY : MAP_SPELL_TARGET_NONE;
    gpMouseManager->SetPointer(!ready ? ADV_ARROW_POINTER :
        boat ? ADV_SKUTTLE_BOAT_POINTER : ADV_DIMENSION_DOOR_POINTER, mouseManager::ADVENTURE_SET);
}

TDimensionDoorWindow::TDimensionDoorWindow()
    : CAdvPopup(0, 0, gScreen.width, gScreen.height,
                BACKDROP)
{
    Widgets.reserve(NWIDGETS);

    const widget* mapWidget = gpAdvManager->advWindow->MapWidget;
    Widgets.push_back(new border(mapWidget->x, mapWidget->y,
        mapWidget->width, mapWidget->height, MAP_ID, widget::BORDER));

    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
        else
            MemError();
    }
}

TDimensionDoorWindow::~TDimensionDoorWindow()
{
    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it) {
        delete *it;
    }
}

i32 TDimensionDoorWindow::WindowHandler(message& msg)
{
    if (OutsideSpellReach(msg))
        return MESSAGE_DISPATCH_CONSUME;
    i32 result = CAdvPopup::WindowHandler(msg);
    if (result)
        return result;

    if (GameTime::ElapsedSince(glTimers[GLOBAL_ANIMATION_TIMER_SLOT]) > 0) {
        gpAdvManager->CompleteDraw(false);
        gpAdvManager->UpdateScreen();
    }

    i32 mouseX = msg.mouseX;
    i32 mouseY = msg.mouseY;

    bool exitFlag = false;
    switch (msg.id) {
    case MESSAGE_KEY_DOWN:
        if (msg.codeX == KEYCODE_ESCAPE) {
            gpWindowManager->dialogReturn = MAP_SPELL_TARGET_NONE;
            exitFlag = true;
        }
        break;

    case MESSAGE_WIDGET:
        switch (msg.codeX) {
        case widget::WIDGET_RIGHT_SELECT:
            if (msg.codeY == MAP_ID) {
                gpWindowManager->dialogReturn = MAP_SPELL_TARGET_NONE;
                exitFlag = true;
            }
            break;
        case widget::WIDGET_SELECT:
            switch (msg.codeY) {
            case MAP_ID:
                if (Era::plugins())
                    pointSpell(mouseX, mouseY, false);
                if (gpWindowManager->dialogReturn == MAP_SPELL_TARGET_READY)
                    exitFlag = true;
                break;
            }
            break;
        case widget::WIDGET_DESELECT:
            switch (msg.codeY) {
            case DIALOG_RETURN_CANCEL:
                gpWindowManager->dialogReturn = MAP_SPELL_TARGET_NONE;
                exitFlag = true;
                break;
            }
            break;
        }
        break;

    case MESSAGE_MOUSE_MOVE:
        // Retail bug: leaving the map does not forget the last tile. If the
        // mouse comes back over the same tile, the pointer stays an arrow and
        // a click does nothing.
        pointSpell(mouseX, mouseY, false);
        break;
    }
    if (exitFlag) {
        msg.id = MESSAGE_WIDGET;
        msg.codeX = msg.codeY = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    }
    return MESSAGE_DISPATCH_CONSUME;
}

i32 TDimensionDoorWindow::ExitDialog(message& msg)
{
    msg.id = MESSAGE_WIDGET;
    msg.codeX = msg.codeY = widget::WIDGET_END_DIALOG;
    gpWindowManager->dialogReturn = MAP_SPELL_TARGET_NONE;
    return MESSAGE_DISPATCH_FORWARD;
}

TSkuttleBoatWindow::TSkuttleBoatWindow()
    : CAdvPopup(0, 0, gScreen.width, gScreen.height,
                BACKDROP)
{
    Widgets.reserve(NWIDGETS);

    const widget* mapWidget = gpAdvManager->advWindow->MapWidget;
    Widgets.push_back(new border(mapWidget->x, mapWidget->y,
        mapWidget->width, mapWidget->height, MAP_ID, widget::BORDER));

    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
        else
            MemError();
    }
}

TSkuttleBoatWindow::~TSkuttleBoatWindow()
{
    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it) {
        delete *it;
    }
}

i32 TSkuttleBoatWindow::WindowHandler(message& msg)
{
    if (OutsideSpellReach(msg))
        return MESSAGE_DISPATCH_CONSUME;
    i32 result = CAdvPopup::WindowHandler(msg);
    if (result)
        return result;

    if (GameTime::ElapsedSince(glTimers[GLOBAL_ANIMATION_TIMER_SLOT]) > 0) {
        gpAdvManager->CompleteDraw(false);
        gpAdvManager->UpdateScreen();
    }

    i32 mouseX = msg.mouseX;
    i32 mouseY = msg.mouseY;

    bool exitFlag = false;
    switch (msg.id) {
    case MESSAGE_KEY_DOWN:
        if (msg.codeX == KEYCODE_ESCAPE) {
            gpWindowManager->dialogReturn = MAP_SPELL_TARGET_NONE;
            exitFlag = true;
        }
        break;

    case MESSAGE_WIDGET:
        switch (msg.codeX) {
        case widget::WIDGET_RIGHT_SELECT:
            if (msg.codeY == MAP_ID) {
                gpWindowManager->dialogReturn = MAP_SPELL_TARGET_NONE;
                exitFlag = true;
            }
            break;
        case widget::WIDGET_SELECT:
            if (msg.codeY == MAP_ID && Era::plugins())
                pointSpell(mouseX, mouseY, true);
            if (msg.codeY == MAP_ID
                && gpWindowManager->dialogReturn == MAP_SPELL_TARGET_READY)
                exitFlag = true;
            break;
        }
        break;

    case MESSAGE_MOUSE_MOVE:
        // Retail bug: as in Dimension Door, coming back over the same tile
        // leaves the arrow and a click does nothing.
        pointSpell(mouseX, mouseY, true);
        break;
    }
    if (exitFlag) {
        msg.id = MESSAGE_WIDGET;
        msg.codeX = msg.codeY = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    }
    return MESSAGE_DISPATCH_CONSUME;
}

i32 TSkuttleBoatWindow::ExitDialog(message& msg)
{
    msg.id = MESSAGE_WIDGET;
    msg.codeX = msg.codeY = widget::WIDGET_END_DIALOG;
    gpWindowManager->dialogReturn = MAP_SPELL_TARGET_NONE;
    return MESSAGE_DISPATCH_FORWARD;
}
