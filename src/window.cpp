#include "va.h"

#include <stdlib.h>
#include <string.h>

#include "window.h"
#include "includes.h"

#include "bitmap16.h"
#include "kb.h"
#include "message.h"
#include "mousemgr.h"
#include "resourcemanager.h"
#include "smackmgr.h"
#include "soundmgr.h"
#include "textresource.h"
#include "textwdgt.h"
#include "widget.h"
#include "winmgr.h"

// Complete's 37-row window-text routing table.  Its initialized bytes occupy
// 0x68c710..0x68c837; the immediately following jktext.txt literal at
// 0x68c838 bounds the array independently.  SetWinText's +0/+2/+4 loads and
// 8-byte stride prove the layout, and the values below are the pinned retail
// initializer rather than an inferred enumeration. Dreamcast original:
// gWinSetup, an external global of window.obj (`?gWinSetup@@3PAUSWinSetup@@A`).
DATA(0x0068c710)
SWinSetup g_winSetup[37] = {
    { 0x06, 0x0067, NULL }, { 0x06, 0x0068, NULL },
    { 0x06, 0x0069, NULL }, { 0x06, 0x006a, NULL },
    { 0x06, 0x006b, NULL }, { 0x06, 0x006c, NULL },
    { 0x06, 0x006d, NULL }, { 0x06, 0x006e, NULL },
    { 0x06, 0x006f, NULL }, { 0x09, 0x0029, NULL },
    { 0x0c, 0x0001, NULL }, { 0x0c, 0x0002, NULL },
    { 0x0e, 0x0320, NULL }, { 0x0e, 0x0321, NULL },
    { 0x0e, 0x0322, NULL }, { 0x0e, 0x0323, NULL },
    { 0x0e, 0x0324, NULL }, { 0x0e, 0x0325, NULL },
    { 0x0e, 0x0326, NULL }, { 0x0e, 0x0327, NULL },
    { 0x0e, 0x025c, NULL }, { 0x0e, 0x025d, NULL },
    { 0x0e, 0x025e, NULL }, { 0x0e, 0x025f, NULL },
    { 0x0e, 0x0260, NULL }, { 0x0e, 0x0261, NULL },
    { 0x0e, 0x0262, NULL }, { 0x0e, 0x0263, NULL },
    { 0x0e, 0x0264, NULL }, { 0x0e, 0x026c, NULL },
    { 0x0e, 0x026d, NULL }, { 0x0e, 0x026e, NULL },
    { 0x16, 0x0001, NULL }, { 0x16, 0x0003, NULL },
    { 0x18, 0x0001, NULL }, { 0x18, 0x0002, NULL },
    { 0x19, 0x0002, NULL }
};

VA(0x005fe9f0, 0x5E)
DC_ADDRESS(0x197138, 0x98)
MAC_ADDRESS(0x20ae1c, 0xa0)
heroWindow::heroWindow(int winX, int winY, int winWidth, int winHeight, unsigned winType)
    : m_sleepCount(0)
{
    nextWindow = prevWindow = NULL;
    priority = -1;
    x = winX;
    y = winY;
    width = winWidth;
    height = winHeight;
    type = winType;
    status = 0;
    headWidget = tailWidget = NULL;
    background = NULL;
    focusId = -1;
}

VA_COMPGEN(0x005fea50, 0x21, SCALAR_DELETING_DTOR, heroWindow)

VA(0x005fea80, 0x60)
DC_ADDRESS(0x1971d0, 0x4c)
MAC_ADDRESS(0x20aebc, 0x94)
heroWindow::~heroWindow()
{
    if (background)
        delete background;
}

