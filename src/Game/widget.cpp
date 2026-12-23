#include <string.h>
#include <string>

#include "widget.h"

#include "bitmap16.h"
#include "message.h"
#include "window.h"
#include "winmgr.h"

// Debug only. Headers used to report widgets outside the screen.
#ifdef _DEBUG
#include <strstream>

#include "kbwin.h"
#include "Platform/Notice.h"
#endif

// Debug only. Report a widget that extends beyond the 800x600 screen.
widget::widget(short widgetX, short widgetY, short widgetWidth, short widgetHeight, short widgetId, short widgetStyle)
    : m_sleepCount(0)
{
    parentWindow = NULL;
    prevWidget = NULL;
    nextWidget = NULL;
    x = widgetX;
    y = widgetY;
    width = widgetWidth;
    height = widgetHeight;
#ifdef _DEBUG
    if (x < 0 || y < 0 || x + width > SCREEN_WIDTH || y + height > SCREEN_HEIGHT) {
        std::ostrstream message;
        message << "Widget ID " << widgetId
                << " is off the edge of the screen."
                << "\nleft = " << x << "   top = " << y
                << "\nright = " << x + width - 1
                << "   bottom = " << y + height - 1 << std::ends;
        platform::showNotice(hwndApp, message.str(), "widget", platform::noticePlain);
        message.freeze(0);
    }
#endif
    id = widgetId;
    status = WIDGET_ACTIVE | WIDGET_DRAWN;
    priority = -1;
    style = widgetStyle;
    RollOver = NULL;
    RightClick = NULL;
    freeText = false;
}

widget::widget()
    : m_sleepCount(0)
{
    RollOver = NULL;
    RightClick = NULL;
    freeText = false;
    status = WIDGET_ACTIVE | WIDGET_DRAWN;
}

widget::~widget()
{
    if (last_hover_widget == this)
        last_hover_widget = NULL;
    if (freeText) {
        if (RightClick)
            delete[] RightClick;
        if (RollOver)
            delete[] RollOver;
    }
}

void widget::initialize(int _x, int _y, int _w, int _h, int _id, int _style)
{
    parentWindow = NULL;
    prevWidget = NULL;
    nextWidget = NULL;
    x = _x;
    y = _y;
    width = _w;
    height = _h;
    id = _id;
    status = WIDGET_ACTIVE | WIDGET_DRAWN;
    priority = -1;
    style = _style;
    // Debug only. Check the bounds again when initializing a widget.
#ifdef _DEBUG
    if (x < 0 || y < 0 || x + width > SCREEN_WIDTH || y + height > SCREEN_HEIGHT) {
        std::ostrstream message;
        message << "Widget ID " << id
                << " is off the edge of the screen."
                << "\nleft = " << x << "   top = " << y
                << "\nright = " << x + width - 1
                << "   bottom = " << y + height - 1 << std::ends;
        platform::showNotice(hwndApp, message.str(), "widget", platform::noticePlain);
        message.freeze(0);
    }
#endif
}

int widget::Open(int newPriority, heroWindow* parent)
{
    priority = newPriority;
    parentWindow = parent;
    return 0;
}

void widget::Close()
{
}

