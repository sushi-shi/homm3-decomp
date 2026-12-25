#include <stdio.h>

#include "winmgr.h"

#include "bitmap16.h"
#include "bitmap816.h"
#include "gestures.h"
#include "global.h"
#include "inputmgr.h"
#include "kb.h"
#include "kbwin.h"
#include "message.h"
#include "mousemgr.h"
#include "pointerspot.h"
#include "redrawcheck.h"
#include "remote.h"
#include "resourcemanager.h"
#include "screen.h"
#include "soundmgr.h"
#include "terrain.h"
#include "widget.h"
#include "window.h"
#include "wingraph.h"
#include "advmgr.h"
#include "smackmgr.h"

// The outermost dialog disables the menus until the last dialog closes.
i32 iDialogNestCount = 0;

// ScreenLimits includes the last pixel.
const SLimitData heroWindowManager::ScreenLimits(
    0, 0, SCREEN_WIDTH - 1, SCREEN_HEIGHT - 1);
const SLimitData heroWindowManager::NullLimits(
    SCREEN_WIDTH - 1, SCREEN_HEIGHT - 1, 0, 0);

// The whole surface behind the screen bitmap, margins included, from x = 0.
static void referenceCanvas(Bitmap16Bit& canvas, Bitmap16Bit& screen)
{
    canvas.reference(canvasWidth(), SCREEN_HEIGHT, screen.GetPitch(),
                     screen.GetMap() - screenMargin());
}

