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
// gWinSetup, an external global of window.obj.
DATA(0x0068c710)
SWinSetup gWinSetup[37] = {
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
OD_ADDRESS(0x728ac0, 0xb7)
DC_LOC(48, 21)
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
    status = NO_STATUS;
    headWidget = tailWidget = NULL;
    background = NULL;
    focusId = -1;
}

VA_COMPGEN(0x005fea50, 0x21, SCALAR_DELETING_DTOR, heroWindow)

VA(0x005fea80, 0x60)
DC_ADDRESS(0x1971d0, 0x4c)
MAC_ADDRESS(0x20aebc, 0x94)
OD_ADDRESS(0x728c00, 0x8a)
DC_LOC(80, 4)
heroWindow::~heroWindow()
{
    if (background)
        delete background;
}

// update is forwarded as is to DrawWindow.
VA(0x005feae0, 0x17A)
DC_ADDRESS(0x19721c, 0xc4)
MAC_ADDRESS(0x20af50, 0x208)
OD_ADDRESS(0x728cb0, 0x1f9)
DC_LOC(94, 58)
int heroWindow::Open(int newPriority, bool update)
{
    if (status & VISIBLE)
        return 3;
    if (type & SAVEBACK) {
        if (SaveBackground())
            return 3;
    }
    priority = newPriority;
    if (type & DROP_SHADOW) {
        gpWindowManager->screenBitmap->Darken(x + width, y + 9, 7, height - 9);
        gpWindowManager->screenBitmap->Darken(x + width, y + 8, 8, height - 8);
        gpWindowManager->screenBitmap->Darken(x + 9, y + height, width - 2, 7);
        gpWindowManager->screenBitmap->Darken(x + 8, y + height, width, 8);
    }
    if (VideoPlaying()) {
        DrawWindow(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
        VideoDrawCurrentFrame();
        if (update && !(type & BACKDROP)) {
            if (type & DROP_SHADOW)
                gpWindowManager->UpdateScreen(x, y, width + 8, height + 8);
            else
                gpWindowManager->UpdateScreen(x, y, width, height);
        }
    } else {
        DrawWindow(update, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
    }
    status = VISIBLE;
    return 0;
}

VA(0x005fec60, 0x49)
DC_ADDRESS(0x1972e0, 0x3c)
MAC_ADDRESS(0x20b158, 0x78)
OD_ADDRESS(0x728f30, 0x71)
DC_LOC(165, 24)
void heroWindow::Close(bool update)
{
    if ((type & SAVEBACK) && (status & VISIBLE))
        RestoreBackground(update);
    widget* current = tailWidget;
    while (current) {
        widget* prev = current->prevWidget;
        RemoveWidget(current);
        current = prev;
    }
    status = NO_STATUS;
}

// Shares the return-zero body. Mac retains this body;
// CSingleSelPopup::handle_message calls it.
DC_ADDRESS(0x19731c, 0x4)
MAC_ADDRESS(0x20b1d0, 0x8)
DC_LOC(194, 2)  // DC stub
int heroWindow::handle_message(message& msg)
{
    return 0;
}

// Shares the empty one-argument body.
DC_ADDRESS(0x197320, 0x4)
DC_LOC(202, 2)  // DC stub
void heroWindow::handle_widget_hover(widget* current)
{
}

VA(0x005fecb0, 0xA5)
DC_ADDRESS(0x197324, 0x8e)
MAC_ADDRESS(0x20b1dc, 0x124)
OD_ADDRESS(0x729000, 0x112)
DC_LOC(214, 59)
void heroWindow::AddWidget(widget* newWidget, int newPriority)
{
    widget* current = tailWidget;
    if (newPriority == -1) {
        if (!current)
            newPriority = 0;
        else
            newPriority = current->priority + 1;
    }
    if (newWidget->Open(newPriority, this))
        return;
    while (current && current->priority > newPriority)
        current = current->prevWidget;
    if (!current) {
        newWidget->nextWidget = headWidget;
        newWidget->prevWidget = NULL;
        headWidget = newWidget;
        if (!tailWidget)
            tailWidget = newWidget;
    } else if (!current->nextWidget) {
        newWidget->prevWidget = tailWidget;
        newWidget->nextWidget = NULL;
        tailWidget->nextWidget = newWidget;
        tailWidget = newWidget;
    } else {
        newWidget->prevWidget = current;
        newWidget->nextWidget = current->nextWidget;
        current->nextWidget->prevWidget = newWidget;
        current->nextWidget = newWidget;
    }
}

VA(0x005fed60, 0x7A)
DC_ADDRESS(0x1973b4, 0x76)
MAC_ADDRESS(0x20b300, 0xe8)
OD_ADDRESS(0x729160, 0xed)
DC_LOC(284, 50)
void heroWindow::RemoveWidget(widget* killWidget)
{
    if (!killWidget)
        return;
    killWidget->Close();
    if (killWidget == headWidget) {
        headWidget = killWidget->nextWidget;
        if (!headWidget)
            tailWidget = NULL;
        else
            headWidget->prevWidget = NULL;
    } else if (killWidget == tailWidget) {
        tailWidget = killWidget->prevWidget;
        tailWidget->nextWidget = NULL;
    } else {
        killWidget->prevWidget->nextWidget = killWidget->nextWidget;
        killWidget->nextWidget->prevWidget = killWidget->prevWidget;
    }
    widget* prev = killWidget->prevWidget;
    if (!prev) {
        tailWidget = NULL;
        headWidget = NULL;
    } else {
        prev->nextWidget = killWidget->nextWidget;
        if (prev->nextWidget)
            prev->nextWidget->prevWidget = prev;
    }
}

// The recorded release body only unlinks matching widgets; the source-line
// gap after RemoveWidget does not establish a missing delete statement.
DC_ADDRESS(0x19742c, 0x54)
DC_LOC(346, 23)
void heroWindow::RemoveAndDeleteWidget(int inID)
{
    widget* current = tailWidget;
    while (current) {
        widget* next = current->prevWidget;
        if (current->id == inID)
            RemoveWidget(current);
        current = next;
    }
}

// DC's message& parameter and GetWidget(focusId) call at 391 are
// canonical; GetWidget's tailWidget/prevWidget walk is inlined. DC413's
// combat-over handling is absent from Complete: the focused widget's result
// goes directly to the ordinary widget traversal. Also inlined in the 4-int
// overload and both WidgetSet/ClearStatus.
VA(0x005fede0, 0x5E)
DC_ADDRESS(0x197480, 0xb0)
MAC_ADDRESS(0x20b3e8, 0xc4)  // linkorder bracket; widget Main-slot calls byte-proven
OD_ADDRESS(0x7292f0, 0xa2)
DC_LOC(381, 58)
int heroWindow::BroadcastMessage(message& msg)
{
    int result = 0;
    widget* current = tailWidget;
    if (focusId != -1) {
        widget* focused = GetWidget(focusId);
        if (focused) {
            result = focused->Main(msg);
            if (result)
                return result;
        }
    }
    while (current) {
        result = current->Main(msg);
        switch (result) {
        case 1:
        case 2:
            return result;
        }
        current = current->prevWidget;
    }
    return result;
}

VA(0x005fee40, 0x8C)
DC_ADDRESS(0x197530, 0x40)
MAC_ADDRESS(0x20b4ac, 0x58)
OD_ADDRESS(0x7293c0, 0x41)
DC_LOC(448, 7)
int heroWindow::BroadcastMessage(int id, int codeX, int codeY, int extra)
{
    message msg;
    msg.id = id;
    msg.codeX = codeX;
    msg.codeY = codeY;
    msg.extra = extra;
    return BroadcastMessage(msg);
}

VA(0x005feed0, 0x8E)
DC_ADDRESS(0x197570, 0x1a)
MAC_ADDRESS(0x20b504, 0x30)
OD_ADDRESS(0x729420, 0x2c)
DC_LOC(466, 2)
int heroWindow::WidgetSetStatus(int id, int status)
{
    return BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_STATUS,
                            id, status);
}

VA(0x005fef60, 0x8E)
DC_ADDRESS(0x19758c, 0x1a)
MAC_ADDRESS(0x20b534, 0x30)
OD_ADDRESS(0x729460, 0x2c)
DC_LOC(477, 2)
int heroWindow::WidgetClearStatus(int id, int status)
{
    return BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS,
                            id, status);
}

