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

// DC gbInDialog and gbSendMouseMoveMessages; the nest counter is retail-only.
// Defined with a zero: retail lays it out behind winmgr's walk-ordered
// .bss (docs/vc6/data-layout.md).
DATA(0x006aad20) int g_dialogNestCount = 0;


// Original ScreenLimits/NullLimits, DC winmgr.cpp:54/56. Retail startup
// 0x602110/0x602140 constructs these immediately before the manager ctor.
// NullLimits is the empty accumulator copied by combat drawing callers.
DATA(0x006aad00) const SLimitData heroWindowManager::ScreenLimits(0, 0, 799, 599);
DATA(0x006aace8) const SLimitData heroWindowManager::NullLimits(799, 599, 0, 0);

VA(0x00602170, 0x38)
DC_ADDRESS(0x19a7ec, 0x54)
MAC_ADDRESS(0x20d13c, 0x6c)
DC_LOC(66, 24)
heroWindowManager::heroWindowManager()
{
    status = 0;
    activeWindow = NULL;
    lastActive = NULL;
    tailWindow = NULL;
    headWindow = NULL;
    screenBitmap = NULL;
    colorCyclingOn = 0;
    bmpFizzleSource = NULL;
    lastHover = -1;
    dialogReturn = -1;
    isWaitingForFadeIn = false;
}

VA(0x006021b0, 0x114)
DC_ADDRESS(0x19a840, 0x11a)
MAC_ADDRESS(0x20d1a8, 0x10c)
DC_LOC(101, 29)
int heroWindowManager::Open(int newPriority)
{
    InitVideo();

    screenBitmap = new Bitmap16Bit(0, 0);
    if (screenBitmap == NULL)
        MemError();

    // DC winmgr.cpp:112 calls these four InitWin accessors.
    screenBitmap->reference(InitWin.GetWidth(), InitWin.GetHeight(),
                            InitWin.GetPitch(), InitWin.GetMap(0, 0));
    screenBitmap->FillRect(0, 0, WINDOW_SCREEN_WIDTH, WINDOW_SCREEN_HEIGHT, 0);

    RECT tempRect;
    tempRect.left = 0;
    tempRect.top = 0;
    tempRect.right = WINDOW_SCREEN_WIDTH;
    tempRect.bottom = WINDOW_SCREEN_HEIGHT;
    RobAppBlit(&tempRect);

    gpMouseManager->SetPointer(0, mouseManager::DEFAULT_SET);
    gpMouseManager->ShowPointer(true);

    priority = newPriority;
    id = 32;
    status = STATUS_ACTIVE;
    strcpy(cMgrName,
           DATA_COMPGEN(0x0068d260, heroWindowManagerName,
                        "heroWindowManager"));
    return 0;
}

VA(0x006022d0, 0x46)
DC_ADDRESS(0x19a95c, 0x62)
MAC_ADDRESS(0x20d2b4, 0xac)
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
    status = 0;
}

VA(0x00602320, 0x36)
DC_ADDRESS(0x19a9c0, 0x46)
MAC_ADDRESS(0x20d360, 0x78)
DC_LOC(181, 23)
int heroWindowManager::Main(message& msg)
{
    int result = 0;

    for (heroWindow* w = tailWindow; w; w = w->prevWindow) {
        if (w->m_sleepCount > 0)
            continue;
        result = w->BroadcastMessage(msg);
        if (result > 0 && result <= MESSAGE_DISPATCH_FORWARD)
            break;
    }
    return result;
}

VA(0x00602360, 0x10)
DC_ADDRESS(0x19aa08, 0x16)
MAC_ADDRESS(0x20d3d8, 0x2c)
DC_LOC(216, 4)
int heroWindowManager::ConvertToHover(message& msg)
{
    return Main(msg);
}

VA(0x00602370, 0x3B)
DC_ADDRESS(0x19aa20, 0x44)
MAC_ADDRESS(0x20d404, 0x64)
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

// update is forwarded directly to the virtual window opener.
VA(0x006023b0, 0xE7)
DC_ADDRESS(0x19aa64, 0x1b0)
MAC_ADDRESS(0x20d468, 0x154)
DC_LOC(267, 99)
void heroWindowManager::AddWindow(heroWindow* newWindow, int newPriority,
                                  bool update)
{
    heroWindow* at = tailWindow;

    if (newWindow->type & heroWindow::BACKDROP) {
        newPriority = 0;
    } else {
        if (newPriority == -1) {
            if (!tailWindow)
                newPriority = 0;
            else
                newPriority = tailWindow->priority + 1;
        }
        if (newPriority != 0 && !headWindow)
            return;
    }

    if (newWindow->Open(newPriority, update))
        return;

    while (at && at->priority > newPriority)
        at = at->prevWindow;

    if (!at) {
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
        heroWindow* prev = killWindow->prevWindow;
        if (prev)
            prev->nextWindow = killWindow->nextWindow;
        heroWindow* next = killWindow->nextWindow;
        if (next)
            next->prevWindow = killWindow->prevWindow;
    }
    if (activeWindow == killWindow)
        activeWindow = NULL;
    lastActive = activeWindow ? activeWindow : tailWindow;
}

