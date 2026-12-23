#include "va.h"

#include <stdio.h>

#include "winmgr.h"

#include "bitmap16.h"
#include "bitmap816.h"
#include "global.h"
#include "inputmgr.h"
#include "kb.h"
#include "kbwin.h"
#include "message.h"
#include "mousemgr.h"
#include "remote.h"
#include "soundmgr.h"
#include "terrain.h"
#include "widget.h"
#include "window.h"
#include "wingraph.h"

// The outermost dialog disables the menus until the last dialog closes.
DATA(0x006aad20) int iDialogNestCount = 0;

// ScreenLimits includes the last pixel. NullLimits starts empty so the
// combat renderer can expand it to cover just the changed pixels.
DATA(0x006aad00) const SLimitData heroWindowManager::ScreenLimits(
    0, 0, SCREEN_WIDTH - 1, SCREEN_HEIGHT - 1);
DATA(0x006aace8) const SLimitData heroWindowManager::NullLimits(
    SCREEN_WIDTH - 1, SCREEN_HEIGHT - 1, 0, 0);

VA(0x00602170, 0x38)
DC_ADDRESS(0x19a7ec, 0x54)
MAC_ADDRESS(0x20d13c, 0x6c)
OD_ADDRESS(0x72f920, 0x92)
DC_LOC(66, 24)
heroWindowManager::heroWindowManager()
{
    status = STATUS_INACTIVE;
    activeWindow = NULL;
    lastActive = NULL;
    tailWindow = NULL;
    headWindow = NULL;
    screenBitmap = NULL;
    colorCyclingOn = 0;
    bmpFizzleSource = NULL;
    lastHover = NO_WIDGET_ID;
    dialogReturn = DIALOG_RETURN_NONE;
    isWaitingForFadeIn = false;
}

VA(0x006021b0, 0x114)
DC_ADDRESS(0x19a840, 0x11a)
MAC_ADDRESS(0x20d1a8, 0x10c)
OD_ADDRESS(0x72f9e0, 0x15c)
DC_LOC(101, 29)
int heroWindowManager::Open(int newPriority)
{
    InitVideo();

    screenBitmap = new Bitmap16Bit(0, 0);
    if (screenBitmap == NULL)
        MemError();

    // Draw directly into the locked back buffer.
    screenBitmap->reference(InitWin.GetWidth(), InitWin.GetHeight(),
                            InitWin.GetPitch(), InitWin.GetMap());
    screenBitmap->FillRect(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, 0);

    RECT tempRect;
    tempRect.left = 0;
    tempRect.top = 0;
    tempRect.right = SCREEN_WIDTH;
    tempRect.bottom = SCREEN_HEIGHT;
    RobAppBlit(&tempRect);

    gpMouseManager->SetPointer(mouseManager::DEFAULT_ARROW_POINTER,
                               mouseManager::DEFAULT_SET);
    gpMouseManager->ShowPointer(true);

    id = 32;
    priority = newPriority;
    status = STATUS_ACTIVE;
    strcpy(cMgrName,
           DATA_COMPGEN(0x0068d260, heroWindowManagerName,
                        "heroWindowManager"));
    return 0;
}

VA(0x006022d0, 0x46)
DC_ADDRESS(0x19a95c, 0x62)
MAC_ADDRESS(0x20d2b4, 0xac)
OD_ADDRESS(0x72fba0, 0xc3)
DC_LOC(142, 28)
void heroWindowManager::Close()
{
    if (status != STATUS_ACTIVE)
        return;
    heroWindow* w = tailWindow;
    while (w) {
        heroWindow* prev = w->prevWindow;
        RemoveWindow(w);
        w = prev;
    }
    if (screenBitmap)
        delete screenBitmap;
    if (bmpFizzleSource)
        delete bmpFizzleSource;
    status = STATUS_INACTIVE;
}

VA(0x00602320, 0x36)
DC_ADDRESS(0x19a9c0, 0x46)
MAC_ADDRESS(0x20d360, 0x78)
DC_LOC(181, 23)
int heroWindowManager::Main(message& msg)
{
    int result = 0;

    heroWindow* w = tailWindow;
    while (w) {
        if (!w->IsAsleep()) {
            result = w->BroadcastMessage(msg);
            switch (result) {
            case MESSAGE_DISPATCH_CONSUME:
            case MESSAGE_DISPATCH_FORWARD:
                return result;
            }
        }
        w = w->prevWindow;
    }
    return result;
}

VA(0x00602360, 0x10)
DC_ADDRESS(0x19aa08, 0x16)
MAC_ADDRESS(0x20d3d8, 0x2c)
OD_ADDRESS(0x72fd60, 0x24)
DC_LOC(216, 4)
int heroWindowManager::ConvertToHover(message& msg)
{
    return Main(msg);
}