VA(0x005feff0, 0x22)
DC_ADDRESS(0x1975a8, 0x30)
MAC_ADDRESS(0x20b564, 0x28)
OD_ADDRESS(0x7294a0, 0x42)
DC_LOC(489, 14)
widget* heroWindow::GetWidget(int id)
{
    widget* current = tailWidget;
    while (current) {
        if (current->id == id)
            return current;
        current = current->prevWidget;
    }
    return NULL;
}

// Chinese SoD 3.1 (0x729500) runs the redraw between
// gpMouseManager->Disable() (after the message) and Enable() (after the
// screen update); English SoD 3.0, 3.1, 3.2 and Complete do not.
VA(0x005ff020, 0xDE)
DC_ADDRESS(0x1975d8, 0xb8)
MAC_ADDRESS(0x20b58c, 0x144)
DC_LOC(516, 51)
void heroWindow::DrawWindow(bool update, int iLowID, int iHighID)
{
    message drawMessage;
    gpMouseManager->Disable();
    widget* current = headWidget;
    drawMessage.id = MESSAGE_WIDGET;
    drawMessage.codeX = widget::WIDGET_DRAW;
    while (current) {
        PollSound();
        if (iLowID == heroWindow::MIN_WIDGET_ID && iHighID == heroWindow::MAX_WIDGET_ID)
            current->Main(drawMessage);
        else if (iLowID <= current->id && current->id <= iHighID)
            current->Main(drawMessage);
        current = current->nextWidget;
    }
    if (update && !(type & BACKDROP)) {
        VideoDrawCurrentFrame();
        if (type & DROP_SHADOW)
            gpWindowManager->UpdateScreen(x, y, width + 8, height + 8);
        else
            gpWindowManager->UpdateScreen(x, y, width, height);
    }
    gpMouseManager->Enable();
}

