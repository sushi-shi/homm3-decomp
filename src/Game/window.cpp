#include <stdlib.h>
#include <string.h>

#include "window.h"
#include "includes.h"

#include "advmgr.h"
#include "bitmap16.h"
#include "canvas.h"
#include "hdoptions.h"
#include "kb.h"
#include "message.h"
#include "mousemgr.h"
#include "resourcemanager.h"
#include "screengeometry.h"
#include "smackmgr.h"
#include "soundmgr.h"
#include "textresource.h"
#include "textwdgt.h"
#include "widget.h"
#include "winmgr.h"

// InitializeWinSetupText reads the sections of jktext.txt in this order.
// Each section starts with a heading that the game skips.
SWinSetup gWinSetup[] = {
    { WIN_TEXT_HERO, 103, NULL }, { WIN_TEXT_HERO, 104, NULL },
    { WIN_TEXT_HERO, 105, NULL }, { WIN_TEXT_HERO, 106, NULL },
    { WIN_TEXT_HERO, 107, NULL }, { WIN_TEXT_HERO, 108, NULL },
    { WIN_TEXT_HERO, 109, NULL }, { WIN_TEXT_HERO, 110, NULL },
    { WIN_TEXT_HERO, 111, NULL },
    { WIN_TEXT_OVERVIEW, 41, NULL },
    { WIN_TEXT_SHIPYARD, 1, NULL }, { WIN_TEXT_SHIPYARD, 2, NULL },
    { WIN_TEXT_THIEVES_GUILD, 800, NULL }, { WIN_TEXT_THIEVES_GUILD, 801, NULL },
    { WIN_TEXT_THIEVES_GUILD, 802, NULL }, { WIN_TEXT_THIEVES_GUILD, 803, NULL },
    { WIN_TEXT_THIEVES_GUILD, 804, NULL }, { WIN_TEXT_THIEVES_GUILD, 805, NULL },
    { WIN_TEXT_THIEVES_GUILD, 806, NULL }, { WIN_TEXT_THIEVES_GUILD, 807, NULL },
    { WIN_TEXT_THIEVES_GUILD, 604, NULL }, { WIN_TEXT_THIEVES_GUILD, 605, NULL },
    { WIN_TEXT_THIEVES_GUILD, 606, NULL }, { WIN_TEXT_THIEVES_GUILD, 607, NULL },
    { WIN_TEXT_THIEVES_GUILD, 608, NULL }, { WIN_TEXT_THIEVES_GUILD, 609, NULL },
    { WIN_TEXT_THIEVES_GUILD, 610, NULL }, { WIN_TEXT_THIEVES_GUILD, 611, NULL },
    { WIN_TEXT_THIEVES_GUILD, 612, NULL }, { WIN_TEXT_THIEVES_GUILD, 620, NULL },
    { WIN_TEXT_THIEVES_GUILD, 621, NULL }, { WIN_TEXT_THIEVES_GUILD, 622, NULL },
    { WIN_TEXT_TAVERN, 1, NULL }, { WIN_TEXT_TAVERN, 3, NULL },
    { WIN_TEXT_GATE, 1, NULL }, { WIN_TEXT_GATE, 2, NULL },
    { WIN_TEXT_BLACKSMITH, 2, NULL }
};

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
    focusId = NO_WIDGET_ID;
}

heroWindow::~heroWindow()
{
    if (background)
        delete background;
}