heroWindowManager::heroWindowManager()
{
    m_savedMargins = NULL;
    m_shownMargins = NULL;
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

i32 heroWindowManager::Open(i32 newPriority)
{
    InitVideo();

    screenBitmap = new Bitmap16Bit(0, 0);
    if (screenBitmap == NULL)
        MemError();

    // Draw directly into the locked back buffer.
    screenBitmap->referenceScreen(canvasWidth(), InitWin.GetHeight(),
                                  InitWin.GetPitch(), InitWin.GetMap() - screenMargin(),
                                  screenMargin());
    Bitmap16Bit canvas(0, 0);
    referenceCanvas(canvas, *screenBitmap);
    canvas.FillRect(0, 0, canvasWidth(), SCREEN_HEIGHT, 0);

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
    ForgetShownMargins();
    status = STATUS_INACTIVE;
}

i32 heroWindowManager::Main(message& msg)
{
    i32 result = 0;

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

i32 heroWindowManager::ConvertToHover(message& msg)
{
    return Main(msg);
}

i32 heroWindowManager::BroadcastMessage(i32 msgId, i32 msgCodeX, i32 msgCodeY, intptr_t msgExtra)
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
void heroWindowManager::AddWindow(heroWindow* newWindow, i32 newPriority,
                                  bool update)
{
    heroWindow* at = tailWindow;

    ForgetFocus(newWindow);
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

    // The window draws itself as it opens.
    const bool marginsWereOpen = Bitmap16Bit::marginsOpen;
    if (newWindow->type & heroWindow::WIDE_MAP) {
        // A game that begins opens its map while the display still shows the
        // picture of the loading, and fades that out.
        if (screenMargin() && !marginsWereOpen) {
            ForgetShownMargins();
            m_shownMargins = CopyMargins();
        }
        Bitmap16Bit::marginsOpen = screenMargin() != 0;
    } else if (newWindow->IsFullScreen()) {
        CloseMargins();
    }
    if (newWindow->Open(newPriority, update)) {
        Bitmap16Bit::marginsOpen = marginsWereOpen;
        if (marginsWereOpen && m_savedMargins)
            RestoreMargins();
        return;
    }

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
    OpenOrCloseMargins();
}

void heroWindowManager::CloseMargins()
{
    if (Bitmap16Bit::marginsOpen)
        SaveMargins();
    Bitmap16Bit::marginsOpen = false;
    FrameMargins();
}

// The margins belong to the adventure map and to what stands on it. A
// window that fills the game's screen above the map closes them.
bool heroWindowManager::MarginsAreOpenWithout(const heroWindow* leaving, bool& mapInStack) const
{
    bool open = false;
    mapInStack = false;
    for (const heroWindow* w = headWindow; w; w = w->nextWindow) {
        if (w == leaving)
            continue;
        if (w->type & heroWindow::WIDE_MAP) {
            open = screenMargin() != 0;
            mapInStack = true;
        } else if (w->IsFullScreen()) {
            open = false;
        }
    }
    return open;
}

void heroWindowManager::OpenOrCloseMargins()
{
    bool mapInStack;
    const bool open = MarginsAreOpenWithout(NULL, mapInStack);
    const bool wereOpen = Bitmap16Bit::marginsOpen;
    Bitmap16Bit::marginsOpen = open;
    if (!open)
        ForgetShownMargins();
    // The map is gone, and what comes next may be a film or the picture of the
    // loading, which open no window. The display keeps the map's margins until
    // then, or fades them out:
    //
    //     display    map|map|map   (fades)   frame|film|frame
    //     buffer     frame|map|frame         frame|film|frame
    if (!open && wereOpen && !mapInStack) {
        m_shownMargins = CopyMargins();
        FrameMargins();
    }
    if (!m_savedMargins)
        return;
    if (open) {
        RestoreMargins();
    } else if (!mapInStack) {
        delete m_savedMargins;
        m_savedMargins = NULL;
    }
}

i32 heroWindowManager::PointerX(i32 x) const
{
    if (!screenMargin() || Bitmap16Bit::marginsOpen)
        return x;
    return x < 0 ? 0 : x >= SCREEN_WIDTH ? SCREEN_WIDTH - 1 : x;
}

// The brown leather of the dialog boxes stands on both sides of a window
// that fills the game's screen. The picture lies on it with a thin gold
// edge and throws a shadow:
//
//     leather        shadow        edge | picture
//     ...............::::::::######=====|
//     40 pixels and more   ->  0
void heroWindowManager::FrameMargins()
{
    if (!screenMargin())
        return;
    Bitmap816* leather = ResourceManager::GetBitmap816("DiBoxBck.pcx");
    if (!leather)
        return;
    Bitmap16Bit canvas(0, 0);
    referenceCanvas(canvas, *screenBitmap);
    const i32 right = screenMargin() + SCREEN_WIDTH;
    for (i32 y = 0; y < SCREEN_HEIGHT; y += leather->GetHeight()) {
        leather->Draw(0, 0, screenMargin(), leather->GetHeight(), &canvas, 0, y, false);
        leather->Draw(0, 0, screenMargin(), leather->GetHeight(), &canvas, right, y, false);
    }
    ResourceManager::Dispose(leather);

    // From the picture outwards.
    static const u8 edge[][3] = {
        { 40, 24, 8 }, { 230, 200, 110 }, { 150, 110, 40 }, { 40, 24, 8 }
    };
    const i32 edgeWidth = sizeof(edge) / sizeof(edge[0]);
    const i32 shadowWidth = 40;
    const i32 darkest = 115;  // of 256
    for (i32 distance = 0; distance < shadowWidth; ++distance) {
        const i32 columns[2] = { screenMargin() - 1 - distance, right + distance };
        const u32 light = darkest + (256 - darkest) * distance / shadowWidth;
        for (i32 side = 0; side < 2; ++side) {
            for (i32 y = 0; y < SCREEN_HEIGHT; ++y) {
                u16* pixel = canvas.GetMap(columns[side], y);
                if (distance < edgeWidth) {
                    *pixel = static_cast<u16>(RGBto16(
                        edge[distance][0], edge[distance][1], edge[distance][2]));
                    continue;
                }
                const u32 color = *pixel;
                *pixel = static_cast<u16>(
                    (((color & Bitmap16Bit::red_mask) * light >> 8) & Bitmap16Bit::red_mask)
                    | (((color & Bitmap16Bit::green_mask) * light >> 8) & Bitmap16Bit::green_mask)
                    | (((color & Bitmap16Bit::blue_mask) * light >> 8) & Bitmap16Bit::blue_mask));
            }
        }
    }
}

bool heroWindowManager::IsTopWindow(const heroWindow* window) const
{
    return window && window == tailWindow;
}

// The display has another shape. Everything on the screen has its place in
// it, so the new margins wait for the adventure map to rest, or for a screen
// without the map:
//
//     display   |  4:3  |        16:9
//     game      |  map  |  town  |  map
//     margins   |   0   |   0    |  132
void heroWindowManager::FitScreen()
{
#if HOMM3_WIDE_SCREEN
    // A click that still waits was meant for the screen as it is.
    if (!platform::windowMarginWaits() || gpInputManager->iHead != gpInputManager->iTail || status != STATUS_ACTIVE || !screenBitmap
        || isWaitingForFadeIn || VideoPlaying())
        return;
    bool mapInStack;
    MarginsAreOpenWithout(NULL, mapInStack);
    if (mapInStack && !gpAdvManager->MayFitScreen())
        return;

    const i32 marginBefore = screenMargin();
    const i32 columnsBefore = mapViewExtraColumns();
    Bitmap16Bit picture(SCREEN_WIDTH, SCREEN_HEIGHT);
    picture.Grab(screenBitmap, 0, 0);
    ForgetShownMargins();
    delete m_savedMargins;
    m_savedMargins = NULL;

    gpMouseManager->Disable();
    platform::takeWindowMargin();
    FitBackBuffer();
    picture.Draw(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, screenBitmap, 0, 0, false);
    Bitmap16Bit::marginsOpen = mapInStack && screenMargin() != 0;
    if (!Bitmap16Bit::marginsOpen)
        FrameMargins();
    gpMouseManager->Enable();
    if (mapInStack)
        gpAdvManager->FitScreen(screenMargin() - marginBefore,
                                mapViewExtraColumns() - columnsBefore);
    UpdateScreen();
#endif
}

// Both margins, side by side.
Bitmap16Bit* heroWindowManager::CopyMargins() const
{
    Bitmap16Bit* margins = new Bitmap16Bit(2 * screenMargin(), SCREEN_HEIGHT);
    Bitmap16Bit canvas(0, 0);
    referenceCanvas(canvas, *screenBitmap);
    canvas.Draw(0, 0, screenMargin(), SCREEN_HEIGHT, margins, 0, 0, false);
    canvas.Draw(screenMargin() + SCREEN_WIDTH, 0, screenMargin(), SCREEN_HEIGHT,
                margins, screenMargin(), 0, false);
    return margins;
}

void heroWindowManager::DrawMargins(const Bitmap16Bit& margins)
{
    Bitmap16Bit canvas(0, 0);
    referenceCanvas(canvas, *screenBitmap);
    margins.Draw(0, 0, screenMargin(), SCREEN_HEIGHT, &canvas, 0, 0, false);
    margins.Draw(screenMargin(), 0, screenMargin(), SCREEN_HEIGHT,
                 &canvas, screenMargin() + SCREEN_WIDTH, 0, false);
}

void heroWindowManager::SaveMargins()
{
    delete m_savedMargins;
    m_savedMargins = CopyMargins();
}

// The window that closes is still to be seen until the game has drawn the
// map. Its frame stays as long (UpdateScreen):
//
//     display    frame|window|frame   ...   map|map|map
//     buffer     map  |window|map           map|map|map
void heroWindowManager::RestoreMargins()
{
    ForgetShownMargins();
    m_shownMargins = CopyMargins();
    DrawMargins(*m_savedMargins);
    delete m_savedMargins;
    m_savedMargins = NULL;
}

void heroWindowManager::UpdatePicture()
{
    if (!m_shownMargins) {
        UpdateScreen();
        return;
    }
    if (isWaitingForFadeIn)
        return;
    gpMouseManager->Disable();
    BlitToScreenWithPointer(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
    gpMouseManager->Enable();
}

void heroWindowManager::ForgetShownMargins()
{
    delete m_shownMargins;
    m_shownMargins = NULL;
}

void heroWindowManager::RemoveWindow(heroWindow* killWindow)
{
    if (!killWindow)
        return;
    ForgetFocus(killWindow);
    // One that puts back what it stood on shows that as it closes.
    bool mapInStack;
    if (m_savedMargins && MarginsAreOpenWithout(killWindow, mapInStack))
        RestoreMargins();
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
    OpenOrCloseMargins();
}

// Each nested try restores one part of the dialog state on failure.
// Cleanup runs in reverse order, just as on a normal return.
//
//     enter                      leave
//     disable menus     <---->   restore menus at depth zero
//       set dialog flag <---->   clear flag
//         sleep windows <---->   wake windows
//           add dialog  <---->   remove dialog
i32 heroWindowManager::DoDialog(heroWindow* dialogWindow,
                                TDialogHandler dialogFunction, i32 bFadeIn)
{
    i32 endFlag;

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
                    i32 result;
                    i32 told = 0;
                    while (!endFlag) {
                        PollSound();
                        Process1WindowsMessage();
                        if (!CarryOutGesture(msg) && !TellMenuPointer(dialogWindow, told, msg))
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
i32 heroWindowManager::DoDialogDraw(heroWindow* dialogWindow,
                                    TDialogHandler dialogFunction,
                                    TDialogHandler dialogDrawFunction,
                                    i32 bFadeIn)
{
    i32 endFlag;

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
                    i32 result;
                    dialogDrawFunction(msg);
                    if (bFadeIn)
                        gpWindowManager->FadeScreen(
                            FADE_FROM_BLACK, DEFAULT_FADE_SPEED, false);
                    gpInputManager->Flush();
                    dialogReturn = DIALOG_RETURN_NONE;
                    while (!endFlag) {
                        PollSound();
                        Process1WindowsMessage();
                        if (!CarryOutGesture(msg))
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

void heroWindowManager::UpdateScreen(i32 x, i32 y, i32 width, i32 height)
{
    if (isWaitingForFadeIn)
        return;
    gpMouseManager->Disable();
    PollSound();
    // An update as wide as the game's screen shows the margins too.
    if (x <= 0 && x + width >= SCREEN_WIDTH) {
        x = -screenMargin();
        width = canvasWidth();
    }
    if (x < -screenMargin())
        x = -screenMargin();
    if (y < 0)
        y = 0;
    if (x + width > SCREEN_WIDTH + screenMargin())
        width = SCREEN_WIDTH + screenMargin() - x;
    if (y + height > SCREEN_HEIGHT)
        height = SCREEN_HEIGHT - y;
    // The map is drawn again, and the margins come with it.
    if (m_shownMargins && width >= SCREEN_WIDTH / 2 && height >= SCREEN_HEIGHT / 2) {
        ForgetShownMargins();
        x = -screenMargin();
        y = 0;
        width = canvasWidth();
        height = SCREEN_HEIGHT;
    }
    BlitToScreenWithPointer(x, y, width, height);
    gpMouseManager->Enable();
    PollSound();
}

// DirectDraw rectangles exclude the right and bottom edges.
void heroWindowManager::BlitToScreenWithPointer(i32 x, i32 y, i32 w, i32 h)
{
    RECT tempRect;
    if (w <= 0 || h <= 0)
        return;
    tempRect.left = x;
    tempRect.top = y;
    tempRect.right = x + w;
    tempRect.bottom = y + h;
    RobAppBlit(&tempRect);
    HOMM3_CHECK_SHOWN();
}

void heroWindowManager::FadeScreen(i32 inOut, i32 speed, bool expect_fadein)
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
void heroWindowManager::ScreenShot()
{
    static i32 currScreenShot = 1;
    char name[16];
    sprintf(name, "SHOT%04d.PCX", currScreenShot);
    ++currScreenShot;
    gpInputManager->Flush();
}

// Save the visible part of the old image before drawing the new one.
void heroWindowManager::SaveFizzleSourceX(i32 startX, i32 startY, i32 width,
                                          i32 height)
{
    if (!bShowIt)
        return;
    const i32 margin = screenBitmap->GetMargin();
    if (startX < -margin) {
        width += startX + margin;
        startX = -margin;
    }
    if (startY < 0) {
        height += startY;
        startY = 0;
    }
    if (startX + width > SCREEN_WIDTH + margin)
        width = SCREEN_WIDTH + margin - startX;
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
void heroWindowManager::FizzleForwardX(i32 startX, i32 startY, i32 width,
                                       i32 height, i32 iFadeTime)
{
    const i32 DEFAULT_FADE_TIME = 33;
    i32 frame;
    if (!bShowIt)
        return;
    const i32 margin = screenBitmap->GetMargin();
    if (startX < -margin) {
        width += startX + margin;
        startX = -margin;
    }
    if (startY < 0) {
        height += startY;
        startY = 0;
    }
    if (startX + width > SCREEN_WIDTH + margin)
        width = SCREEN_WIDTH + margin - startX;
    if (startY + height > SCREEN_HEIGHT)
        height = SCREEN_HEIGHT - startY;

    if (width <= 0 || height <= 0)
        return;
    i32 iColorCyclingSave = colorCyclingOn;
    colorCyclingOn = 0;
    if (iFadeTime == USE_DEFAULT_FADE_TIME)
        iFadeTime = DEFAULT_FADE_TIME;

    Bitmap16Bit bmpFizzleTarget(width, height);
    bmpFizzleTarget.Grab(screenBitmap, startX, startY);

    for (frame = 0; frame < 8; frame++) {
        u32 next_frame_time = GameTime::Get() + iFadeTime;
        const i32 FRACTION_BITS = 16;
        const i32 factor = (frame << FRACTION_BITS) / 8;

        const u16* src = bmpFizzleTarget.GetMap();
        u16* dst = screenBitmap->GetMap(startX, startY);
        const u16* odst = bmpFizzleSource->GetMap();

        for (i32 y = 0; y < height; y++) {
            u16* d = dst;
            const u16* s = src;
            const u16* od = odst;
            for (i32 x = 0; x < width; x++) {
                const i32 oldRed = *od & Bitmap16Bit::red_mask;
                i32 toRed = *s & Bitmap16Bit::red_mask;
                const i32 og = *od & Bitmap16Bit::green_mask;
                i32 toGreen = *s & Bitmap16Bit::green_mask;
                const i32 oldBlue = *od & Bitmap16Bit::blue_mask;
                i32 toBlue = *s & Bitmap16Bit::blue_mask;
                const i32 outRed =
                    ((toRed - oldRed) * factor >> FRACTION_BITS) + oldRed;
                const i32 outGreen =
                    ((toGreen - og) * factor >> FRACTION_BITS) + og;
                const i32 outBlue =
                    ((toBlue - oldBlue) * factor >> FRACTION_BITS) + oldBlue;
                *d = static_cast<u16>(
                    (outRed & Bitmap16Bit::red_mask)
                    | (outGreen & Bitmap16Bit::green_mask)
                    | (outBlue & Bitmap16Bit::blue_mask));
                d++;
                s++;
                od++;
            }
        // Each bitmap has its own pitch in bytes.
            dst = reinterpret_cast<u16*>(
                reinterpret_cast<u8*>(dst) + screenBitmap->GetPitch());
            src = reinterpret_cast<const u16*>(
                reinterpret_cast<const u8*>(src) + bmpFizzleTarget.GetPitch());
            odst = reinterpret_cast<const u16*>(
                reinterpret_cast<const u8*>(odst) + bmpFizzleSource->GetPitch());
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

void heroWindowManager::NextFlashFrame(i32 startX, i32 startY, i32 width,
                                      i32 height, i32 iFadeTime)
{
    u32 next_frame_time = GameTime::Get() + iFadeTime;
    PollSound();
    BlitToScreenWithPointer(startX, startY, width, height);
    GameTime::DelayTil(next_frame_time);
}

// Never called. Alternate the two images three times, ending on the saved
// source. The default interval is 100 milliseconds.
void heroWindowManager::Flash(i32 startX, i32 startY, i32 width, i32 height,
                             i32 iFadeTime)
{
    const i32 DEFAULT_FADE_TIME = 100;
    if (!bShowIt)
        return;
    const i32 margin = screenBitmap->GetMargin();
    if (startX < -margin) {
        width += startX + margin;
        startX = -margin;
    }
    if (startY < 0) {
        height += startY;
        startY = 0;
    }
    if (startX + width > SCREEN_WIDTH + margin)
        width = SCREEN_WIDTH + margin - startX;
    if (startY + height > SCREEN_HEIGHT)
        height = SCREEN_HEIGHT - startY;
    if (width <= 0 || height <= 0)
        return;
    i32 iColorCyclingSave = colorCyclingOn;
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
void heroWindowManager::FadeBlit(i32 sx, i32 sy, i32 sw, i32 sh,
                                 const Bitmap816* src_bmp, i32 dx, i32 dy,
                                 bool tblit, i32 nframes, i32 period)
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
    const u16* spal = src_bmp->GetPalette().Palette;
    for (i32 frame = 1; frame <= nframes; ++frame) {
        u32 next_frame_time = GameTime::Get() + period;
        const i32 shift = 16;
        const i32 factor = (frame << shift) / nframes;
        const u8* src = src_bmp->GetMap(sx, sy);
        u16* dst = screenBitmap->GetMap(dx, dy);
        const u16* odst = saved_dest.GetMap();
        if (tblit) {
            for (i32 y = 0; y < sh; ++y) {
                u16* d = dst;
                const u8* s = src;
                const u16* od = odst;
                for (i32 x = 0; x < sw; ++x) {
                    if (*s) {
                        u16 color = spal[*s];
                        const i32 oldRed = *od & Bitmap16Bit::red_mask;
                        i32 red = color & Bitmap16Bit::red_mask;
                        const i32 og = *od & Bitmap16Bit::green_mask;
                        i32 green = color & Bitmap16Bit::green_mask;
                        const i32 oldBlue = *od & Bitmap16Bit::blue_mask;
                        i32 blue = color & Bitmap16Bit::blue_mask;
                        i32 newRed = ((red - oldRed) * factor >> shift) + oldRed;
                        i32 newGreen = ((green - og) * factor >> shift) + og;
                        i32 newBlue = ((blue - oldBlue) * factor >> shift) + oldBlue;
                        *d = static_cast<u16>(
                            (newRed & Bitmap16Bit::red_mask)
                            | (newGreen & Bitmap16Bit::green_mask)
                            | (newBlue & Bitmap16Bit::blue_mask));
                    }
                    ++d;
                    ++s;
                    ++od;
                }
                dst = reinterpret_cast<u16*>(
                    reinterpret_cast<u8*>(dst) + screenBitmap->GetPitch());
                src += src_bmp->GetPitch();
                odst = reinterpret_cast<const u16*>(
                    reinterpret_cast<const u8*>(odst) + saved_dest.GetPitch());
            }
        } else {
            for (i32 y = 0; y < sh; ++y) {
                u16* d = dst;
                const u8* s = src;
                const u16* od = odst;
                for (i32 x = 0; x < sw; ++x) {
                    u16 color = spal[*s];
                    const i32 oldRed = *od & Bitmap16Bit::red_mask;
                    i32 red = color & Bitmap16Bit::red_mask;
                    const i32 og = *od & Bitmap16Bit::green_mask;
                    i32 green = color & Bitmap16Bit::green_mask;
                    const i32 oldBlue = *od & Bitmap16Bit::blue_mask;
                    i32 blue = color & Bitmap16Bit::blue_mask;
                    i32 newRed = ((red - oldRed) * factor >> shift) + oldRed;
                    i32 newGreen = ((green - og) * factor >> shift) + og;
                    i32 newBlue = ((blue - oldBlue) * factor >> shift) + oldBlue;
                    *d = static_cast<u16>(
                        (newRed & Bitmap16Bit::red_mask)
                        | (newGreen & Bitmap16Bit::green_mask)
                        | (newBlue & Bitmap16Bit::blue_mask));
                    ++d;
                    ++s;
                    ++od;
                }
                dst = reinterpret_cast<u16*>(
                    reinterpret_cast<u8*>(dst) + screenBitmap->GetPitch());
                src += src_bmp->GetPitch();
                odst = reinterpret_cast<const u16*>(
                    reinterpret_cast<const u8*>(odst) + saved_dest.GetPitch());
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
void heroWindowManager::FadeToBlack(i32 speed, bool expect_fadein)
{
    const i32 FADE_PERIOD = 50;
    const i32 FADE_STEPS = 3;
    const u32 red_mask_2 = Bitmap16Bit::red_mask | (Bitmap16Bit::red_mask << 16);
    const u32 green_mask_2 = Bitmap16Bit::green_mask | (Bitmap16Bit::green_mask << 16);
    const u32 blue_mask_2 = Bitmap16Bit::blue_mask | (Bitmap16Bit::blue_mask << 16);
    // What the display shows fades, and the buffer gets its own margins back.
    Bitmap16Bit* const nextMargins = m_shownMargins ? CopyMargins() : NULL;
    if (m_shownMargins)
        DrawMargins(*m_shownMargins);
    ForgetShownMargins();
    Bitmap16Bit canvas(0, 0);
    referenceCanvas(canvas, *screenBitmap);
    Bitmap16Bit bmpFadeSource(canvasWidth(), SCREEN_HEIGHT);
    bmpFadeSource.Grab(&canvas, 0, 0);

    gpMouseManager->Disable();

    for (i32 shift = 0; shift < FADE_STEPS; shift++) {
        u32 next_fade_time = GameTime::Get() + FADE_PERIOD;
        u32 time1 = GameTime::Get();
        u32* dst = reinterpret_cast<u32*>(
            canvas.GetMap());
        const u32* src = reinterpret_cast<const u32*>(
            bmpFadeSource.GetMap());
        for (i32 y = 0; y < SCREEN_HEIGHT; y++) {
            u32* pixelDst = dst;
            const u32* pixelSrc = src;
            for (i32 x = 0; x < canvasWidth() / 2; x++) {
                const u32 r = (*pixelSrc & red_mask_2) >> shift;
                const u32 g = (*pixelSrc & green_mask_2) >> shift;
                const u32 b = (*pixelSrc & blue_mask_2) >> shift;
                *pixelDst = (r & red_mask_2) | (g & green_mask_2)
                    | (b & blue_mask_2);
                pixelDst++;
                pixelSrc++;
            }
            dst = reinterpret_cast<u32*>(
                reinterpret_cast<u8*>(dst) + canvas.GetPitch());
            src = reinterpret_cast<const u32*>(
                reinterpret_cast<const u8*>(src) + bmpFadeSource.GetPitch());
        }
        BlitToScreenWithPointer(-screenMargin(), 0, canvasWidth(),
                                SCREEN_HEIGHT);
        u32 time2 = GameTime::Get();
        if (time2 - time1 > FADE_PERIOD)
            break;
        GameTime::DelayTil(next_fade_time);
    }

    canvas.FillRect(0, 0, canvasWidth(), SCREEN_HEIGHT, 0);
    BlitToScreenWithPointer(-screenMargin(), 0, canvasWidth(),
                            SCREEN_HEIGHT);
    if (expect_fadein) {
        bmpFadeSource.Draw(0, 0, canvasWidth(), SCREEN_HEIGHT,
                           &canvas, 0, 0, false);
    } else if (screenMargin()) {
        // The next screen draws only its own 800 pixels. What stands beside
        // it comes back with it.
        const i32 right = screenMargin() + SCREEN_WIDTH;
        bmpFadeSource.Draw(0, 0, screenMargin(), SCREEN_HEIGHT,
                           &canvas, 0, 0, false);
        bmpFadeSource.Draw(right, 0, screenMargin(), SCREEN_HEIGHT,
                           &canvas, right, 0, false);
    }
    if (nextMargins)
        DrawMargins(*nextMargins);
    delete nextMargins;
}

// Restore quarter and half brightness in turn, then copy the undimmed
// image back to the display.
void heroWindowManager::FadeFromBlack(i32 speed)
{
    const i32 FADE_PERIOD = 50;
    const i32 FADE_STEPS = 3;
    const u32 red_mask_2 = Bitmap16Bit::red_mask | (Bitmap16Bit::red_mask << 16);
    const u32 green_mask_2 = Bitmap16Bit::green_mask | (Bitmap16Bit::green_mask << 16);
    const u32 blue_mask_2 = Bitmap16Bit::blue_mask | (Bitmap16Bit::blue_mask << 16);
    ForgetShownMargins();
    Bitmap16Bit canvas(0, 0);
    referenceCanvas(canvas, *screenBitmap);
    Bitmap16Bit bmpFadeSource(canvasWidth(), SCREEN_HEIGHT);
    bmpFadeSource.Grab(&canvas, 0, 0);

    for (i32 shift = FADE_STEPS - 1; shift > 0; shift--) {
        u32 next_fade_time = GameTime::Get() + FADE_PERIOD;
        u32 time1 = GameTime::Get();
        u32* dst = reinterpret_cast<u32*>(
            canvas.GetMap());
        const u32* src = reinterpret_cast<const u32*>(
            bmpFadeSource.GetMap());
        for (i32 y = 0; y < SCREEN_HEIGHT; y++) {
            u32* pixelDst = dst;
            const u32* pixelSrc = src;
            for (i32 x = 0; x < canvasWidth() / 2; x++) {
                const u32 r = (*pixelSrc & red_mask_2) >> shift;
                const u32 g = (*pixelSrc & green_mask_2) >> shift;
                const u32 b = (*pixelSrc & blue_mask_2) >> shift;
                *pixelDst = (r & red_mask_2) | (g & green_mask_2)
                    | (b & blue_mask_2);
                pixelDst++;
                pixelSrc++;
            }
            dst = reinterpret_cast<u32*>(
                reinterpret_cast<u8*>(dst) + canvas.GetPitch());
            src = reinterpret_cast<const u32*>(
                reinterpret_cast<const u8*>(src) + bmpFadeSource.GetPitch());
        }
        BlitToScreenWithPointer(-screenMargin(), 0, canvasWidth(),
                                SCREEN_HEIGHT);
        u32 time2 = GameTime::Get();
        if (time2 - time1 > FADE_PERIOD)
            break;
        GameTime::DelayTil(next_fade_time);
    }

    bmpFadeSource.Draw(0, 0, canvasWidth(), SCREEN_HEIGHT,
                  &canvas, 0, 0, false);
    BlitToScreenWithPointer(-screenMargin(), 0, canvasWidth(),
                            SCREEN_HEIGHT);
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