VA(0x005ff100, 0xBD)
DC_ADDRESS(0x19776c, 0x70)
MAC_ADDRESS(0x20b6d0, 0xc0)
OD_ADDRESS(0x729680, 0x110)
DC_LOC(635, 16)
int heroWindow::SaveBackground()
{
    if (type & DROP_SHADOW)
        background = new Bitmap16Bit(width + 8, height + 8);
    else
        background = new Bitmap16Bit(width, height);
    background->Grab(gpWindowManager->screenBitmap, x, y);
    return 0;
}

// Both guards are unbraced. Dreamcast records two scopes for each
// (window.cpp:682/683 at dc 0x1977ee/0x1977f0, and 687/688 at dc
// 0x197810/0x197814): the selection statement and its substatement. A braced
// substatement would add a third, coincident scope
// (docs/matching/dc-line-tables.md, "Scope model").
// Without the check below this body costs 174 IL tuples, one under C1's limit
// for saving an ordinary body (cost below 175), so heroWindow::Close
// (0x5fec60) expands it where retail calls it (Close 0%). One-tuple-dearer
// spellings that leave these bytes alone and close Close, measured:
// `background == NULL` 176, `update != 0` 177, a positive
// `if (background) { ... }` body 175 (which Dreamcast's own return row at
// line 683 contradicts), one braced guard 176, both 178; the release check
// below 184 (adopted).
// Evidence for the check: Dreamcast leaves lines 689..691 unrecorded exactly
// between the update arm and the delete, and retail's retained call from
// Close needs this body at cost 175 or more. Not evidence: the same gap is
// equally explained by a console `#if` variant of the update arm (Dreamcast's
// arm has constant extents), and the check repeats the entry guard.
// FLAGGED FOR CLEANUP (accepted for 100%): release-evaluated check that raises the body above VC6's save limit.
// The /Od SoD 3.1 body (0x7297e0) is identical with or without it.
VA(0x005ff1c0, 0x7E)
DC_ADDRESS(0x1977dc, 0x98)
MAC_ADDRESS(0x20b790, 0xe0)
OD_ADDRESS(0x7297e0, 0xd9)
DC_LOC(664, 32)
void heroWindow::RestoreBackground(bool update)
{
    if (!background)
        return;
    background->Draw(0, 0, background->GetWidth(), background->GetHeight(),
                     gpWindowManager->screenBitmap, x, y, false);
    if (update)
        gpWindowManager->UpdateScreen(x, y, background->GetWidth(), background->GetHeight());
    HOMM3_RELEASE_VERIFY(background != NULL);
    delete background;
    background = NULL;
}

