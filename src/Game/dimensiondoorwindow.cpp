#include "va.h"

#include "dimensiondoorwindow.h"

#include "advmgr.h"
#include "adventuremapwindow.h"
#include "border.h"
#include "kb.h"
#include "kbwin.h"
#include "mapcell.h"
#include "message.h"
#include "mousemgr.h"
#include "terrain.h"
#include "widget.h"
#include "winmgr.h"

VA(0x004916f0, 0x164)
DC_ADDRESS(0x0827f8, 0x140)
MAC_ADDRESS(0x0a2b94, 0x160)
DC_LOC(53, 19)
TDimensionDoorWindow::TDimensionDoorWindow()
    : CAdvPopup(0, 0, WINDOW_SCREEN_WIDTH, WINDOW_SCREEN_HEIGHT,
                BACKDROP)
{
    Widgets.reserve(NWIDGETS);

    const widget* mapWidget = gpAdvManager->advWindow->MapWidget;
    Widgets.push_back(new border(mapWidget->x, mapWidget->y,
        mapWidget->width, mapWidget->height, MAP_ID, 1));

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
        else
            MemError();
    }
}

VA_COMPGEN(0x00491860, 0x21, SCALAR_DELETING_DTOR, TDimensionDoorWindow)

VA(0x00491890, 0x6B)
DC_ADDRESS(0x082938, 0x68)
MAC_ADDRESS(0x0a2cf4, 0xac)
DC_LOC(74, 6)
TDimensionDoorWindow::~TDimensionDoorWindow()
{
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        delete *it;
    }
}

// The two handlers are one shape as well - a base forward, an animation
// catch-up, then a switch on msg->id with the same three arms. The
// skuttle-boat one has no WIDGET_DESELECT arm, keeps its exit flag in an
// int, tests the message's own mouse position, hovers on
// `cell->type == BOAT && cell->is_trigger` instead of the dimension-door
// passability mask, and arms cursor 42 instead of 41.

