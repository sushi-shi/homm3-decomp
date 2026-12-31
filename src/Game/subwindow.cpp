// Each subwindow registers its widgets with the parent and remembers
// their range of IDs. Before the first addition the range is empty.

#include <string>

#include "subwindow.h"

#include "bitmap16.h"
#include "era_display.h"
#include "soundmgr.h"
#include "widget.h"
#include "window.h"
#include "winmgr.h"

TSubWindow::TSubWindow()
    : X(0), Y(0), Width(0), Height(0), ParentWindow(NULL),
      FirstWidgetID(heroWindow::MAX_WIDGET_ID), LastWidgetID(heroWindow::MIN_WIDGET_ID),
      Background(NULL)
{
}

TSubWindow::TSubWindow(i32 x, i32 y, i32 w, i32 h, heroWindow* parent_window)
    : X(x), Y(y), Width(w), Height(h), ParentWindow(parent_window),
      FirstWidgetID(heroWindow::MAX_WIDGET_ID), LastWidgetID(heroWindow::MIN_WIDGET_ID),
      Background(NULL)
{
}

TSubWindow::~TSubWindow()
{
    if (Background)
        delete Background;
}

void TSubWindow::initialize(i32 x, i32 y, i32 w, i32 h, heroWindow* parent_window)
{
    X = x;
    Y = y;
    Width = w;
    Height = h;
    ParentWindow = parent_window;
}

void TSubWindow::AddWidget(widget* newWidget, i32 newPriority)
{
    newWidget->x += static_cast<i16>(X);
    newWidget->y += static_cast<i16>(Y);
    if (newWidget->id < FirstWidgetID)
        FirstWidgetID = newWidget->id;
    if (newWidget->id > LastWidgetID)
        LastWidgetID = newWidget->id;
    ParentWindow->AddWidget(newWidget, newPriority);
}

void TSubWindow::RemoveWidget(widget* killWidget)
{
    ParentWindow->RemoveWidget(killWidget);
}

void TSubWindow::Draw(bool update, i32 iLowID, i32 iHighID)
{
    Era::MarginDrawing margin(*ParentWindow, X, Y, Width, Height, update);
    if (iLowID == heroWindow::MIN_WIDGET_ID)
        iLowID = FirstWidgetID;
    if (iHighID == heroWindow::MAX_WIDGET_ID)
        iHighID = LastWidgetID;
    ParentWindow->DrawWindow(false, iLowID, iHighID);
    if (update) {
        gpWindowManager->UpdateScreen(
            X + ParentWindow->x, Y + ParentWindow->y, Width, Height);
    }
}

void TSubWindow::updateScreen(i32 extraColumn)
{
    i32 x = X + ParentWindow->x, y = Y + ParentWindow->y;
    if (Era::battleDisplay() && (X < 0 || X >= SCREEN_WIDTH))
        Era::updateMargin(x, y, Width + extraColumn, Height);
    else
        gpWindowManager->UpdateScreen(x, y, Width + extraColumn, Height);
}

void TSubWindow::SaveBackground()
{
    Background = new Bitmap16Bit(Width, Height);
    PollSound();
    if (Era::battleDisplay() && (X < 0 || X >= SCREEN_WIDTH))
        Background->Grab(Era::battleDisplay(), X + ParentWindow->x + Era::fieldLeft(),
                         Y + ParentWindow->y + Era::fieldTop());
    else
        Background->Grab(gpWindowManager->screenBitmap, X + ParentWindow->x, Y + ParentWindow->y);
    PollSound();
}

void TSubWindow::ReplaceBackground(const Bitmap16Bit& screen)
{
    // A panel beside the battlefield covers nothing of the scene.
    if (!Background || (Era::battleDisplay() && (X < 0 || X >= SCREEN_WIDTH)))
        return;
    Background->Grab(&screen, X + ParentWindow->x, Y + ParentWindow->y);
}

void TSubWindow::RestoreBackground()
{
    if (!Background)
        return;
    i32 drawX = X + ParentWindow->x;
    i32 drawY = Y + ParentWindow->y;
    if (Era::battleDisplay() && (X < 0 || X >= SCREEN_WIDTH))
        Background->Draw(0, 0, Width, Height, Era::battleDisplay(),
                         drawX + Era::fieldLeft(), drawY + Era::fieldTop(), false);
    else
        Background->Draw(0, 0, Width, Height, gpWindowManager->screenBitmap, drawX, drawY, false);
    // Refresh one extra column at the right edge.
    updateScreen(1);
    delete Background;
    Background = NULL;
}