// Save the background before darkening the shadow. A second pass over
// a smaller rectangle leaves a lighter rim on each strip.
//
//     +----------------+  .  top of window
//     |                |  .  8 pixels
//     |                |##|
//     |     window     |##|  right strip
//     |                |##|
//     +----------------+##|
//        |################|  bottom strip
//        +----------------+
//     <8>
int heroWindow::Open(int newPriority, bool update)
{
    if (status & VISIBLE)
        return 3;
    // The high-resolution layout drops the shadow of an undecorated
    // window whose shadow would reach the screen's right or bottom
    // edge. The test toggles the attribute once per edge, so a window
    // reaching both edges keeps its shadow.
    if (gScreen.highResolutionLayout && !IsDecorated() && (type & DROP_SHADOW)) {
        if (x + width + DropShadowXOffset >= gScreen.width)
            type ^= DROP_SHADOW;
        if (y + height + DropShadowYOffset >= gScreen.height)
            type ^= DROP_SHADOW;
    }
    if (type & SAVEBACK) {
        if (SaveBackground())
            return 3;
    }
    priority = newPriority;
    if (IsDecorated()) {
        DrawDecorations();
        DrawWindow(false);
        VideoDrawCurrentFrame();
        if (update && !(type & (BACKDROP | NO_OPEN_UPDATE)))
            UpdateWindowArea();
        status = VISIBLE;
        return 0;
    }
    if (type & DROP_SHADOW)
        DrawDropShadow();
    if (VideoPlaying()) {
        DrawWindow(false);
        VideoDrawCurrentFrame();
        if (update && !(type & BACKDROP)) {
            if (type & DROP_SHADOW)
                gpWindowManager->UpdateScreen(x, y, width + DropShadowXOffset, height + DropShadowYOffset);
            else
                gpWindowManager->UpdateScreen(x, y, width, height);
        }
    } else {
        DrawWindow(update);
    }
    status = VISIBLE;
    return 0;
}

void heroWindow::Close(bool update)
{
    if (IsDecorated() && (type & NO_CLOSE_UPDATE))
        update = false;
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

int heroWindow::handle_message(message& msg)
{
    return 0;
}

void heroWindow::handle_widget_hover(widget* current)
{
}

// Draw from the head forward. Dispatch input from the tail backward.
// Equal priorities keep insertion order. Priority -1 appends at the top.
void heroWindow::AddWidget(widget* newWidget, int newPriority)
{
    widget* current = tailWidget;
    if (newPriority == APPEND_PRIORITY) {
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
        // Retail bug: inserting before the head leaves the old head's
        // previous link unchanged. A backward walk misses the new widget.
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
    // Retail bug: this second unlink clears both ends when removing
    // the head, even if the list still contains other widgets.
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

// Despite the name, this only removes the widgets from the message list.
// Their owner remains responsible for deleting them.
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

// The focused widget gets first refusal. If it returns zero, start over
// at the tail. The focused widget may receive the message twice.
int heroWindow::BroadcastMessage(message& msg)
{
    int result = 0;
    widget* current = tailWidget;
    if (focusId != NO_WIDGET_ID) {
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
        case MESSAGE_DISPATCH_CONSUME:
        case MESSAGE_DISPATCH_FORWARD:
            return result;
        }
        current = current->prevWidget;
    }
    return result;
}

int heroWindow::BroadcastMessage(int id, int codeX, int codeY, int extra)
{
    message msg;
    msg.id = id;
    msg.codeX = codeX;
    msg.codeY = codeY;
    msg.extra = extra;
    return BroadcastMessage(msg);
}

int heroWindow::WidgetSetStatus(int id, int status)
{
    return BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_STATUS,
                            id, status);
}

int heroWindow::WidgetClearStatus(int id, int status)
{
    return BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_CLEAR_STATUS,
                            id, status);
}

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

void heroWindow::DrawWindow(bool update, int iLowID, int iHighID)
{
    // The HD edition checks the map before the adventure screen is drawn.
    if (gHDOptions.active && kHDFixAutofixMap && gpAdvManager)
        gpAdvManager->CheckMapBeforeDraw(this);

    message drawMessage;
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
        if (IsDecorated())
            UpdateWindowArea();
        else if (type & DROP_SHADOW)
            gpWindowManager->UpdateScreen(x, y, width + DropShadowXOffset, height + DropShadowYOffset);
        else
            gpWindowManager->UpdateScreen(x, y, width, height);
    }
}

// The saved background is the window with its frame and shadow, or the
// whole screen when the window draws the backdrop or dims the screen.
int heroWindow::SaveBackground()
{
    int saveX;
    int saveY;
    int saveWidth;
    int saveHeight;
    GetOuterRect(saveX, saveY, saveWidth, saveHeight);
    background = new Bitmap16Bit(saveWidth, saveHeight);
    background->Grab(gpWindowManager->screenBitmap, saveX, saveY);
    return 0;
}

// Restore the whole saved bitmap, including any shadow, then discard it.
void heroWindow::RestoreBackground(bool update)
{
    if (background == NULL)
        return;
    int saveX;
    int saveY;
    int saveWidth;
    int saveHeight;
    GetOuterRect(saveX, saveY, saveWidth, saveHeight);
    background->Draw(0, 0, background->GetWidth(), background->GetHeight(),
                     gpWindowManager->screenBitmap, saveX, saveY, false);
    if (update)
        gpWindowManager->UpdateScreen(saveX, saveY, background->GetWidth(), background->GetHeight());
    delete background;
    background = NULL;
}

