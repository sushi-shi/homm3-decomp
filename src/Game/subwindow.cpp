// Each subwindow registers its widgets with the parent and remembers
// their range of IDs. Before the first addition the range is empty.

#include <string>

#include "subwindow.h"

#include "bitmap16.h"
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

TSubWindow::TSubWindow(int x, int y, int w, int h, heroWindow* parent_window)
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

void TSubWindow::initialize(int x, int y, int w, int h, heroWindow* parent_window)
{
    X = x;
    Y = y;
    Width = w;
    Height = h;
    ParentWindow = parent_window;
}

void TSubWindow::AddWidget(widget* newWidget, int newPriority)
{
    newWidget->x += static_cast<short>(X);
    newWidget->y += static_cast<short>(Y);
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

void TSubWindow::Draw(bool update, int iLowID, int iHighID)
{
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

void TSubWindow::SaveBackground()
{
    Background = new Bitmap16Bit(Width, Height);
    PollSound();
    Background->Grab(gpWindowManager->screenBitmap,
        X + ParentWindow->x, Y + ParentWindow->y);
    PollSound();
}

#if HOMM3_FIX_DRAWING
void TSubWindow::ReplaceBackground(const Bitmap16Bit& screen)
{
    if (Background)
        Background->Grab(&screen, X + ParentWindow->x, Y + ParentWindow->y);
}
#endif

void TSubWindow::RestoreBackground()
{
    if (!Background)
        return;
    int drawX = X + ParentWindow->x;
    int drawY = Y + ParentWindow->y;
    Background->Draw(0, 0, Background->GetWidth(), Background->GetHeight(),
        gpWindowManager->screenBitmap, drawX, drawY, false);
    // Refresh one extra column at the right edge.
    gpWindowManager->UpdateScreen(drawX, drawY, Width + 1, Height);
    delete Background;
    Background = NULL;
}