VA(0x00491900, 0x1B9)
DC_ADDRESS(0x0829a0, 0x1e2)
MAC_ADDRESS(0x0a2da0, 0x26c)  // vtable slot 9 + source order
DC_LOC(100, 102)
int TDimensionDoorWindow::WindowHandler(message& msg)
{
    int result = CAdvPopup::WindowHandler(msg);
    if (result)
        return result;

    if (GameTime::ElapsedSince(glTimers[GLOBAL_ADVENTURE_ANIMATION_TIMER_SLOT]) > 0) {
        gpAdvManager->CompleteDraw(false);
        gpAdvManager->UpdateScreen(0, 0);
    }

    int mouseX = msg.mouseX;
    int mouseY = msg.mouseY;

    bool exitFlag = false;
    switch (msg.id) {
    case MESSAGE_KEY_DOWN:
        if (msg.codeX == KEYCODE_ESCAPE) {
            gpWindowManager->dialogReturn = 0;
            exitFlag = true;
        }
        break;

    case MESSAGE_WIDGET:
        switch (msg.codeX) {
        case widget::WIDGET_RIGHT_SELECT:
            if (msg.codeY == MAP_ID) {
                gpWindowManager->dialogReturn = 0;
                exitFlag = true;
            }
            break;
        case widget::WIDGET_SELECT:
            switch (msg.codeY) {
            case MAP_ID:
                if (gpWindowManager->dialogReturn == 1)
                    exitFlag = true;
                break;
            }
            break;
        case widget::WIDGET_DESELECT:
            switch (msg.codeY) {
            case DIALOG_RETURN_CANCEL:
                gpWindowManager->dialogReturn = 0;
                exitFlag = true;
                break;
            }
            break;
        }
        break;

    case MESSAGE_MOUSE_MOVE:
        if (gpAdvManager->InMapArea(mouseX, mouseY)) {
            mouseX /= 32;
            mouseY /= 32;
            if (gpAdvManager->lastHoverX != mouseX
                || gpAdvManager->lastHoverY != mouseY) {
                gpAdvManager->lastHoverX = mouseX;
                gpAdvManager->lastHoverY = mouseY;
                NewmapCell* cell = gpAdvManager->GetCell(
                    gpAdvManager->get_mouse_map_point());
                if (cell->is_trigger || cell->IsBlocked) {
                    gpWindowManager->dialogReturn = 0;
                    gpMouseManager->SetPointer(ADV_ARROW_POINTER,
                        mouseManager::ADVENTURE_SET);
                } else {
                    gpWindowManager->dialogReturn = 1;
                    gpMouseManager->SetPointer(ADV_DIMENSION_DOOR_POINTER,
                        mouseManager::ADVENTURE_SET);
                }
            }
        } else {
            gpWindowManager->dialogReturn = 0;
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

// The twin of the skuttle-boat window's exit path: the two classes share
// it verbatim.

VA(0x00491ac0, 0x2C)
DC_ADDRESS(0x082b84, 0x16)
MAC_ADDRESS(0x0a300c, 0x2c)  // vtable slot 14 + source order
DC_LOC(208, 6)
int TDimensionDoorWindow::ExitDialog(message& msg)
{
    msg.id = MESSAGE_WIDGET;
    msg.codeX = msg.codeY = widget::WIDGET_END_DIALOG;
    gpWindowManager->dialogReturn = 0;
    return MESSAGE_DISPATCH_FORWARD;
}

VA(0x00491af0, 0x164)
DC_ADDRESS(0x082b9c, 0x114)
MAC_ADDRESS(0x0a3038, 0x160)
DC_LOC(235, 16)
TSkuttleBoatWindow::TSkuttleBoatWindow()
    : CAdvPopup(0, 0, WINDOW_SCREEN_WIDTH, WINDOW_SCREEN_HEIGHT,
                BACKDROP)
{
    Widgets.reserve(NWIDGETS);

    const widget* mapWidget = gpAdvManager->advWindow->MapWidget;
    Widgets.push_back(new border(mapWidget->x, mapWidget->y,
        mapWidget->width, mapWidget->height, MAP_ID, 1));

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
        else
            MemError();
    }
}

VA_COMPGEN(0x00491c60, 0x21, SCALAR_DELETING_DTOR, TSkuttleBoatWindow)

VA(0x00491c90, 0x6B)
DC_ADDRESS(0x082cb0, 0x62)
MAC_ADDRESS(0x0a3198, 0xac)
DC_LOC(254, 3)
TSkuttleBoatWindow::~TSkuttleBoatWindow()
{
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        delete *it;
    }
}

VA(0x00491d00, 0x1A9)
DC_ADDRESS(0x082d14, 0x1bc)
MAC_ADDRESS(0x0a3244, 0x248)  // vtable slot 9 + source order
DC_LOC(280, 109)
int TSkuttleBoatWindow::WindowHandler(message& msg)
{
    int result = CAdvPopup::WindowHandler(msg);
    if (result)
        return result;

    if (GameTime::ElapsedSince(glTimers[GLOBAL_ADVENTURE_ANIMATION_TIMER_SLOT]) > 0) {
        gpAdvManager->CompleteDraw(false);
        gpAdvManager->UpdateScreen(0, 0);
    }

    int mouseX = msg.mouseX;
    int mouseY = msg.mouseY;

    BOOL exitFlag = FALSE;
    switch (msg.id) {
    case MESSAGE_KEY_DOWN:
        if (msg.codeX == KEYCODE_ESCAPE) {
            gpWindowManager->dialogReturn = 0;
            exitFlag = TRUE;
        }
        break;

    case MESSAGE_WIDGET:
        switch (msg.codeX) {
        case widget::WIDGET_RIGHT_SELECT:
            if (msg.codeY == MAP_ID) {
                gpWindowManager->dialogReturn = 0;
                exitFlag = TRUE;
            }
            break;
        case widget::WIDGET_SELECT:
            if (msg.codeY == MAP_ID && gpWindowManager->dialogReturn == 1)
                exitFlag = TRUE;
            break;
        }
        break;

    case MESSAGE_MOUSE_MOVE:
        if (gpAdvManager->InMapArea(msg.mouseX, msg.mouseY)) {
            mouseX /= 32;
            mouseY /= 32;
            if (gpAdvManager->lastHoverX != mouseX
                || gpAdvManager->lastHoverY != mouseY) {
                gpAdvManager->lastHoverX = mouseX;
                gpAdvManager->lastHoverY = mouseY;
                NewmapCell* cell = gpAdvManager->GetCell(
                    gpAdvManager->get_mouse_map_point());
                if (cell->type == BOAT && cell->is_trigger) {
                    gpWindowManager->dialogReturn = 1;
                    gpMouseManager->SetPointer(ADV_SKUTTLE_BOAT_POINTER,
                        mouseManager::ADVENTURE_SET);
                } else {
                    gpWindowManager->dialogReturn = 0;
                    gpMouseManager->SetPointer(ADV_ARROW_POINTER,
                        mouseManager::ADVENTURE_SET);
                }
            }
        } else {
            gpWindowManager->dialogReturn = 0;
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

VA(0x00491eb0, 0x2c)
DC_ADDRESS(0x082ed0, 0x1c)
MAC_ADDRESS(0x0a348c, 0x2c)  // vtable slot 14 + source order
DC_LOC(395, 6)
int TSkuttleBoatWindow::ExitDialog(message& msg)
{
    msg.id = MESSAGE_WIDGET;
    msg.codeX = msg.codeY = widget::WIDGET_END_DIALOG;
    gpWindowManager->dialogReturn = 0;
    return MESSAGE_DISPATCH_FORWARD;
}
