// 13 functions in link order.
#include "va.h"

#include <string.h>
#include <string>

#include "widget.h"

#include "bitmap16.h"
#include "message.h"
#include "window.h"
#include "winmgr.h"

// Dead in retail (debug build only; SoD 3.1 /Od 0x727850, unconfirmed in
// Complete): the headers of the off-screen reports (constructor, initialize).
#ifdef _DEBUG
#include <strstream>

#include "kbwin.h"
#endif

// Dead in retail (debug build only; SoD 3.1 /Od 0x727850, unconfirmed in
// Complete): the off-screen report. The /Od build (debug CRT) has it between
// the rectangle and the id stores; DC, a release build, leaves exactly there
// a 22-line gap (56..77) in an otherwise contiguous body, and no release
// build (SoD 3.1 English, SoD 3.2, Complete) has its strings. The stores
// follow the /Od order, which retail's scheduled body does not contradict.
VA(0x005fe340, 0x62)
DC_ADDRESS(0x196b4c, 0x88)
MAC_ADDRESS(0x20a504, 0x54)
OD_ADDRESS(0x727850, 0x23a)
DC_LOC(43, 52)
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
    if (x < 0 || y < 0 || x + width > 800 || y + height > 600) {
        std::ostrstream message;
        message << "Widget ID " << widgetId
                << " is off the edge of the screen."
                << "\nleft = " << x << "   top = " << y
                << "\nright = " << x + width - 1
                << "   bottom = " << y + height - 1 << std::ends;
        MessageBoxA(hwndApp, message.str(), "widget", MB_OK);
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

VA_COMPGEN(0x005fe3b0, 0x5C, SCALAR_DELETING_DTOR, widget)

VA(0x005fe410, 0x1D)
DC_ADDRESS(0x196bd4, 0x3a)
MAC_ADDRESS(0x20a558, 0x28)
OD_ADDRESS(0x727b70, 0x4d)
DC_LOC(106, 10)
widget::widget()
    : m_sleepCount(0)
{
    RollOver = NULL;
    RightClick = NULL;
    freeText = false;
    status = WIDGET_ACTIVE | WIDGET_DRAWN;
}

VA(0x005fe430, 0x45)
DC_ADDRESS(0x196c10, 0x5a)
MAC_ADDRESS(0x20a580, 0x98)
OD_ADDRESS(0x727bd0, 0x79)
DC_LOC(127, 13)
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

VA(0x005fe480, 0x4E)
DC_ADDRESS(0x196c6c, 0x50)
MAC_ADDRESS(0x20a618, 0x54)
OD_ADDRESS(0x727c70, 0x20d)
DC_LOC(152, 51)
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
    // Dead in retail (debug build only; SoD 3.1 /Od 0x727c70, unconfirmed
    // in Complete): the constructor's off-screen report, after the stores.
#ifdef _DEBUG
    if (x < 0 || y < 0 || x + width > 800 || y + height > 600) {
        std::ostrstream message;
        message << "Widget ID " << id
                << " is off the edge of the screen."
                << "\nleft = " << x << "   top = " << y
                << "\nright = " << x + width - 1
                << "   bottom = " << y + height - 1 << std::ends;
        MessageBoxA(hwndApp, message.str(), "widget", MB_OK);
        message.freeze(0);
    }
#endif
}

VA(0x005fe4d0, 0x17)
DC_ADDRESS(0x196cbc, 0xe)
MAC_ADDRESS(0x20a66c, 0x14)
OD_ADDRESS(0x727f00, 0x2b)
DC_LOC(214, 6)
int widget::Open(int newPriority, heroWindow* parent)
{
    priority = newPriority;
    parentWindow = parent;
    return 0;
}

// heroWindow::RemoveWidget calls it; it shares the empty no-argument body.
DC_ADDRESS(0x196ccc, 0x4)
MAC_ADDRESS(0x20a680, 0x4)
DC_LOC(235, 2)  // DC stub
void widget::Close()
{
}