VA(0x005feae0, 0x17A)
DC_ADDRESS(0x19721c, 0xc4)
MAC_ADDRESS(0x20af50, 0x208)
// The native public records update as bool, forwarded as is to drawWindow.
int heroWindow::open(int newPriority, bool update)
{
    if (status & WINDOW_STATE_OPEN)
        return 3;
    if (type & WINDOW_FLAG_SAVE_BACKGROUND) {
        if (saveBackground())
            return 3;
    }
    priority = newPriority;
    if (type & WINDOW_FLAG_SHADOWED) {
        gpWindowManager->m_screenBitmap->Darken(x + width, y + 9, 7, height - 9);
        gpWindowManager->m_screenBitmap->Darken(x + width, y + 8, 8, height - 8);
        gpWindowManager->m_screenBitmap->Darken(x + 9, y + height, width - 2, 7);
        gpWindowManager->m_screenBitmap->Darken(x + 8, y + height, width, 8);
    }
    if (videoPlaying()) {
        drawWindow(false, WINDOW_ALL_WIDGETS_LOW, WINDOW_ALL_WIDGETS_HIGH);
        videoDrawCurrentFrame();
        if (update && !(type & WINDOW_FLAG_FIXED_LAYER)) {
            if (type & WINDOW_FLAG_SHADOWED)
                gpWindowManager->updateScreen(x, y, width + 8, height + 8);
            else
                gpWindowManager->updateScreen(x, y, width, height);
        }
    } else {
        drawWindow(update, WINDOW_ALL_WIDGETS_LOW, WINDOW_ALL_WIDGETS_HIGH);
    }
    status = WINDOW_STATE_OPEN;
    return 0;
}

VA(0x005fec60, 0x49)
DC_ADDRESS(0x1972e0, 0x3c)
MAC_ADDRESS(0x20b158, 0x78)
void heroWindow::close(unsigned char update)
{
    if ((type & WINDOW_FLAG_SAVE_BACKGROUND) && (status & WINDOW_STATE_OPEN))
        restoreBackground(update);
    widget* current = tailWidget;
    while (current) {
        widget* prev = current->m_prevWidget;
        removeWidget(current);
        current = prev;
    }
    status = 0;
}

// Original: heroWindow::handle_message; window.cpp:194
// Shares the return-zero body. Mac retains this body;
// CSingleSelPopup::handleMessage calls it.
DC_ADDRESS(0x19731c, 0x4)
MAC_ADDRESS(0x20b1d0, 0x8)
int heroWindow::handleMessage(message& msg)
{
    return 0;
}

// Original: heroWindow::handle_widget_hover; window.cpp:202
// Shares the empty one-argument body.
DC_ADDRESS(0x197320, 0x4)
void heroWindow::handleWidgetHover(widget* current)
{
}

VA(0x005fecb0, 0xA5)
DC_ADDRESS(0x197324, 0x8e)
MAC_ADDRESS(0x20b1dc, 0x124)
void heroWindow::addWidget(widget* newWidget, int newPriority)
{
    widget* current = tailWidget;
    if (newPriority == -1) {
        if (!current)
            newPriority = 0;
        else
            newPriority = current->m_priority + 1;
    }
    if (newWidget->open(newPriority, this))
        return;
    while (current && current->m_priority > newPriority)
        current = current->m_prevWidget;
    if (!current) {
        newWidget->m_nextWidget = headWidget;
        newWidget->m_prevWidget = NULL;
        headWidget = newWidget;
        if (!tailWidget)
            tailWidget = newWidget;
    } else if (!current->m_nextWidget) {
        newWidget->m_prevWidget = tailWidget;
        newWidget->m_nextWidget = NULL;
        tailWidget->m_nextWidget = newWidget;
        tailWidget = newWidget;
    } else {
        newWidget->m_prevWidget = current;
        newWidget->m_nextWidget = current->m_nextWidget;
        current->m_nextWidget->m_prevWidget = newWidget;
        current->m_nextWidget = newWidget;
    }
}

VA(0x005fed60, 0x7A)
DC_ADDRESS(0x1973b4, 0x76)
MAC_ADDRESS(0x20b300, 0xe8)
void heroWindow::removeWidget(widget* killWidget)
{
    if (!killWidget)
        return;
    killWidget->close();
    if (killWidget == headWidget) {
        widget* next = killWidget->m_nextWidget;
        headWidget = next;
        if (!next)
            tailWidget = NULL;
        else
            next->m_prevWidget = NULL;
    } else if (killWidget == tailWidget) {
        widget* prev = killWidget->m_prevWidget;
        tailWidget = prev;
        prev->m_nextWidget = NULL;
    } else {
        killWidget->m_prevWidget->m_nextWidget = killWidget->m_nextWidget;
        killWidget->m_nextWidget->m_prevWidget = killWidget->m_prevWidget;
    }
    widget* prev = killWidget->m_prevWidget;
    if (!prev) {
        headWidget = tailWidget = NULL;
    } else {
        widget* next = killWidget->m_nextWidget;
        prev->m_nextWidget = next;
        if (next)
            next->m_prevWidget = prev;
    }
}