// Dead in retail (never called; SoD 3.1 /Od 0x7298f0, unconfirmed in
// Complete): nothing calls it, so the linker drops its body.
// This relative-motion API uses the same saved-background operations as
// Complete's CenterWindow, with desktop 800x600 clipping. No standalone
// MoveWindow address is claimed.
DC_ADDRESS(0x197874, 0x106)
OD_ADDRESS(0x7298f0, 0x1ac)
DC_LOC(707, 61)
void heroWindow::MoveWindow(int deltaX, int deltaY)
{
    int newX;
    int newY;
    int startX = x;
    int startY = y;
    int startW = width;
    int startH = height;
    newX = x + deltaX;
    newY = y + deltaY;
    if (newX < 0)
        newX = 0;
    if (newY < 0)
        newY = 0;
    if (newX + width > WINDOW_SCREEN_WIDTH)
        newX = WINDOW_SCREEN_WIDTH - width;
    if (newY + height > WINDOW_SCREEN_HEIGHT)
        newY = WINDOW_SCREEN_HEIGHT - height;
    background->Draw(0, 0, background->GetWidth(), background->GetHeight(),
                       gpWindowManager->screenBitmap, x, y, false);
    x = newX;
    y = newY;
    background->Grab(gpWindowManager->screenBitmap, x, y);
    DrawWindow(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
    startW += abs(x - startX);
    startH += abs(y - startY);
    if (x < startX)
        startX = x;
    if (y < startY)
        startY = y;
    gpWindowManager->UpdateScreen(startX, startY, startW, startH);
}

// DC 825 calls GetWidth/GetHeight and the bitmap-pointer Draw overload;
// 836 calls the bitmap-pointer Grab overload. The null-background arm stores
// X then Y at 814/815, and the drawing arm is an else scope ending at 852.
// DC 798/799 copy the defaulted centerX/centerY into fresh registers before
// the 803..809 clamps, so the clamps and stores work on newX/newY (as
// MoveWindow names its targets). Retail's lone `mov edi, eax` copy of the
// defaulted Y is that second local; restoring the pair closes the former
// whole-body EBX/EDI role swap (92.88 -> 100). Clamping the parameters in
// place, with any default/clamp/store order or brace shape, stays at 92.88.
VA(0x005ff240, 0x162)
DC_ADDRESS(0x19797c, 0x152)
MAC_ADDRESS(0x20b870, 0x1b0)  // anchor-global
OD_ADDRESS(0x729b10, 0x1f3)
DC_LOC(778, 75)
void heroWindow::CenterWindow(int centerX, int centerY)
{
    int newX;
    int newY;
    int startX = x;
    int startY = y;
    int startW = width;
    int startH = height;
    if (centerX == -1)
        centerX = (WINDOW_SCREEN_WIDTH - width) / 2;
    if (centerY == -1)
        centerY = (WINDOW_SCREEN_HEIGHT - height) / 2;
    newX = centerX;
    newY = centerY;
    if (newX < 0)
        newX = 0;
    if (newY < 0)
        newY = 0;
    if (newX + width > WINDOW_SCREEN_WIDTH)
        newX = WINDOW_SCREEN_WIDTH - width;
    if (newY + height > WINDOW_SCREEN_HEIGHT)
        newY = WINDOW_SCREEN_HEIGHT - height;
    if (!background) {
        x = newX;
        y = newY;
    } else {
        background->Draw(0, 0, background->GetWidth(), background->GetHeight(),
                           gpWindowManager->screenBitmap, x, y, false);
        x = newX;
        y = newY;
        background->Grab(gpWindowManager->screenBitmap, x, y);
        DrawWindow(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
        startW += abs(x - startX);
        startH += abs(y - startY);
        if (x < startX)
            startX = x;
        if (y < startY)
            startY = y;
        gpWindowManager->UpdateScreen(startX, startY, startW, startH);
    }
}

VA(0x005ff3b0, 0x23)
DC_ADDRESS(0x197ad0, 0x1c)
MAC_ADDRESS(0x20ba20, 0x34)
OD_ADDRESS(0x729d80, 0x3a)
DC_LOC(855, 5)
int heroWindow::findWidget(int mx, int my) const
{
    widget* found = findWidgetPtr(mx, my);
    if (found)
        return found->id;
    return -1;
}

VA(0x005ff3e0, 0x7D)
DC_ADDRESS(0x197aec, 0xf0)
MAC_ADDRESS(0x20ba54, 0xd8)
OD_ADDRESS(0x729dd0, 0x101)
DC_LOC(865, 25)
widget* heroWindow::findWidgetPtr(int mx, int my) const
{
    mx -= x;
    my -= y;
    for (TWidgetVector::const_reverse_iterator it = Widgets.rbegin();
         it != Widgets.rend(); it++) {
        widget* found = *it;
        if (mx >= found->x && my >= found->y
            && mx < found->x + found->width
            && my < found->y + found->height
            && (found->status & widget::WIDGET_ACTIVE)
            && !(found->status & widget::WIDGET_DIMMED)
            && !(found->status & widget::WIDGET_DIMMED_NODRAW)) {
            return found;
        }
    }
    return NULL;
}

DC_ADDRESS(0x197bdc, 0x2a)
DC_LOC(893, 8)
void heroWindow::EnableAllWidgets(bool enable)
{
    widget* current = tailWidget;
    while (current) {
        current->enable(enable);
        current = current->prevWidget;
    }
}

VA(0x005ff460, 0x21)
DC_ADDRESS(0x197c08, 0x1a)
MAC_ADDRESS(0x20bb48, 0x3c)
OD_ADDRESS(0x729f70, 0x32)
DC_LOC(904, 3)
void heroWindow::DoModal(bool fadeIn)
{
    gpWindowManager->DoDialog(this, HeroWindowHandler, fadeIn);
}

VA(0x005ff490, 0x6C)
DC_ADDRESS(0x197c24, 0x50)
MAC_ADDRESS(0x20bb84, 0x98)
OD_ADDRESS(0x729fb0, 0x80)
DC_LOC(909, 22)
void heroWindow::SetFocus(int id)
{
    widget* current;
    if (focusId != -1) {
        current = GetWidget(focusId);
        focusId = -1;
        if (current)
            current->OnKillFocus();
    }
    focusId = id;
    if (focusId != -1) {
        current = GetWidget(focusId);
        if (current)
            current->OnSetFocus();
    }
}

// doModal passes its address to the window manager. The STATIC member DC's
// fieldlist marks it as: it dispatches message::window's vtable slot 3
// (handle_message).
VA(0x005ff500, 0xC)
DC_ADDRESS(0x197c74, 0x18)
MAC_ADDRESS(0x20bc1c, 0x34)
OD_ADDRESS(0x72a050, 0x25)
DC_LOC(934, 4)
int heroWindow::HeroWindowHandler(message& msg)
{
    return msg.window->handle_message(msg);
}

VA(0x005ff510, 0x60)
DC_ADDRESS(0x197c8c, 0x48)
MAC_ADDRESS(0x20bc50, 0x7c)
OD_ADDRESS(0x72a080, 0x75)
DC_LOC(942, 5)
void heroWindow::delete_widgets()
{
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it)
        delete *it;
    Widgets.clear();
}

VA(0x005ff570, 0x32)
DC_ADDRESS(0x197cd4, 0x72)
MAC_ADDRESS(0x20bccc, 0x74)
OD_ADDRESS(0x72a120, 0x5d)
DC_LOC(949, 8)
void heroWindow::AddWidgetsToMessageStream()
{
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
        else
            MemError();
    }
}