VA(0x00602370, 0x3B)
DC_ADDRESS(0x19aa20, 0x44)
MAC_ADDRESS(0x20d404, 0x64)
OD_ADDRESS(0x72fd90, 0x44)
DC_LOC(234, 9)
int heroWindowManager::BroadcastMessage(int msgId, int msgCodeX, int msgCodeY, int msgExtra)
{
    message msg;

    msg.id = msgId;
    msg.codeX = msgCodeX;
    msg.codeY = msgCodeY;
    msg.extra = msgExtra;
    return Main(msg);
}

// The first window must open at priority zero. Backdrops use zero and
// ordinary dialogs request the next priority above the current top.
VA(0x006023b0, 0xE7)
DC_ADDRESS(0x19aa64, 0x1b0)
MAC_ADDRESS(0x20d468, 0x154)
DC_LOC(267, 99)
void heroWindowManager::AddWindow(heroWindow* newWindow, int newPriority,
                                  bool update)
{
    heroWindow* at = tailWindow;

    if (newWindow->type & heroWindow::BACKDROP)
        newPriority = 0;
    if (newPriority == APPEND_PRIORITY) {
        if (!at)
            newPriority = 0;
        else
            newPriority = at->priority + 1;
    }
    if (newPriority != 0 && !headWindow)
        return;

    if (newWindow->Open(newPriority, update))
        return;

    while (at && at->priority > newPriority)
        at = at->prevWindow;

    if (!at) {
        // Retail bug: inserting before the head leaves the old head's
        // previous link unchanged. A backward walk misses the new window.
        newWindow->nextWindow = headWindow;
        newWindow->prevWindow = NULL;
        headWindow = newWindow;
        if (!tailWindow)
            tailWindow = newWindow;
    } else if (!at->nextWindow) {
        newWindow->prevWindow = tailWindow;
        newWindow->nextWindow = NULL;
        tailWindow->nextWindow = newWindow;
        tailWindow = newWindow;
    } else {
        newWindow->prevWindow = at;
        newWindow->nextWindow = at->nextWindow;
        at->nextWindow->prevWindow = newWindow;
        at->nextWindow = newWindow;
    }
    activeWindow = lastActive;
    lastActive = newWindow;
}

VA(0x006024a0, 0x78)
DC_ADDRESS(0x19ac14, 0x104)
MAC_ADDRESS(0x20d5bc, 0x104)
DC_LOC(387, 59)
void heroWindowManager::RemoveWindow(heroWindow* killWindow)
{
    if (!killWindow)
        return;
    killWindow->Close(true);
    if (killWindow == headWindow) {
        headWindow = killWindow->nextWindow;
        if (!headWindow)
            tailWindow = NULL;
        else
            headWindow->prevWindow = NULL;
    } else if (killWindow == tailWindow) {
        tailWindow = killWindow->prevWindow;
        tailWindow->nextWindow = NULL;
    } else {
        if (killWindow->prevWindow)
            killWindow->prevWindow->nextWindow = killWindow->nextWindow;
        if (killWindow->nextWindow)
            killWindow->nextWindow->prevWindow = killWindow->prevWindow;
    }
    if (activeWindow == killWindow)
        activeWindow = NULL;
    if (!activeWindow)
        lastActive = tailWindow;
    else
        lastActive = activeWindow;
}

// Each nested try restores one part of the dialog state on failure.
// Cleanup runs in reverse order, just as on a normal return.
//
//     enter                      leave
//     disable menus     <---->   restore menus at depth zero
//       set dialog flag <---->   clear flag
//         sleep windows <---->   wake windows
//           add dialog  <---->   remove dialog
VA(0x00602520, 0x280)
DC_ADDRESS(0x19ad18, 0x1dc)
MAC_ADDRESS(0x20d6c0, 0x308)  // anchor-global
DC_LOC(461, 179)
int heroWindowManager::DoDialog(heroWindow* dialogWindow,
                                TDialogHandler dialogFunction, int bFadeIn)
{
    int endFlag;

    if (iDialogNestCount++ == 0)
        SetNoDialogMenus(0);
    try {
        gbInDialog = 1;
        try {
            SleepAllWindows(true);
            try {
                lastHover = NO_WIDGET_ID;
                if (dialogWindow)
                    AddWindow(dialogWindow, APPEND_PRIORITY, true);
                try {
                    if (bFadeIn)
                        gpWindowManager->FadeScreen(
                            FADE_FROM_BLACK, DEFAULT_FADE_SPEED, false);
                    gpInputManager->Flush();
                    dialogReturn = DIALOG_RETURN_NONE;
                    endFlag = 0;
                    message msg;
                    int result;
                    while (!endFlag) {
                        PollSound();
                        Process1WindowsMessage();
                        msg = gpInputManager->GetEvent();
                        msg.window = dialogWindow;
                        gpMouseManager->Main(msg);
                        if (dialogWindow
                            && (msg.id != MESSAGE_MOUSE_MOVE
                                || gbSendMouseMoveMessages)) {
                            result = dialogWindow->BroadcastMessage(msg);
                            if (result == MESSAGE_DISPATCH_CONSUME)
                                continue;
                            if (result == MESSAGE_DISPATCH_FORWARD
                                && msg.id == MESSAGE_WIDGET
                                && msg.codeX == widget::WIDGET_END_DIALOG) {
                                dialogReturn = msg.codeY;
                                endFlag = 1;
                            }
                        }
                        msg.window = dialogWindow;
                        result = dialogFunction(msg);
                        if (result == MESSAGE_DISPATCH_FORWARD
                            && msg.id == MESSAGE_WIDGET
                            && msg.codeX == widget::WIDGET_END_DIALOG)
                            endFlag = 1;
                    }
                } catch (...) {
                    if (dialogWindow)
                        RemoveWindow(dialogWindow);
                    throw;
                }
                if (dialogWindow)
                    RemoveWindow(dialogWindow);
            } catch (...) {
                SleepAllWindows(false);
                throw;
            }
            SleepAllWindows(false);
        } catch (...) {
            gbInDialog = 0;
            throw;
        }
        gbInDialog = 0;
    } catch (...) {
        if (--iDialogNestCount == 0)
            SetNoDialogMenus(1);
        throw;
    }
    if (--iDialogNestCount == 0)
        SetNoDialogMenus(1);
    return 0;
}

