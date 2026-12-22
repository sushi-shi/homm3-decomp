#include <stdio.h>

#include "winmgr.h"

#include "bitmap16.h"
#include "bitmap816.h"
#include "global.h"
#include "hdoptions.h"
#include "inputmgr.h"
#include "kb.h"
#include "kbwin.h"
#include "message.h"
#include "mousemgr.h"
#include "remote.h"
#include "screengeometry.h"
#include "soundmgr.h"
#include "terrain.h"
#include "widget.h"
#include "window.h"
#include "wingraph.h"

// The outermost dialog disables the menus until the last dialog closes.
int g_dialogNestCount = 0;

// The 800 x 600 canvas. ScreenLimits includes the last pixel; NullLimits
// is empty, the start of a rectangle that grows to cover what changes.
const SLimitData heroWindowManager::ScreenLimits(
    0, 0, LAYOUT_WIDTH - 1, LAYOUT_HEIGHT - 1);
const SLimitData heroWindowManager::NullLimits(
    LAYOUT_WIDTH - 1, LAYOUT_HEIGHT - 1, 0, 0);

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

int heroWindowManager::Open(int newPriority)
{
    InitVideo();

    screenBitmap = new Bitmap16Bit(0, 0);
    if (screenBitmap == NULL)
        MemError();

    // Draw directly into the locked back buffer.
    screenBitmap->reference(InitWin.GetWidth(), InitWin.GetHeight(),
                            InitWin.GetPitch(), InitWin.GetMap());
    screenBitmap->FillRect(0, 0, gScreen.width, gScreen.height, 0);

    RECT tempRect;
    tempRect.left = 0;
    tempRect.top = 0;
    tempRect.right = gScreen.width;
    tempRect.bottom = gScreen.height;
    RobAppBlit(&tempRect);

    gpMouseManager->SetPointer(mouseManager::DEFAULT_ARROW_POINTER,
                               mouseManager::DEFAULT_SET);
    gpMouseManager->ShowPointer(true);

    id = 32;
    priority = newPriority;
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
    status = STATUS_INACTIVE;
}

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

// The first window must open at priority zero. Backdrops use zero and
// ordinary dialogs request the next priority above the current top.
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
int heroWindowManager::DoDialog(heroWindow* dialogWindow,
                                TDialogHandler dialogFunction, int bFadeIn)
{
    int endFlag;

    if (g_dialogNestCount++ == 0)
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
        if (--g_dialogNestCount == 0)
            SetNoDialogMenus(1);
        throw;
    }
    if (--g_dialogNestCount == 0)
        SetNoDialogMenus(1);
    return 0;
}

// Draw once before the optional fade, then redraw when the handler asks.
// Here the handler also sees messages consumed by a widget. Flush pending
// input again when the dialog closes normally.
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
        if (--g_dialogNestCount == 0)
            SetNoDialogMenus(1);
        throw;
    }
    if (--g_dialogNestCount == 0)
        SetNoDialogMenus(1);
    return 0;
}

// A right-button release or either left-button action dismisses a quick
// view. Keep the network active while waiting so it can also close the view.
void heroWindowManager::DoQuickView(heroWindow* window)
{
    gpMouseManager->HidePointer();
    gpMouseManager->SetQuickViewOpen(true);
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
        gpMouseManager->SetQuickViewOpen(false);
        gpMouseManager->ShowPointer(false);
        throw;
    }
    gpMouseManager->SetQuickViewOpen(false);
    gpMouseManager->ShowPointer(false);
}

void heroWindowManager::UpdateScreen()
{
    UpdateScreen(0, 0, gScreen.width, gScreen.height);
}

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
    if (x + width > gScreen.width)
        width = gScreen.width - x;
    if (y + height > gScreen.height)
        height = gScreen.height - y;
    BlitToScreenWithPointer(x, y, width, height);
    gpMouseManager->Enable();
    PollSound();
}

// DirectDraw rectangles exclude the right and bottom edges.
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

namespace {
bool FadeRuns(EScreenFadeScope scope)
{
    if (!gHDOptions.active)
        return true;
    switch (scope) {
    case FADE_ON_ANY_SCREEN:
        return true;
    case FADE_ONLY_WITHOUT_HD:
        return false;
    default:
        return !gScreen.HasRoomForFrames() && gHDOptions.darkTransitions;
    }
}
}

void heroWindowManager::FadeScreen(int inOut, int speed, bool expect_fadein,
                                   EScreenFadeScope scope)
{
    if (!FadeRuns(scope))
        return;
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
void heroWindowManager::ScreenShot()
{
    static int currScreenShot = 1;
    char name[16];
    sprintf(name, "SHOT%04d.PCX", currScreenShot);
    ++currScreenShot;
    gpInputManager->Flush();
}

// Save the visible part of the old image before drawing the new one.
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
    if (startX + width > gScreen.width)
        width = gScreen.width - startX;
    if (startY + height > gScreen.height)
        height = gScreen.height - startY;

    if (width <= 0 || height <= 0)
        return;
    if (bmpFizzleSource)
        delete bmpFizzleSource;
    bmpFizzleSource = new Bitmap16Bit(width, height);
    bmpFizzleSource->Grab(gpWindowManager->screenBitmap, startX, startY);
}

