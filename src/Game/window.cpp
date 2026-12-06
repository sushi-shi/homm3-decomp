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

// Complete's 37-row window-text routing table.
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

heroWindow::~heroWindow()
{
    if (background)
        delete background;
}

// update is forwarded as is to drawWindow.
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

// Shares the return-zero body.
int heroWindow::handle_message(message& msg)
{
    return 0;
}

// Shares the empty one-argument body.
void heroWindow::handle_widget_hover(widget* current)
{
}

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

void heroWindow::RemoveWidget(widget* killWidget)
{
    if (!killWidget)
        return;
    killWidget->Close();
    if (killWidget == headWidget) {
        widget* next = killWidget->nextWidget;
        headWidget = next;
        if (!next)
            tailWidget = NULL;
        else
            next->prevWidget = NULL;
    } else if (killWidget == tailWidget) {
        widget* prev = killWidget->prevWidget;
        tailWidget = prev;
        prev->nextWidget = NULL;
    } else {
        killWidget->prevWidget->nextWidget = killWidget->nextWidget;
        killWidget->nextWidget->prevWidget = killWidget->prevWidget;
    }
    widget* prev = killWidget->prevWidget;
    if (!prev) {
        headWidget = tailWidget = NULL;
    } else {
        widget* next = killWidget->nextWidget;
        prev->nextWidget = next;
        if (next)
            next->prevWidget = prev;
    }
}

// The recorded release body only unlinks matching widgets.
void heroWindow::RemoveAndDeleteWidget(int inID)
{
    widget* current = headWidget;
    while (current) {
        widget* next = current->nextWidget;
        if (current->id == inID)
            RemoveWidget(current);
        current = next;
    }
}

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
        if (result > 0 && result <= 2)
            return result;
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
    message drawMessage;
    drawMessage.id = MESSAGE_WIDGET;
    drawMessage.codeX = widget::WIDGET_DRAW;
    widget* current = headWidget;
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
}

int heroWindow::SaveBackground()
{
    if (type & DROP_SHADOW)
        background = new Bitmap16Bit(width + 8, height + 8);
    else
        background = new Bitmap16Bit(width, height);
    background->Grab(gpWindowManager->screenBitmap, x, y);
    return 0;
}

// Both guards are unbraced.
void heroWindow::RestoreBackground(bool update)
{
    if (!background)
        return;
    background->Draw(0, 0, background->GetWidth(), background->GetHeight(),
                     gpWindowManager->screenBitmap, x, y, false);
    if (update)
        gpWindowManager->UpdateScreen(x, y, background->GetWidth(), background->GetHeight());
    static_cast<void>(background != NULL);
    delete background;
    background = NULL;
}

// This relative-motion API uses the same saved-background operations as
// Complete's CenterWindow, with desktop 800x600 clipping.
void heroWindow::MoveWindow(int deltaX, int deltaY)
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

void heroWindow::CenterWindow(int centerX, int centerY)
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

int heroWindow::findWidget(int mx, int my) const
{
    widget* found = findWidgetPtr(mx, my);
    if (found)
        return found->id;
    return -1;
}

widget* heroWindow::findWidgetPtr(int mx, int my) const
{
    mx -= x;
    my -= y;
    for (widget* const* it = Widgets.end(); it != Widgets.begin(); --it) {
        widget* found = it[-1];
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

void heroWindow::EnableAllWidgets(bool enable)
{
    widget* current = headWidget;
    while (current) {
        current->enable(enable);
        current = current->nextWidget;
    }
}

void heroWindow::DoModal(bool fadeIn)
{
    gpWindowManager->DoDialog(this, HeroWindowHandler, fadeIn);
}

void heroWindow::SetFocus(int id)
{
    if (focusId != -1) {
        widget* current = GetWidget(focusId);
        focusId = -1;
        if (current)
            current->OnKillFocus();
    }
    focusId = id;
    if (id != -1) {
        widget* current = GetWidget(id);
        if (current)
            current->OnSetFocus();
    }
}

// doModal passes its address to the window manager.
int heroWindow::HeroWindowHandler(message& msg)
{
    return msg.window->handle_message(msg);
}

void heroWindow::delete_widgets()
{
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            delete *it;
    }
    Widgets.clear();
}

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
void heroWindow::sleepAllWidgets(bool sleep)
{
    if (sleep) {
        if (m_sleepCount++ == 0)
            onSleepChange(true);
    } else {
        if (--m_sleepCount == 0)
            onSleepChange(false);
    }
}

void heroWindow::onSleepChange(bool on)
{
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it)
        (*it)->sleep(on);
}