// Draw once before the optional fade, then redraw when the handler asks.
// Here the handler also sees messages consumed by a widget. Flush pending
// input again when the dialog closes normally.
VA(0x006027a0, 0x29A)
DC_ADDRESS(0x19aef4, 0x208)
MAC_ADDRESS(0x20d9c8, 0x340)  // anchor-global
DC_LOC(645, 141)
int heroWindowManager::DoDialogDraw(heroWindow* dialogWindow,
                                    TDialogHandler dialogFunction,
                                    TDialogHandler dialogDrawFunction,
                                    int bFadeIn)
{
    int endFlag;

    if (iDialogNestCount++ == 0)
        SetNoDialogMenus(0);
    try {
        gbInDialog = 1;
        try {
            SleepAllWindows(true);
            try {
                lastHover = NO_WIDGET_ID;
                if (dialogWindow)
                    AddWindow(dialogWindow, APPEND_PRIORITY, true);
                try {
                    endFlag = 0;
                    message msg;
                    int result;
                    dialogDrawFunction(msg);
                    if (bFadeIn)
                        gpWindowManager->FadeScreen(
                            FADE_FROM_BLACK, DEFAULT_FADE_SPEED, false);
                    gpInputManager->Flush();
                    dialogReturn = DIALOG_RETURN_NONE;
                    while (!endFlag) {
                        PollSound();
                        Process1WindowsMessage();
                        msg = gpInputManager->GetEvent();
                        msg.window = dialogWindow;
                        gpMouseManager->Main(msg);
                        if (dialogWindow
                            && (msg.id != MESSAGE_MOUSE_MOVE
                                || gbSendMouseMoveMessages)) {
                            result = dialogWindow->BroadcastMessage(msg);
                            if (result == MESSAGE_DISPATCH_FORWARD
                                && msg.id == MESSAGE_WIDGET
                                && msg.codeX == widget::WIDGET_END_DIALOG) {
                                dialogReturn = msg.codeY;
                                endFlag = 1;
                            }
                        }
                        msg.window = dialogWindow;
                        result = dialogFunction(msg);
                        if (result == MESSAGE_DISPATCH_FORWARD
                            && msg.id == MESSAGE_WIDGET) {
                            switch (msg.codeX) {
                            case widget::WIDGET_END_DIALOG:
                                endFlag = 1;
                                break;
                            case widget::WIDGET_REDRAW_DIALOG:
                                dialogDrawFunction(msg);
                                break;
                            }
                        }
                    }
                } catch (...) {
                    if (dialogWindow)
                        RemoveWindow(dialogWindow);
                    throw;
                }
                if (dialogWindow)
                    RemoveWindow(dialogWindow);
                gpInputManager->Flush();
            } catch (...) {
                SleepAllWindows(false);
                throw;
            }
            SleepAllWindows(false);
        } catch (...) {
            gbInDialog = 0;
            throw;
        }
        gbInDialog = 0;
    } catch (...) {
        if (--iDialogNestCount == 0)
            SetNoDialogMenus(1);
        throw;
    }
    if (--iDialogNestCount == 0)
        SetNoDialogMenus(1);
    return 0;
}