// Original: heroWindow::RemoveAndDeleteWidget; window.cpp:346
// The recorded release body only unlinks matching widgets; the source-line
// gap after RemoveWidget does not establish a missing delete statement.
DC_ADDRESS(0x19742c, 0x54)
void heroWindow::removeAndDeleteWidget(int id)
{
    widget* current = headWidget;
    while (current) {
        widget* next = current->m_nextWidget;
        if (current->m_id == id)
            removeWidget(current);
        current = next;
    }
}

// E:\gamedcs\window.cpp:381
// DC's message& parameter and GetWidget(focusId) call at 391 are
// canonical; GetWidget's tailWidget/prevWidget walk is inlined. DC413's
// combat-over handling is absent from Complete: the focused widget's result
// goes directly to the ordinary widget traversal. Also inlined in the 4-int
// overload and both WidgetSet/ClearStatus.
VA(0x005fede0, 0x5E)
DC_ADDRESS(0x197480, 0xb0)
MAC_ADDRESS(0x20b3e8, 0xc4)  // linkorder bracket; widget Main-slot calls byte-proven
int heroWindow::broadcastMessage(message& msg)
{
    int result = 0;
    widget* current = tailWidget;
    if (focusId != -1) {
        widget* focused = getWidget(focusId);
        if (focused) {
            result = focused->main(msg);
            if (result)
                return result;
        }
    }
    while (current) {
        result = current->main(msg);
        if (result > 0 && result <= 2)
            return result;
        current = current->m_prevWidget;
    }
    return result;
}

VA(0x005fee40, 0x8C)
DC_ADDRESS(0x197530, 0x40)
MAC_ADDRESS(0x20b4ac, 0x58)
int heroWindow::broadcastMessage(int id, int codeX, int codeY, int extra)
{
    message msg;
    msg.id = id;
    msg.codeX = codeX;
    msg.codeY = codeY;
    msg.m_extra = extra;
    return broadcastMessage(msg);
}

VA(0x005feed0, 0x8E)
DC_ADDRESS(0x197570, 0x1a)
MAC_ADDRESS(0x20b504, 0x30)
int heroWindow::widgetSetStatus(int id, int status)
{
    return broadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_STATUS,
                            id, status);
}

VA(0x005fef60, 0x8E)
DC_ADDRESS(0x19758c, 0x1a)
MAC_ADDRESS(0x20b534, 0x30)
int heroWindow::widgetClearStatus(int id, int status)
{
    return broadcastMessage(MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS,
                            id, status);
}

VA(0x005feff0, 0x22)
DC_ADDRESS(0x1975a8, 0x30)
MAC_ADDRESS(0x20b564, 0x28)
widget* heroWindow::getWidget(int id)
{
    widget* current = tailWidget;
    while (current) {
        if (current->m_id == id)
            return current;
        current = current->m_prevWidget;
    }
    return NULL;
}

VA(0x005ff020, 0xDE)
DC_ADDRESS(0x1975d8, 0xb8)
MAC_ADDRESS(0x20b58c, 0x144)
void heroWindow::drawWindow(bool update, int lowID, int highID)
{
    message msg;
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_DRAW;
    widget* current = headWidget;
    while (current) {
        pollSound();
        if (lowID == WINDOW_ALL_WIDGETS_LOW && highID == WINDOW_ALL_WIDGETS_HIGH)
            current->main(msg);
        else if (lowID <= current->m_id && current->m_id <= highID)
            current->main(msg);
        current = current->m_nextWidget;
    }
    if (update && !(type & WINDOW_FLAG_FIXED_LAYER)) {
        videoDrawCurrentFrame();
        if (type & WINDOW_FLAG_SHADOWED)
            gpWindowManager->updateScreen(x, y, width + 8, height + 8);
        else
            gpWindowManager->updateScreen(x, y, width, height);
    }
}