// The 32-bit screen fades and cross-fades on 8-bit channels, in its own
// steps (the HD edition's true colour):
//
//   fade out    4/4  3/4  2/4  1/4  0     five frames without pauses
//   fade in     0    1/4  2/4  3/4  4/4   five frames without pauses
//   cross-fade  new 1/8 .. 7/8            seven frames of iFadeTime ms,
//                                         then the new picture
//
// Every channel of a pixel is scaled by weight / 2^shift; the unused byte
// is cleared.
static inline TPixel32 ScalePixel32(TPixel32 pixel, unsigned int weight,
                                    int shift)
{
    return ((((pixel >> 16) & 0xff) * weight >> shift) << 16)
        | ((((pixel >> 8) & 0xff) * weight >> shift) << 8)
        | ((pixel & 0xff) * weight >> shift);
}

static inline TPixel32 MixPixel32(TPixel32 to, unsigned int toWeight,
                                  TPixel32 from, unsigned int fromWeight)
{
    return ((((to >> 16) & 0xff) * toWeight
             + ((from >> 16) & 0xff) * fromWeight) >> 3 << 16)
        | ((((to >> 8) & 0xff) * toWeight
            + ((from >> 8) & 0xff) * fromWeight) >> 3 << 8)
        | (((to & 0xff) * toWeight + (from & 0xff) * fromWeight) >> 3);
}

static void ScaleScreen32(Bitmap16Bit* screen, const Bitmap16Bit& source,
                          unsigned int quarters)
{
    for (int y = 0; y < screen->GetHeight(); ++y) {
        TPixel32* out = screen->GetMap32(0, y);
        const TPixel32* in = source.GetMap32(0, y);
        for (int x = 0; x < screen->GetWidth(); ++x)
            out[x] = ScalePixel32(in[x], quarters, 2);
    }
}

void heroWindowManager::FadeScreen32(bool toBlack, bool expect_fadein)
{
    Bitmap16Bit bmpFadeSource(gScreen.width, gScreen.height);
    bmpFadeSource.Grab(screenBitmap, 0, 0);
    for (int step = 0; step <= 4; ++step) {
        unsigned long next_fade_time = GameTime::Get() + 1;
        ScaleScreen32(screenBitmap, bmpFadeSource, toBlack ? 4 - step : step);
        BlitToScreenWithPointer(0, 0, gScreen.width, gScreen.height);
        GameTime::DelayTil(next_fade_time);
    }
    if (toBlack) {
        screenBitmap->FillRect(0, 0, gScreen.width, gScreen.height, 0);
        BlitToScreenWithPointer(0, 0, gScreen.width, gScreen.height);
        if (!expect_fadein)
            return;
    }
    bmpFadeSource.Draw(0, 0, gScreen.width, gScreen.height,
                       screenBitmap, 0, 0, false);
}