// A right-button release or either left-button action dismisses a quick
// view. Keep the network active while waiting so it can also close the view.
VA(0x00602a40, 0x188)
DC_ADDRESS(0x19b0fc, 0xf2)
MAC_ADDRESS(0x20dd08, 0x224)
DC_LOC(795, 36)
void heroWindowManager::DoQuickView(heroWindow* window)
{
    gpMouseManager->HidePointer();
    try {
        SleepAllWindows(true);
        try {
            if (window)
                AddWindow(window, APPEND_PRIORITY, true);
            try {
                message msg;
                bool done = false;
                do {
                    PollSound();
                    Process1WindowsMessage();
                    msg = gpInputManager->GetEvent();
                    done = msg.id == MESSAGE_RIGHT_BUTTON_UP
                        || msg.id == MESSAGE_LEFT_BUTTON_DOWN
                        || msg.id == MESSAGE_LEFT_BUTTON_UP;
                    if (gbRemoteOn && pDPlay) {
                        CNetMsgHandler* pump =
                            pDPlay->GetNetMsgHandler();
                        if (pump) {
                            pump->CheckHandleNet(true, NULL);
                            if (pump->GetAbortPopupMsg())
                                done = true;
                        }
                    }
                } while (!done);
            } catch (...) {
                if (window)
                    RemoveWindow(window);
                throw;
            }
            if (window)
                RemoveWindow(window);
        } catch (...) {
            SleepAllWindows(false);
            throw;
        }
        SleepAllWindows(false);
    } catch (...) {
        gpMouseManager->ShowPointer(false);
        throw;
    }
    gpMouseManager->ShowPointer(false);
}

VA(0x00602bd0, 0x7C)
DC_ADDRESS(0x19b230, 0xf8)
MAC_ADDRESS(0x20df2c, 0x9c)
OD_ADDRESS(0x7309b0, 0xaa)
DC_LOC(856, 47)
void heroWindowManager::UpdateScreen(int x, int y, int width, int height)
{
    if (isWaitingForFadeIn)
        return;
    gpMouseManager->Disable();
    PollSound();
    if (x < 0)
        x = 0;
    if (y < 0)
        y = 0;
    if (x + width > SCREEN_WIDTH)
        width = SCREEN_WIDTH - x;
    if (y + height > SCREEN_HEIGHT)
        height = SCREEN_HEIGHT - y;
    BlitToScreenWithPointer(x, y, width, height);
    gpMouseManager->Enable();
    PollSound();
}

// DirectDraw rectangles exclude the right and bottom edges.
DC_ADDRESS(0x19b3c4, 0x2a)
MAC_ADDRESS(0x20dfc8, 0x74)
DC_LOC(964, 10)
void heroWindowManager::BlitToScreenWithPointer(int x, int y, int w, int h)
{
    RECT tempRect;
    if (w <= 0 || h <= 0)
        return;
    tempRect.left = x;
    tempRect.top = y;
    tempRect.right = x + w;
    tempRect.bottom = y + h;
    RobAppBlit(&tempRect);
}

VA(0x00602c50, 0x63)
DC_ADDRESS(0x19b428, 0x66)
MAC_ADDRESS(0x20e03c, 0xb4)
OD_ADDRESS(0x730af0, 0x83)
DC_LOC(1007, 33)
void heroWindowManager::FadeScreen(int inOut, int speed, bool expect_fadein)
{
    if (inOut == FADE_TO_BLACK) {
        if (expect_fadein)
            gpMouseManager->HidePointer();
        FadeToBlack(speed, expect_fadein);
        if (expect_fadein)
            isWaitingForFadeIn = true;
    } else {
        FadeFromBlack(speed);
        if (isWaitingForFadeIn)
            gpMouseManager->ShowPointer(false);
        isWaitingForFadeIn = false;
    }
}

// Generate the next file name and flush input. No image is written.
DC_ADDRESS(0x19b490, 0x2c)
DC_LOC(1051, 21)
void heroWindowManager::ScreenShot()
{
    DATA(0x0068d25c) static int currScreenShot = 1;
    char name[16];
    sprintf(name, "SHOT%04d.PCX", currScreenShot);
    ++currScreenShot;
    gpInputManager->Flush();
}

// Save the visible part of the old image before drawing the new one.
//
// Evidence: all nine SoD callers of 0x730c00 pair it with the eight-frame
// fade at 0x730db0.
VA(0x00602cc0, 0xF2)
DC_ADDRESS(0x19b5c0, 0xaa)
MAC_ADDRESS(0x20e0f0, 0x110) // MAC_ABSTRACTION_FROM(tokens1:bede0a020786,56.9853): restore the DC-proven bitmap Grab overload; Mac 0x20e1e8 expands its map/width/height/pitch forwarding.
DC_LOC(1125, 37)
void heroWindowManager::SaveFizzleSourceX(int startX, int startY, int width,
                                          int height)
{
    if (!bShowIt)
        return;
    if (startX < 0) {
        width += startX;
        startX = 0;
    }
    if (startY < 0) {
        height += startY;
        startY = 0;
    }
    if (startX + width > SCREEN_WIDTH)
        width = SCREEN_WIDTH - startX;
    if (startY + height > SCREEN_HEIGHT)
        height = SCREEN_HEIGHT - startY;

    if (width <= 0 || height <= 0)
        return;
    if (bmpFizzleSource)
        delete bmpFizzleSource;
    bmpFizzleSource = new Bitmap16Bit(width, height);
    bmpFizzleSource->Grab(gpWindowManager->screenBitmap, startX, startY);
}

