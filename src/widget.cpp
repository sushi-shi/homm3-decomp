// 13 functions in link order.
#include "va.h"

#include <string.h>
#include <string>

#include "widget.h"

#include "bitmap16.h"
#include "message.h"
#include "terrain.h"
#include "window.h"
#include "winmgr.h"

VA(0x005fe340, 0x62)
DC_ADDRESS(0x196b4c, 0x88)
MAC_ADDRESS(0x20a504, 0x54)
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
    freeText = 0;
}

VA_COMPGEN(0x005fe3b0, 0x5C, SCALAR_DELETING_DTOR, widget)

VA(0x005fe410, 0x1D)
DC_ADDRESS(0x196bd4, 0x3a)
MAC_ADDRESS(0x20a558, 0x28)
widget::widget()
    : m_sleepCount(0)
{
    RollOver = NULL;
    RightClick = NULL;
    freeText = 0;
    status = WIDGET_ACTIVE | WIDGET_DRAWN;
}

VA(0x005fe430, 0x45)
DC_ADDRESS(0x196c10, 0x5a)
MAC_ADDRESS(0x20a580, 0x98)
widget::~widget()
{
    if (s_lastHoverWidget == this)
        clearHoverWidget();
    if (freeText) {
        if (RightClick)
            delete[] RightClick;
        if (RollOver)
            delete[] RollOver;
    }
}

VA(0x005fe480, 0x4E)
DC_ADDRESS(0x196c6c, 0x50)
MAC_ADDRESS(0x20a618, 0x54)
void widget::initialize(int _x, int _y, int w, int h, int _id, int _style)
{
    parentWindow = NULL;
    prevWidget = NULL;
    nextWidget = NULL;
    x = _x;
    y = _y;
    width = w;
    height = h;
    id = _id;
    status = WIDGET_ACTIVE | WIDGET_DRAWN;
    priority = -1;
    style = _style;
}

VA(0x005fe4d0, 0x17)
DC_ADDRESS(0x196cbc, 0xe)
MAC_ADDRESS(0x20a66c, 0x14)
int widget::open(int newPriority, heroWindow* parent)
{
    priority = newPriority;
    parentWindow = parent;
    return 0;
}

// Original: widget::Close; widget.cpp:235
// heroWindow::RemoveWidget calls it; it shares the empty no-argument body.
DC_ADDRESS(0x196ccc, 0x4)
MAC_ADDRESS(0x20a680, 0x4)
void widget::close()
{
}

VA(0x005fe4f0, 0x2C8)
DC_ADDRESS(0x196cd0, 0x2b8)
MAC_ADDRESS(0x20a684, 0x388)
int widget::main(message& msg)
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
        if (s_lastHoverWidget != this) {
            s_lastHoverWidget = this;
            processHover();
        }
        return 2;
    }
    case MESSAGE_WIDGET:
        switch (msg.codeX) {
        case WIDGET_DRAW:
            if (status & WIDGET_DRAWN)
                draw();
            if ((status & (WIDGET_DRAWN | WIDGET_DIMMED))
                == (WIDGET_DRAWN | WIDGET_DIMMED))
                dim();
            break;
        case WIDGET_SET_STATUS:
            if (msg.codeY != id)
                break;
            if (msg.m_extra == WIDGET_DIMMED_NODRAW) {
                status |= WIDGET_DIMMED;
                return 1;
            }
            status |= msg.m_extra;
            if (msg.m_extra == WIDGET_DISABLED)
                return 1;
            if (status & WIDGET_DIMMED) {
                draw();
                dim();
            }
            if (status & WIDGET_UPDATE) {
                gpWindowManager->updateScreen(
                    x + parentWindow->x, y + parentWindow->y, width, height);
                status &= ~WIDGET_UPDATE;
            }
            return 1;
        case WIDGET_CLEAR_STATUS: {
            if (msg.codeY != id)
                break;
            short flags = msg.m_extra;
            if (msg.m_extra == WIDGET_DIMMED_NODRAW) {
                status &= ~WIDGET_DIMMED;
                return 1;
            }
            status &= ~flags;
            if (flags & WIDGET_DIMMED)
                draw();
            if (flags & WIDGET_UPDATE)
                gpWindowManager->updateScreen(
                    x + parentWindow->x, y + parentWindow->y, width, height);
            return 1;
        }
        case WIDGET_SET_X:
            if (msg.codeY != id)
                break;
            x = msg.m_extra;
            return 1;
        case WIDGET_SET_Y:
            if (msg.codeY != id)
                break;
            y = msg.m_extra;
            return 1;
        case WIDGET_SET_WIDTH:
            if (msg.codeY != id)
                break;
            width = msg.m_extra;
            return 1;
        }
        break;
    }
    return 0;
}

VA(0x005fe7c0, 0x40)
DC_ADDRESS(0x196f88, 0x40)
MAC_ADDRESS(0x20aa0c, 0x74)
int widget::sendMessage(widget::ECommands command, int extra)
{
    message msg;
    msg.id = MESSAGE_WIDGET;
    msg.codeX = command;
    msg.codeY = id;
    msg.m_extra = extra;
    msg.window = parentWindow;
    return main(msg);
}

VA(0x005fe800, 0x32)
DC_ADDRESS(0x196fc8, 0x34)
MAC_ADDRESS(0x20aa80, 0x54)
void widget::dim() const
{
    gpWindowManager->m_screenBitmap->Darken(
        x + parentWindow->x, y + parentWindow->y, width, height);
}

VA(0x005fe840, 0xE9)
DC_ADDRESS(0x196ffc, 0xaa)
MAC_ADDRESS(0x20aad4, 0x110)
void widget::setHelpText(const char* text, const char* rclick, bool copyText)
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
        freeText = 1;
        if (text) {
            RollOver = new char[strlen(text) + 1];
            strcpy(RollOver, text);
        }
        if (rclick) {
            RightClick = new char[strlen(rclick) + 1];
            strcpy(RightClick, rclick);
        }
    } else {
        freeText = 0;
        RollOver = const_cast<char*>(text);
        RightClick = const_cast<char*>(rclick);
    }
}

VA(0x005fe930, 0xC)
DC_ADDRESS(0x1970a8, 0x18)
MAC_ADDRESS(0x20abe4, 0x34)
void widget::processHover()
{
    parentWindow->handleWidgetHover(this);
}

// Dreamcast calls sendMessage in both enable branches; the helper is
// inlined here.
VA(0x005fe940, 0x83)
DC_ADDRESS(0x1970c0, 0x44)
MAC_ADDRESS(0x20ac18, 0x40)
void widget::enable(unsigned char on)
{
    if (on)
        sendMessage(WIDGET_CLEAR_STATUS, WIDGET_DISABLED);
    else
        sendMessage(WIDGET_SET_STATUS, WIDGET_DISABLED);
}

// widget::`scalar deleting destructor' (dc 0x197104) is claimed in
// retail link order above, at 0x5fe3b0.

DATA(0x006aac68)
widget* widget::s_lastHoverWidget;

// Complete-only sleep/wake hook: widget's vtable slot 12, shared with the
// empty one-argument body. The body stays out of the header:
// button::onSleepChange keeps its qualified base call.
MAC_ADDRESS(0x20ac58, 0x4)
void widget::onSleepChange(int on)
{
}
