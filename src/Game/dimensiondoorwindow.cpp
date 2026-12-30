#include "dimensiondoorwindow.h"

#include "advmgr.h"
#include "adventuremapwindow.h"
#include "border.h"
#include "hdoptions.h"
#include "kb.h"
#include "kbwin.h"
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
        && row <= advManager::DIMENSION_DOOR_REACH_Y + 1) {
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
        if (gpAdvManager->InMapArea(mouseX, mouseY)) {
            mouseX /= ADV_TILE_SIZE;
            mouseY /= ADV_TILE_SIZE;
            if (gpAdvManager->lastHoverX != mouseX
                || gpAdvManager->lastHoverY != mouseY) {
                gpAdvManager->lastHoverX = mouseX;
                gpAdvManager->lastHoverY = mouseY;
                NewmapCell* cell = gpAdvManager->GetCell(
                    gpAdvManager->get_mouse_map_point());
                if (cell->is_trigger || cell->IsBlocked) {
                    gpWindowManager->dialogReturn = MAP_SPELL_TARGET_NONE;
                    gpMouseManager->SetPointer(ADV_ARROW_POINTER,
                        mouseManager::ADVENTURE_SET);
                } else {
                    gpWindowManager->dialogReturn = MAP_SPELL_TARGET_READY;
                    gpMouseManager->SetPointer(ADV_DIMENSION_DOOR_POINTER,
                        mouseManager::ADVENTURE_SET);
                }
            }
        } else {
            gpWindowManager->dialogReturn = MAP_SPELL_TARGET_NONE;
            gpMouseManager->SetPointer(ADV_ARROW_POINTER,
                mouseManager::ADVENTURE_SET);
            return MESSAGE_DISPATCH_CONSUME;
        }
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

    BOOL exitFlag = FALSE;
    switch (msg.id) {
    case MESSAGE_KEY_DOWN:
        if (msg.codeX == KEYCODE_ESCAPE) {
            gpWindowManager->dialogReturn = MAP_SPELL_TARGET_NONE;
            exitFlag = TRUE;
        }
        break;

    case MESSAGE_WIDGET:
        switch (msg.codeX) {
        case widget::WIDGET_RIGHT_SELECT:
            if (msg.codeY == MAP_ID) {
                gpWindowManager->dialogReturn = MAP_SPELL_TARGET_NONE;
                exitFlag = TRUE;
            }
            break;
        case widget::WIDGET_SELECT:
            if (msg.codeY == MAP_ID
                && gpWindowManager->dialogReturn == MAP_SPELL_TARGET_READY)
                exitFlag = TRUE;
            break;
        }
        break;

    case MESSAGE_MOUSE_MOVE:
        // Retail bug: as in Dimension Door, coming back over the same tile
        // leaves the arrow and a click does nothing.
        if (gpAdvManager->InMapArea(msg.mouseX, msg.mouseY)) {
            mouseX /= ADV_TILE_SIZE;
            mouseY /= ADV_TILE_SIZE;
            if (gpAdvManager->lastHoverX != mouseX
                || gpAdvManager->lastHoverY != mouseY) {
                gpAdvManager->lastHoverX = mouseX;
                gpAdvManager->lastHoverY = mouseY;
                NewmapCell* cell = gpAdvManager->GetCell(
                    gpAdvManager->get_mouse_map_point());
                if (cell->type == BOAT && cell->is_trigger) {
                    gpWindowManager->dialogReturn = MAP_SPELL_TARGET_READY;
                    gpMouseManager->SetPointer(ADV_SKUTTLE_BOAT_POINTER,
                        mouseManager::ADVENTURE_SET);
                } else {
                    gpWindowManager->dialogReturn = MAP_SPELL_TARGET_NONE;
                    gpMouseManager->SetPointer(ADV_ARROW_POINTER,
                        mouseManager::ADVENTURE_SET);
                }
            }
        } else {
            gpWindowManager->dialogReturn = MAP_SPELL_TARGET_NONE;
            gpMouseManager->SetPointer(ADV_ARROW_POINTER,
                mouseManager::ADVENTURE_SET);
            return MESSAGE_DISPATCH_CONSUME;
        }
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