// Nested sleeps notify widgets only on the first sleep and final wake.
//
// Evidence: the Chinese jumps to 0x72a1a0 and 0x72a230 support Sleep
// and protected OnSleep. The override at 0x41fb00 agrees independently.
VA(0x005ff5b0, 0x33)
MAC_ADDRESS(0x20bd40, 0x74)  // anchor-callee, callers byte-proven
void heroWindow::Sleep(bool sleep)
{
    if (sleep) {
        if (m_sleepCount++ == 0)
            OnSleep(true);
    } else {
        if (--m_sleepCount == 0)
            OnSleep(false);
    }
}

VA(0x005ff5f0, 0x4F)
MAC_ADDRESS(0x20bdb4, 0xbc)
void heroWindow::OnSleep(bool goToSleep)
{
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it)
        (*it)->sleep(goToSleep);
}

VA(0x005ff640, 0x61)
DC_ADDRESS(0x197d48, 0x54)
MAC_ADDRESS(0x20be70, 0x40)
OD_ADDRESS(0x72a2a0, 0x47)
DC_LOC(966, 4)
CHeroWindowEx::CHeroWindowEx(int winX, int winY, int winWidth, int winHeight,
                             unsigned winType)
    : heroWindow(winX, winY, winWidth, winHeight, winType)
{
    m_lastIMHoverID = -1;
}