VA(0x005fe4f0, 0x2C8)
DC_ADDRESS(0x196cd0, 0x2b8)
MAC_ADDRESS(0x20a684, 0x388)
OD_ADDRESS(0x727f60, 0x421)
DC_LOC(249, 222)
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
                    return 1;
                }
                status |= msg.extra & 0xffff;
                if (msg.extra == WIDGET_DISABLED)
                    return 1;
                if (status & WIDGET_DIMMED) {
                    Draw();
                    Dim();
                }
                if (status & WIDGET_UPDATE) {
                    gpWindowManager->UpdateScreen(
                        parentWindow->x + x, parentWindow->y + y, width, height);
                    status &= ~WIDGET_UPDATE;
                }
                return 1;
            }
            break;
        case WIDGET_CLEAR_STATUS:
            if (msg.codeY == id) {
                short flags = msg.extra & 0xffff;
                if (msg.extra == WIDGET_DIMMED_NODRAW) {
                    flags = WIDGET_DIMMED;
                    status &= ~flags;
                    return 1;
                }
                status &= ~flags;
                if (flags & WIDGET_DIMMED)
                    Draw();
                if (flags & WIDGET_UPDATE)
                    gpWindowManager->UpdateScreen(
                        parentWindow->x + x, parentWindow->y + y, width, height);
                return 1;
            }
            break;
        case WIDGET_SET_X:
            if (msg.codeY == id) {
                x = msg.extra;
                return 1;
            }
            break;
        case WIDGET_SET_Y:
            if (msg.codeY == id) {
                y = msg.extra;
                return 1;
            }
            break;
        case WIDGET_SET_WIDTH:
            if (msg.codeY == id) {
                width = msg.extra;
                return 1;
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
            return 2;
        }
        break;
    }
    }
    return 0;
}

VA(0x005fe7c0, 0x40)
DC_ADDRESS(0x196f88, 0x40)
MAC_ADDRESS(0x20aa0c, 0x74)
OD_ADDRESS(0x728490, 0x52)
DC_LOC(477, 9)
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

VA(0x005fe800, 0x32)
DC_ADDRESS(0x196fc8, 0x34)
MAC_ADDRESS(0x20aa80, 0x54)
OD_ADDRESS(0x728500, 0x57)
DC_LOC(494, 9)
void widget::Dim() const
{
    gpWindowManager->screenBitmap->Darken(
        parentWindow->x + x, parentWindow->y + y, width, height);
}

VA(0x005fe840, 0xE9)
DC_ADDRESS(0x196ffc, 0xaa)
MAC_ADDRESS(0x20aad4, 0x110)
OD_ADDRESS(0x728570, 0x12a)
DC_LOC(511, 42)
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

VA(0x005fe930, 0xC)
DC_ADDRESS(0x1970a8, 0x18)
MAC_ADDRESS(0x20abe4, 0x34)
OD_ADDRESS(0x7286f0, 0x28)
DC_LOC(555, 3)
void widget::process_hover()
{
    parentWindow->handle_widget_hover(this);
}

// Dreamcast calls send_message in both enable branches; the helper is
// inlined here.
VA(0x005fe940, 0x83)
DC_ADDRESS(0x1970c0, 0x44)
MAC_ADDRESS(0x20ac18, 0x40)
OD_ADDRESS(0x728730, 0x3b)
DC_LOC(560, 12)
void widget::enable(bool arg)
{
    if (arg)
        send_message(WIDGET_CLEAR_STATUS, WIDGET_DISABLED);
    else
        send_message(WIDGET_SET_STATUS, WIDGET_DISABLED);
}

// widget::`scalar deleting destructor' (dc 0x197104) is claimed in
// retail link order above, at 0x5fe3b0.

DATA(0x006aac68)
widget* widget::last_hover_widget;

// Sleep/wake hook, absent from Dreamcast: widget's vtable slot 12, shared
// with the empty one-argument body. The body stays out of the header:
// button::on_sleep keeps its qualified base call.
// The flag is one byte: the /Od SoD 3.1 button override (0x4a09a0) loads it
// `mov al, [ebp+8]` before forwarding it (retail's /O2 forwards the whole
// slot either way).
MAC_ADDRESS(0x20ac58, 0x4)
void widget::on_sleep(bool goToSleep)
{
}
