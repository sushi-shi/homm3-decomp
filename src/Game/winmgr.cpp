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

int g_dialogNestCount;

// NullLimits is the empty accumulator copied by combat drawing callers.
const SLimitData heroWindowManager::ScreenLimits(0, 0, 799, 599);
const SLimitData heroWindowManager::NullLimits(799, 599, 0, 0);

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

int heroWindowManager::Open(int newPriority)
{
    InitVideo();

    screenBitmap = new Bitmap16Bit(0, 0);
    if (screenBitmap == NULL)
        MemError();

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
           "heroWindowManager");
    return 0;
}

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

int heroWindowManager::ConvertToHover(message& msg)
{
    return Main(msg);
}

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

void heroWindowManager::UpdateScreen(int x, int y, int width, int height)
{
    if (isWaitingForFadeIn)
        return;
    gpMouseManager->Disable();  // No mutation in release.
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
    gpMouseManager->Enable();
    PollSound();
}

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

void heroWindowManager::ScreenShot()
{
    static int currScreenShot;
    char name[16];
    sprintf(name, "SHOT%04d.PCX", currScreenShot);
    ++currScreenShot;
    gpInputManager->Flush();
}

// The ordinary non-X interface shares the saved bitmap with the X family.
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

// The X interface independently has eight frames and a 33ms default.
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
    int savedColorCycling = colorCyclingOn;
    colorCyclingOn = 0;
    if (iFadeTime == -1)
        iFadeTime = DEFAULT_FADE_TIME;
    Bitmap16Bit target(width, height);
    target.Grab(screenBitmap, startX, startY);
    for (int frame = 0; frame < 4; ++frame) {
        unsigned long next_frame_time = GameTime::Get() + iFadeTime;
        const int factor = (frame << 16) / 4;
        const unsigned short* src = target.GetMap(0, 0);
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
                reinterpret_cast<const unsigned char*>(src) + target.GetPitch());
            odst = reinterpret_cast<const unsigned short*>(
                reinterpret_cast<const unsigned char*>(odst) + bmpFizzleSource->GetPitch());
        }
        PollSound();
        BlitToScreenWithPointer(startX, startY, width, height);
        GameTime::DelayTil(next_frame_time);
    }
    target.Draw(0, 0, width, height, screenBitmap, startX, startY, false);
    BlitToScreenWithPointer(startX, startY, width, height);
    colorCyclingOn = savedColorCycling;
    ReleaseFizzleSource();
}

// Cross-fade the saved fizzle source forward into the live screen over eight
// frames, then blit the destination in whole.

// The row pointers step by byte pitch. The manager disables colour cycling
// for the whole fade and restores it with the saved source.

void heroWindowManager::FizzleForwardX(int startX, int startY, int width,
                                       int height, int iFadeTime)
{
    const int DEFAULT_FADE_TIME = 33;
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
            int iColorCyclingSave = colorCyclingOn;
            colorCyclingOn = 0;
            if (iFadeTime == -1)
                iFadeTime = DEFAULT_FADE_TIME;

            Bitmap16Bit bmpFizzleTarget(width, height);
            bmpFizzleTarget.Grab(screenBitmap, startX, startY);

            for (int frame = 0; frame < 8; frame++) {
                unsigned long next_frame_time = GameTime::Get() + iFadeTime;
                const int factor = (frame << 16) / 8;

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
                            ((toRed - fromRed) * factor >> 16) + fromRed;
                        const int outGreen =
                            ((toGreen - fromGreen) * factor >> 16) + fromGreen;
                        const int outBlue =
                            ((toBlue - fromBlue) * factor >> 16) + fromBlue;
                        *d = static_cast<unsigned short>(
                            (outRed & Bitmap16Bit::red_mask)
                            | (outGreen & Bitmap16Bit::green_mask)
                            | (outBlue & Bitmap16Bit::blue_mask));
                        d++;
                        s++;
                        od++;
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

            bmpFizzleTarget.Draw(0, 0, width, height, screenBitmap,
                             startX, startY, false);
            BlitToScreenWithPointer(startX, startY, width, height);

            colorCyclingOn = iColorCyclingSave;
            ReleaseFizzleSource();
        }
    }
}

void heroWindowManager::ReleaseFizzleSource()
{
    if (bmpFizzleSource)
        delete bmpFizzleSource;
    bmpFizzleSource = NULL;
}

void heroWindowManager::NextFlashFrame(int startX, int startY, int width,
                                      int height, int iFadeTime)
{
    unsigned long next_frame_time = GameTime::Get() + iFadeTime;
    PollSound();
    BlitToScreenWithPointer(startX, startY, width, height);
    GameTime::DelayTil(next_frame_time);
}