VA(0x005ff100, 0xBD)
DC_ADDRESS(0x19776c, 0x70)
MAC_ADDRESS(0x20b6d0, 0xc0)
int heroWindow::saveBackground()
{
    if (type & WINDOW_FLAG_SHADOWED)
        background = new Bitmap16Bit(width + 8, height + 8);
    else
        background = new Bitmap16Bit(width, height);
    background->Grab(gpWindowManager->m_screenBitmap, x, y);
    return 0;
}

VA(0x005ff1c0, 0x7E)
DC_ADDRESS(0x1977dc, 0x98)
MAC_ADDRESS(0x20b790, 0xe0)
void heroWindow::restoreBackground(unsigned char update)
{
    if (!background)
        return;
    background->Draw(0, 0, background->GetWidth(), background->GetHeight(),
                     gpWindowManager->m_screenBitmap->GetMap(0, 0), x, y,
                     gpWindowManager->m_screenBitmap->GetWidth(),
                     gpWindowManager->m_screenBitmap->GetHeight(),
                     gpWindowManager->m_screenBitmap->GetPitch(), false);
    if (update)
        gpWindowManager->updateScreen(x, y, background->GetWidth(), background->GetHeight());
    delete background;
    background = NULL;
}

// Original: heroWindow::MoveWindow; window.cpp:707
// This relative-motion API uses the same saved-background operations as
// Complete's CenterWindow, with desktop 800x600 clipping. No standalone
// MoveWindow address is claimed.
DC_ADDRESS(0x197874, 0x106)
void heroWindow::moveWindow(int deltaX, int deltaY)
{
    int startX = x;
    int startY = y;
    int newX = x + deltaX;
    int newY = y + deltaY;
    int startW = width;
    int startH = height;
    if (newX < 0)
        newX = 0;
    if (newY < 0)
        newY = 0;
    if (width + newX > WINDOW_SCREEN_WIDTH)
        newX = WINDOW_SCREEN_WIDTH - width;
    if (height + newY > WINDOW_SCREEN_HEIGHT)
        newY = WINDOW_SCREEN_HEIGHT - height;
    background->Draw(0, 0, background->GetWidth(), background->GetHeight(),
                       gpWindowManager->m_screenBitmap, x, y, false);
    x = newX;
    y = newY;
    background->Grab(gpWindowManager->m_screenBitmap, x, y);
    drawWindow(false, WINDOW_ALL_WIDGETS_LOW, WINDOW_ALL_WIDGETS_HIGH);
    startW += abs(x - startX);
    startH += abs(y - startY);
    if (x < startX)
        startX = x;
    if (y < startY)
        startY = y;
    gpWindowManager->updateScreen(startX, startY, startW, startH);
}

// E:\gamedcs\window.cpp:778
// DC 825 calls GetWidth/GetHeight and the bitmap-pointer Draw overload;
// 836 calls the bitmap-pointer Grab overload. The null-background arm stores
// X then Y at 814/815, and the drawing arm is an else scope ending at 852.
// DC 798/799 copy the defaulted centerX/centerY into fresh registers before
// the 803..809 clamps, so the clamps and stores work on newX/newY (as
// moveWindow names its targets). Retail's lone `mov edi, eax` copy of the
// defaulted Y is that second local; restoring the pair closes the former
// whole-body EBX/EDI role swap (92.88 -> 100). Clamping the parameters in
// place, with any default/clamp/store order or brace shape, stays at 92.88.
VA(0x005ff240, 0x162)
DC_ADDRESS(0x19797c, 0x152)
MAC_ADDRESS(0x20b870, 0x1b0)  // anchor-global
void heroWindow::centerWindow(int centerX, int centerY)
{
    int startX = x;
    int startY = y;
    int startW = width;
    int startH = height;
    if (centerX == -1)
        centerX = (WINDOW_SCREEN_WIDTH - width) / 2;
    if (centerY == -1)
        centerY = (WINDOW_SCREEN_HEIGHT - height) / 2;
    int newX = centerX;
    int newY = centerY;
    if (newX < 0)
        newX = 0;
    if (newY < 0)
        newY = 0;
    if (width + newX > WINDOW_SCREEN_WIDTH)
        newX = WINDOW_SCREEN_WIDTH - width;
    if (height + newY > WINDOW_SCREEN_HEIGHT)
        newY = WINDOW_SCREEN_HEIGHT - height;
    if (!background) {
        x = newX;
        y = newY;
    } else {
        background->Draw(0, 0, background->GetWidth(), background->GetHeight(),
                           gpWindowManager->m_screenBitmap, x, y, false);
        x = newX;
        y = newY;
        background->Grab(gpWindowManager->m_screenBitmap, x, y);
        drawWindow(false, WINDOW_ALL_WIDGETS_LOW, WINDOW_ALL_WIDGETS_HIGH);
        startW += abs(x - startX);
        startH += abs(y - startY);
        if (x < startX)
            startX = x;
        if (y < startY)
            startY = y;
        gpWindowManager->updateScreen(startX, startY, startW, startH);
    }
}