CHeroWindowEx::CHeroWindowEx(int winX, int winY, int winWidth, int winHeight,
                             unsigned winType)
    : heroWindow(winX, winY, winWidth, winHeight, winType)
{
    m_lastIMHoverID = -1;
}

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

// The three arms dispatch through slots 11/10/12 in that order, and the
// no-match arm returns 0 without re-testing the exit flag.
int CHeroWindowEx::WindowHandler(message& msg)
{
    bool bExitFlag = false;

    if ((msg.qualifier & MESSAGE_MODIFIER_RIGHT)
        && (msg.codeX == widget::WIDGET_SELECT
            || msg.codeX == widget::WIDGET_RIGHT_SELECT)) {
        if (ProcessRightSelect(msg.codeY))
            return 1;
    } else if (msg.id == MESSAGE_MOUSE_MOVE) {
        if (ProcessHover(msg.mouseX, msg.mouseY))
            return 1;
    } else if (msg.id == MESSAGE_WIDGET
               && msg.codeX == widget::WIDGET_DESELECT) {
        OnWidgetDeselect(msg.codeY, bExitFlag);
    } else {
        return 0;
    }
    if (bExitFlag) {
        msg.id = MESSAGE_WIDGET;
        msg.codeY = widget::WIDGET_END_DIALOG;
        msg.codeX = widget::WIDGET_END_DIALOG;
        return 2;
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
    for (int i = start; i < stop; i++) {
        widget* current = GetWidget(i);
        if (current)
            current->set_help_text(pHelpText[i - start].Rollover,
                                   pHelpText[i - start].RightClick, copyText);
    }
}

bool InitializeWinSetupText()
{
    TTextResource* textResource = ResourceManager::GetText(
        "jktext.txt");
    if (!textResource)
        return false;

    int textLine = 0;
    int setup = 0;
    int i;

    ++textLine;
    for (i = 0; i < 9; ++i, ++textLine, ++setup) {
        gWinSetup[setup].m_text = textResource->GetText(textLine);
    }

    ++textLine;
    for (i = 0; i < 1; ++i, ++textLine, ++setup) {
        gWinSetup[setup].m_text = textResource->GetText(textLine);
    }

    ++textLine;
    for (i = 0; i < 2; ++i, ++textLine, ++setup) {
        gWinSetup[setup].m_text = textResource->GetText(textLine);
    }

    ++textLine;
    for (i = 0; i < 20; ++i, ++textLine, ++setup) {
        gWinSetup[setup].m_text = textResource->GetText(textLine);
    }

    ++textLine;
    for (i = 0; i < 2; ++i, ++textLine, ++setup) {
        gWinSetup[setup].m_text = textResource->GetText(textLine);
    }

    ++textLine;
    for (i = 0; i < 2; ++i, ++textLine, ++setup) {
        gWinSetup[setup].m_text = textResource->GetText(textLine);
    }

    ++textLine;
    for (i = 0; i < 1; ++i, ++textLine, ++setup) {
        gWinSetup[setup].m_text = textResource->GetText(textLine);
    }

    return true;
}

void SetWinText(heroWindow* win, int winId)
{
    message msg;
    msg.id = 0;
    msg.codeX = 0;
    msg.codeY = 0;
    msg.qualifier = 0;
    msg.mouseX = 0;
    msg.mouseY = 0;
    msg.extra = 0;
    msg.window = NULL;
    for (unsigned i = 0; i < sizeof(gWinSetup) / sizeof(gWinSetup[0]); ++i) {
        if (gWinSetup[i].m_windowId == winId) {
            msg.id = MESSAGE_WIDGET;
            msg.codeX = widget::WIDGET_SET_TEXT;
            msg.codeY = gWinSetup[i].m_widgetId;
            msg.extra = reinterpret_cast<int>(gWinSetup[i].m_text);
            win->BroadcastMessage(msg);
        }
    }
}