// Pause color cycling while blending each color component independently.
// The saved source holds the old pixels. Capture the new pixels from the
// screen before the first frame overwrites them.
//
//    frame         0   1   2   3   4   5   6   7   final copy
//    old eighths   8   7   6   5   4   3   2   1       0
//    new eighths   0   1   2   3   4   5   6   7       8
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
    if (startX + width > gScreen.width)
        width = gScreen.width - startX;
    if (startY + height > gScreen.height)
        height = gScreen.height - startY;

    if (width <= 0 || height <= 0)
        return;
    int iColorCyclingSave = colorCyclingOn;
    colorCyclingOn = 0;
    if (iFadeTime == USE_DEFAULT_FADE_TIME)
        iFadeTime = DEFAULT_FADE_TIME;

    Bitmap16Bit bmpFizzleTarget(width, height);
    bmpFizzleTarget.Grab(screenBitmap, startX, startY);

    for (frame = TrueColorScreen() ? 1 : 0; frame < 8; frame++) {
        unsigned long next_frame_time = GameTime::Get() + iFadeTime;
        if (TrueColorScreen()) {
            for (int y = 0; y < height; y++) {
                const TPixel32* s = bmpFizzleTarget.GetMap32(0, y);
                const TPixel32* od = bmpFizzleSource->GetMap32(0, y);
                TPixel32* d = screenBitmap->GetMap32(startX, startY + y);
                for (int x = 0; x < width; x++)
                    d[x] = MixPixel32(s[x], frame, od[x], 8 - frame);
            }
            PollSound();
            BlitToScreenWithPointer(startX, startY, width, height);
            GameTime::DelayTil(next_frame_time);
            continue;
        }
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

// Never called. Alternate the two images three times, ending on the saved
// source. The default interval is 100 milliseconds.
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
    if (startX + width > gScreen.width)
        width = gScreen.width - startX;
    if (startY + height > gScreen.height)
        height = gScreen.height - startY;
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

// Never called. Blend an indexed bitmap into a saved copy of the destination.
// For transparent blits, skip pixels with palette index zero.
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

    if (TrueColorScreen()) {
        src_bmp->Draw(sx, sy, sw, sh, screenBitmap, dx, dy, tblit);
        UpdateScreen(dx, dy, sw, sh);
        return;
    }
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
void heroWindowManager::FadeToBlack(int speed, bool expect_fadein)
{
    if (TrueColorScreen()) {
        FadeScreen32(true, expect_fadein);
        return;
    }
    const int FADE_PERIOD = 50;
    const int FADE_STEPS = 3;
    const unsigned int red_mask_2 = Bitmap16Bit::red_mask | (Bitmap16Bit::red_mask << 16);
    const unsigned int green_mask_2 = Bitmap16Bit::green_mask | (Bitmap16Bit::green_mask << 16);
    const unsigned int blue_mask_2 = Bitmap16Bit::blue_mask | (Bitmap16Bit::blue_mask << 16);
    Bitmap16Bit bmpFadeSource(gScreen.width, gScreen.height);
    bmpFadeSource.Grab(screenBitmap, 0, 0);

    gpMouseManager->Disable();

    for (int shift = 0; shift < FADE_STEPS; shift++) {
        unsigned long next_fade_time = GameTime::Get() + FADE_PERIOD;
        unsigned long time1 = GameTime::Get();
        unsigned int* dst = reinterpret_cast<unsigned int*>(
            screenBitmap->GetMap());
        const unsigned int* src = reinterpret_cast<const unsigned int*>(
            bmpFadeSource.GetMap());
        for (int y = 0; y < gScreen.height; y++) {
            unsigned int* pixelDst = dst;
            const unsigned int* pixelSrc = src;
            for (int x = 0; x < gScreen.width / 2; x++) {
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
        BlitToScreenWithPointer(0, 0, gScreen.width,
                                gScreen.height);
        unsigned long time2 = GameTime::Get();
        if (time2 - time1 > FADE_PERIOD)
            break;
        GameTime::DelayTil(next_fade_time);
    }

    screenBitmap->FillRect(0, 0, gScreen.width, gScreen.height, 0);
    BlitToScreenWithPointer(0, 0, gScreen.width,
                            gScreen.height);
    if (expect_fadein) {
        bmpFadeSource.Draw(0, 0, gScreen.width, gScreen.height,
                           screenBitmap, 0, 0, false);
    }
}

// Restore quarter and half brightness in turn, then copy the undimmed
// image back to the display.
void heroWindowManager::FadeFromBlack(int speed)
{
    if (TrueColorScreen()) {
        FadeScreen32(false, false);
        BlitToScreenWithPointer(0, 0, gScreen.width, gScreen.height);
        return;
    }
    const int FADE_PERIOD = 50;
    const int FADE_STEPS = 3;
    const unsigned int red_mask_2 = Bitmap16Bit::red_mask | (Bitmap16Bit::red_mask << 16);
    const unsigned int green_mask_2 = Bitmap16Bit::green_mask | (Bitmap16Bit::green_mask << 16);
    const unsigned int blue_mask_2 = Bitmap16Bit::blue_mask | (Bitmap16Bit::blue_mask << 16);
    Bitmap16Bit bmpFadeSource(gScreen.width, gScreen.height);
    bmpFadeSource.Grab(screenBitmap, 0, 0);

    for (int shift = FADE_STEPS - 1; shift > 0; shift--) {
        unsigned long next_fade_time = GameTime::Get() + FADE_PERIOD;
        unsigned long time1 = GameTime::Get();
        unsigned int* dst = reinterpret_cast<unsigned int*>(
            screenBitmap->GetMap());
        const unsigned int* src = reinterpret_cast<const unsigned int*>(
            bmpFadeSource.GetMap());
        for (int y = 0; y < gScreen.height; y++) {
            unsigned int* pixelDst = dst;
            const unsigned int* pixelSrc = src;
            for (int x = 0; x < gScreen.width / 2; x++) {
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
        BlitToScreenWithPointer(0, 0, gScreen.width,
                                gScreen.height);
        unsigned long time2 = GameTime::Get();
        if (time2 - time1 > FADE_PERIOD)
            break;
        GameTime::DelayTil(next_fade_time);
    }

    bmpFadeSource.Draw(0, 0, gScreen.width, gScreen.height,
                  screenBitmap, 0, 0, false);
    BlitToScreenWithPointer(0, 0, gScreen.width,
                            gScreen.height);
}

// Put the top window to sleep first and wake it last.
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