// Pause color cycling while blending each color component independently.
// The saved source holds the old pixels. Capture the new pixels from the
// screen before the first frame overwrites them.
//
//    frame         0   1   2   3   4   5   6   7   final copy
//    old eighths   8   7   6   5   4   3   2   1       0
//    new eighths   0   1   2   3   4   5   6   7       8
//
// Evidence: Mac keeps BlitToScreenWithPointer at both updates. SoD 3.1
// /Od 0x730db0 records the shift as a local constant.
VA(0x00602dc0, 0x2F7)
DC_ADDRESS(0x19b8fc, 0x2aa)
MAC_ADDRESS(0x20e200, 0x3e0)  // anchor-import + exhaustive tail order
OD_ADDRESS(0x730db0, 0x3b7)
DC_LOC(1314, 122)
void heroWindowManager::FizzleForwardX(int startX, int startY, int width,
                                       int height, int iFadeTime)
{
    const int DEFAULT_FADE_TIME = 33;
    int frame;
    if (!bShowIt)
        return;
    if (startX < 0) {
        width += startX;
        startX = 0;
    }
    if (startY < 0) {
        height += startY;
        startY = 0;
    }
    if (startX + width > SCREEN_WIDTH)
        width = SCREEN_WIDTH - startX;
    if (startY + height > SCREEN_HEIGHT)
        height = SCREEN_HEIGHT - startY;

    if (width <= 0 || height <= 0)
        return;
    int iColorCyclingSave = colorCyclingOn;
    colorCyclingOn = 0;
    if (iFadeTime == USE_DEFAULT_FADE_TIME)
        iFadeTime = DEFAULT_FADE_TIME;

    Bitmap16Bit bmpFizzleTarget(width, height);
    bmpFizzleTarget.Grab(screenBitmap, startX, startY);

    for (frame = 0; frame < 8; frame++) {
        unsigned long next_frame_time = GameTime::Get() + iFadeTime;
        const int FRACTION_BITS = 16;
        const int factor = (frame << FRACTION_BITS) / 8;

        const unsigned short* src = bmpFizzleTarget.GetMap();
        unsigned short* dst = screenBitmap->GetMap(startX, startY);
        const unsigned short* odst = bmpFizzleSource->GetMap();

        for (int y = 0; y < height; y++) {
            unsigned short* d = dst;
            const unsigned short* s = src;
            const unsigned short* od = odst;
            for (int x = 0; x < width; x++) {
                // Original: or (DC name, reserved in standard C++).
                const int oldRed = *od & Bitmap16Bit::red_mask;
                int toRed = *s & Bitmap16Bit::red_mask;
                const int og = *od & Bitmap16Bit::green_mask;
                int toGreen = *s & Bitmap16Bit::green_mask;
                const int oldBlue = *od & Bitmap16Bit::blue_mask;
                int toBlue = *s & Bitmap16Bit::blue_mask;
                const int outRed =
                    ((toRed - oldRed) * factor >> FRACTION_BITS) + oldRed;
                const int outGreen =
                    ((toGreen - og) * factor >> FRACTION_BITS) + og;
                const int outBlue =
                    ((toBlue - oldBlue) * factor >> FRACTION_BITS) + oldBlue;
                *d = static_cast<unsigned short>(
                    (outRed & Bitmap16Bit::red_mask)
                    | (outGreen & Bitmap16Bit::green_mask)
                    | (outBlue & Bitmap16Bit::blue_mask));
                d++;
                s++;
                od++;
            }
        // Each bitmap has its own pitch in bytes.
            dst = reinterpret_cast<unsigned short*>(
                reinterpret_cast<unsigned char*>(dst) + screenBitmap->GetPitch());
            src = reinterpret_cast<const unsigned short*>(
                reinterpret_cast<const unsigned char*>(src) + bmpFizzleTarget.GetPitch());
            odst = reinterpret_cast<const unsigned short*>(
                reinterpret_cast<const unsigned char*>(odst) + bmpFizzleSource->GetPitch());
        }

        PollSound();
        BlitToScreenWithPointer(startX, startY, width, height);
        GameTime::DelayTil(next_frame_time);
    }

    bmpFizzleTarget.Draw(0, 0, width, height, screenBitmap,
                     startX, startY, false);
    BlitToScreenWithPointer(startX, startY, width, height);

    colorCyclingOn = iColorCyclingSave;
    ReleaseFizzleSource();
}

VA(0x006030c0, 0x19)
DC_ADDRESS(0x19bba8, 0x2c)
MAC_ADDRESS(0x20e5e0, 0x54)
OD_ADDRESS(0x731260, 0x53)
DC_LOC(1447, 6)
void heroWindowManager::ReleaseFizzleSource()
{
    if (bmpFizzleSource)
        delete bmpFizzleSource;
    bmpFizzleSource = NULL;
}