// Drawing is a broadcast. Other widget commands carry a target ID in
// codeY. For mouse movement over an active widget, replace the mouse Y
// coordinate with that widget's ID before forwarding the event.
int widget::Main(message& msg)
{
    if (is_asleep())
        return 0;
    switch (msg.id) {
    case MESSAGE_WIDGET:
        switch (msg.codeX) {
        case WIDGET_DRAW:
            if (status & WIDGET_DRAWN)
                Draw();
            if ((status & (WIDGET_DRAWN | WIDGET_DIMMED))
                == (WIDGET_DRAWN | WIDGET_DIMMED))
                Dim();
            break;
        case WIDGET_SET_STATUS:
            if (msg.codeY == id) {
                if (msg.extra == WIDGET_DIMMED_NODRAW) {
                    status |= WIDGET_DIMMED;
                    return MESSAGE_DISPATCH_CONSUME;
                }
                status |= msg.extra & 0xffff;
                if (msg.extra == WIDGET_DISABLED)
                    return MESSAGE_DISPATCH_CONSUME;
                if (status & WIDGET_DIMMED) {
                    Draw();
                    Dim();
                }
                if (status & WIDGET_UPDATE) {
                    gpWindowManager->UpdateScreen(
                        parentWindow->x + x, parentWindow->y + y, width, height);
                    status &= ~WIDGET_UPDATE;
                }
                return MESSAGE_DISPATCH_CONSUME;
            }
            break;
        case WIDGET_CLEAR_STATUS:
            if (msg.codeY == id) {
                short flags = msg.extra & 0xffff;
                if (msg.extra == WIDGET_DIMMED_NODRAW) {
                    flags = WIDGET_DIMMED;
                    status &= ~flags;
                    return MESSAGE_DISPATCH_CONSUME;
                }
                status &= ~flags;
                if (flags & WIDGET_DIMMED)
                    Draw();
                if (flags & WIDGET_UPDATE)
                    gpWindowManager->UpdateScreen(
                        parentWindow->x + x, parentWindow->y + y, width, height);
                return MESSAGE_DISPATCH_CONSUME;
            }
            break;
        case WIDGET_SET_X:
            if (msg.codeY == id) {
                x = msg.extra;
                return MESSAGE_DISPATCH_CONSUME;
            }
            break;
        case WIDGET_SET_Y:
            if (msg.codeY == id) {
                y = msg.extra;
                return MESSAGE_DISPATCH_CONSUME;
            }
            break;
        case WIDGET_SET_WIDTH:
            if (msg.codeY == id) {
                width = msg.extra;
                return MESSAGE_DISPATCH_CONSUME;
            }
            break;
        }
        break;
    case MESSAGE_MOUSE_MOVE: {
        if (!(status & WIDGET_ACTIVE))
            return 0;
        short mouseX = msg.codeX - parentWindow->x;
        short mouseY = msg.codeY - parentWindow->y;
        if (mouseX >= x && mouseY >= y && mouseX < x + width
            && mouseY < y + height) {
            msg.codeY = id;
            if (last_hover_widget != this) {
                last_hover_widget = this;
                process_hover();
            }
            return MESSAGE_DISPATCH_FORWARD;
        }
        break;
    }
    }
    return 0;
}

int widget::send_message(widget::ECommands command, int extra)
{
    message msg;
    msg.id = MESSAGE_WIDGET;
    msg.codeX = command;
    msg.codeY = id;
    msg.extra = extra;
    msg.window = parentWindow;
    return Main(msg);
}

void widget::Dim() const
{
    gpWindowManager->screenBitmap->Darken(
        parentWindow->x + x, parentWindow->y + y, width, height);
}

// The two help strings share one ownership flag. Either copy both or
// keep pointers to text that the caller owns.
void widget::set_help_text(const char* text, const char* rclick, bool copyText)
{
    if (RollOver) {
        if (freeText)
            delete[] RollOver;
        RollOver = NULL;
    }
    if (RightClick) {
        if (freeText)
            delete[] RightClick;
        RightClick = NULL;
    }
    if (copyText) {
        freeText = true;
        if (text) {
            RollOver = new char[strlen(text) + 1];
            strcpy(RollOver, text);
        }
        if (rclick) {
            RightClick = new char[strlen(rclick) + 1];
            strcpy(RightClick, rclick);
        }
    } else {
        freeText = false;
        RollOver = const_cast<char*>(text);
        RightClick = const_cast<char*>(rclick);
    }
}

void widget::process_hover()
{
    parentWindow->handle_widget_hover(this);
}

void widget::enable(bool arg)
{
    if (arg)
        send_message(WIDGET_CLEAR_STATUS, WIDGET_DISABLED);
    else
        send_message(WIDGET_SET_STATUS, WIDGET_DISABLED);
}

widget* widget::last_hover_widget;

// Derived controls can respond to the first sleep and final wake.
void widget::on_sleep(bool goToSleep)
{
}