// FOUR try levels, each re-running one cleanup and rethrowing. Innermost
// first they are: RemoveWindow, the SleepAllWidgets(0) walk, gbInDialog =
// 0, and the nest-count decrement.
VA(0x00602520, 0x280)
DC_ADDRESS(0x19ad18, 0x1dc)
MAC_ADDRESS(0x20d6c0, 0x308)  // anchor-global
DC_LOC(461, 179)
int heroWindowManager::DoDialog(heroWindow* dialogWindow,
                                TDialogHandler dialogFunction, int bFadeIn)
{
    int endFlag;

    if (g_dialogNestCount++ == 0)
        SetNoDialogMenus(0);
    try {
        gbInDialog = 1;
        try {
            sleepAllWindows(true);
            try {
                lastHover = -1;
                if (dialogWindow)
                    AddWindow(dialogWindow, -1, true);
                try {
                    if (bFadeIn)
                        gpWindowManager->FadeScreen(0, 4, false);
                    gpInputManager->Flush();
                    message msg;
                    dialogReturn = -1;
                    endFlag = 0;
                    msg.id = 0;
                    msg.codeX = 0;
                    msg.codeY = 0;
                    msg.qualifier = 0;
                    msg.mouseX = 0;
                    msg.mouseY = 0;
                    msg.extra = 0;
                    msg.window = NULL;
                    while (!endFlag) {
                        PollSound();
                        Process1WindowsMessage();
                        msg = gpInputManager->GetEvent();
                        msg.window = dialogWindow;
                        gpMouseManager->Main(msg);
                        if (dialogWindow
                            && (msg.id != MESSAGE_MOUSE_MOVE
                                || gbSendMouseMoveMessages)) {
                            int result = dialogWindow->BroadcastMessage(msg);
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
                        if (dialogFunction(msg) == MESSAGE_DISPATCH_FORWARD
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
                sleepAllWindows(false);
                throw;
            }
            sleepAllWindows(false);
        } catch (...) {
            gbInDialog = 0;
            throw;
        }
        gbInDialog = 0;
    } catch (...) {
        if (--g_dialogNestCount == 0)
            SetNoDialogMenus(1);
        throw;
    }
    if (--g_dialogNestCount == 0)
        SetNoDialogMenus(1);
    return 0;
}

// DoDialog's sibling, with the same four try levels. Four deliberate
// divergences from DoDialog: the draw callback runs once before the fade;
// the window's CONSUME verdict does NOT short-circuit the handler; the
// level-2 body flushes the input queue after RemoveWindow; and the
// handler's verdict is a two-case SWITCH, not an if/else chain.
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

    if (g_dialogNestCount++ == 0)
        SetNoDialogMenus(0);
    try {
        gbInDialog = 1;
        try {
            sleepAllWindows(true);
            try {
                lastHover = -1;
                if (dialogWindow)
                    AddWindow(dialogWindow, -1, true);
                try {
                    message msg;
                    endFlag = 0;
                    msg.id = 0;
                    msg.codeX = 0;
                    msg.codeY = 0;
                    msg.qualifier = 0;
                    msg.mouseX = 0;
                    msg.mouseY = 0;
                    msg.extra = 0;
                    msg.window = NULL;
                    dialogDrawFunction(msg);
                    if (bFadeIn)
                        gpWindowManager->FadeScreen(0, 4, false);
                    gpInputManager->Flush();
                    dialogReturn = -1;
                    while (!endFlag) {
                        PollSound();
                        Process1WindowsMessage();
                        msg = gpInputManager->GetEvent();
                        msg.window = dialogWindow;
                        gpMouseManager->Main(msg);
                        if (dialogWindow
                            && (msg.id != MESSAGE_MOUSE_MOVE
                                || gbSendMouseMoveMessages)) {
                            if (dialogWindow->BroadcastMessage(msg)
                                    == MESSAGE_DISPATCH_FORWARD
                                && msg.id == MESSAGE_WIDGET
                                && msg.codeX == widget::WIDGET_END_DIALOG) {
                                dialogReturn = msg.codeY;
                                endFlag = 1;
                            }
                        }
                        msg.window = dialogWindow;
                        if (dialogFunction(msg) == MESSAGE_DISPATCH_FORWARD
                            && msg.id == MESSAGE_WIDGET) {
                            switch (msg.codeX) {
                            case widget::WIDGET_END_DIALOG:
                                endFlag = 1;
                                break;
                            case widget::WIDGET_RETURN_32:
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
                sleepAllWindows(false);
                throw;
            }
            sleepAllWindows(false);
        } catch (...) {
            gbInDialog = 0;
            throw;
        }
        gbInDialog = 0;
    } catch (...) {
        if (--g_dialogNestCount == 0)
            SetNoDialogMenus(1);
        throw;
    }
    if (--g_dialogNestCount == 0)
        SetNoDialogMenus(1);
    return 0;
}

VA(0x00602a40, 0x188)
DC_ADDRESS(0x19b0fc, 0xf2)
MAC_ADDRESS(0x20dd08, 0x224)
DC_LOC(795, 36)
void heroWindowManager::DoQuickView(heroWindow* window)
{
    gpMouseManager->HidePointer();
    try {
        sleepAllWindows(true);
        try {
            if (window)
                AddWindow(window, -1, true);
            try {
                for (;;) {
                    message msg;
                    PollSound();
                    Process1WindowsMessage();
                    msg = gpInputManager->GetEvent();
                    bool done =
                        msg.id == MESSAGE_RIGHT_BUTTON_UP
                        || msg.id == MESSAGE_LEFT_BUTTON_DOWN
                        || msg.id == MESSAGE_LEFT_BUTTON_UP;
                    if (gbRemoteOn && pDPlay) {
                        CNetMsgHandler* pump =
                            pDPlay->GetNetMsgHandler();
                        if (pump) {
                            pump->CheckHandleNet(true, NULL);
                            if (pump->GetAbortPopupMsg())
                                break;
                        }
                    }
                    if (done)
                        break;
                }
            } catch (...) {
                if (window)
                    RemoveWindow(window);
                throw;
            }
            if (window)
                RemoveWindow(window);
        } catch (...) {
            sleepAllWindows(false);
            throw;
        }
        sleepAllWindows(false);
    } catch (...) {
        gpMouseManager->ShowPointer(false);
        throw;
    }
    gpMouseManager->ShowPointer(false);
}

VA(0x00602bd0, 0x7C)
DC_ADDRESS(0x19b230, 0xf8)
MAC_ADDRESS(0x20df2c, 0x9c)
DC_LOC(856, 47)
void heroWindowManager::UpdateScreen(int x, int y, int width, int height)
{
    if (isWaitingForFadeIn)
        return;
    gpMouseManager->Disable();  // DC 0x19b280; no mutation in release.
    PollSound();
    if (x < 0)
        x = 0;
    if (y < 0)
        y = 0;
    if (x + width > WINDOW_SCREEN_WIDTH)
        width = WINDOW_SCREEN_WIDTH - x;
    if (y + height > WINDOW_SCREEN_HEIGHT)
        height = WINDOW_SCREEN_HEIGHT - y;
    BlitToScreenWithPointer(x, y, width, height);
    gpMouseManager->Enable();  // DC winmgr.cpp:899.
    PollSound();
}

// Inlined in UpdateScreen, FadeToBlack and FadeIn, which call RobAppBlit.
// The older DC DDAppBlit(const RECT&) null/global-mdr1 wrapper is
// console-only.
DC_ADDRESS(0x19b3c4, 0x2a)
MAC_ADDRESS(0x20dfc8, 0x74)
DC_LOC(964, 10)
void heroWindowManager::BlitToScreenWithPointer(int x, int y, int w, int h)
{
    RECT tempRect;
    if (w > 0 && h > 0) {
        tempRect.left = x;
        tempRect.top = y;
        tempRect.right = x + w;
        tempRect.bottom = y + h;
        RobAppBlit(&tempRect);
    }
}

VA(0x00602c50, 0x63)
DC_ADDRESS(0x19b428, 0x66)
MAC_ADDRESS(0x20e03c, 0xb4)
DC_LOC(1007, 33)
void heroWindowManager::FadeScreen(int inOut, int speed, bool expect_fadein)
{
    if (inOut == 1) {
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

// DC release retains only the counter/name and input flush; it emits no image
// export call. Preserve that observed operation without inventing an exporter
// or assigning an unproven Complete address to the counter.
DC_ADDRESS(0x19b490, 0x2c)
DC_LOC(1051, 21)
void heroWindowManager::ScreenShot()
{
    // 1 in Dreamcast's .data (3:0x1fc74) and in retail's (0x68d25c, ahead of
    // the object's first literal).
    DATA(0x0068d25c) static int currScreenShot = 1;
    char name[16];
    sprintf(name, "SHOT%04d.PCX", currScreenShot);
    ++currScreenShot;
    gpInputManager->Flush();
}

// The ordinary non-X interface shares the saved bitmap with the X family;
// no distinct Complete body is claimed.
DC_ADDRESS(0x19b4bc, 0x104)
DC_LOC(1085, 37)
void heroWindowManager::SaveFizzleSource(int startX, int startY, int width, int height)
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
    if (startX + width > WINDOW_SCREEN_WIDTH)
        width = WINDOW_SCREEN_WIDTH - startX;
    if (startY + height > WINDOW_SCREEN_HEIGHT)
        height = WINDOW_SCREEN_HEIGHT - startY;
    if (width <= 0 || height <= 0)
        return;
    if (bmpFizzleSource)
        delete bmpFizzleSource;
    bmpFizzleSource = new Bitmap16Bit(width, height);
    bmpFizzleSource->Grab(gpWindowManager->screenBitmap, startX, startY);
}

VA(0x00602cc0, 0xF2)
DC_ADDRESS(0x19b5c0, 0xaa)
MAC_ADDRESS(0x20e0f0, 0x110) // MAC_ABSTRACTION_FROM(tokens1:bede0a020786,56.9853): restore the DC-proven bitmap Grab overload; Mac 0x20e1e8 expands its map/width/height/pitch forwarding.
DC_LOC(1125, 37)
void heroWindowManager::SaveFizzleSourceX(int startX, int startY, int width,
                                          int height)
{
    if (bShowIt) {
        if (startX < 0) {
            width += startX;
            startX = 0;
        }
        if (startY < 0) {
            height += startY;
            startY = 0;
        }
        if (startX + width > WINDOW_SCREEN_WIDTH)
            width = WINDOW_SCREEN_WIDTH - startX;
        if (startY + height > WINDOW_SCREEN_HEIGHT)
            height = WINDOW_SCREEN_HEIGHT - startY;

        if (width > 0 && height > 0) {
            delete bmpFizzleSource;
            bmpFizzleSource = new Bitmap16Bit(width, height);
            bmpFizzleSource->Grab(gpWindowManager->screenBitmap,
                                    startX, startY);
        }
    }
}

// DC proves four frames and a 10ms default for this non-X operation. The
// retained X interface independently has eight frames and a 33ms default.
DC_ADDRESS(0x19b66c, 0x28e)
DC_LOC(1194, 117)
void heroWindowManager::FizzleForward(int startX, int startY, int width,
                                     int height, int iFadeTime)
{
    const int DEFAULT_FADE_TIME = 10;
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
    if (startX + width > WINDOW_SCREEN_WIDTH)
        width = WINDOW_SCREEN_WIDTH - startX;
    if (startY + height > WINDOW_SCREEN_HEIGHT)
        height = WINDOW_SCREEN_HEIGHT - startY;
    if (width <= 0 || height <= 0)
        return;
    int iColorCyclingSave = colorCyclingOn;
    colorCyclingOn = 0;
    if (iFadeTime == -1)
        iFadeTime = DEFAULT_FADE_TIME;
    Bitmap16Bit bmpFizzleTarget(width, height);
    bmpFizzleTarget.Grab(screenBitmap, startX, startY);
    for (int frame = 0; frame < 4; ++frame) {
        unsigned long next_frame_time = GameTime::Get() + iFadeTime;
        const int factor = (frame << 16) / 4;
        const unsigned short* src = bmpFizzleTarget.GetMap(0, 0);
        unsigned short* dst = screenBitmap->GetMap(startX, startY);
        const unsigned short* odst = bmpFizzleSource->GetMap(0, 0);
        for (int y = 0; y < height; ++y) {
            unsigned short* d = dst;
            const unsigned short* s = src;
            const unsigned short* od = odst;
            for (int x = 0; x < width; ++x) {
                const int oldRed = *od & Bitmap16Bit::blue_mask;
                const int red = *s & Bitmap16Bit::blue_mask;
                const int oldGreen = *od & Bitmap16Bit::green_mask;
                const int green = *s & Bitmap16Bit::green_mask;
                const int oldBlue = *od & Bitmap16Bit::red_mask;
                const int blue = *s & Bitmap16Bit::red_mask;
                *d = static_cast<unsigned short>(
                    ((((red - oldRed) * factor >> 16) + oldRed) & Bitmap16Bit::blue_mask)
                    | ((((green - oldGreen) * factor >> 16) + oldGreen) & Bitmap16Bit::green_mask)
                    | ((((blue - oldBlue) * factor >> 16) + oldBlue) & Bitmap16Bit::red_mask));
                ++d;
                ++s;
                ++od;
            }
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
    bmpFizzleTarget.Draw(0, 0, width, height, screenBitmap, startX, startY, false);
    BlitToScreenWithPointer(startX, startY, width, height);
    colorCyclingOn = iColorCyclingSave;
    ReleaseFizzleSource();
}

// E:\gamedcs\winmgr.cpp:1314. Cross-fade the saved fizzle source forward
// into the live screen over eight frames, then blit the destination in whole.

// Each frame interpolates the three 16-bit colour channels separately with a
// 16.16 fraction: `alpha = (frame << 16) / 8`, and per channel
// `((b & M) - (a & M)) * alpha >> 16) + (a & M)` re-masked with M. The three
// results are OR'd red | green | blue - retail evaluates the operands
// right-to-left (the blue channel's arithmetic comes first) and combines them
// left-associatively, which is what that spelling produces.

// The row pointers step by byte pitch. The manager disables colour cycling
// for the whole fade and restores it with the saved source.

// Mac retains BlitToScreenWithPointer at both update sites; inlined here.
//
// SoD 3.1 /Od 0x730db0 form: frame declared second, the early returns and
// the 16.16 fraction's shift as a named constant in the frame loop.
VA(0x00602dc0, 0x2F7)
DC_ADDRESS(0x19b8fc, 0x2aa)
MAC_ADDRESS(0x20e200, 0x3e0)  // anchor-import + exhaustive tail order
DC_LOC(1314, 122)
void heroWindowManager::FizzleForwardX(int startX, int startY, int width,
                                       int height, int iFadeTime)
{
    // DC locals: DEFAULT_FADE_TIME and factor are const int; src/odst
    // are read-only row pointers. Target, screen, then source are
    // initialized in that order. DC 1389..1394 reads the old/new red,
    // green, then blue channels; 1396..1402 interpolates and combines them
    // in that order.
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
    if (startX + width > WINDOW_SCREEN_WIDTH)
        width = WINDOW_SCREEN_WIDTH - startX;
    if (startY + height > WINDOW_SCREEN_HEIGHT)
        height = WINDOW_SCREEN_HEIGHT - startY;

    if (width <= 0 || height <= 0)
        return;
    int iColorCyclingSave = colorCyclingOn;
    colorCyclingOn = 0;
    if (iFadeTime == -1)
        iFadeTime = DEFAULT_FADE_TIME;

    Bitmap16Bit bmpFizzleTarget(width, height);
    bmpFizzleTarget.Grab(screenBitmap, startX, startY);

    for (frame = 0; frame < 8; frame++) {
        unsigned long next_frame_time = GameTime::Get() + iFadeTime;
        const int FRACTION_BITS = 16;
        const int factor = (frame << FRACTION_BITS) / 8;

        const unsigned short* src = bmpFizzleTarget.GetMap(0, 0);
        unsigned short* dst = screenBitmap->GetMap(startX, startY);
        const unsigned short* odst = bmpFizzleSource->GetMap(0, 0);

        for (int y = 0; y < height; y++) {
            unsigned short* d = dst;
            const unsigned short* s = src;
            const unsigned short* od = odst;
            for (int x = 0; x < width; x++) {
                int fromRed = *od & Bitmap16Bit::red_mask;
                int toRed = *s & Bitmap16Bit::red_mask;
                int fromGreen = *od & Bitmap16Bit::green_mask;
                int toGreen = *s & Bitmap16Bit::green_mask;
                int fromBlue = *od & Bitmap16Bit::blue_mask;
                int toBlue = *s & Bitmap16Bit::blue_mask;
                const int outRed =
                    ((toRed - fromRed) * factor >> FRACTION_BITS) + fromRed;
                const int outGreen =
                    ((toGreen - fromGreen) * factor >> FRACTION_BITS) + fromGreen;
                const int outBlue =
                    ((toBlue - fromBlue) * factor >> FRACTION_BITS) + fromBlue;
                *d = static_cast<unsigned short>(
                    (outRed & Bitmap16Bit::red_mask)
                    | (outGreen & Bitmap16Bit::green_mask)
                    | (outBlue & Bitmap16Bit::blue_mask));
                d++;
                s++;
                od++;
            }
            // Canonical DC GetPitch boundaries (lines 1407/1409).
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
    // DC line 1434 calls the ordinary helper; inlined.
    ReleaseFizzleSource();
}

VA(0x006030c0, 0x19)
DC_ADDRESS(0x19bba8, 0x2c)
MAC_ADDRESS(0x20e5e0, 0x54)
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
// Complete): nothing calls it, so the linker drops its body.
// The default fade time is the unoptimized SoD 3.1 game's 100 (/Od
// 0x731330, unreferenced there and linked out of Complete); Dreamcast's
// body has 10.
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
    if (startX + width > WINDOW_SCREEN_WIDTH)
        width = WINDOW_SCREEN_WIDTH - startX;
    if (startY + height > WINDOW_SCREEN_HEIGHT)
        height = WINDOW_SCREEN_HEIGHT - startY;
    if (width <= 0 || height <= 0)
        return;
    int savedColorCycling = colorCyclingOn;
    colorCyclingOn = 0;
    if (iFadeTime == -1)
        iFadeTime = DEFAULT_FADE_TIME;
    Bitmap16Bit target(width, height);
    target.Grab(screenBitmap, startX, startY);
    NextFlashFrame(startX, startY, width, height, iFadeTime);
    bmpFizzleSource->Draw(0, 0, width, height, screenBitmap, startX, startY, false);
    NextFlashFrame(startX, startY, width, height, iFadeTime);
    target.Draw(0, 0, width, height, screenBitmap, startX, startY, false);
    NextFlashFrame(startX, startY, width, height, iFadeTime);
    bmpFizzleSource->Draw(0, 0, width, height, screenBitmap, startX, startY, false);
    NextFlashFrame(startX, startY, width, height, iFadeTime);
    target.Draw(0, 0, width, height, screenBitmap, startX, startY, false);
    NextFlashFrame(startX, startY, width, height, iFadeTime);
    bmpFizzleSource->Draw(0, 0, width, height, screenBitmap, startX, startY, false);
    BlitToScreenWithPointer(startX, startY, width, height);
    colorCyclingOn = savedColorCycling;
    ReleaseFizzleSource();
}

// DC records separate transparent/opaque loops, palette lookup and three
// component interpolation; no standalone address is claimed for this older
// entry point.
DC_ADDRESS(0x19be28, 0x394)
DC_LOC(1545, 154)
void heroWindowManager::FadeBlit(int sx, int sy, int sw, int sh,
                                 const Bitmap816* src_bmp, int dx, int dy,
                                 bool tblit, int nframes, int period)
{
    if (dx < 0) {
        sx -= dx;
        sw += dx;
        dx = 0;
    }
    if (dy < 0) {
        sy -= dy;
        sh += dy;
        dy = 0;
    }
    if (dx + sw > screenBitmap->GetWidth())
        sw = screenBitmap->GetWidth() - dx;
    if (dy + sh > screenBitmap->GetHeight())
        // DC line 1582 really calls GetWidth here, despite testing Height.
        sh = screenBitmap->GetWidth() - dy;
    if (sw <= 0 || sh <= 0)
        return;

    Bitmap16Bit saved_dest(sw, sh);
    saved_dest.Grab(screenBitmap, dx, dy);
    const unsigned short* spal = src_bmp->GetPalette().Palette;
    for (int frame = 1; frame <= nframes; ++frame) {
        unsigned long next_frame_time = GameTime::Get() + period;
        const int factor = (frame << 16) / nframes;
        const unsigned char* src = src_bmp->GetMap(sx, sy);
        unsigned short* dst = screenBitmap->GetMap(dx, dy);
        const unsigned short* odst = saved_dest.GetMap(0, 0);
        if (tblit) {
            for (int y = 0; y < sh; ++y) {
                const unsigned char* s = src;
                unsigned short* d = dst;
                const unsigned short* od = odst;
                for (int x = 0; x < sw; ++x) {
                    if (*s) {
                        unsigned short color = spal[*s];
                        const int oldRed = *od & Bitmap16Bit::blue_mask;
                        const int red = color & Bitmap16Bit::blue_mask;
                        const int oldGreen = *od & Bitmap16Bit::green_mask;
                        const int green = color & Bitmap16Bit::green_mask;
                        const int oldBlue = *od & Bitmap16Bit::red_mask;
                        const int blue = color & Bitmap16Bit::red_mask;
                        *d = static_cast<unsigned short>(
                            ((((red - oldRed) * factor >> 16) + oldRed) & Bitmap16Bit::blue_mask)
                            | ((((green - oldGreen) * factor >> 16) + oldGreen) & Bitmap16Bit::green_mask)
                            | ((((blue - oldBlue) * factor >> 16) + oldBlue) & Bitmap16Bit::red_mask));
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
                const unsigned char* s = src;
                unsigned short* d = dst;
                const unsigned short* od = odst;
                for (int x = 0; x < sw; ++x) {
                    unsigned short color = spal[*s];
                    const int oldRed = *od & Bitmap16Bit::blue_mask;
                    const int red = color & Bitmap16Bit::blue_mask;
                    const int oldGreen = *od & Bitmap16Bit::green_mask;
                    const int green = color & Bitmap16Bit::green_mask;
                    const int oldBlue = *od & Bitmap16Bit::red_mask;
                    const int blue = color & Bitmap16Bit::red_mask;
                    *d = static_cast<unsigned short>(
                        ((((red - oldRed) * factor >> 16) + oldRed) & Bitmap16Bit::blue_mask)
                        | ((((green - oldGreen) * factor >> 16) + oldGreen) & Bitmap16Bit::green_mask)
                        | ((((blue - oldBlue) * factor >> 16) + oldBlue) & Bitmap16Bit::red_mask));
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

// E:\gamedcs\winmgr.cpp:1707 - the fade-out, FadeScreen's first call.

// The three colour masks are widened into both halves of a dword so one
// pass handles two 16-bit pixels; the fade itself is three passes that
// shift every component right by the pass index and re-mask it into its
// own field, so pass 0 is a plain copy. `speed` is dropped on the floor -
// the pacing is the fixed 50 ms per pass below - but the parameter is real:
// FadeScreen forwards it.
//
// Mac checks its display mode to choose gamma or bitmap fade paths; those
// are platform paths, not missing helpers in the Windows fade. DC names
// const unsigned pixel masks, a read-only pixel source and the fade period,
// and the source row owner stays const across pitch advances (DC FadeFrom
// 19c450/19c468/19c502). DC locals: bmpFadeSource, red_mask_2,
// green_mask_2, blue_mask_2, next_fade_time and time1.
//
// SoD 3.1 /Od 0x731e00 form: FADE_PERIOD and the pass count declared first,
// each mask spelled plain | shifted, and the second time read into its own
// local. /Od reads *pixelSrc for each channel; DC's const r is kept.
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
    Bitmap16Bit bmpFadeSource(WINDOW_SCREEN_WIDTH, WINDOW_SCREEN_HEIGHT);
    bmpFadeSource.Grab(screenBitmap, 0, 0);

    // DC winmgr.cpp:1793 calls mouseManager::Disable after Grab; its result
    // is unused.
    gpMouseManager->Disable();

    for (int shift = 0; shift < FADE_STEPS; shift++) {
        unsigned long next_fade_time = GameTime::Get() + FADE_PERIOD;
        unsigned long time1 = GameTime::Get();
        unsigned int* dst = reinterpret_cast<unsigned int*>(
            screenBitmap->GetMap(0, 0));
        const unsigned int* src = reinterpret_cast<const unsigned int*>(
            bmpFadeSource.GetMap(0, 0));
        for (int y = 0; y < WINDOW_SCREEN_HEIGHT; y++) {
            const unsigned int* pixelSrc = src;
            unsigned int* pixelDst = dst;
            for (int x = 0; x < WINDOW_SCREEN_WIDTH / 2; x++) {
                const unsigned int r = *pixelSrc;
                unsigned long blue = (r & red_mask_2) >> shift;
                unsigned long green = (r & green_mask_2) >> shift;
                unsigned long red = (r & blue_mask_2) >> shift;
                *pixelDst = (red & blue_mask_2) | (green & green_mask_2)
                    | (blue & red_mask_2);
                pixelDst++;
                pixelSrc++;
            }
            dst = reinterpret_cast<unsigned int*>(
                reinterpret_cast<unsigned char*>(dst) + screenBitmap->GetPitch());
            src = reinterpret_cast<const unsigned int*>(
                reinterpret_cast<const unsigned char*>(src) + bmpFadeSource.GetPitch());
        }
        BlitToScreenWithPointer(0, 0, WINDOW_SCREEN_WIDTH,
                                WINDOW_SCREEN_HEIGHT);
        unsigned long time2 = GameTime::Get();
        if (time2 - time1 > FADE_PERIOD)
            break;
        GameTime::DelayTil(next_fade_time);
    }

    screenBitmap->FillRect(0, 0, WINDOW_SCREEN_WIDTH, WINDOW_SCREEN_HEIGHT, 0);
    BlitToScreenWithPointer(0, 0, WINDOW_SCREEN_WIDTH,
                            WINDOW_SCREEN_HEIGHT);
    if (expect_fadein) {
        bmpFadeSource.Draw(0, 0, WINDOW_SCREEN_WIDTH, WINDOW_SCREEN_HEIGHT,
                           screenBitmap, 0, 0, false);
    }
}

// E:\gamedcs\winmgr.cpp:1866 - the fade-in, FadeScreen's second call. The
// mirror of FadeToBlack: the same three-pass shift walked
// DOWNWARDS from 2 and stopping before 0, so the last pass is the
// half-brightness frame and the full-brightness image is restored by
// the Draw below rather than by a pass of its own.

// Dreamcast rows 1957/1958 (FadeToBlack 1804/1805) take the screen map for
// dst before the fade copy's map for src, store with `*dst = ...` and
// `dst++` on separate rows (1973/1974), and advance dst's row before src's
// on row 1977 (1824). DC's function-scope dst/src are those row pointers
// (unsigned int* / const unsigned int*, advanced by the byte pitch). The
// row's pixel walkers are register locals, src's loaded first (1962/1965).
// Unrecorded row 1975 is the source increment: `*pixelSrc` is read and
// incremented after the store.
//
// Dead in retail (never read; SoD 3.1 /Od 0x732140, unconfirmed in
// Complete): the pass count FadeToBlack loops to, declared here too.
// SoD 3.1 /Od 0x732140 form: FADE_PERIOD first, the masks spelled plain |
// shifted and the second time's own local; DC's next_fade_time and time1
// name the first two.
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
    Bitmap16Bit bmpFadeSource(WINDOW_SCREEN_WIDTH, WINDOW_SCREEN_HEIGHT);
    bmpFadeSource.Grab(screenBitmap, 0, 0);

    for (int shift = FADE_STEPS - 1; shift > 0; shift--) {
        unsigned long next_fade_time = GameTime::Get() + FADE_PERIOD;
        unsigned long time1 = GameTime::Get();
        unsigned int* dst = reinterpret_cast<unsigned int*>(
            screenBitmap->GetMap(0, 0));
        const unsigned int* src = reinterpret_cast<const unsigned int*>(
            bmpFadeSource.GetMap(0, 0));
        for (int y = 0; y < WINDOW_SCREEN_HEIGHT; y++) {
            const unsigned int* pixelSrc = src;
            unsigned int* pixelDst = dst;
            for (int x = 0; x < WINDOW_SCREEN_WIDTH / 2; x++) {
                unsigned long blue = (*pixelSrc & red_mask_2) >> shift;
                unsigned long green = (*pixelSrc & green_mask_2) >> shift;
                unsigned long red = (*pixelSrc & blue_mask_2) >> shift;
                *pixelDst = (red & blue_mask_2) | (green & green_mask_2)
                    | (blue & red_mask_2);
                pixelDst++;
                pixelSrc++;
            }
            dst = reinterpret_cast<unsigned int*>(
                reinterpret_cast<unsigned char*>(dst) + screenBitmap->GetPitch());
            src = reinterpret_cast<const unsigned int*>(
                reinterpret_cast<const unsigned char*>(src) + bmpFadeSource.GetPitch());
        }
        BlitToScreenWithPointer(0, 0, WINDOW_SCREEN_WIDTH,
                                WINDOW_SCREEN_HEIGHT);
        unsigned long time2 = GameTime::Get();
        if (time2 - time1 > FADE_PERIOD)
            break;
        GameTime::DelayTil(next_fade_time);
    }

    bmpFadeSource.Draw(0, 0, WINDOW_SCREEN_WIDTH, WINDOW_SCREEN_HEIGHT,
                  screenBitmap, 0, 0, false);
    BlitToScreenWithPointer(0, 0, WINDOW_SCREEN_WIDTH,
                            WINDOW_SCREEN_HEIGHT);
}

// Mac retains this shared window-state helper; DoDialog, DoDialogDraw and
// DoQuickView call it for the initial sleep and both normal and exception
// cleanup paths, and Windows inlines it there.
MAC_ADDRESS(0x20ece4, 0x70)
void heroWindowManager::sleepAllWindows(bool sleep)
{
    heroWindow* window;
    if (sleep) {
        for (window = tailWindow; window; window = window->prevWindow)
            window->SleepAllWidgets(true);
    } else {
        for (window = headWindow; window; window = window->nextWindow)
            window->SleepAllWidgets(false);
    }
}
