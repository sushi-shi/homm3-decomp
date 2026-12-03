// 10 functions in link order.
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
TSubWindow::TSubWindow()
    : X(0), Y(0), Width(0), Height(0), ParentWindow(NULL),
      FirstWidgetID(0xffff), LastWidgetID(0xffff0001), Background(NULL)
{
}

VA_COMPGEN(0x005aa390, 0x21, SCALAR_DELETING_DTOR, TSubWindow)

VA(0x005aa3c0, 0x4F)
DC_ADDRESS(0x158dac, 0x66)
MAC_ADDRESS(0x19b8c8, 0x94)
TSubWindow::TSubWindow(int inX, int inY, int w, int h, heroWindow* parentWindow)
    : X(inX), Y(inY), Width(w), Height(h), ParentWindow(parentWindow),
      FirstWidgetID(0xffff), LastWidgetID(0xffff0001), Background(NULL)
{
}

VA(0x005aa410, 0x60)
DC_ADDRESS(0x158e14, 0x4a)
MAC_ADDRESS(0x19b95c, 0x94)
TSubWindow::~TSubWindow()
{
    if (Background)
        delete Background;
}

VA(0x005aa470, 0x25)
DC_ADDRESS(0x158e60, 0x1c)
MAC_ADDRESS(0x19b9f0, 0x18)
void TSubWindow::initialize(int inX, int inY, int w, int h, heroWindow* parentWindow)
{
    X = inX;
    Y = inY;
    Width = w;
    Height = h;
    ParentWindow = parentWindow;
}

VA(0x005aa4a0, 0x45)
DC_ADDRESS(0x158e7c, 0x3e)
MAC_ADDRESS(0x19ba08, 0x6c)
void TSubWindow::addWidget(widget* newWidget, int newPriority)
{
    newWidget->x += static_cast<short>(X);
    newWidget->y += static_cast<short>(Y);
    if (newWidget->id < FirstWidgetID)
        FirstWidgetID = newWidget->id;
    if (newWidget->id > LastWidgetID)
        LastWidgetID = newWidget->id;
    ParentWindow->addWidget(newWidget, newPriority);
}

// Original: TSubWindow::RemoveWidget; subwindow.cpp:111
DC_ADDRESS(0x158ebc, 0x12)
void TSubWindow::removeWidget(widget* killWidget)
{
    ParentWindow->removeWidget(killWidget);
}

VA(0x005aa4f0, 0x63)
DC_ADDRESS(0x158ed0, 0x7c)
MAC_ADDRESS(0x19ba74, 0xa4)
void TSubWindow::draw(unsigned char update, int lowID, int highID)
{
    if (lowID == heroWindow::MIN_WIDGET_ID)
        lowID = FirstWidgetID;
    if (highID == heroWindow::MAX_WIDGET_ID)
        highID = LastWidgetID;
    ParentWindow->drawWindow(false, lowID, highID);
    if (update) {
        // DC selects a full combat refresh for its combat-mode branch;
        // Complete has only this ordinary parent-relative rectangle path.
        gpWindowManager->updateScreen(
            X + ParentWindow->x, Y + ParentWindow->y, Width, Height);
    }
}

VA(0x005aa560, 0xA1)
DC_ADDRESS(0x158f4c, 0x58)
MAC_ADDRESS(0x19bb18, 0x9c)
void TSubWindow::saveBackground()
{
    Background = new Bitmap16Bit(Width, Height);
    pollSound();
    Background->Grab(gpWindowManager->screenBitmap,
        X + ParentWindow->x, Y + ParentWindow->y);
    pollSound();
}

VA(0x005aa610, 0x7A)
DC_ADDRESS(0x158fa4, 0xf0)
MAC_ADDRESS(0x19bbb4, 0xf8)
void TSubWindow::restoreBackground()
{
    if (Background) {
        int drawX = X + ParentWindow->x;
        int drawY = Y + ParentWindow->y;
        Bitmap16Bit* screen = gpWindowManager->screenBitmap;
        // The Bitmap16Bit-destination Draw overload.
        Background->Draw(0, 0, Background->GetWidth(), Background->GetHeight(),
            screen, drawX, drawY, false);
        gpWindowManager->updateScreen(drawX, drawY, Width + 1, Height);
        delete Background;
        Background = NULL;
    }
}