DC_ADDRESS(0x19bbd4, 0x80)
DC_LOC(1455, 6)
void heroWindowManager::NextFlashFrame(int startX, int startY, int width,
                                      int height, int iFadeTime)
{
    unsigned long next_frame_time = GameTime::Get() + iFadeTime;
    PollSound();
    BlitToScreenWithPointer(startX, startY, width, height);
    GameTime::DelayTil(next_frame_time);
}

// Dead in retail (never called; SoD 3.1 /Od 0x731330, unconfirmed in
// Complete): alternate the two images three times, ending on the saved
// source. The default interval is 100 milliseconds.
DC_ADDRESS(0x19bc54, 0x1d2)
OD_ADDRESS(0x731330, 0x28f)
DC_LOC(1463, 71)
void heroWindowManager::Flash(int startX, int startY, int width, int height,
                             int iFadeTime)
{
    const int DEFAULT_FADE_TIME = 100;
    if (!bShowIt)
        return;
    if (startX < 0) {
        width += startX;
        startX = 0;
    }
    if (startY < 0) {
        height += startY;
        startY = 0;
    }
    if (startX + width > SCREEN_WIDTH)
        width = SCREEN_WIDTH - startX;
    if (startY + height > SCREEN_HEIGHT)
        height = SCREEN_HEIGHT - startY;
    if (width <= 0 || height <= 0)
        return;
    int iColorCyclingSave = colorCyclingOn;
    colorCyclingOn = 0;
    if (iFadeTime == USE_DEFAULT_FADE_TIME)
        iFadeTime = DEFAULT_FADE_TIME;
    Bitmap16Bit bmpFizzleTarget(width, height);
    bmpFizzleTarget.Grab(screenBitmap, startX, startY);
    NextFlashFrame(startX, startY, width, height, iFadeTime);
    bmpFizzleSource->Draw(0, 0, width, height, screenBitmap, startX, startY, false);
    NextFlashFrame(startX, startY, width, height, iFadeTime);
    bmpFizzleTarget.Draw(0, 0, width, height, screenBitmap, startX, startY, false);
    NextFlashFrame(startX, startY, width, height, iFadeTime);
    bmpFizzleSource->Draw(0, 0, width, height, screenBitmap, startX, startY, false);
    NextFlashFrame(startX, startY, width, height, iFadeTime);
    bmpFizzleTarget.Draw(0, 0, width, height, screenBitmap, startX, startY, false);
    NextFlashFrame(startX, startY, width, height, iFadeTime);
    bmpFizzleSource->Draw(0, 0, width, height, screenBitmap, startX, startY, false);
    BlitToScreenWithPointer(startX, startY, width, height);
    colorCyclingOn = iColorCyclingSave;
    ReleaseFizzleSource();
}