VA_COMPGEN(0x005ff6b0, 0x21, SCALAR_DELETING_DTOR, CHeroWindowEx)

VA(0x005ff6e0, 0xAE)
DC_ADDRESS(0x197d9c, 0xba)
MAC_ADDRESS(0x20beb0, 0x130)
OD_ADDRESS(0x72a350, 0x11c)
DC_LOC(972, 41)
bool CHeroWindowEx::ProcessHover(int mouseX, int mouseY)
{
    textWidget* rollover = GetRolloverWidget();
    if (!rollover)
        return false;
    widget* hit = findWidgetPtr(mouseX, mouseY);
    int id = -1;
    if (hit)
        id = hit->id;
    if (id != m_lastIMHoverID) {
        m_lastIMHoverID = id;
        const char* text = "";
        if (hit) {
            text = hit->get_help_text();
            if (!text)
                text = "";
            gpMouseManager->SetPointer(1, mouseManager::DEFAULT_SET);
        } else {
            gpMouseManager->SetPointer(0, mouseManager::DEFAULT_SET);
        }
        rollover->SetText(text);
        DrawWindow(false, rollover->id, rollover->id);
        gpWindowManager->UpdateScreen(rollover->x + x, rollover->y + y,
                                      rollover->width, rollover->height);
    }
    return true;
}