VA(0x005ff3b0, 0x23)
DC_ADDRESS(0x197ad0, 0x1c)
MAC_ADDRESS(0x20ba20, 0x34)
int heroWindow::findWidget(int mx, int my) const
{
    widget* found = findWidgetPtr(mx, my);
    if (found)
        return found->m_id;
    return -1;
}

VA(0x005ff3e0, 0x7D)
DC_ADDRESS(0x197aec, 0xf0)
MAC_ADDRESS(0x20ba54, 0xd8)
widget* heroWindow::findWidgetPtr(int mx, int my) const
{
    mx -= x;
    my -= y;
    for (widget* const* it = Widgets.end(); it != Widgets.begin(); --it) {
        widget* found = it[-1];
        if (mx >= found->m_x && my >= found->m_y
            && mx < found->m_x + found->m_width
            && my < found->m_y + found->m_height
            && (found->m_status & widget::WIDGET_ACTIVE)
            && !(found->m_status & widget::WIDGET_DIMMED)
            && !(found->m_status & widget::WIDGET_DIMMED_NODRAW))
            return found;
    }
    return NULL;
}

// Original: heroWindow::EnableAllWidgets; window.cpp:893
DC_ADDRESS(0x197bdc, 0x2a)
void heroWindow::enableAllWidgets(unsigned char enable)
{
    widget* current = headWidget;
    while (current) {
        current->enable(enable);
        current = current->m_nextWidget;
    }
}

VA(0x005ff460, 0x21)
DC_ADDRESS(0x197c08, 0x1a)
MAC_ADDRESS(0x20bb48, 0x3c)
void heroWindow::doModal(bool fadeIn)
{
    gpWindowManager->doDialog(this, heroWindowHandler, fadeIn);
}

VA(0x005ff490, 0x6C)
DC_ADDRESS(0x197c24, 0x50)
MAC_ADDRESS(0x20bb84, 0x98)
void heroWindow::setFocus(int id)
{
    if (focusId != -1) {
        widget* current = getWidget(focusId);
        focusId = -1;
        if (current)
            current->onKillFocus();
    }
    focusId = id;
    if (id != -1) {
        widget* current = getWidget(id);
        if (current)
            current->onSetFocus();
    }
}

// E:\gamedcs\window.cpp:934
// doModal passes its address to the window manager. The STATIC member DC's
// fieldlist marks it as: it dispatches message::window's vtable slot 3
// (handle_message).
VA(0x005ff500, 0xC)
DC_ADDRESS(0x197c74, 0x18)
MAC_ADDRESS(0x20bc1c, 0x34)
int heroWindow::heroWindowHandler(message& msg)
{
    return msg.window->handleMessage(msg);
}

VA(0x005ff510, 0x60)
DC_ADDRESS(0x197c8c, 0x48)
MAC_ADDRESS(0x20bc50, 0x7c)
void heroWindow::deleteWidgets()
{
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            delete *it;
    }
    Widgets.clear();
}

