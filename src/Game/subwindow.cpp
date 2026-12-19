// Each subwindow registers its widgets with the parent and remembers
// their range of IDs. Before the first addition the range is empty.
#include "va.h"

#include <string>

#include "subwindow.h"

#include "bitmap16.h"
#include "soundmgr.h"
#include "widget.h"
#include "window.h"
#include "winmgr.h"

VA(0x005aa340, 0x41)
DC_ADDRESS(0x158d34, 0x78)
MAC_ADDRESS(0x19b838, 0x90)
OD_ADDRESS(0x6aa940, 0x7e)
DC_LOC(43, 2)
TSubWindow::TSubWindow()
    : X(0), Y(0), Width(0), Height(0), ParentWindow(NULL),
      FirstWidgetID(heroWindow::MAX_WIDGET_ID), LastWidgetID(heroWindow::MIN_WIDGET_ID),
      Background(NULL)
{
}

VA_COMPGEN(0x005aa390, 0x21, SCALAR_DELETING_DTOR, TSubWindow)

VA(0x005aa3c0, 0x4F)
DC_ADDRESS(0x158dac, 0x66)
MAC_ADDRESS(0x19b8c8, 0x94)
OD_ADDRESS(0x6aaa30, 0x7b)
DC_LOC(51, 2)
TSubWindow::TSubWindow(int x, int y, int w, int h, heroWindow* parent_window)
    : X(x), Y(y), Width(w), Height(h), ParentWindow(parent_window),
      FirstWidgetID(heroWindow::MAX_WIDGET_ID), LastWidgetID(heroWindow::MIN_WIDGET_ID),
      Background(NULL)
{
}

VA(0x005aa410, 0x60)
DC_ADDRESS(0x158e14, 0x4a)
MAC_ADDRESS(0x19b95c, 0x94)
OD_ADDRESS(0x6aaad0, 0x8a)
DC_LOC(56, 4)
TSubWindow::~TSubWindow()
{
    if (Background)
        delete Background;
}

VA(0x005aa470, 0x25)
DC_ADDRESS(0x158e60, 0x1c)
MAC_ADDRESS(0x19b9f0, 0x18)
OD_ADDRESS(0x6aab80, 0x42)
DC_LOC(63, 7)
void TSubWindow::initialize(int x, int y, int w, int h, heroWindow* parent_window)
{
    X = x;
    Y = y;
    Width = w;
    Height = h;
    ParentWindow = parent_window;
}

VA(0x005aa4a0, 0x45)
DC_ADDRESS(0x158e7c, 0x3e)
MAC_ADDRESS(0x19ba08, 0x6c)
OD_ADDRESS(0x6aabe0, 0x8a)
DC_LOC(82, 18)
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

DC_ADDRESS(0x158ebc, 0x12)
DC_LOC(111, 3)
void TSubWindow::RemoveWidget(widget* killWidget)
{
    ParentWindow->RemoveWidget(killWidget);
}

VA(0x005aa4f0, 0x63)
DC_ADDRESS(0x158ed0, 0x7c)
MAC_ADDRESS(0x19ba74, 0xa4)
OD_ADDRESS(0x6aacc0, 0x99)
DC_LOC(125, 25)
void TSubWindow::Draw(bool update, int iLowID, int iHighID)
{
    if (iLowID == heroWindow::MIN_WIDGET_ID)
        iLowID = FirstWidgetID;
    if (iHighID == heroWindow::MAX_WIDGET_ID)
        iHighID = LastWidgetID;
    ParentWindow->DrawWindow(false, iLowID, iHighID);
    if (update) {
        // Evidence: DC also has a combat-specific full refresh.
        gpWindowManager->UpdateScreen(
            X + ParentWindow->x, Y + ParentWindow->y, Width, Height);
    }
}

VA(0x005aa560, 0xA1)
DC_ADDRESS(0x158f4c, 0x58)
MAC_ADDRESS(0x19bb18, 0x9c)
OD_ADDRESS(0x6aad80, 0xc2)
DC_LOC(161, 9)
void TSubWindow::SaveBackground()
{
    Background = new Bitmap16Bit(Width, Height);
    PollSound();
    Background->Grab(gpWindowManager->screenBitmap,
        X + ParentWindow->x, Y + ParentWindow->y);
    PollSound();
}

VA(0x005aa610, 0x7A)
DC_ADDRESS(0x158fa4, 0xf0)
MAC_ADDRESS(0x19bbb4, 0xf8)
DC_LOC(181, 28)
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