VA(0x005ff790, 0x82)
DC_ADDRESS(0x197e58, 0x5a)
MAC_ADDRESS(0x20bfe0, 0xb4)
OD_ADDRESS(0x72a4c0, 0x7b)
DC_LOC(1016, 17)
bool CHeroWindowEx::ProcessRightSelect(int id)
{
    widget* current = GetWidget(id);
    if (!current)
        return false;
    const char* text = current->get_rclick_text();
    if (!text)
        return false;
    if (strlen(text) == 0)
        return false;
    NormalDialog(text, NORMAL_DIALOG_POPUP, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    return true;
}

// vtable slot 9. The three arms dispatch
// through slots 11/10/12 in that order, and the no-match arm returns 0
// without re-testing the exit flag.
VA(0x005ff820, 0xA5)
DC_ADDRESS(0x197eb4, 0x92)
MAC_ADDRESS(0x20c094, 0x104)  // anchor-vtable (slot 9 of 0x243ce8)
OD_ADDRESS(0x72a560, 0x103)
DC_LOC(1036, 77)
int CHeroWindowEx::WindowHandler(message& msg)
{
    // Dead in retail (never read; SoD 3.1 /Od 0x72a560, unconfirmed in
    // Complete): OnWidgetDeselect's result kept in a zeroed local nothing
    // reads (name ours).
    int rv = 0;
    bool bExitFlag = false;

    if ((msg.qualifier & MESSAGE_MODIFIER_RIGHT)
        && (msg.codeX == widget::WIDGET_SELECT
            || msg.codeX == widget::WIDGET_RIGHT_SELECT)) {
        if (ProcessRightSelect(msg.codeY))
            return 1;
    } else if (msg.id == MESSAGE_MOUSE_MOVE) {
        if (ProcessHover(msg.mouseX, msg.mouseY))
            return 1;
    } else if (msg.id == MESSAGE_WIDGET) {
        switch (msg.codeX) {
        case widget::WIDGET_DESELECT:
            rv = OnWidgetDeselect(msg.codeY, bExitFlag);
            break;
        }
    }
    if (bExitFlag) {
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
DC_LOC(1122, 2)  // DC stub
int CHeroWindowEx::OnWidgetDeselect(int id, bool& bExitFlag)
{
    return 0;
}

VA(0x005ff8d0, 0x3)
DC_ADDRESS(0x197f4c, 0x4)
MAC_ADDRESS(0x20c1a0, 0x8)
DC_LOC(1128, 2)  // DC stub
textWidget* CHeroWindowEx::GetRolloverWidget()
{
    return NULL;
}

VA(0x005ff8e0, 0x75)
DC_ADDRESS(0x197f50, 0x88)
MAC_ADDRESS(0x20c1a8, 0x7c)
OD_ADDRESS(0x72a6f0, 0x6c)
DC_LOC(1133, 10)
void CHeroWindowEx::SetHelpText(THelpText* pHelpText, int start, int stop,
                                bool copyText)
{
    widget* current;
    for (int i = start; i < stop; i++) {
        current = GetWidget(i);
        if (current)
            current->set_help_text(pHelpText[i - start].Rollover,
                                   pHelpText[i - start].RightClick, copyText);
    }
}

VA(0x005ff960, 0xC3)
DC_ADDRESS(0x197fd8, 0x158)
MAC_ADDRESS(0x20c224, 0x200)
OD_ADDRESS(0x72a780, 0x24a)
DC_LOC(1201, 78)
bool InitializeWinSetupText()
{
    int i;
    TTextResource* textResource = ResourceManager::GetText(
        DATA_COMPGEN(0x0068c838, winSetupTextName, "jktext.txt"));
    if (!textResource)
        return false;

    int textLine = 0;
    int setup = 0;

    ++textLine;
    for (i = 0; i < 9; i++) {
        gWinSetup[setup].m_text = textResource->GetText(textLine);
        textLine++;
        setup++;
    }

    ++textLine;
    for (i = 0; i < 1; i++) {
        gWinSetup[setup].m_text = textResource->GetText(textLine);
        textLine++;
        setup++;
    }

    ++textLine;
    for (i = 0; i < 2; i++) {
        gWinSetup[setup].m_text = textResource->GetText(textLine);
        textLine++;
        setup++;
    }

    ++textLine;
    for (i = 0; i < 20; i++) {
        gWinSetup[setup].m_text = textResource->GetText(textLine);
        textLine++;
        setup++;
    }

    ++textLine;
    for (i = 0; i < 2; i++) {
        gWinSetup[setup].m_text = textResource->GetText(textLine);
        textLine++;
        setup++;
    }

    ++textLine;
    for (i = 0; i < 2; i++) {
        gWinSetup[setup].m_text = textResource->GetText(textLine);
        textLine++;
        setup++;
    }

    ++textLine;
    for (i = 0; i < 1; i++) {
        gWinSetup[setup].m_text = textResource->GetText(textLine);
        textLine++;
        setup++;
    }

    return true;
}

VA(0x005ffa30, 0xC1)
DC_ADDRESS(0x198130, 0x7c)
MAC_ADDRESS(0x20c424, 0xa0)
OD_ADDRESS(0x72aa60, 0x8a)
DC_LOC(1283, 17)
void SetWinText(heroWindow* win, int winId)
{
    message msg;
    // Dead in retail (never read; SoD 3.1 /Od 0x72aa60, unconfirmed in
    // Complete): the count of texts sent.
    int count = 0;
    for (unsigned i = 0; i < sizeof(gWinSetup) / sizeof(gWinSetup[0]); i++) {
        if (gWinSetup[i].m_windowId == winId) {
            count++;
            msg.id = MESSAGE_WIDGET;
            msg.codeX = widget::WIDGET_SET_TEXT;
            msg.codeY = gWinSetup[i].m_widgetId;
            msg.extra = reinterpret_cast<int>(gWinSetup[i].m_text);
            win->BroadcastMessage(msg);
        }
    }
}