VA(0x005ff570, 0x32)
DC_ADDRESS(0x197cd4, 0x72)
MAC_ADDRESS(0x20bccc, 0x74)
void heroWindow::addWidgetsToMessageStream()
{
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            addWidget(*it, -1);
        else
            memError();
    }
}

// Nested sleeps notify widgets only on the first sleep and final wake.
VA(0x005ff5b0, 0x33)
MAC_ADDRESS(0x20bd40, 0x74)  // anchor-callee, callers byte-proven
void heroWindow::sleepAllWidgets(unsigned char sleep)
{
    if (sleep) {
        if (m_sleepCount++ == 0)
            onSleepChange(1);
    } else {
        if (--m_sleepCount == 0)
            onSleepChange(0);
    }
}

VA(0x005ff5f0, 0x4F)
MAC_ADDRESS(0x20bdb4, 0xbc)
void heroWindow::onSleepChange(unsigned char on)
{
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it)
        (*it)->sleep(on);
}

VA(0x005ff640, 0x61)
DC_ADDRESS(0x197d48, 0x54)
MAC_ADDRESS(0x20be70, 0x40)
CHeroWindowEx::CHeroWindowEx(int winX, int winY, int winWidth, int winHeight,
                             unsigned winType)
    : heroWindow(winX, winY, winWidth, winHeight, winType)
{
    m_rolloverId = -1;
}

VA_COMPGEN(0x005ff6b0, 0x21, SCALAR_DELETING_DTOR, CHeroWindowEx)

VA(0x005ff6e0, 0xAE)
DC_ADDRESS(0x197d9c, 0xba)
MAC_ADDRESS(0x20beb0, 0x130)
unsigned char CHeroWindowEx::processHover(int mouseX, int mouseY)
{
    textWidget* rollover = getRolloverWidget();
    if (!rollover)
        return 0;
    widget* hit = findWidgetPtr(mouseX, mouseY);
    int id = -1;
    if (hit)
        id = hit->m_id;
    if (id != m_rolloverId) {
        m_rolloverId = id;
        const char* text = "";
        if (hit) {
            text = hit->getHelpText();
            if (!text)
                text = "";
            gpMouseManager->setPointer(1, mouseManager::DEFAULT_SET);
        } else {
            gpMouseManager->setPointer(0, mouseManager::DEFAULT_SET);
        }
        rollover->setText(text);
        drawWindow(false, rollover->m_id, rollover->m_id);
        gpWindowManager->updateScreen(rollover->m_x + x, rollover->m_y + y,
                                      rollover->m_width, rollover->m_height);
    }
    return 1;
}