bool heroWindow::IsDecorated() const
{
    return gScreen.HasRoomForBackdrop()
        && (type & (FRAMED | SCREEN_BACKDROP | DIM_SCREEN | NO_OPEN_UPDATE
                    | NO_CLOSE_UPDATE));
}

bool heroWindow::CoversScreen() const
{
    return IsDecorated() && (type & (SCREEN_BACKDROP | DIM_SCREEN));
}

// The window with its frame and its shadow, or the whole screen.
//
//     outer +----------------------+
//           | frame +----------+   |
//           |       |  window  |   |##
//           |       +----------+   |## shadow, 8 pixels
//           +----------------------+##
//              #######################
void heroWindow::GetOuterRect(int& outerX, int& outerY, int& outerWidth,
                              int& outerHeight) const
{
    if (CoversScreen()) {
        outerX = 0;
        outerY = 0;
        outerWidth = gScreen.width;
        outerHeight = gScreen.height;
        return;
    }
    outerX = x;
    outerY = y;
    outerWidth = width;
    outerHeight = height;
    if (IsDecorated() && (type & FRAMED)) {
        outerX -= SCREEN_FRAME_WIDTH;
        outerY -= SCREEN_FRAME_WIDTH;
        outerWidth += 2 * SCREEN_FRAME_WIDTH;
        outerHeight += 2 * SCREEN_FRAME_WIDTH;
    }
    if (type & DROP_SHADOW) {
        outerWidth += DropShadowXOffset;
        outerHeight += DropShadowYOffset;
    }
}

// Darken a rectangle of the screen, cut at the screen's edges.
static void DarkenOnScreen(int x, int y, int w, int h)
{
    if (x < 0) {
        w += x;
        x = 0;
    }
    if (y < 0) {
        h += y;
        y = 0;
    }
    if (w <= 0 || h <= 0)
        return;
    gpWindowManager->screenBitmap->Darken(x, y, w, h);
}

// Two passes over each strip, the second smaller, leave a lighter rim
// (see Open). A framed window casts its shadow from the frame.
void heroWindow::DrawDropShadow()
{
    int left = x;
    int top = y;
    int w = width;
    int h = height;
    if (IsDecorated() && (type & FRAMED)) {
        left -= SCREEN_FRAME_WIDTH;
        top -= SCREEN_FRAME_WIDTH;
        w += 2 * SCREEN_FRAME_WIDTH;
        h += 2 * SCREEN_FRAME_WIDTH;
    }
    DarkenOnScreen(left + w, top + DropShadowYOffset + 1,
                   DropShadowXOffset - 1, h - DropShadowYOffset - 1);
    DarkenOnScreen(left + w, top + DropShadowYOffset,
                   DropShadowXOffset, h - DropShadowYOffset);
    DarkenOnScreen(left + DropShadowXOffset + 1, top + h,
                   w - 2, DropShadowYOffset - 1);
    DarkenOnScreen(left + DropShadowXOffset, top + h,
                   w, DropShadowYOffset);
}

// Backdrop, dimmed screen, frame and shadow, in that order, before the
// window draws its widgets.
void heroWindow::DrawDecorations()
{
    if (type & SCREEN_BACKDROP)
        DrawScreenBackdrop();
    if (type & DIM_SCREEN)
        gpWindowManager->screenBitmap->Darken(0, 0, gScreen.width, gScreen.height);
    if (type & FRAMED)
        DrawFrameAround(x, y, width, height);
    if (type & DROP_SHADOW)
        DrawDropShadow();
}

void heroWindow::SetHeight(int newHeight)
{
    int outerX;
    int outerY;
    int outerWidth;
    int outerHeight;
    GetOuterRect(outerX, outerY, outerWidth, outerHeight);
    if (background) {
        background->Draw(0, 0, background->GetWidth(), background->GetHeight(),
                         gpWindowManager->screenBitmap, outerX, outerY, false);
        delete background;
        background = NULL;
    }
    height = newHeight;
    if (type & SAVEBACK)
        SaveBackground();
    if (IsDecorated())
        DrawDecorations();
    else if (type & DROP_SHADOW)
        DrawDropShadow();
    DrawWindow(false);

    int newOuterX;
    int newOuterY;
    int newOuterWidth;
    int newOuterHeight;
    GetOuterRect(newOuterX, newOuterY, newOuterWidth, newOuterHeight);
    const int left = min(outerX, newOuterX);
    const int top = min(outerY, newOuterY);
    gpWindowManager->UpdateScreen(left, top,
                                  max(outerX + outerWidth, newOuterX + newOuterWidth) - left,
                                  max(outerY + outerHeight, newOuterY + newOuterHeight) - top);
}

