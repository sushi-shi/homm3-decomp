#include "dimensiondoorwindow.h"

#include "advmgr.h"
#include "border.h"
#include "kb.h"
#include "kbwin.h"
#include "mapcell.h"
#include "message.h"
#include "mousemgr.h"
#include "terrain.h"
#include "widget.h"
#include "winmgr.h"

TDimensionDoorWindow::TDimensionDoorWindow()
    : CAdvPopup(0, 0, WINDOW_SCREEN_WIDTH, WINDOW_SCREEN_HEIGHT,
                BACKDROP)
{
    Widgets.reserve(2);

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

TDimensionDoorWindow::~TDimensionDoorWindow()
{
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            delete *it;
    }
}

// The two handlers are one shape as well - a base forward, an animation
// catch-up, then a switch on msg->id with the same three arms. They differ
// in exactly three places: the skuttle-boat one has no WIDGET_DESELECT arm,
// its hover test is `cell->type == BOAT && cell->is_trigger` instead of the
// dimension-door passability mask, and it arms cursor 42 instead of 41.

int TDimensionDoorWindow::WindowHandler(message& msg)
{
    int result = CAdvPopup::WindowHandler(msg);
    if (result)
        return result;

    unsigned long lastFrame = glTimers[GLOBAL_ADVENTURE_ANIMATION_TIMER_SLOT];
    if (GameTime::ElapsedSince(lastFrame) > 0) {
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

    case MESSAGE_MOUSE_MOVE:
        if (gpAdvManager->InMapArea(mouseX, mouseY)) {
            int cellX = mouseX / 32;
            int cellY = mouseY / 32;
            if (gpAdvManager->lastHoverX != cellX
                || gpAdvManager->lastHoverY != cellY) {
                gpAdvManager->lastHoverX = cellX;
                gpAdvManager->lastHoverY = cellY;
                NewmapCell* cell = gpAdvManager->GetCell(
                    gpAdvManager->get_mouse_map_point());
                if (!cell->IsBlocked && !cell->is_trigger) {
                    gpWindowManager->dialogReturn = 1;
                    gpMouseManager->SetPointer(ADV_DIMENSION_DOOR_POINTER,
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
        }
        break;

    case MESSAGE_WIDGET:
        switch (msg.codeX) {
        case widget::WIDGET_SELECT:
            if (msg.codeY != MAP_ID)
                break;
            if (gpWindowManager->dialogReturn != 1)
                break;
            msg.id = MESSAGE_WIDGET;
            msg.codeX = msg.codeY = widget::WIDGET_END_DIALOG;
            return MESSAGE_DISPATCH_FORWARD;
        case widget::WIDGET_DESELECT:
            if (msg.codeY == DIALOG_RETURN_CANCEL) {
                gpWindowManager->dialogReturn = 0;
                exitFlag = true;
            }
            break;
        case widget::WIDGET_RIGHT_SELECT:
            if (msg.codeY == MAP_ID) {
                gpWindowManager->dialogReturn = 0;
                exitFlag = true;
            }
            break;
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

int TDimensionDoorWindow::ExitDialog(message& msg)
{
    msg.id = MESSAGE_WIDGET;
    msg.codeX = msg.codeY = widget::WIDGET_END_DIALOG;
    gpWindowManager->dialogReturn = 0;
    return MESSAGE_DISPATCH_FORWARD;
}

TSkuttleBoatWindow::TSkuttleBoatWindow()
    : CAdvPopup(0, 0, WINDOW_SCREEN_WIDTH, WINDOW_SCREEN_HEIGHT,
                BACKDROP)
{
    Widgets.reserve(2);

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

TSkuttleBoatWindow::~TSkuttleBoatWindow()
{
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            delete *it;
    }
}

int TSkuttleBoatWindow::WindowHandler(message& msg)
{
    int result = CAdvPopup::WindowHandler(msg);
    if (result)
        return result;

    unsigned long lastFrame = glTimers[GLOBAL_ADVENTURE_ANIMATION_TIMER_SLOT];
    if (GameTime::ElapsedSince(lastFrame) > 0) {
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

    case MESSAGE_MOUSE_MOVE:
        if (gpAdvManager->InMapArea(mouseX, mouseY)) {
            int cellX = mouseX / 32;
            int cellY = mouseY / 32;
            if (gpAdvManager->lastHoverX != cellX
                || gpAdvManager->lastHoverY != cellY) {
                gpAdvManager->lastHoverX = cellX;
                gpAdvManager->lastHoverY = cellY;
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
        }
        break;

    case MESSAGE_WIDGET:
        switch (msg.codeX) {
        case widget::WIDGET_SELECT:
            if (msg.codeY != MAP_ID)
                break;
            if (gpWindowManager->dialogReturn != 1)
                break;
            msg.id = MESSAGE_WIDGET;
            msg.codeX = msg.codeY = widget::WIDGET_END_DIALOG;
            return MESSAGE_DISPATCH_FORWARD;
        case widget::WIDGET_RIGHT_SELECT:
            if (msg.codeY == MAP_ID) {
                gpWindowManager->dialogReturn = 0;
                exitFlag = true;
            }
            break;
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

int TSkuttleBoatWindow::ExitDialog(message& msg)
{
    msg.id = MESSAGE_WIDGET;
    msg.codeX = msg.codeY = widget::WIDGET_END_DIALOG;
    gpWindowManager->dialogReturn = 0;
    return MESSAGE_DISPATCH_FORWARD;
}