VA(0x005ff790, 0x82)
DC_ADDRESS(0x197e58, 0x5a)
MAC_ADDRESS(0x20bfe0, 0xb4)
unsigned char CHeroWindowEx::processRightSelect(int id)
{
    widget* current = getWidget(id);
    if (!current)
        return 0;
    const char* text = current->getRclickText();
    if (!text)
        return 0;
    if (strlen(text) == 0)
        return 0;
    normalDialog(text, NORMAL_DIALOG_POPUP, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    return 1;
}

// E:\gamedcs\window.cpp:1036 - vtable slot 9. The three arms dispatch
// through slots 11/10/12 in that order, and the no-match arm returns 0
// without re-testing the exit flag.
VA(0x005ff820, 0xA5)
DC_ADDRESS(0x197eb4, 0x92)
MAC_ADDRESS(0x20c094, 0x104)  // anchor-vtable (slot 9 of 0x243ce8)
int CHeroWindowEx::windowHandler(message& msg)
{
    bool exitFlag = false;

    if ((msg.qualifier & MESSAGE_MODIFIER_RIGHT)
        && (msg.codeX == widget::WIDGET_SELECT
            || msg.codeX == widget::WIDGET_RIGHT_SELECT)) {
        if (processRightSelect(msg.codeY))
            return 1;
    } else if (msg.id == MESSAGE_MOUSE_MOVE) {
        if (processHover(msg.mouseX, msg.mouseY))
            return 1;
    } else if (msg.id == MESSAGE_WIDGET
               && msg.codeX == widget::WIDGET_DESELECT) {
        onWidgetDeselect(msg.codeY, exitFlag);
    } else {
        return 0;
    }
    if (exitFlag) {
        msg.id = MESSAGE_WIDGET;
        msg.codeY = widget::WIDGET_END_DIALOG;
        msg.codeX = widget::WIDGET_END_DIALOG;
        return 2;
    }
    return 0;
}

// E:\gamedcs\window.cpp:1122/1123. Ordinary source-owned body, not a
// header inline; it shares t_stdio_file_adapter::write's body, which owns
// the claim.
DC_ADDRESS(0x197f48, 0x4)
MAC_ADDRESS(0x20c198, 0x8)
int CHeroWindowEx::onWidgetDeselect(int id, bool& exitFlag)
{
    return 0;
}

VA(0x005ff8d0, 0x3)
DC_ADDRESS(0x197f4c, 0x4)
MAC_ADDRESS(0x20c1a0, 0x8)
textWidget* CHeroWindowEx::getRolloverWidget()
{
    return NULL;
}

VA(0x005ff8e0, 0x75)
DC_ADDRESS(0x197f50, 0x88)
MAC_ADDRESS(0x20c1a8, 0x7c)
void CHeroWindowEx::setHelpText(THelpText* helpText, int start, int stop,
                                bool copyText)
{
    for (int i = start; i < stop; i++) {
        widget* current = getWidget(i);
        if (current)
            current->setHelpText(helpText[i - start].m_text,
                                   helpText[i - start].m_rclick, copyText);
    }
}

VA(0x005ff960, 0xC3)
DC_ADDRESS(0x197fd8, 0x158)
MAC_ADDRESS(0x20c224, 0x200)
unsigned char initializeWinSetupText()
{
    TTextResource* textResource = ResourceManager::GetText(
        DATA_COMPGEN(0x0068c838, winSetupTextName, "jktext.txt"));
    if (!textResource)
        return 0;

    int textLine = 0;
    int setup = 0;
    int i;

    ++textLine;
    for (i = 0; i < 9; ++i, ++textLine, ++setup) {
        g_winSetup[setup].m_text = textResource->GetText(textLine);
    }

    ++textLine;
    for (i = 0; i < 1; ++i, ++textLine, ++setup) {
        g_winSetup[setup].m_text = textResource->GetText(textLine);
    }

    ++textLine;
    for (i = 0; i < 2; ++i, ++textLine, ++setup) {
        g_winSetup[setup].m_text = textResource->GetText(textLine);
    }

    ++textLine;
    for (i = 0; i < 20; ++i, ++textLine, ++setup) {
        g_winSetup[setup].m_text = textResource->GetText(textLine);
    }

    ++textLine;
    for (i = 0; i < 2; ++i, ++textLine, ++setup) {
        g_winSetup[setup].m_text = textResource->GetText(textLine);
    }

    ++textLine;
    for (i = 0; i < 2; ++i, ++textLine, ++setup) {
        g_winSetup[setup].m_text = textResource->GetText(textLine);
    }

    ++textLine;
    for (i = 0; i < 1; ++i, ++textLine, ++setup) {
        g_winSetup[setup].m_text = textResource->GetText(textLine);
    }

    return 1;
}

VA(0x005ffa30, 0xC1)
DC_ADDRESS(0x198130, 0x7c)
MAC_ADDRESS(0x20c424, 0xa0)
void setWinText(heroWindow* win, int winId)
{
    message msg;
    msg.id = 0;
    msg.codeX = 0;
    msg.codeY = 0;
    msg.qualifier = 0;
    msg.mouseX = 0;
    msg.mouseY = 0;
    msg.m_extra = 0;
    msg.window = NULL;
    for (unsigned i = 0; i < sizeof(g_winSetup) / sizeof(g_winSetup[0]); ++i) {
        if (g_winSetup[i].m_windowId == winId) {
            msg.id = MESSAGE_WIDGET;
            msg.codeX = widget::WIDGET_SET_TEXT;
            msg.codeY = g_winSetup[i].m_widgetId;
            msg.m_extraText = g_winSetup[i].m_text;
            win->broadcastMessage(msg);
        }
    }
}