// Dead in retail (never called; SoD 3.1 /Od 0x731670, unconfirmed in
// Complete): blend an indexed bitmap into a saved copy of the destination.
// For transparent blits, skip pixels with palette index zero.
//
// Evidence: SoD reads the masks in red, green, blue order at 0x8217e4,
// 0x8217dc and 0x8217e0, as in FizzleForwardX.
DC_ADDRESS(0x19be28, 0x394)
OD_ADDRESS(0x731670, 0x5b7)
DC_LOC(1545, 154)
void heroWindowManager::FadeBlit(int sx, int sy, int sw, int sh,
                                 const Bitmap816* src_bmp, int dx, int dy,
                                 bool tblit, int nframes, int period)
{
    if (dx < 0) {
        sx += -dx;
        sw -= -dx;
        dx = 0;
    }
    if (dy < 0) {
        sy += -dy;
        sh -= -dy;
        dy = 0;
    }
    if (dx + sw > screenBitmap->GetWidth())
        sw = screenBitmap->GetWidth() - dx;
    if (dy + sh > screenBitmap->GetHeight())
        // Retail bug: bottom clipping uses the screen width for the height.
        sh = screenBitmap->GetWidth() - dy;
    if (sw <= 0 || sh <= 0)
        return;

    Bitmap16Bit saved_dest(sw, sh);
    saved_dest.Grab(screenBitmap, dx, dy);
    const unsigned short* spal = src_bmp->GetPalette().Palette;
    for (int frame = 1; frame <= nframes; ++frame) {
        unsigned long next_frame_time = GameTime::Get() + period;
        const int shift = 16;
        const int factor = (frame << shift) / nframes;
        const unsigned char* src = src_bmp->GetMap(sx, sy);
        unsigned short* dst = screenBitmap->GetMap(dx, dy);
        const unsigned short* odst = saved_dest.GetMap();
        if (tblit) {
            for (int y = 0; y < sh; ++y) {
                unsigned short* d = dst;
                const unsigned char* s = src;
                const unsigned short* od = odst;
                for (int x = 0; x < sw; ++x) {
                    if (*s) {
                        unsigned short color = spal[*s];
                        const int oldRed = *od & Bitmap16Bit::red_mask;
                        int red = color & Bitmap16Bit::red_mask;
                        const int og = *od & Bitmap16Bit::green_mask;
                        int green = color & Bitmap16Bit::green_mask;
                        const int oldBlue = *od & Bitmap16Bit::blue_mask;
                        int blue = color & Bitmap16Bit::blue_mask;
                        int newRed = ((red - oldRed) * factor >> shift) + oldRed;
                        int newGreen = ((green - og) * factor >> shift) + og;
                        int newBlue = ((blue - oldBlue) * factor >> shift) + oldBlue;
                        *d = static_cast<unsigned short>(
                            (newRed & Bitmap16Bit::red_mask)
                            | (newGreen & Bitmap16Bit::green_mask)
                            | (newBlue & Bitmap16Bit::blue_mask));
                    }
                    ++d;
                    ++s;
                    ++od;
                }
                dst = reinterpret_cast<unsigned short*>(
                    reinterpret_cast<unsigned char*>(dst) + screenBitmap->GetPitch());
                src += src_bmp->GetPitch();
                odst = reinterpret_cast<const unsigned short*>(
                    reinterpret_cast<const unsigned char*>(odst) + saved_dest.GetPitch());
            }
        } else {
            for (int y = 0; y < sh; ++y) {
                unsigned short* d = dst;
                const unsigned char* s = src;
                const unsigned short* od = odst;
                for (int x = 0; x < sw; ++x) {
                    unsigned short color = spal[*s];
                    const int oldRed = *od & Bitmap16Bit::red_mask;
                    int red = color & Bitmap16Bit::red_mask;
                    const int og = *od & Bitmap16Bit::green_mask;
                    int green = color & Bitmap16Bit::green_mask;
                    const int oldBlue = *od & Bitmap16Bit::blue_mask;
                    int blue = color & Bitmap16Bit::blue_mask;
                    int newRed = ((red - oldRed) * factor >> shift) + oldRed;
                    int newGreen = ((green - og) * factor >> shift) + og;
                    int newBlue = ((blue - oldBlue) * factor >> shift) + oldBlue;
                    *d = static_cast<unsigned short>(
                        (newRed & Bitmap16Bit::red_mask)
                        | (newGreen & Bitmap16Bit::green_mask)
                        | (newBlue & Bitmap16Bit::blue_mask));
                    ++d;
                    ++s;
                    ++od;
                }
                dst = reinterpret_cast<unsigned short*>(
                    reinterpret_cast<unsigned char*>(dst) + screenBitmap->GetPitch());
                src += src_bmp->GetPitch();
                odst = reinterpret_cast<const unsigned short*>(
                    reinterpret_cast<const unsigned char*>(odst) + saved_dest.GetPitch());
            }
        }
        UpdateScreen(dx, dy, sw, sh);
        GameTime::DelayTil(next_frame_time);
    }
}

// Both fades use fixed 50 ms steps regardless of speed. If a frame takes
// longer, skip to the final image. The masks cover two pixels at a time.
// Mask again after the shift to prevent color bits crossing into a neighbor.
//
//                  shift 0   shift 1    shift 2
//    fade out        full ---> half ---> quarter ---> black
//    fade in         full <--- half <--- quarter <--- black
//                     ^
//             final copy on fade-in
//
// When a fade-in follows, put the original image back in the drawing
// buffer while the display stays black.
VA(0x006030e0, 0x1F9)
DC_ADDRESS(0x19c1bc, 0x1fa)
MAC_ADDRESS(0x20e634, 0x444) // MAC_ABSTRACTION_FROM(tokens1:a24615a82ad2,6.7766): restore bitmap Grab/Draw wrappers; Mac 0x20e6a8/0x20e7b8 and 0x20e8c8/0x20ea54 expand them in its separate fade paths.
DC_LOC(1707, 150)
void heroWindowManager::FadeToBlack(int speed, bool expect_fadein)
{
    const int FADE_PERIOD = 50;
    const int FADE_STEPS = 3;
    const unsigned int red_mask_2 = Bitmap16Bit::red_mask | (Bitmap16Bit::red_mask << 16);
    const unsigned int green_mask_2 = Bitmap16Bit::green_mask | (Bitmap16Bit::green_mask << 16);
    const unsigned int blue_mask_2 = Bitmap16Bit::blue_mask | (Bitmap16Bit::blue_mask << 16);
    Bitmap16Bit bmpFadeSource(SCREEN_WIDTH, SCREEN_HEIGHT);
    bmpFadeSource.Grab(screenBitmap, 0, 0);

    gpMouseManager->Disable();

    for (int shift = 0; shift < FADE_STEPS; shift++) {
        unsigned long next_fade_time = GameTime::Get() + FADE_PERIOD;
        unsigned long time1 = GameTime::Get();
        unsigned int* dst = reinterpret_cast<unsigned int*>(
            screenBitmap->GetMap());
        const unsigned int* src = reinterpret_cast<const unsigned int*>(
            bmpFadeSource.GetMap());
        for (int y = 0; y < SCREEN_HEIGHT; y++) {
            unsigned int* pixelDst = dst;
            const unsigned int* pixelSrc = src;
            for (int x = 0; x < SCREEN_WIDTH / 2; x++) {
                const unsigned int r = (*pixelSrc & red_mask_2) >> shift;
                const unsigned int g = (*pixelSrc & green_mask_2) >> shift;
                const unsigned int b = (*pixelSrc & blue_mask_2) >> shift;
                *pixelDst = (r & red_mask_2) | (g & green_mask_2)
                    | (b & blue_mask_2);
                pixelDst++;
                pixelSrc++;
            }
            dst = reinterpret_cast<unsigned int*>(
                reinterpret_cast<unsigned char*>(dst) + screenBitmap->GetPitch());
            src = reinterpret_cast<const unsigned int*>(
                reinterpret_cast<const unsigned char*>(src) + bmpFadeSource.GetPitch());
        }
        BlitToScreenWithPointer(0, 0, SCREEN_WIDTH,
                                SCREEN_HEIGHT);
        unsigned long time2 = GameTime::Get();
        if (time2 - time1 > FADE_PERIOD)
            break;
        GameTime::DelayTil(next_fade_time);
    }

    screenBitmap->FillRect(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, 0);
    BlitToScreenWithPointer(0, 0, SCREEN_WIDTH,
                            SCREEN_HEIGHT);
    if (expect_fadein) {
        bmpFadeSource.Draw(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT,
                           screenBitmap, 0, 0, false);
    }
}