void heroWindow::UpdateWindowArea()
{
    int outerX;
    int outerY;
    int outerWidth;
    int outerHeight;
    GetOuterRect(outerX, outerY, outerWidth, outerHeight);
    gpWindowManager->UpdateScreen(outerX, outerY, outerWidth, outerHeight);
}

// Never called. Move by a relative offset, keeping the window on screen.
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
    if (newX + width > gScreen.width)
        newX = gScreen.width - width;
    if (newY + height > gScreen.height)
        newY = gScreen.height - height;
    background->Draw(0, 0, background->GetWidth(), background->GetHeight(),
                       gpWindowManager->screenBitmap, x, y, false);
    x = newX;
    y = newY;
    background->Grab(gpWindowManager->screenBitmap, x, y);
    DrawWindow(false);
    startW += abs(x - startX);
    startH += abs(y - startY);
    if (x < startX)
        startX = x;
    if (y < startY)
        startY = y;
    gpWindowManager->UpdateScreen(startX, startY, startW, startH);
}

// A coordinate of -1 centers that axis. With a saved background, erase
// the old window, save the new location and refresh the rectangle that
// covers both positions.
void heroWindow::CenterWindow(int centerX, int centerY)
{
    int newX;
    int newY;
    int startX = x;
    int startY = y;
    int startW = width;
    int startH = height;
    if (centerX == DIALOG_CENTER)
        centerX = (gScreen.width - width) / 2;
    if (centerY == DIALOG_CENTER)
        centerY = (gScreen.height - height) / 2;
    newX = centerX;
    newY = centerY;
    if (newX < 0)
        newX = 0;
    if (newY < 0)
        newY = 0;
    if (newX + width > gScreen.width)
        newX = gScreen.width - width;
    if (newY + height > gScreen.height)
        newY = gScreen.height - height;
    if (!background) {
        x = newX;
        y = newY;
    } else {
        background->Draw(0, 0, background->GetWidth(), background->GetHeight(),
                           gpWindowManager->screenBitmap, x, y, false);
        x = newX;
        y = newY;
        background->Grab(gpWindowManager->screenBitmap, x, y);
        DrawWindow(false);
        startW += abs(x - startX);
        startH += abs(y - startY);
        if (x < startX)
            startX = x;
        if (y < startY)
            startY = y;
        gpWindowManager->UpdateScreen(startX, startY, startW, startH);
    }
}

int heroWindow::findWidget(int mx, int my) const
{
    widget* found = findWidgetPtr(mx, my);
    if (found)
        return found->id;
    return NO_WIDGET_ID;
}

// Hit testing uses the widget vector in reverse insertion order, which
// may differ from the priority order used for messages.
widget* heroWindow::findWidgetPtr(int mx, int my) const
{
    mx -= x;
    my -= y;
    for (TWidgetVector::const_reverse_iterator it = Widgets.rbegin();
         it != Widgets.rend(); it++) {
        widget* found = *it;
        if (mx < found->x || my < found->y
            || mx >= found->x + found->width || my >= found->y + found->height)
            continue;
        if ((found->status & widget::WIDGET_ACTIVE)
            && !(found->status & widget::WIDGET_DIMMED)
            && !(found->status & widget::WIDGET_DIMMED_NODRAW))
            return found;
    }
    return NULL;
}

void heroWindow::EnableAllWidgets(bool enable)
{
    widget* current = tailWidget;
    while (current) {
        current->enable(enable);
        current = current->prevWidget;
    }
}

void heroWindow::DoModal(bool fadeIn)
{
    gpWindowManager->DoDialog(this, HeroWindowHandler, fadeIn);
}

