#include <string.h>
#include <string>

#include "widget.h"

#include "bitmap16.h"
#include "message.h"
#include "window.h"
#include "winmgr.h"

widget::widget(short widgetX, short widgetY, short widgetWidth, short widgetHeight, short widgetId, short widgetStyle)
    : m_sleepCount(0)
{
    x = widgetX;
    y = widgetY;
    width = widgetWidth;
    height = widgetHeight;
    id = widgetId;
    parentWindow = NULL;
    prevWidget = NULL;
    nextWidget = NULL;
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
        clear_hover_widget();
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
}

int widget::Open(int newPriority, heroWindow* parent)
{
    priority = newPriority;
    parentWindow = parent;
    return 0;
}

// heroWindow::RemoveWidget calls it; it shares the empty no-argument body.
void widget::Close()
{
}

int widget::Main(message& msg)
{
    if (m_sleepCount > 0)
        return 0;
    switch (msg.id) {
    case MESSAGE_MOUSE_MOVE: {
        if (!(status & WIDGET_ACTIVE))
            break;
        short mouseX = msg.codeX - parentWindow->x;
        short mouseY = msg.codeY - parentWindow->y;
        if (mouseX < x || mouseY < y || mouseX >= x + width
            || mouseY >= y + height)
            break;
        msg.codeY = id;
        if (last_hover_widget != this) {
            last_hover_widget = this;
            process_hover();
        }
        return 2;
    }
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
            if (msg.codeY != id)
                break;
            if (msg.extra == WIDGET_DIMMED_NODRAW) {
                status |= WIDGET_DIMMED;
                return 1;
            }
            status |= msg.extra;
            if (msg.extra == WIDGET_DISABLED)
                return 1;
            if (status & WIDGET_DIMMED) {
                Draw();
                Dim();
            }
            if (status & WIDGET_UPDATE) {
                gpWindowManager->UpdateScreen(
                    x + parentWindow->x, y + parentWindow->y, width, height);
                status &= ~WIDGET_UPDATE;
            }
            return 1;
        case WIDGET_CLEAR_STATUS: {
            if (msg.codeY != id)
                break;
            short flags = msg.extra;
            if (msg.extra == WIDGET_DIMMED_NODRAW) {
                status &= ~WIDGET_DIMMED;
                return 1;
            }
            status &= ~flags;
            if (flags & WIDGET_DIMMED)
                Draw();
            if (flags & WIDGET_UPDATE)
                gpWindowManager->UpdateScreen(
                    x + parentWindow->x, y + parentWindow->y, width, height);
            return 1;
        }
        case WIDGET_SET_X:
            if (msg.codeY != id)
                break;
            x = msg.extra;
            return 1;
        case WIDGET_SET_Y:
            if (msg.codeY != id)
                break;
            y = msg.extra;
            return 1;
        case WIDGET_SET_WIDTH:
            if (msg.codeY != id)
                break;
            width = msg.extra;
            return 1;
        }
        break;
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
        x + parentWindow->x, y + parentWindow->y, width, height);
}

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

// The body stays out of the header: button::onSleepChange keeps its
// qualified base call.
void widget::onSleepChange(int on)
{
}