// Restore quarter and half brightness in turn, then copy the undimmed
// image back to the display.
//
// Evidence: DC records separate row and pixel pointers with the source
// read-only. SoD 3.1 /Od 0x732140 has two distinct clock reads.
VA(0x006032e0, 0x1E5)
DC_ADDRESS(0x19c3b8, 0x230)
MAC_ADDRESS(0x20ea78, 0x26c)  // anchor-caller
DC_LOC(1866, 155)
void heroWindowManager::FadeFromBlack(int speed)
{
    const int FADE_PERIOD = 50;
    const int FADE_STEPS = 3;
    const unsigned int red_mask_2 = Bitmap16Bit::red_mask | (Bitmap16Bit::red_mask << 16);
    const unsigned int green_mask_2 = Bitmap16Bit::green_mask | (Bitmap16Bit::green_mask << 16);
    const unsigned int blue_mask_2 = Bitmap16Bit::blue_mask | (Bitmap16Bit::blue_mask << 16);
    Bitmap16Bit bmpFadeSource(SCREEN_WIDTH, SCREEN_HEIGHT);
    bmpFadeSource.Grab(screenBitmap, 0, 0);

    for (int shift = FADE_STEPS - 1; shift > 0; shift--) {
        unsigned long next_fade_time = GameTime::Get() + FADE_PERIOD;
        unsigned long time1 = GameTime::Get();
        unsigned int* dst = reinterpret_cast<unsigned int*>(
            screenBitmap->GetMap());
        const unsigned int* src = reinterpret_cast<const unsigned int*>(
            bmpFadeSource.GetMap());
        for (int y = 0; y < SCREEN_HEIGHT; y++) {
            unsigned int* pixelDst = dst;
            const unsigned int* pixelSrc = src;
            for (int x = 0; x < SCREEN_WIDTH / 2; x++) {
                const unsigned int r = (*pixelSrc & red_mask_2) >> shift;
                const unsigned int g = (*pixelSrc & green_mask_2) >> shift;
                const unsigned int b = (*pixelSrc & blue_mask_2) >> shift;
                *pixelDst = (r & red_mask_2) | (g & green_mask_2)
                    | (b & blue_mask_2);
                pixelDst++;
                pixelSrc++;
            }
            dst = reinterpret_cast<unsigned int*>(
                reinterpret_cast<unsigned char*>(dst) + screenBitmap->GetPitch());
            src = reinterpret_cast<const unsigned int*>(
                reinterpret_cast<const unsigned char*>(src) + bmpFadeSource.GetPitch());
        }
        BlitToScreenWithPointer(0, 0, SCREEN_WIDTH,
                                SCREEN_HEIGHT);
        unsigned long time2 = GameTime::Get();
        if (time2 - time1 > FADE_PERIOD)
            break;
        GameTime::DelayTil(next_fade_time);
    }

    bmpFadeSource.Draw(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT,
                  screenBitmap, 0, 0, false);
    BlitToScreenWithPointer(0, 0, SCREEN_WIDTH,
                            SCREEN_HEIGHT);
}

// Put the top window to sleep first and wake it last.
//
// Evidence: Mac retains the calls on entry, normal exit and exceptional
// exit. The private method fits the SoD 3.1 jump table.
MAC_ADDRESS(0x20ece4, 0x70)
void heroWindowManager::SleepAllWindows(bool sleep)
{
    heroWindow* window;
    if (sleep) {
        for (window = tailWindow; window; window = window->prevWindow)
            window->Sleep(true);
    } else {
        for (window = headWindow; window; window = window->nextWindow)
            window->Sleep(false);
    }
}