void heroWindow::SetFocus(int id)
{
    widget* current;
    if (focusId != NO_WIDGET_ID) {
        current = GetWidget(focusId);
        focusId = NO_WIDGET_ID;
        if (current)
            current->OnKillFocus();
    }
    focusId = id;
    if (focusId != NO_WIDGET_ID) {
        current = GetWidget(focusId);
        if (current)
            current->OnSetFocus();
    }
}

// DoModal uses this callback to reach the window stored in the message.
int heroWindow::HeroWindowHandler(message& msg)
{
    return msg.window->handle_message(msg);
}

void heroWindow::delete_widgets()
{
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it)
        delete *it;
    Widgets.clear();
}

void heroWindow::AddWidgetsToMessageStream()
{
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
        else
            MemError();
    }
}

// Nested sleeps notify widgets only on the first sleep and final wake.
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

void heroWindow::OnSleep(bool goToSleep)
{
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it)
        (*it)->sleep(goToSleep);
}

CHeroWindowEx::CHeroWindowEx(int winX, int winY, int winWidth, int winHeight,
                             unsigned winType)
    : heroWindow(winX, winY, winWidth, winHeight, winType)
{
    m_lastIMHoverID = NO_WIDGET_ID;
}

bool CHeroWindowEx::ProcessHover(int mouseX, int mouseY)
{
    textWidget* rollover = GetRolloverWidget();
    if (!rollover)
        return false;
    widget* hit = findWidgetPtr(mouseX, mouseY);
    int id = NO_WIDGET_ID;
    if (hit)
        id = hit->id;
    if (id != m_lastIMHoverID) {
        m_lastIMHoverID = id;
        const char* text = "";
        if (hit) {
            text = hit->get_help_text();
            if (!text)
                text = "";
            gpMouseManager->SetPointer(
                mouseManager::DEFAULT_HOVER_POINTER, mouseManager::DEFAULT_SET);
        } else {
            gpMouseManager->SetPointer(
                mouseManager::DEFAULT_ARROW_POINTER, mouseManager::DEFAULT_SET);
        }
        rollover->SetText(text);
        DrawWindow(false, rollover->id, rollover->id);
        gpWindowManager->UpdateScreen(rollover->x + x, rollover->y + y,
                                      rollover->width, rollover->height);
    }
    return true;
}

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
    NormalDialog(text, NORMAL_DIALOG_POPUP);
    return true;
}

// Right clicks show help. Moving the mouse updates rollover text. A
// released widget can ask to close the dialog through bExitFlag.
int CHeroWindowEx::WindowHandler(message& msg)
{
    bool bExitFlag = false;

    if ((msg.qualifier & MESSAGE_MODIFIER_RIGHT)
        && (msg.codeX == widget::WIDGET_SELECT
            || msg.codeX == widget::WIDGET_RIGHT_SELECT)) {
        if (ProcessRightSelect(msg.codeY))
            return MESSAGE_DISPATCH_CONSUME;
    } else if (msg.id == MESSAGE_MOUSE_MOVE) {
        if (ProcessHover(msg.mouseX, msg.mouseY))
            return MESSAGE_DISPATCH_CONSUME;
    } else if (msg.id == MESSAGE_WIDGET) {
        switch (msg.codeX) {
        case widget::WIDGET_DESELECT:
            OnWidgetDeselect(msg.codeY, bExitFlag);
            break;
        }
    }
    if (bExitFlag) {
        msg.id = MESSAGE_WIDGET;
        msg.codeY = widget::WIDGET_END_DIALOG;
        msg.codeX = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    }
    return 0;
}

int CHeroWindowEx::OnWidgetDeselect(int id, bool& bExitFlag)
{
    return 0;
}

textWidget* CHeroWindowEx::GetRolloverWidget()
{
    return NULL;
}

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

bool InitializeWinSetupText()
{
    int i;
    TTextResource* textResource = ResourceManager::GetText(
        "jktext.txt");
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

void SetWinText(heroWindow* win, int winId)
{
    message msg;
    for (unsigned i = 0; i < sizeof(gWinSetup) / sizeof(gWinSetup[0]); i++) {
        if (gWinSetup[i].m_windowId == winId) {
            msg.id = MESSAGE_WIDGET;
            msg.codeX = widget::WIDGET_SET_TEXT;
            msg.codeY = gWinSetup[i].m_widgetId;
            msg.extra = reinterpret_cast<int>(gWinSetup[i].m_text);
            win->BroadcastMessage(msg);
        }
    }
}