void heroWindowManager::Flash(int startX, int startY, int width, int height,
                             int iFadeTime)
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
        sh = screenBitmap->GetWidth() - dy;
    if (sw <= 0 || sh <= 0)
        return;

    Bitmap16Bit saved_dest(sw, sh);
    saved_dest.Grab(screenBitmap, dx, dy);
    const unsigned short* sourcePalette = src_bmp->GetPalette().Palette;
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
                        unsigned short color = sourcePalette[*s];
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
                    unsigned short color = sourcePalette[*s];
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

// The fade-out, FadeScreen's first call.

// The three colour masks are widened into both halves of a dword so one
// pass handles two 16-bit pixels; the fade itself is three passes that
// shift every component right by the pass index and re-mask it into its
// own field, so pass 0 is a plain copy. `speed` is dropped on the floor -
// the pacing is the fixed 50 ms per pass below - but the parameter is real:
// FadeScreen forwards it.
void heroWindowManager::FadeToBlack(int speed, bool expect_fadein)
{
    const unsigned int red_mask_2 = (Bitmap16Bit::red_mask << 16) | Bitmap16Bit::red_mask;
    const unsigned int green_mask_2 = (Bitmap16Bit::green_mask << 16) | Bitmap16Bit::green_mask;
    const unsigned int blue_mask_2 = (Bitmap16Bit::blue_mask << 16) | Bitmap16Bit::blue_mask;
    const int FADE_PERIOD = 50;
    Bitmap16Bit bmpFadeSource(WINDOW_SCREEN_WIDTH, WINDOW_SCREEN_HEIGHT);
    bmpFadeSource.Grab(screenBitmap, 0, 0);

    gpMouseManager->Disable();

    for (int shift = 0; shift < 3; shift++) {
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
        if (GameTime::Get() - time1 > FADE_PERIOD)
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

// The fade-in, FadeScreen's second call. The mirror of FadeToBlack: the
// same three-pass shift walked DOWNWARDS from 2 and stopping before 0, so
// the last pass is the half-brightness frame and the full-brightness
// image is restored by the Draw below rather than by a pass of its own.

// The row's pixel walkers are register locals, src's loaded first
// (1962/1965). Unrecorded row 1975 is the source increment: `*pixelSrc` is
// read and incremented after the store.
void heroWindowManager::FadeFromBlack(int speed)
{
    const unsigned int red_mask_2 = (Bitmap16Bit::red_mask << 16) | Bitmap16Bit::red_mask;
    const unsigned int green_mask_2 = (Bitmap16Bit::green_mask << 16) | Bitmap16Bit::green_mask;
    const unsigned int blue_mask_2 = (Bitmap16Bit::blue_mask << 16) | Bitmap16Bit::blue_mask;
    const int fadePeriod = 50;
    Bitmap16Bit bmpFadeSource(WINDOW_SCREEN_WIDTH, WINDOW_SCREEN_HEIGHT);
    bmpFadeSource.Grab(screenBitmap, 0, 0);

    for (int shift = 2; shift > 0; shift--) {
        unsigned long deadline = GameTime::Get() + fadePeriod;
        unsigned long started = GameTime::Get();
        unsigned int* dst = reinterpret_cast<unsigned int*>(
            screenBitmap->GetMap(0, 0));
        const unsigned int* src = reinterpret_cast<const unsigned int*>(
            bmpFadeSource.GetMap(0, 0));
        for (int y = 0; y < WINDOW_SCREEN_HEIGHT; y++) {
            const unsigned int* pixelSrc = src;
            unsigned int* pixelDst = dst;
            for (int x = 0; x < WINDOW_SCREEN_WIDTH / 2; x++) {
                unsigned long pair = *pixelSrc;
                unsigned long blue = (pair & red_mask_2) >> shift;
                unsigned long green = (pair & green_mask_2) >> shift;
                unsigned long red = (pair & blue_mask_2) >> shift;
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
        if (GameTime::Get() - started > fadePeriod)
            break;
        GameTime::DelayTil(deadline);
    }

    bmpFadeSource.Draw(0, 0, WINDOW_SCREEN_WIDTH, WINDOW_SCREEN_HEIGHT,
                  screenBitmap, 0, 0, false);
    BlitToScreenWithPointer(0, 0, WINDOW_SCREEN_WIDTH,
                            WINDOW_SCREEN_HEIGHT);
}

void heroWindowManager::sleepAllWindows(bool sleep)
{
    heroWindow* window;
    if (sleep) {
        for (window = tailWindow; window; window = window->prevWindow)
            window->sleepAllWidgets(true);
    } else {
        for (window = headWindow; window; window = window->nextWindow)
            window->sleepAllWidgets(false);
    }
}
